/* bmlight.cpp: shadows and light of the battle models on the map, after the Path of Radiance port.

     map.battle_models_shadow = on | off    on   a soft shadow on the ground in the figure's own shape
     map.battle_models_light = on | off     on   form on the bodies instead of even brightness

   Shadow. The game draws a round spot under every unit (rE fn_800FA264, layer 3 of the camera, when
   ground and units are in the picture). Units with a battle model are left out there and drawn once
   more here: flattened onto the ground by the camera's view matrix, into the picture's alpha only
   (fe10_bm_shadow_state replaces the material just before each display list, gx_aurora.cpp). The alpha
   is copied to a texture and tiles of ground write it back blurred, with a depth test, so that nothing
   standing on the ground is touched. One rectangle over the picture then darkens by it: a pixel is
   darkened once however many shadows meet there. Afterwards the alpha is what the game cleared it to. The
   game sets RGBA6_Z24 once at the start and its 3D battles draw with the picture's alpha: they are black
   in a format without it.

   Light. The scene's light 1 comes nearly from above and lights everything evenly, made for the small map
   models. For battle models: less base light, that light more from the side (GX light 7) and one from the
   camera (light 6) that falls off towards the outlines. Called by rA fn_80013CF0. Only where a light set
   leaves slots 6 and 7 free. Both are scaled so that the figures stay as bright as the scene made them.

   The world's z axis points down. FE10_BM_SHADOW="x,y,dark,blur,lift" (x,y: way of the shadow for one
   unit of height, 0,0 = the scene's light) and FE10_BM_LIGHT="base,key,camera,side,even" are for tuning,
   FE10_TRACE_BMSHADOW=1 prints the units. */
#include <dolphin/gx.h>
#include <dolphin/gx/GXAurora.h>

#include "fe10/endian.h"
#include "fe10/mods.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <unordered_map>
#include <vector>

extern "C" {
extern uint8_t lbl_803EC898[];                          /* the map */
extern uint32_t lbl_803BFAD8[][8];                      /* textures loaded last */
extern uint8_t lbl_804CB086, lbl_804CB0E5;              /* fog type set last; texture coordinates set last */
extern uint32_t lbl_804CB088;                           /* light set loaded last */
float fn_801142F0(void* map, float x, float y);         /* height of the ground */
void* fn_8000F470(void);                                /* the current camera (GCamera) */
void* fn_80010BB0(int set);                             /* light set */
void fn_800183F0(void* actor);                          /* draw an actor's three parts */
void fn_80018434(void* actor);
void fn_80018478(void* actor);
GXColor fn_8002177C(void);                              /* the colour the picture is cleared to */
void fn_8002230C(void);                                 /* forget the cached GX state */
void* fn_80007F3C(void* actor);                         /* model data: +0x3C, +0x40, +0x44 its parts */
uint32_t VIGetRetraceCount(void);
void fe10_bm_tex_forget(void);                          /* gx_aurora.cpp */
/* 0: not drawing a shadow. 1: the material sets nothing but its texture (rA fn_8001444C), so the state stays.
   2: it sets its own, replaced before every display list. 3: as 2, and the next materials must */
int fe10_bm_shadow_on = 0;
}

namespace {
struct Camera {   /* rA GCamera */
    uint16_t flags;
    uint8_t x2, x3;
    float vp[6];
    uint16_t sc[4];
    float proj[4][4], viewProj[4][4], view[3][4];
};
static_assert(offsetof(Camera, view) == 0xA4);
struct Light { uint8_t id, type, x2; int8_t link; uint8_t rgba[4]; float pos[3], dir[3], x20; };
struct LightSet { uint8_t x0, x1, ambient[4], x6[2]; Light lights[8]; };
static_assert(sizeof(Light) == 0x24 && offsetof(LightSet, lights) == 8);

/* the units drawn with a battle model, with their weapon and arrow */
struct Noted { const void* unit; void* actor[3]; int n; uint32_t when; };
std::vector<Noted> gNoted;
std::unordered_map<const void*, uint32_t> gLit;   /* the actors again, for fe10_bm_light: asked for every material of a picture */
bool gLightOn;
Noted* gNow;
struct Shown { const Noted* unit; float x, y; int alpha; };
std::vector<Shown> gShown;

template <size_t N> const float* tune(const char* env, std::array<float, N>& v, bool& read) {
    if (!read) {
        read = true;
        if (const char* e = getenv(env))
            for (size_t i = 0; i < N && *e; i++) {
                char* end;
                v[i] = strtof(e, &end);
                e = *end == ',' ? end + 1 : end;
            }
    }
    return v.data();
}
const float* shadowTune() {
    static std::array<float, 5> v{0.f, 0.f, .6f, 2.f, .02f};
    static bool read;
    return tune("FE10_BM_SHADOW", v, read);
}
const float* lightTune() {
    static std::array<float, 5> v{.6f, .7f, .55f, 2.5f, 1.25f};
    static bool read;
    return tune("FE10_BM_LIGHT", v, read);
}
bool trace() { static const bool t = getenv("FE10_TRACE_BMSHADOW") != nullptr; return t; }

/* the light all others lean on: type 1, a direction. Null: none */
const Light* sun(const LightSet* s) {
    for (const Light& l : s->lights)
        if (l.type == 1) return &l;
    return nullptr;
}
void mul(const float (*a)[4], const float (*b)[4], float (*o)[4]) {
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 4; c++) o[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c] + (c == 3 ? a[r][3] : 0.f);
}
void load(const float (*m)[4]) {
    GXLoadPosMtxImm(m, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
}
void vtx() {
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetNumChans(0);
    GXSetNumIndStages(0);
    GXSetCullMode(GX_CULL_NONE);
}
void stage(GXTevStageID s, GXTexCoordID c, GXTexMapID m, GXTevKAlphaSel k) {
    GXSetTevDirect(s);
    GXSetTevSwapMode(s, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevOrder(s, c, m, GX_COLOR_NULL);
    GXSetTevKAlphaSel(s, k);
    GXSetTevColorIn(s, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO);
    GXSetTevColorOp(s, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(s, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
}
/* a rectangle over the camera's whole picture, drawn in the camera's space so that projection and
   viewport stay as they are. alpha >= 0: sets the picture's alpha; -1: darkens the picture by it */
void cover(const Camera& c, int alpha) {
    static const float kId[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
    const float n = c.proj[2][3] / (c.proj[2][2] - 1.f);   /* near plane, 0 .. -w of GX's depth */
    const float d = std::fabs(n) > 1e-4f && std::isfinite(n) ? std::fabs(n) * 2.f : 2.f;
    vtx();
    load(kId);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    stage(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_TEV_KASEL_K3_A);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_KONST);
    GXSetTevKColor(GX_KCOLOR3, GXColor{0, 0, 0, (u8)std::max(alpha, 0)});
    GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);
    GXSetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
    if (alpha < 0) GXSetBlendMode(GX_BM_BLEND, GX_BL_ZERO, GX_BL_INVDSTALPHA, GX_LO_CLEAR);
    else GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR);
    GXSetColorUpdate(alpha < 0);
    GXSetAlphaUpdate(alpha >= 0);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    for (int i = 0; i < 4; i++) {
        const float x = i == 1 || i == 2 ? 1.f : -1.f, y = i >= 2 ? -1.f : 1.f;
        GXPosition3f32(d * (x + c.proj[0][2]) / c.proj[0][0], d * (y + c.proj[1][2]) / c.proj[1][1], -d);
    }
    GXEnd();
}

/* the picture's alpha as a texture */
alignas(32) uint8_t gMask[640 * 528];
struct Size { u16 w, h; };
Size copy(const Camera& c) {
    const Size s = {(u16)std::clamp(((int)std::ceil(c.vp[0] + c.vp[2]) + 15) & ~15, 16, 640),
                    (u16)std::clamp(((int)std::ceil(c.vp[1] + c.vp[3]) + 7) & ~7, 8, 528)};
    GXSetTexCopySrc(0, 0, s.w, s.h);
    GXSetTexCopyDst(s.w, s.h, GX_CTF_A8, GX_FALSE);
    GXCopyTex(gMask, GX_FALSE);
    GXPixModeSync();
    GXInvalidateTexAll();
    return s;
}

/* the ground tile by tile, kTile strips each. Asking the game for heights is slow and the ground hardly
   ever changes: kept for a while */
constexpr int kTile = 4;
constexpr int kStrip = (kTile + 1) * 2;   /* vertices */
struct Tile { std::array<uint8_t, kTile * (3 + kStrip * 12)> list; uint32_t when; };   /* as a display list */
std::map<uint32_t, Tile> gTiles;
const Tile& tile(int x, int y, uint32_t now) {
    Tile& t = gTiles[(uint32_t)(x + 0x4000) << 16 | (uint32_t)(y + 0x4000)];
    if (t.when && now - t.when < 40 + (uint32_t)(x * 7 + y * 3 & 31)) return t;
    t.when = now ? now : 1;
    float g[kTile + 1][kTile + 1][3];
    for (int j = 0; j <= kTile; j++)
        for (int i = 0; i <= kTile; i++) {
            /* just inside the tile: two tiles at a step have different heights on their common edge */
            const float px = x + (float)i / kTile, py = y + (float)j / kTile;
            const float ix = std::clamp(px, x + .001f, x + .999f), iy = std::clamp(py, y + .001f, y + .999f);
            g[j][i][0] = px, g[j][i][1] = py, g[j][i][2] = fn_801142F0(lbl_803EC898, ix, iy) - shadowTune()[4];
        }
    uint8_t* o = t.list.data();
    for (int j = 0; j < kTile; j++) {
        *o++ = GX_TRIANGLESTRIP | GX_VTXFMT0, *o++ = 0, *o++ = kStrip;
        for (int i = 0; i < kStrip; i++)
            for (int k = 0; k < 3; k++) {
                uint32_t f;
                memcpy(&f, &g[j + (i & 1)][i >> 1][k], 4);
                for (int s = 24; s >= 0; s -= 8) *o++ = (uint8_t)(f >> s);
            }
    }
    return t;
}
/* the tiles write the mask back blurred (8 samples). depth: only where the ground is seen */
void ground(const Camera& c, const std::vector<const Tile*>& tiles, Size s, float dark, float blur, bool depth) {
    static const float kTap[8][2] = {{.35f, 0}, {-.35f, 0}, {0, .35f}, {0, -.35f}, {.7f, .7f}, {-.7f, .7f}, {.7f, -.7f}, {-.7f, -.7f}};
    vtx();
    load(c.view);
    GXTexObj o;
    GXInitTexObj(&o, gMask, s.w, s.h, GX_TF_I8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&o, GX_LINEAR, GX_LINEAR, 0, 0, 0, GX_FALSE, GX_FALSE, GX_ANISO_1);
    GXLoadTexObj(&o, GX_TEXMAP0);
    GXSetNumTexGens(8);
    GXSetNumTevStages(8);
    GXSetTevKColor(GX_KCOLOR3, GXColor{0, 0, 0, (u8)std::lround(dark * 255.f / 8.f)});
    const float sx = .5f * c.vp[2] / s.w, sy = .5f * c.vp[3] / s.h;
    for (int i = 0; i < 8; i++) {
        /* clip x / w -> place in the copy, plus the sample's offset, times w (= -z of the view) */
        const float u = c.vp[0] / s.w + sx + kTap[i][0] * blur / s.w, v = c.vp[1] / s.h + sy + kTap[i][1] * blur / s.h;
        const float p[3][4] = {{sx * c.proj[0][0], 0, sx * c.proj[0][2] - u, 0}, {0, -sy * c.proj[1][1], -sy * c.proj[1][2] - v, 0}, {0, 0, -1, 0}};
        float m[3][4];
        mul(p, c.view, m);
        const u32 id = GX_TEXMTX0 + 3 * i;
        const GXTevStageID t = (GXTevStageID)(GX_TEVSTAGE0 + i);
        GXLoadTexMtxImm(m, id, GX_MTX3x4);
        GXSetTexCoordGen2((GXTexCoordID)(GX_TEXCOORD0 + i), GX_TG_MTX3x4, GX_TG_POS, id, GX_FALSE, GX_PTIDENTITY);
        stage(t, (GXTexCoordID)(GX_TEXCOORD0 + i), GX_TEXMAP0, GX_TEV_KASEL_K3_A);
        GXSetTevAlphaIn(t, GX_CA_ZERO, GX_CA_TEXA, GX_CA_KONST, i ? GX_CA_APREV : GX_CA_ZERO);
    }
    GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);
    GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR);
    GXSetZMode(depth ? GX_TRUE : GX_FALSE, depth ? GX_LEQUAL : GX_ALWAYS, GX_FALSE);
    GXSetColorUpdate(GX_FALSE);
    GXSetAlphaUpdate(GX_TRUE);
    static std::vector<uint8_t> list;   /* one list: every draw of its own wakes Aurora's thread */
    list.clear();
    for (const Tile* t : tiles) list.insert(list.end(), t->list.begin(), t->list.end());
    GXCallDisplayList(list.data(), (u32)list.size());
}
int gAlpha;   /* of the unit being drawn into the mask */
int gState;    /* the mask's state is set, 1 with a part's own texture, 2 with the white one; -1: something else was set since */
bool gSolid;
const Camera* camera() {
    const Camera* c = (const Camera*)fn_8000F470();
    return c && c->proj[3][2] == -1.f ? c : nullptr;   /* perspective */
}
}  // namespace

extern "C" {
/* rE fn_800F7890.cpp: unit m (its actor) and what it holds are being drawn */
void fe10_bm_note(const void* unit, void* actor) {
    const uint32_t now = VIGetRetraceCount();
    gNow = nullptr;
    for (Noted& n : gNoted)
        if (n.unit == unit || now - n.when > 600) { gNow = &n; break; }
    if (!gNow) gNow = &gNoted.emplace_back();
    *gNow = {unit, {actor}, 1, now};
    static uint32_t read = ~0u;
    if (read != now) {
        read = now, gLightOn = fe10_setting_bool("map.battle_models_light", 1);
        if (gLit.size() > 600) gLit.clear();
    }
    gLit[actor] = now;
}
void fe10_bm_note_part(void* actor) {
    if (gNow && gNow->n < 3) gNow->actor[gNow->n++] = actor, gLit[actor] = gNow->when;
}
void fe10_bm_note_end(void) { gNow = nullptr; }
/* A map loaded over another within the 30 pictures that casts_shadow looks back has the old units'
   memory in use again: what goes away must be forgotten at once. */
void fe10_bm_forget(int (*gone)(void*)) {   /* memory is dropped (fe10_bm_heap_reset); gone(actor) = it was in there */
    fe10_bm_tex_forget();
    gNow = nullptr;
    gShown.clear();
    std::erase_if(gNoted, [gone](const Noted& n) { return std::any_of(n.actor, n.actor + n.n, gone); });
    std::erase_if(gLit, [gone](const auto& l) { return gone((void*)l.first); });
}
void fe10_bm_forget_unit(const void* unit) {   /* its models are released */
    fe10_bm_tex_forget();
    gNow = nullptr;
    gShown.clear();
    for (const Noted& n : gNoted)
        if (n.unit == unit)
            for (int i = 0; i < n.n; i++) gLit.erase(n.actor[i]);
    std::erase_if(gNoted, [unit](const Noted& n) { return n.unit == unit; });
}

/* rE fn_800FA264, for every unit that gets a round spot: 1 = it casts its own shadow instead */
int fe10_bm_casts_shadow(const void* unit, float x, float y, int alpha) {
    if (gNoted.empty() || !fe10_setting_bool("map.battle_models_shadow", 1) || !camera()) return 0;
    const uint32_t now = VIGetRetraceCount();
    for (const Noted& n : gNoted)
        if (n.unit == unit) {
            if (now - n.when > 30) return 0;
            gShown.push_back({&n, x, y, alpha});
            return 1;
        }
    return 0;
}

void fe10_bm_shadow_mode(int mode) {
    if (mode != 1) gState = -1;
    fe10_bm_shadow_on = mode;
}
/* The next parts in mode 1 have no holes: a white texture. Without any it would be another pipeline, and
   every change between the two costs Aurora a new draw and a new copy of all matrices. */
void fe10_bm_shadow_solid(int solid) {
    if (solid && gState != 2) {
        alignas(32) static uint8_t white[32];
        memset(white, 0xFF, sizeof white);
        GXTexObj o;
        GXInitTexObj(&o, white, 8, 4, GX_TF_I8, GX_CLAMP, GX_CLAMP, GX_FALSE);
        GXInitTexObjLOD(&o, GX_NEAR, GX_NEAR, 0, 0, 0, GX_FALSE, GX_FALSE, GX_ANISO_1);
        GXLoadTexObj(&o, GX_TEXMAP0);
        memset(lbl_803BFAD8, 0, 32);   /* the game must load its own again */
    }
    if (gState != -1) gState = solid ? 2 : 1;
    gSolid = solid;
}
/* gx_aurora.cpp, before a display list while fe10_bm_shadow_on: only the shape counts */
void fe10_bm_shadow_state(void) {
    if (fe10_bm_shadow_on == 1) {
        if (gState != -1) return;
        gState = gSolid ? 2 : 1;
        GXSetNumTexGens(1);
        lbl_804CB0E5 = 1;
        GXSetNumChans(0);
    }
    GXSetNumTevStages(1);
    const bool tex = lbl_804CB0E5 != 0;   /* cut-out parts (hair, capes) keep their holes */
    stage(GX_TEVSTAGE0, tex ? GX_TEXCOORD0 : GX_TEXCOORD_NULL, tex ? GX_TEXMAP0 : GX_TEXMAP_NULL, GX_TEV_KASEL_1);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, tex ? GX_CA_TEXA : GX_CA_KONST);
    GXSetAlphaCompare(GX_GREATER, 100, GX_AOP_AND, GX_ALWAYS, 0);
    GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR);
    GXSetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
    GXSetCullMode(GX_CULL_NONE);
    GXSetColorUpdate(GX_FALSE);
    GXSetAlphaUpdate(GX_TRUE);
    GXSetDstAlpha(GX_TRUE, (u8)gAlpha);
}

/* rE fn_800FA264, after the spots */
void fe10_bm_shadows(void) {
    std::vector<Shown> shown;
    shown.swap(gShown);
    Camera* cam = (Camera*)camera();
    if (shown.empty() || !cam) return;
    const float* k = shadowTune();
    const uint32_t now = VIGetRetraceCount();
    /* away from the scene's light, as the light on the bodies; not too long */
    float lx = k[0], ly = k[1];
    if (lx == 0.f && ly == 0.f) {
        lx = .5f, ly = -.25f;
        if (const Light* l = sun((const LightSet*)fn_80010BB0(1))) {
            const float h = std::sqrt(l->pos[0] * l->pos[0] + l->pos[1] * l->pos[1]);
            if (h > .01f) {
                const float len = std::clamp(h / std::max(l->pos[2], .1f), .4f, .6f);
                lx = l->pos[0] / h * len, ly = l->pos[1] / h * len;
            }
        }
    }
    float view[3][4];
    memcpy(view, cam->view, sizeof view);
    GXSetFog(GX_FOG_NONE, 0, 1, .1f, 1, GXColor{0, 0, 0, 0});   /* it would tint the darkening */
    AuroraGXBeginMask(1);   /* apart from the picture, which would be split and copied for every step */
    vtx();
    fn_8002230C();   /* the figures' materials set only what the game thinks has changed */

    std::vector<const Tile*> tiles;
    std::map<uint32_t, bool> have;
    AuroraGXSetReuseArrays(true);   /* the figures' vertices were copied when they were drawn themselves */
    auto h = [](float x, float y) { return fn_801142F0(lbl_803EC898, x, y); };
    for (const Shown& s : shown) {
        const float h0 = h(s.x, s.y);
        float sx = (h(s.x + .4f, s.y) - h(s.x - .4f, s.y)) / .8f, sy = (h(s.x, s.y + .4f) - h(s.x, s.y - .4f)) / .8f;
        if (std::fabs(sx) > .8f) sx = 0;   /* a step, not a slope */
        if (std::fabs(sy) > .8f) sy = 0;
        static int n;
        if (trace() && n++ < 200)
            fprintf(stderr, "fe10: bm shadow at %.2f %.2f ground %.2f slope %.2f %.2f way %.2f %.2f parts %d alpha %d\n", s.x, s.y, h0, sx, sy, lx, ly, s.unit->n, s.alpha);
        /* p + t (lx, ly, 1) on the plane z = h0 + sx (px - x) + sy (py - y) */
        const float d = 1.f - sx * lx - sy * ly;
        const float t[4] = {sx / d, sy / d, -1.f / d, (h0 - sx * s.x - sy * s.y) / d}, way[3] = {lx, ly, 1.f};
        float flat[3][4];
        for (int r = 0; r < 3; r++)
            for (int c = 0; c < 4; c++) flat[r][c] = (r == c ? 1.f : 0.f) + way[r] * t[c];
        mul(view, flat, cam->view);
        gAlpha = s.alpha;
        for (int i = 0; i < s.unit->n; i++) {
            void* a = s.unit->actor[i];
            const uint32_t* parts = (const uint32_t*)((const uint8_t*)fn_80007F3C(a) + 0x3C);
            fe10_bm_shadow_mode(2);   /* until a material says it leaves the state alone */
            if (parts[0]) fn_800183F0(a);
            if (parts[1]) fn_80018434(a);
            if (parts[2]) fn_80018478(a);
            AuroraGXPublish();
            fe10_bm_shadow_on = 0;
        }
        const int bx = (int)std::floor(s.x + lx * .8f - 2.f + .5f), by = (int)std::floor(s.y + ly * .8f - 2.f + .5f);
        for (int y = by; y < by + 4; y++)
            for (int x = bx; x < bx + 4; x++) {
                if (x < 0 || y < 0 || x > 63 || y > 63) continue;   /* the game's maps are at most 64 wide */
                if (bool& b = have[(uint32_t)x << 16 | (uint32_t)y]; !b) b = true, tiles.push_back(&tile(x, y, now));
            }
    }
    AuroraGXSetReuseArrays(false);
    memcpy(cam->view, view, sizeof view);
    lbl_804CB088 = 0;   /* a light set loaded meanwhile was turned with the flattened view */
    GXSetDstAlpha(GX_FALSE, 0);

    /* blurred twice: first everywhere, so that no light rim appears around the bodies, then only on
       the ground that is seen */
    Size s = copy(*cam);
    AuroraGXBeginMask(1);
    ground(*cam, tiles, s, 1.f, k[3] * .45f, false);
    s = copy(*cam);
    AuroraGXEndMask();
    cover(*cam, 0);
    ground(*cam, tiles, s, k[2], k[3], true);
    cover(*cam, -1);
    cover(*cam, fn_8002177C().a);

    for (int i = 0; i < 8; i++) GXSetTevKAlphaSel((GXTevStageID)(GX_TEVSTAGE0 + i), GX_TEV_KASEL_1);
    fn_8002230C();
    lbl_804CB086 = 0xFF;   /* fn_80011838 sets the fog again */
}

/* rA fn_80013CF0, before the colour channel is set up: amb = the base light, mask = the lights */
void fe10_bm_light(const void* actor, const void* set, uint8_t* amb, uint8_t* mask) {
    if (!gLightOn || gLit.empty() || fe10_bm_shadow_on) return;
    const auto it = gLit.find(actor);
    if (it == gLit.end() || VIGetRetraceCount() - it->second > 30) return;
    const LightSet* s = (const LightSet*)set;
    const Light* l = sun(s);
    const Camera* c = (const Camera*)fn_8000F470();
    if (!l || !c || !(*mask & 1 << l->id) || s->lights[6].type || s->lights[7].type) return;
    const float* k = lightTune();
    float d[3] = {l->pos[0] * k[3], l->pos[1] * k[3], l->pos[2]};   /* the way the light goes */
    const float n = -1.0e6f / std::max(std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), .01f);
    float pos[3];
    for (int r = 0; r < 3; r++) pos[r] = (c->view[r][0] * d[0] + c->view[r][1] * d[1] + c->view[r][2] * d[2]) * n;
    u8 key[3], eye[3];
    const float strength = l->x2 ? l->x2 / 100.f : 1.f;
    /* as bright as before: a surface that faces the camera gets about what the scene's own light gave it */
    const float len = std::sqrt(l->pos[0] * l->pos[0] + l->pos[1] * l->pos[1] + l->pos[2] * l->pos[2]);
    const float sunZ = len > .01f ? -(c->view[2][0] * l->pos[0] + c->view[2][1] * l->pos[1] + c->view[2][2] * l->pos[2]) / len : 0.f;
    float was = 0, is = 0;
    for (int i = 0; i < 3; i++) {
        const float full = std::min(255.f, amb[i] + l->rgba[i] * strength);
        was += std::min(255.f, amb[i] + l->rgba[i] * strength * std::max(sunZ, 0.f)) - amb[i] * k[0];
        is += full * (k[1] * std::max(pos[2] / 1.0e6f, 0.f) + k[2]);
    }
    const float even = is > 1.f ? std::clamp(k[4] * was / is, .8f, 1.1f) : 1.f;
    static int told;
    if (trace() && told++ < 3) fprintf(stderr, "fe10: bm light base %d %d %d sun %d %d %d x %.2f, faces the camera %.2f, even %.2f\n", amb[0], amb[1], amb[2], l->rgba[0], l->rgba[1], l->rgba[2], strength, sunZ, even);
    for (int i = 0; i < 3; i++) {
        const float full = std::min(255.f, amb[i] + l->rgba[i] * strength);   /* what the game gives a lit face */
        key[i] = (u8)std::min(255.f, full * k[1] * even);
        eye[i] = (u8)std::min(255.f, full * k[2] * even);
        amb[i] = (u8)std::min(255.f, amb[i] * k[0]);
    }
    auto put = [](GXLightID id, float x, float y, float z, const u8* rgb) {
        GXLightObj o;
        GXInitLightPos(&o, x, y, z);
        GXInitLightDir(&o, 0, 0, -1);
        GXInitLightDistAttn(&o, 0, 1, GX_DA_OFF);
        GXInitLightSpot(&o, 0, GX_SP_OFF);
        GXInitLightColor(&o, GXColor{rgb[0], rgb[1], rgb[2], 255});
        GXLoadLightObjImm(&o, id);
    };
    put(GX_LIGHT7, pos[0], pos[1], pos[2], key);
    put(GX_LIGHT6, 0, 0, 1.0e6f, eye);
    *mask = (uint8_t)((*mask & ~(1 << l->id)) | 0xC0);
}
}
