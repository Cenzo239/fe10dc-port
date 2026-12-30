/* unitmenu.cpp: with the mouse, a selected unit's commands stand beside it at once, while the squares it
   can reach stay clickable (docs/port/INPUT.md "Mouse"). After KronoFox's for the Path of Radiance port.

     [input] unit_menu = beside | game     beside    game: the menu at its place, after the move

   - Choosing where to go (rC2 fn_80052FC8, every frame): the entries of the unit menu's definition
     (lbl_803CAA20) say themselves whether they are there where the unit stands. Their state functions build
     target lists on the map's work layers, so those are put back afterwards. A click on one goes on like
     Confirm on the unit's own square, and the game's menu that opens then chooses that entry unseen. Back
     from what it opened: the same picture again, not the game's menu. Move, the first one, only puts the
     menu away, so that no square is hidden; Back brings it back.
   - A click on a square goes there as ever; the game's menu then opens beside the unit. With the keyboard
     it does too; a controller has it at its place.
   - A click on another unit that can still act selects that one.
   - A click on an enemy that some reachable square brings into reach walks there and chooses Attack; the
     target choice starts on that enemy.
   All on the game thread. */
#include "fe10/vcall.h"   /* before the C++ headers: libstdc++ takes the name __is_pointer */
#include "fe10/endian.h"
#include "fe10/host.h"
#include "fe10/input.h"
#include "fe10/mods.h"
#include "fe10/ui.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

extern "C" {
bool fe10_mouse_project(float x, float y, float z, float* u, float* v);   /* mouse.cpp */
extern uint8_t lbl_803CA870[];    /* the action being made: +0 unit, +0xC command, +0xF/+0x10 from, +0x15 movement, +0x16 second move */
extern uint8_t lbl_803E7320[];    /* target list: count, current, entries of 0x24 bytes from +8 (x, y) */
extern uint8_t lbl_803EC898[];    /* map: w, h, +0xD unit ids, +0x710E move costs (s16), 64 per row, and work layers */
extern uint8_t lbl_803CAB38[];    /* GameData: map cursor +0x934 / +0x938 */
extern uint8_t lbl_803CAA20[], lbl_803CAA2C[];   /* the unit menu, that of a unit that has acted */
extern uint8_t lbl_803790D0[];    /* vtable of the map menu's End */
extern uint32_t lbl_804CB160[2];  /* the map menu's definition */
extern uint32_t lbl_804CB700;     /* 0x80 input locked, 0x820 a tutorial demonstration plays the pad */
extern uint8_t* lbl_804CB810;     /* units, 0x3F0 bytes each, from id 1 */
extern void* lbl_804CB5B8;        /* pad object: vtable +0x48 the new presses */
int fn_80050248(void);            /* the state function of Attack */
int fe10_mouse_hand_off;          /* rO fn_800712E8: a hand the mouse does not lead */
void fe10_unitlist_paint(int x, int y, int w, int h, float z, float t, int n, const char* const* names, void* const* items, const uint8_t* states, int over);   /* rO fn_80068EC4.cpp */
void* fn_80085EF8(uint8_t id);    /* menu item process */
void* fn_800677E4(void);          /* the unit under the cursor */
uint8_t fn_80044FEC(void* unit);  /* 6: own, can act; 2: an enemy */
int fn_80067D74(signed char x, signed char y);   /* reachable */
void fn_800620A8(void* gameData, float x, float y);                 /* the map cursor to the square (x, y) */
void fn_8014083C(uint8_t x, uint8_t y, uint8_t move);               /* the way starts again at (x, y) */
void fn_80140864(signed char x, signed char y);                     /* ... goes on to (x, y) */
signed char fn_8012408C(void* unit);                                /* its movement */
void fn_80083DC4(void* proc, int label);
void fn_8013F204(void);                                             /* the reachable squares away */
void fn_800312BC(void);                                             /* the plate "Move" away */
void fn_80114D00(void* map);
float fn_801146A8(void* map, int x, int y, int corner);
}

namespace {
constexpr float kW = 120, kRow = 32, kTop = 20;   /* the list: width, rows, the first one's place, as fn_80069220 */
constexpr float kBottom = 392;                    /* below it stand hud.cpp's buttons, or the game's help bar */
constexpr int kMove = 99;                         /* Entry::index of Move: not one of the definition's */
constexpr int kMap = 0x26240, kList = 0x1208, kCtx = 0x130, kX = 0x102, kY = 0x103;   /* sizes; the unit's square */
const bool gTrace = getenv("FE10_TRACE_MOUSE") != nullptr;

/* Where the window stands beside the unit: the side, how far from it (in widths of the unit) and whether
   level with it, below or above. Kept from one frame to the next, so it stays with the unit. */
struct Spot { bool left = false; int away = 0, level = 0; };
Spot gSpot;   /* the game's menu's */

struct Entry { int index; bool on; std::string name; };
std::vector<Entry> gList;
float gShownX, gShownY;         /* the list's window, 608 wide picture */
int gShownAt = -1000, gOverId;
uint8_t* gUnit;                /* the one the list is for */
int gNow, gTick = -1000;       /* frames; the last with the squares shown */
int gPick = -1;                /* clicked entry (index in the definition) */
bool gMove;                    /* Move was clicked: only the squares */
int8_t gMoveSecond;            /* ... in the first or the second move of this unit */
int gAuto = -1;                /* the game's menu chooses it */
bool gDirect;                  /* ... without a step: back from it is back to the squares */
uint8_t* gMenu;                /* the game's menu standing beside the unit or choosing itself */
uint32_t gMenuDef;             /* its definition: the next menu can get the same memory */
bool gBeside, gPlaced;
int gAct;                      /* fe10_menu_auto: 1 choose, 2 back, 3 done */

void* gSwitch;
int gSwitchAt;
int gTargetX = -1, gTargetY = -1, gTargetAt;   /* the enemy clicked */
int gEndTurnAt = -1000;        /* End Turn clicked: the map menu that opens now chooses End */
int gWindowAt = -1000;         /* the last frame with a menu window of the game */
uint8_t* gMapMenu;

/* menu process (rK menu.h): +0x30 x y w h (s16), +0x3C definition, +0x40 item ids, +0xA4 count, +0xA6 cursor, +0xA8 shown;
   item process: +0x34 item, +0x39 state, +0x3A index in the definition */
uint32_t word(const void* p, int off) {
    uint32_t d;
    memcpy(&d, (const uint8_t*)p + off, 4);
    return d;
}
bool ours(const void* menu) { return gMenu && menu == gMenu && word(menu, 0x3C) == gMenuDef; }
bool isDef(uint32_t def, const void* d) { return def && fe10_p32(def) == d; }
uint8_t* unitNow() {
    const uint32_t p = word(lbl_803CA870, 0);
    return p ? (uint8_t*)fe10_p32(p) : nullptr;
}
bool unseen(const uint8_t* unit) { return (word(unit, 0x10C) & 0x40) != 0; }   /* in the fog of war */
int at(const uint8_t* unit, int off) { return (int8_t)unit[off]; }
bool allowed() {
    static const char* const env = getenv("FE10_HUD");   /* scripted runs stay as they were without it */
    static const bool on = env ? *env != '0' : !getenv("FE10_BOT") && !getenv("FE10_OFFSCREEN") && !getenv("FE10_SHOT");
    return on && !(lbl_804CB700 & 0x820);   /* a tutorial demonstration points at the menu where the game puts it */
}
bool beside() {
    return allowed() && fe10_mouse_enabled() && strcmp(fe10_setting("input.unit_menu", "beside"), "game") != 0;
}
void* entryAt(int i) { return fe10_vcall_vt<void*>(lbl_803CAA20, word(lbl_803CAA20, 4), 0x44, i); }
int entryState(void* e, int i) { return fe10_vcall<int>(e, 0, 0x28, e, i) & 0xFF; }   /* 0 there, 1 chosen first, 2 grey, 3 not there */
std::string entryName(void* e) {
    const char* n = fe10_vcall_vt<const char*>(e, word(e, 0), 0x0C);
    return n ? n : "?";
}
bool isAttack(void* e) { return fe10_vslot(word(e, 0), 0x24) == (void*)fn_80050248 || fe10_vslot(word(e, 0), 0x28) == (void*)fn_80050248 || entryName(e) == "Attack"; }

/* asks the commands without leaving a trace in the map's layers */
struct Ask {
    std::vector<uint8_t> map{lbl_803EC898, lbl_803EC898 + kMap}, list{lbl_803E7320, lbl_803E7320 + kList}, ctx{lbl_803CA870, lbl_803CA870 + kCtx};
    uint8_t* unit = unitNow();
    uint8_t x = unit[kX], y = unit[kY];
    void stand(int tx, int ty) { unit[kX] = (uint8_t)tx, unit[kY] = (uint8_t)ty; }
    ~Ask() {
        memcpy(lbl_803EC898, map.data(), kMap);
        memcpy(lbl_803E7320, list.data(), kList);
        memcpy(lbl_803CA870, ctx.data(), kCtx);
        unit[kX] = x, unit[kY] = y;
    }
};

void ask() {
    gList.clear();
    gUnit = unitNow();
    if (!gUnit) return;
    bool room = false;   /* a square to go to */
    for (int i = 0; i < 64 * 64 && !room; i++)
        room = i != at(gUnit, kX) + 64 * at(gUnit, kY) && fn_80067D74((signed char)(i & 63), (signed char)(i >> 6));
    if (room) gList.push_back({kMove, true, "Move"});
    Ask a;
    for (int i = 0; void* e = entryAt(i); i++) {
        const int s = entryState(e, i);
        if (s != 3) gList.push_back({i, s != 2, entryName(e)});
    }
    if (gTrace) {
        std::string t;
        for (const Entry& e : gList) t += (t.empty() ? "" : ", ") + e.name + (e.on ? "" : " (grey)");
        fprintf(stderr, "fe10-unit: at %d,%d: %s\n", a.x, a.y, t.c_str());
    }
}

/* where the unit stands on the picture (picture units); false: not known now */
struct Box { float x0, y0, x1, y1; };
bool unitBox(const uint8_t* unit, float W, Box& b) {
    const int x = at(unit, kX), y = at(unit, kY);
    b = {1e9f, 1e9f, -1e9f, -1e9f};
    for (int c = 0; c < 8; c++) {
        float u, v;
        if (!fe10_mouse_project((float)(x + (c & 1)), (float)(y + (c >> 1 & 1)), fn_801146A8(lbl_803EC898, x, y, c & 3) + (c & 4 ? 1.1f : 0.f), &u, &v)) return false;
        b.x0 = std::min(b.x0, u * W), b.x1 = std::max(b.x1, u * W);
        b.y0 = std::min(b.y0, v * fe10ui::kH), b.y1 = std::max(b.y1, v * fe10ui::kH);
    }
    return true;
}
bool spotAt(const Box& b, float W, float w, float h, const Spot& s, float& X, float& Y) {
    const float gap = 8, lo = 8, hi = W - 8 - w, end = std::max(8.f, kBottom - h);
    const float step = std::max(12.f, (b.x1 - b.x0) * 0.8f) * (float)s.away;
    X = s.left ? b.x0 - gap - w - step : b.x1 + gap + step;
    Y = s.level == 0 ? (b.y0 + b.y1 - h) * 0.5f : s.level == 1 ? b.y1 + gap : b.y0 - gap - h;
    const bool fits = X >= lo && X <= hi && (!s.level || (Y >= 8 && Y <= end));
    X = std::clamp(X, lo, std::max(lo, hi)), Y = std::clamp(Y, 8.f, end);
    return fits;
}
/* what it would hide: units that a click can mean count most (with the game's menu open: enemies), then
   reachable squares */
struct Seen { float x, y; bool unit; };
void around(const uint8_t* unit, float W, bool units, std::vector<Seen>& v) {
    const int ux = at(unit, kX), uy = at(unit, kY);
    int32_t mw, mh;
    memcpy(&mw, lbl_803EC898, 4), memcpy(&mh, lbl_803EC898 + 4, 4);
    for (int y = std::max(0, uy - 9); y <= std::min({63, mh - 1, uy + 9}); y++)
        for (int x = std::max(0, ux - 9); x <= std::min({63, mw - 1, ux + 9}); x++) {
            const uint8_t id = lbl_803EC898[0xD + x + 64 * y];
            uint8_t* other = id && lbl_804CB810 && !(x == ux && y == uy) ? lbl_804CB810 + (size_t)(id - 1) * 0x3F0 : nullptr;
            const int kind = other && !unseen(other) ? fn_80044FEC(other) : 0;
            const bool counts = kind == 2 || (units && kind == 6);
            if (!counts && !fn_80067D74((signed char)x, (signed char)y)) continue;
            const float z = fn_801146A8(lbl_803EC898, x, y, 0);
            float u, t;
            if (fe10_mouse_project(x + 0.5f, y + 0.5f, z, &u, &t)) v.push_back({u * W, t * fe10ui::kH, counts});
            if (counts && fe10_mouse_project(x + 0.5f, y + 0.5f, z + 1.f, &u, &t)) v.push_back({u * W, t * fe10ui::kH, true});
        }
}
int hidden(const std::vector<Seen>& v, float X, float Y, float w, float h, float W) {
    int n = 0;
    /* the game's windows: the terrain, below it the goal and the turn; what is being done, top right */
    if ((X < W * 0.34f && Y < 88) || (X < W * 0.2f && Y < 176) || (X + w > W * 0.7f && Y < 76)) n += 300;
    for (const Seen& s : v) {
        const float m = s.unit ? 6.f : 0.f;   /* a unit is wider than its middle */
        if (s.x >= X - m && s.x < X + w + m && s.y >= Y - m && s.y < Y + h + m) n += s.unit ? 1000 : 4;
    }
    return n;
}
/* beside the unit, where it hides no unit to click and few reachable squares. false: the unit is not on
   the picture */
bool place(const uint8_t* unit, float W, float w, float h, bool units, bool choose, Spot& spot, float& X, float& Y) {
    Box b;
    if (!unitBox(unit, W, b)) return false;
    if (b.x1 < 0 || b.x0 > W || b.y1 < 0 || b.y0 > fe10ui::kH) return false;
    std::vector<Seen> v;
    around(unit, W, units, v);
    int now = 1 << 30;
    if (!choose) {
        const bool fits = spotAt(b, W, w, h, spot, X, Y);
        if (fits && hidden(v, X, Y, w, h, W) < 1000) return true;
        now = hidden(v, X, Y, w, h, W) / 1000 + (fits ? 0 : 1);   /* the camera moved: only for something better */
    }
    int best = 1 << 30;
    Spot found = spot;
    float bx = X, by = Y;
    for (int level = 0; level < 3; level++)
        for (int away = 0; away < 6; away++)
            for (int left = 0; left < 2; left++) {
                const Spot s{left != 0, away, level};
                float x, y;
                const bool fits = spotAt(b, W, w, h, s, x, y);
                const int n = hidden(v, x, y, w, h, W) + (fits ? 0 : 1000) + away * 7 + (level ? 9 : 0) + left * 5;
                if (n < best) best = n, found = s, bx = x, by = y;
            }
    if (choose || best / 1000 < now) spot = found, X = bx, Y = by;
    return true;
}
/* the game's menu there. The 2D of the game is 608 wide, whatever the picture is */
void placeMenu(bool choose) {
    uint8_t* unit = unitNow();
    if (!unit) return;
    int16_t r[4];
    memcpy(r, gMenu + 0x30, 8);
    float x, y;
    if (!place(unit, 608, r[2], r[3], false, choose, gSpot, x, y)) return;
    r[0] = (int16_t)std::lround(x), r[1] = (int16_t)std::lround(y);
    memcpy(gMenu + 0x30, r, 4);
    gPlaced = true;
}

uint32_t pressed() { return fe10_vcall<uint32_t>(lbl_804CB5B8, 0, 0x48); }
void cursorTo(int x, int y) {
    fn_800620A8(lbl_803CAB38, (float)x, (float)y);
    fe10_mouse_cursor_set();
}
void leave(void* proc, int label) {
    fn_80083DC4(proc, label);
    fn_8013F204();
    fn_800312BC();
}
/* as Confirm on the square (x, y) */
void go(void* proc, int x, int y) {
    const int ux = at(gUnit, kX), uy = at(gUnit, kY);
    if (x == ux && y == uy) fn_8014083C((uint8_t)ux, (uint8_t)uy, (uint8_t)fn_8012408C(gUnit));
    else fn_80140864((signed char)x, (signed char)y);
    cursorTo(x, y);
    leave(proc, 6);
    fe10ui::sound("SFX_SYS_SELECT1");
}

/* the square to attack (tx, ty) from: the unit's own, else the nearest */
bool attackSquare(int tx, int ty, int& bx, int& by) {
    struct Sq { int x, y, cost; };
    std::vector<Sq> sq;
    const int ux = at(gUnit, kX), uy = at(gUnit, kY);
    int32_t mw, mh;
    memcpy(&mw, lbl_803EC898, 4), memcpy(&mh, lbl_803EC898 + 4, 4);
    for (int y = 0; y < mh && y < 64; y++)
        for (int x = 0; x < mw && x < 64; x++) {
            if (std::abs(x - tx) + std::abs(y - ty) > 12 || !fn_80067D74((signed char)x, (signed char)y)) continue;
            int16_t c;
            memcpy(&c, lbl_803EC898 + 0x710E + 2 * (x + 64 * y), 2);
            sq.push_back({x, y, x == ux && y == uy ? -1 : (int)c});
        }
    std::stable_sort(sq.begin(), sq.end(), [](const Sq& p, const Sq& q) { return p.cost < q.cost; });
    Ask a;
    for (const Sq& s : sq) {
        a.stand(s.x, s.y);
        if (fe10_unit_reaches(tx, ty)) return bx = s.x, by = s.y, true;
    }
    return false;
}
}  // namespace

extern "C" {

int fe10_unitmenu_shown(void) {
    return gNow - gTick <= 1 && !gMove && !(lbl_804CB700 & 0x820) && fe10_input_mouse_last() && beside() && !gList.empty();
}
int fe10_unitmenu_window(void) { return gNow - gWindowAt <= 1; }
int fe10_unitmenu_moving(void) { return gNow - gTick <= 1; }
void fe10_unitmenu_look(void) {
    if (gUnit) cursorTo(at(gUnit, kX), at(gUnit, kY));
}
void fe10_unitmenu_frame(void) { gNow++; }

/* the list, drawn by the game's own code, in its picture (608 wide) */
void fe10_unitmenu_paint(void) {
    if (!fe10_unitmenu_shown()) return;
    const int n = (int)gList.size();
    const float h = (float)n * kRow + kTop;
    static Spot spot;
    static const uint8_t* unit;
    static int since, opened;
    const bool fresh = unit != gUnit || gNow - since > 2;
    unit = gUnit, since = gNow;
    if (fresh) opened = gNow;
    float x, y;
    if (!place(gUnit, 608, kW, h, true, fresh, spot, x, y)) return;
    gShownX = x, gShownY = y, gShownAt = gNow;
    std::vector<const char*> names;
    std::vector<void*> items;
    std::vector<uint8_t> states;
    int over = -1;
    for (int i = 0; i < n; i++) {
        const Entry& e = gList[i];
        names.push_back(e.name.c_str());
        items.push_back(e.index == kMove ? nullptr : entryAt(e.index));
        states.push_back(e.on ? 0 : 2);
        if (gOverId == 1001 + e.index) over = i;
    }
    const uint32_t vt = word(lbl_803CAA20, 4);
    const int d = fe10_vcall_vt<int>(lbl_803CAA20, vt, 0x68) + 1;   /* frames the game's takes to open */
    fe10_unitlist_paint((int)std::lround(x), (int)std::lround(y), (int)kW, (int)h, fe10_vcall_vt<float>(lbl_803CAA20, vt, 0x70),
                        std::min(1.f, (float)(gNow - opened + 1) / (float)d), n, names.data(), items.data(), states.data(), over);
}

void fe10_unitmenu_draw(int over, int click) {
    using namespace fe10ui;
    gOverId = over;
    if (!fe10_unitmenu_shown() || gNow - gShownAt > 2) return;
    const float k = width() / 608, x0 = gShownX * k, x1 = (gShownX + kW) * k, top = gShownY + kTop - 4;   /* the letters stand high in their row */
    fe10_hud_zone(1000, x0, gShownY, x1, gShownY + (float)gList.size() * kRow + 32);   /* the window's edge: not the map below it */
    for (size_t i = 0; i < gList.size(); i++) {
        const Entry& e = gList[i];
        const int id = 1001 + e.index;
        fe10_hud_zone(id, x0, top + (float)i * kRow, x1, top + (float)(i + 1) * kRow);
        if (click != id) continue;
        if (e.index == kMove) gMove = true, gMoveSecond = (int8_t)lbl_803CA870[0x16], sound("SFX_SYS_SELECT1");
        else if (e.on) gPick = e.index;
        else sound("SFX_SYS_ERROR1");
    }
}

int fe10_unit_move_tick(void* proc) {
    uint8_t* unit = unitNow();
    if (!unit || !allowed()) return 0;
    const bool second = lbl_803CA870[0x16] != 0;
    if (gNow - gTick > 1 || unit != gUnit) {   /* the squares are shown anew */
        gPick = gAuto = -1;
        gDirect = false, gMenu = nullptr, gAct = 0;
        if (unit != gUnit || gMoveSecond != (int8_t)lbl_803CA870[0x16]) gMove = false;   /* else back from the square it went to */
        if (beside()) ask();
        else gList.clear();
    }
    gUnit = unit;
    gTick = gNow;
    if (lbl_804CB700 & 0x8A0) return 0;
    if (gMove && !fe10_input_mouse_last()) gMove = false;   /* another device took over: Back is the game's */
    if (gMove && (pressed() & 0x800)) {
        gMove = false;
        fe10ui::sound("SFX_SYS_CANCEL1");
        return 1;
    }
    if (gPick >= 0) {
        gAuto = gPick, gPick = -1, gDirect = true;
        go(proc, at(unit, kX), at(unit, kY));
        return 1;
    }
    if (!(pressed() & 0x400) || !fe10_mouse_enabled()) return 0;
    uint8_t* on = (uint8_t*)fn_800677E4();
    if (!on || on == unit || second || unseen(on)) return 0;
    const int kind = fn_80044FEC(on);
    if (kind == 6 && beside() && fe10_input_mouse_last()) {   /* another unit: that one instead (as Back, then Confirm on it) */
        gSwitch = on, gSwitchAt = gNow;
        fn_80114D00(lbl_803EC898);
        leave(proc, 0xA);
        return 1;
    }
    if (kind == 2) {
        int bx, by, index = -1;
        for (int i = 0; void* e = entryAt(i); i++)
            if (index < 0 && isAttack(e)) index = i;
        const int tx = at(on, kX), ty = at(on, kY);
        if (index < 0 || !attackSquare(tx, ty, bx, by)) return 0;
        if (gTrace) fprintf(stderr, "fe10-unit: attack %d,%d from %d,%d\n", tx, ty, bx, by);
        gAuto = index, gDirect = bx == at(unit, kX) && by == at(unit, kY);
        gTargetX = tx, gTargetY = ty, gTargetAt = gNow;
        go(proc, bx, by);
        return 1;
    }
    return 0;
}

void* fe10_unit_switch(void) {
    uint8_t* u = (uint8_t*)gSwitch;
    gSwitch = nullptr;
    gMove = false;   /* no unit is selected */
    if (!u || gNow - gSwitchAt > 60) return nullptr;
    cursorTo(at(u, kX), at(u, kY));
    return u;
}

/* the target choice starts on the enemy that was clicked */
void* fe10_unit_target(void* list, void* first) {
    if (gTargetX < 0) return first;
    const int x = gTargetX, y = gTargetY, n = (int)word(list, 0);
    if (gNow - gTargetAt > 60 * 60) return gTargetX = -1, first;
    for (int i = 0; i < n && i < 128; i++) {
        uint8_t* e = (uint8_t*)list + 8 + i * 0x24;
        if ((int8_t)e[0] == x && (int8_t)e[1] == y) return gTargetX = -1, e;
    }
    return first;
}

/* directmove.cpp */
int fe10_unit_command(int x, int y, int tx, int ty, int enemy) {
    if (!unitNow()) return -1;
    Ask a;
    a.stand(x, y);
    for (int i = 0; void* e = entryAt(i); i++) {
        if (isAttack(e) != (enemy != 0)) continue;
        if (enemy) return fe10_unit_reaches(tx, ty) ? i : -1;
        memset(lbl_803E7320, 0, 4);
        if (entryState(e, i) >= 2) continue;
        const int n = (int)word(lbl_803E7320, 0);
        for (int k = 0; k < n && k < 128; k++) {
            const uint8_t* t = lbl_803E7320 + 8 + k * 0x24;
            if ((int8_t)t[0] == tx && (int8_t)t[1] == ty && !t[2]) return i;
        }
    }
    return -1;
}
void fe10_unit_aim(int entry, int tx, int ty) {
    gAuto = entry, gDirect = false;
    gTargetX = tx, gTargetY = ty, gTargetAt = gNow;
}

void fe10_map_menu_end(void) { gEndTurnAt = gNow; }

void fe10_menu_opened(void* menu) {
    uint8_t* m = (uint8_t*)menu;
    const uint32_t def = word(m, 0x3C);
    const int n = (int8_t)m[0xA4];
    if (isDef(def, lbl_804CB160)) {
        gMapMenu = nullptr;
        const bool end = gNow - gEndTurnAt < 90;   /* later it is a menu the player opened */
        gEndTurnAt = -1000;
        for (int i = 0; end && i < n; i++) {
            const uint8_t* it = (const uint8_t*)fn_80085EF8(m[0x40 + i]);
            if (fe10_p32(word(fe10_p32(word(it, 0x34)), 0)) == (void*)lbl_803790D0) m[0xA6] = m[0xA7] = (uint8_t)i, gMapMenu = m, m[0xA8] = 0;
        }
        return;
    }
    if (!isDef(def, lbl_803CAA20)) return;
    gMenu = nullptr, gAct = 0, gMenuDef = def, gPlaced = false;
    if (!allowed()) return;
    if (gTrace) fprintf(stderr, "fe10-unit: menu %p opened, choice %d, direct %d\n", menu, gAuto, gDirect);
    if (gAuto >= 0) {
        for (int i = 0; i < n; i++) {
            const uint8_t* it = (const uint8_t*)fn_80085EF8(m[0x40 + i]);
            if (it[0x3A] == gAuto && it[0x39] != 2) m[0xA6] = m[0xA7] = (uint8_t)i, gAct = 1;
        }
        gAuto = -1;
        if (!gAct) gDirect = false, gTargetX = -1;
    } else {
        gTargetX = -1;
        const uint8_t* u = unitNow();
        if (gDirect && u && !lbl_803CA870[0x16] && lbl_803CA870[0xF] == u[kX] && lbl_803CA870[0x10] == u[kY]) gAct = 2;
        gDirect = false;
    }
    gBeside = beside() && fe10_input_by_key();
    if (!gBeside && !gAct) return;
    gMenu = m;
    if (gAct) m[0xA8] = 0;
    if (gBeside) placeMenu(true);
}

void fe10_menu_drawn(void* menu) {
    if (allowed()) gWindowAt = gNow;
    if (ours(menu) && gBeside && gPlaced) placeMenu(false);
}

int fe10_menu_auto(void* menu) {
    uint8_t* m = (uint8_t*)menu;
    if (menu == gMapMenu) {
        gMapMenu = nullptr;
        m[0xA8] = 1;
        return isDef(word(m, 0x3C), lbl_804CB160) ? 1 : 0;
    }
    if (!ours(menu) || !gAct) return 0;
    const int a = gAct;
    if (gTrace) fprintf(stderr, "fe10-unit: menu %p act %d, cursor %d of %d\n", menu, a, m[0xA6], m[0xA4]);
    if (a == 1) return gAct = 3, 1;
    /* it has the input again after its choice: back from there, or the choice was refused */
    if (a == 2 || gDirect) return gAct = 0, gDirect = false, gTargetX = -1, gMenu = nullptr, 2;
    gAct = 0;
    m[0xA8] = 1;
    return 0;
}
}
