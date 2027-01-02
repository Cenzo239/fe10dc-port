/* The black lids of closed rooms, seen from behind.
 *
 * Some halls (1-4, 4-E-2, 4-E-4) are boxes: where their walls end, black surfaces cover the world outside. They are laid
 * out for the game's three camera directions, from the front. Since the map camera turns all the way round
 * (mouse.cpp fe10_camera_turn), such a lid can lie between the camera and the floor and hide half of the map.
 * While the camera looks from further round than the game's own directions, they are left out. The walls below them
 * only have an inner side, so that the room is open towards the camera. The background, which has a colour of its own
 * that nobody was meant to see (1-4: light green), is black meanwhile.
 *
 * A lid: triangles that are black at all three corners and higher than kHigh, in a mesh where they cover more than
 * kLarge in all. They share display lists with the rest of the hall, so such a list is written once more without them. */
#include "fe10/input.h"

#include <dolphin/gx.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <tuple>
#include <vector>

extern "C" void fe10_GXCallDisplayList(const void* list, u32 nbytes);

namespace {
constexpr float kTile = 5.f;             /* model units */
constexpr float kHigh = 4.f * kTile, kLarge = 15.f * kTile * kTile;
constexpr int kBlack = 20;
enum : u32 { MTX = 1, POS = 0x200, NRM = 0x400, CLR = 0x1000, TEX0 = 0x4000 };

bool gShown;                             /* left out in this frame */
struct List {
    uint64_t sum = 0;
    std::vector<u8> without;             /* empty: no lid in it */
};
u32 be16(const u8* p) { return p[0] << 8 | p[1]; }
/* of the list and its points: memory is used again by the next map */
uint64_t sumOf(const u8* list, u32 size, const u8* pos) {
    uint64_t h = 1469598103934665603ull;
    const auto add = [&](const u8* p, u32 n) { for (u32 i = 0; i < n; i++) h = (h ^ p[i]) * 1099511628211ull; };
    for (u32 i = 0; i < 8; i++) add(list + (size - std::min(size, 32u)) / 7 * i, std::min(size, 32u));
    add(pos, 48);
    return h;
}
void build(List& out, const u8* dl, u32 size, u32 flags, const u8* pos, int frac, const u8* clr) {
    u32 atPos = flags & MTX ? 1 : 0, atClr = atPos + 2 + (flags & NRM ? 2 : 0), stride = atClr + 2;
    for (int i = 0; i < 8; i++) stride += flags & (TEX0 << i) ? 2 : 0;
    const float scale = 1.f / (float)(1 << frac);
    float area = 0.f;
    std::vector<u8> to;
    const auto lid = [&](const u8* a, const u8* b, const u8* c) {
        float p[3][3], high = -1e9f;
        const u8* v[3] = {a, b, c};
        for (int i = 0; i < 3; i++) {
            const u8* col = clr + 4 * be16(v[i] + atClr);
            if (col[0] > kBlack || col[1] > kBlack || col[2] > kBlack) return false;
            for (int k = 0; k < 3; k++) p[i][k] = (float)(s16)be16(pos + 6 * be16(v[i] + atPos) + 2 * k) * scale;
            high = std::max(high, p[i][1]);
        }
        if (high < kHigh) return false;
        float u[3], w[3];
        for (int k = 0; k < 3; k++) u[k] = p[1][k] - p[0][k], w[k] = p[2][k] - p[0][k];
        const float x = u[1] * w[2] - u[2] * w[1], y = u[2] * w[0] - u[0] * w[2], z = u[0] * w[1] - u[1] * w[0];
        area += 0.5f * std::sqrt(x * x + y * y + z * z);
        return true;
    };
    std::vector<u8> tris;
    for (u32 at = 0; at < size;) {
        const u8 op = dl[at];
        if (op == 0) { at++; continue; }
        if (op < 0x80 || op >= 0xA8 || at + 3 > size) return;   /* not a list of triangles only: left as it is */
        const u32 n = be16(dl + at + 1), kind = op & 0xF8, bytes = 3 + n * stride;
        if (at + bytes > size) return;
        const u8* v = dl + at + 3;
        tris.clear();
        u32 cut = 0;
        const auto tri = [&](u32 a, u32 b, u32 c) {
            const u8 *pa = v + a * stride, *pb = v + b * stride, *pc = v + c * stride;
            if (lid(pa, pb, pc)) { cut++; return; }
            for (const u8* q : {pa, pb, pc}) tris.insert(tris.end(), q, q + stride);
        };
        if (kind == GX_TRIANGLES) for (u32 i = 0; i + 2 < n; i += 3) tri(i, i + 1, i + 2);
        else if (kind == GX_TRIANGLESTRIP) for (u32 i = 0; i + 2 < n; i++) i & 1 ? tri(i + 1, i, i + 2) : tri(i, i + 1, i + 2);
        else if (kind == GX_TRIANGLEFAN) for (u32 i = 1; i + 1 < n; i++) tri(0, i, i + 1);
        else if (kind == GX_QUADS) for (u32 i = 0; i + 3 < n; i += 4) tri(i, i + 1, i + 2), tri(i, i + 2, i + 3);
        else return;
        if (!cut) to.insert(to.end(), dl + at, dl + at + bytes);
        else for (size_t i = 0; i < tris.size();) {             /* at most 65535 points in one go */
            const size_t points = std::min<size_t>((tris.size() - i) / stride, 65535);
            to.insert(to.end(), {(u8)(GX_TRIANGLES | (op & 7)), (u8)(points >> 8), (u8)points});
            to.insert(to.end(), tris.begin() + i, tris.begin() + i + points * stride);
            i += points * stride;
        }
        at += bytes;
    }
    if (area < kLarge) return;
    to.resize((to.size() + 31) / 32 * 32 + (to.empty() ? 32 : 0));
    out.without = std::move(to);
}
}

/* rA fn_80018888, a part of a model is drawn. 1 = done here, without its lids */
extern "C" int fe10_lids_draw(const void* list, u32 size, u32 flags, const void* pos, int frac, const void* clr) {
    if (!(flags & CLR) || !(flags & POS) || flags & ~(MTX | POS | NRM | CLR | 0xFFu * TEX0) || !list || !pos || !clr || !size) return 0;
    if (!fe10_camera_behind()) return 0;
    /* a replaced list stays alive: Aurora may still read it */
    static std::map<std::tuple<const void*, u32, uint64_t>, std::unique_ptr<List>> lists;
    const uint64_t sum = sumOf((const u8*)list, size, (const u8*)pos);
    auto& l = lists[{list, size, sum}];
    if (!l) {
        l = std::make_unique<List>();
        build(*l, (const u8*)list, size, flags, (const u8*)pos, frac, (const u8*)clr);
        static const bool trace = getenv("FE10_TRACE_MOUSE") != nullptr;
        if (trace && !l->without.empty()) fprintf(stderr, "fe10: lids: list %p of %u bytes -> %zu\n", list, size, l->without.size());
    }
    if (l->without.empty()) return 0;
    gShown = true;
    fe10_GXCallDisplayList(l->without.data(), (u32)l->without.size());
    return 1;
}
/* gx_aurora.cpp, at the end of a frame: 1 = the next one begins with black */
extern "C" int fe10_lids_shown(void) {
    const bool was = gShown;
    gShown = false;
    return was;
}
