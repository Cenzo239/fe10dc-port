/* directmove.cpp: the selected unit walks at once where the stick or the d-pad points, instead of a cursor
   with an arrow (docs/port/MODS.md "Direct movement"). After the Path of Radiance port, which follows
   ATMachine/Forerunner's Four Riders.

     input.direct_move = on | off     on

   Player phase, choosing where to go, every step of the game:
   - The unit's model (its place on the map, +4 / +8) walks from the middle of one square to the middle of
     the next, in eight directions, as fast as its class walks, only over squares it can reach and not
     through walls. Its square (+0x102 / +0x103) stays the old one until the move is confirmed, as when the
     game walks it. The map cursor, not drawn, is kept on the model, so everything that asks the cursor works
     as ever.
   - Confirm: the move is made without the walk. Back from the unit menu: the model stands where it was
     confirmed.
   - Back: to where it started.
   - Towards an enemy that a weapon reaches from here, but no step closer keeps in reach: the cursor shows on
     the enemy, Confirm attacks it, Back lets go of it. A door, a chest or whatever else a command of the unit
     menu works on beside the unit is chosen the same way.
   - Fog: a step into a hidden enemy ends the unit's turn there, as in the game. On a square somebody else
     has it first goes back to the last free one.
   - The mouse used last: the game's own way (unitmenu.cpp), also while a tutorial plays the pad.
   Scripted runs have it off (FE10_BOT, FE10_OFFSCREEN, FE10_SHOT) without FE10_HUD=1.
   Game thread. FE10_TRACE_DIRECT=1 logs. */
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
#include <utility>

extern "C" {
extern uint8_t lbl_803CA870[];    /* the action: +0 unit, +0xC command, +0x16 second move */
extern uint8_t lbl_803EC898[];    /* map: +8 first and last column and row, 64 per row: +0xD unit ids, +0x200D seen, +0x300D hidden enemies, +0x710E move costs, +0xF18E taken */
extern uint8_t* lbl_804CB810;     /* units of 0x3F0 bytes, id - 1 */
extern uint8_t lbl_803CAB38[];    /* game data: +0x11 the side whose phase it is, cursor +0x934, camera +0x93C, drawn cursor +0x944, its height +0x94C */
extern uint8_t lbl_804CB830;      /* fog: 1, 2 */
extern void* lbl_804CB5B8;        /* pad object: +0x34 held, +0x48 new presses, +0x50 / +0x54 the stick */
extern uint32_t lbl_804CB700;     /* 0x80 input locked, 0x820 a tutorial demonstration plays the pad */
extern uint8_t lbl_80413510[];    /* the drawn map cursor: +0x6D4 shown */
extern signed char lbl_80369430[16][2];   /* the d-pad's directions */
extern char lbl_80367D50[];       /* +5 the name of the walking motion */
float fn_80113F00(void* map, float x, float y);   /* the ground's height */
float fn_801142F0(void* map, float x, float y);   /* ... for the cursor */
int16_t fn_80115CD8(void* map, signed char x, signed char y);   /* what a square costs the unit */
int fn_80116DB8(void* map, signed char x, signed char y, signed char x2, signed char y2);   /* no wall between two squares */
int fn_80067D74(signed char x, signed char y);    /* it can stay there */
uint8_t fn_80044FEC(void* unit);                  /* 2: an enemy */
void* fn_8000F470(void);                          /* camera: +0x108 its yaw */
void* fn_800F43F0(void* unit);                    /* character data (big-endian): +0x10 -> +0x14 how long a square takes */
int fn_800F0994(const char* name);                /* a motion's number */
void* fn_80102928(void* unit, int motion, int frames, uint16_t flags, void* parent);
void* fn_80102E10(void* unit, int frames, void* p, float degrees, void* parent);   /* turns it */
float fn_80176A4C(float x, float y, float x2, float y2);   /* the direction, degrees */
void fn_80103D50(void* unit, int frames);         /* stands */
void* fn_80103410(void* unit, const uint8_t* path, int flags, void* parent);   /* walks along a path */
void fn_800F3F14(void* unit, float rate);         /* the motion's tempo */
void fn_800F39DC(void* unit);                     /* the model back on the unit's square */
void fn_800453B4(void* action, int command);
int fn_801107A0(void* item, void* unit);          /* a weapon's reach: from */
int fn_801107C0(void* item, void* unit);          /* ... to */
int fe10_weapon_can(void* unit, int slot);        /* rC fn_8004FFF8.cpp */
}

namespace {
constexpr float kDiag = 0.3827f;        /* sin 22.5: more to the side is a diagonal */
constexpr float kAim = 0.866f;          /* cos 30: that far beside the direction a target still counts */
constexpr int kX = 0x102, kY = 0x103;

struct Sq {
    int x = 0, y = 0;
    Sq() = default;
    Sq(int x_, int y_) : x(x_), y(y_) {}
    bool operator==(const Sq& o) const { return x == o.x && y == o.y; }
};

uint8_t* gUnit;            /* being moved */
Sq gAt, gNext;             /* the square it is on or leaves; the one it walks to */
Sq gFree;                  /* the last one it was on that it could stay on */
bool gStep;                /* on its way there */
bool gWalks;               /* the walking motion runs */
float gSpeed, gRate;       /* squares per step of the game; the motion's tempo */
int gAim = -1;             /* what Confirm would do: -1 move, else the unit menu's entry */
Sq gAimAt;
uint8_t* gBackUnit;        /* Confirm was pressed: from gBackFrom to gBackAt */
Sq gBackFrom, gBackAt;
bool gCaught;              /* ran into a hidden enemy */
Sq gThingFrom, gThingAt;   /* the last answer about a square beside it */
int gThing = -1;

template <class T> T rd(const void* p) { T v; memcpy(&v, p, sizeof v); return v; }
template <class T> void wr(void* p, T v) { memcpy(p, &v, sizeof v); }
void* at32(const void* p) {
    const uint32_t v = rd<uint32_t>(p);
    return v ? fe10_p32(v) : nullptr;
}
bool on() {
    static const char* const env = getenv("FE10_HUD");
    static const bool can = env ? *env != '0' : !getenv("FE10_BOT") && !getenv("FE10_OFFSCREEN") && !getenv("FE10_SHOT");
    return can && fe10_setting_bool("input.direct_move", 1);
}
bool trace() {
    static const bool t = getenv("FE10_TRACE_DIRECT") != nullptr;
    return t;
}
template <class R> R pad(unsigned slot) { return fe10_vcall<R>(lbl_804CB5B8, 0, slot); }
uint8_t* acting() { return (uint8_t*)at32(lbl_803CA870); }
Sq home(const uint8_t* u) { return {(int8_t)u[kX], (int8_t)u[kY]}; }
bool inside(Sq s) {
    const int8_t* b = (const int8_t*)lbl_803EC898 + 8;
    return s.x >= std::max<int>(b[0], 0) && s.y >= std::max<int>(b[1], 0) && s.x < b[2] && s.y < b[3];
}
uint8_t layer(int base, Sq s) { return lbl_803EC898[base + s.x + 64 * s.y]; }
bool reach(Sq s) { return inside(s) && rd<int16_t>(lbl_803EC898 + 0x710E + 2 * (s.x + 64 * s.y)) >= 0; }
bool open(Sq a, Sq b) { return reach(b) && fn_80116DB8(lbl_803EC898, (signed char)b.x, (signed char)b.y, (signed char)a.x, (signed char)a.y); }
bool stays(Sq s) { return fn_80067D74((signed char)s.x, (signed char)s.y) != 0; }
bool fog() { return lbl_804CB830 == 1 || lbl_804CB830 == 2; }
float px(const uint8_t* u) { return rd<float>(u + 4); }
float py(const uint8_t* u) { return rd<float>(u + 8); }
int sign(float v) { return v > 0 ? 1 : -1; }
int apart(Sq a, Sq b) { return std::abs(a.x - b.x) + std::abs(a.y - b.y); }

void put(uint8_t* u, float x, float y) {
    wr(u + 4, x), wr(u + 8, y), wr(u + 0xC, fn_80113F00(lbl_803EC898, x, y));
}
void motion(uint8_t* u, bool walk) {
    if (walk == gWalks) return;
    gWalks = walk;
    if (walk) fn_80102928(u, fn_800F0994(lbl_80367D50 + 5), 8, 0, nullptr);
    else fn_80103D50(u, 8);
    fn_800F3F14(u, walk ? gRate : 1.f);
}
void turn(uint8_t* u, float x, float y) {   /* towards (x, y); +0xC4 degrees x 64 */
    float now = rd<int16_t>(u + 0xC4) / 64.f;
    now += std::remainder(fn_80176A4C(px(u), py(u), x, y) - now, 360.f) * 0.3f;
    fn_80102E10(u, 0, nullptr, std::fmod(now + 720.f, 360.f), nullptr);
}
void letGo() {   /* the model is somebody else's again */
    gUnit = nullptr, gStep = false, gAim = -1, gThing = -1;
}
/* game steps per square, as the game's walk has them (rE fn_800FF998, fn_800FDDE8) */
int pace(uint8_t* u) {
    const uint8_t* d = (const uint8_t*)fn_800F43F0(u);
    const uint32_t s = d ? __builtin_bswap32(rd<uint32_t>(d + 0x10)) : 0;
    const uint8_t* m = s ? (const uint8_t*)fe10_p32(s) : nullptr;
    int ms = m ? m[0x14] * 10 : 200;
    if (u[0xC6]) ms = ms * 100 / u[0xC6];
    return std::max(4, (int)(ms / 16.666666f));
}
void start(uint8_t* u) {
    letGo();
    gUnit = u;
    const int own = pace(u), p = std::clamp(own, 8, 12);   /* the slow classes: as fast as soldiers */
    gSpeed = 1.f / p;
    gRate = std::clamp((float)own / p, 1.f, 2.f);
    gWalks = false, gCaught = false;
    gAt = home(u);
    if (gBackUnit == u && gBackFrom == gAt && reach(gBackAt)) {
        gAt = gBackAt;
        put(u, gAt.x + 0.5f, gAt.y + 0.5f);
    }
    gFree = gAt;
    gBackUnit = nullptr;
    if (trace()) fprintf(stderr, "fe10-direct: from %d,%d, %d steps per square (own %d)\n", gAt.x, gAt.y, p, own);
}

/* the way pushed, +x and +y of the map: the stick, turned with the camera, or the d-pad */
bool pushed(float& x, float& y) {
    const float sx = (float)pad<int>(0x50), sy = (float)pad<int>(0x54);
    if (sx * sx + sy * sy > 400) {
        const uint8_t* cam = (const uint8_t*)fn_8000F470();
        const float a = cam ? -rd<float>(cam + 0x108) * 0.017453292f : 0.f, c = std::cos(a), s = std::sin(a);
        x = c * sx - s * sy, y = -(s * sx + c * sy);
    } else {
        const signed char* d = lbl_80369430[fe10_camera_pad(pad<uint32_t>(0x34) & 0xF)];
        x = d[0], y = d[1];
    }
    const float len = std::hypot(x, y);
    if (len < 0.01f) return false;
    x /= len, y /= len;
    return true;
}

/* the next square that way; a way that is blocked slides along what blocks it */
bool choose(float x, float y, Sq& to) {
    const float ax = std::fabs(x), ay = std::fabs(y);
    const Sq h{gAt.x + sign(x), gAt.y}, v{gAt.x, gAt.y + sign(y)}, d{h.x, v.y};
    auto take = [&](Sq s) { return open(gAt, s) ? (to = s, true) : false; };
    if (ax > kDiag && ay > kDiag) {
        if ((open(gAt, h) && open(h, d)) || (open(gAt, v) && open(v, d))) return to = d, true;
        return ax >= ay ? take(h) || take(v) : take(v) || take(h);
    }
    return ax >= ay ? take(h) || (ay > 0.15f && take(v)) : take(v) || (ax > 0.15f && take(h));
}

bool hits(uint8_t* u, int dist) {
    for (int i = 0; i < 7; i++) {
        void* item = at32(u + 0x1BC + i * 0x28);
        if (!item) break;
        if (fe10_weapon_can(u, i) && dist >= (uint8_t)fn_801107A0(item, u) && dist <= (uint8_t)fn_801107C0(item, u)) return true;
    }
    return false;
}
bool enemyAt(uint8_t* u, Sq s) {
    if (!inside(s)) return false;
    const int id = layer(0xD, s);
    if (!id) return false;
    uint8_t* o = lbl_804CB810 + (id - 1) * 0x3F0;
    return o != u && fn_80044FEC(o) == 2 && !(fog() && !layer(0x200D, s));
}
bool enemyThatWay(uint8_t* u, float x, float y, Sq& out) {
    float best = kAim - 0.001f;
    int bestDist = 99;
    for (int dy = -10; dy <= 10; dy++)
        for (int dx = -10; dx <= 10; dx++) {
            const Sq s{gAt.x + dx, gAt.y + dy};
            const int dist = std::abs(dx) + std::abs(dy);
            if (!dist || dist > 10) continue;
            const float c = (dx * x + dy * y) / std::hypot((float)dx, (float)dy);
            if (c < best || (c < best + 0.002f && dist >= bestDist) || !enemyAt(u, s) || !hits(u, dist)) continue;
            best = c, bestDist = dist, out = s;
        }
    return bestDist < 99;
}
/* a door, a chest: the entry of the unit menu that works on the square beside it */
int thingThatWay(float x, float y, Sq& out) {
    Sq s = gAt;
    if (std::fabs(x) >= kAim) s.x += sign(x);
    else if (std::fabs(y) >= kAim) s.y += sign(y);
    else return -1;
    if (!inside(s) || layer(0xD, s)) return -1;
    if (gThing == -1 || !(gThingFrom == gAt) || !(gThingAt == s)) {
        gThingFrom = gAt, gThingAt = s;
        gThing = fe10_unit_command(gAt.x, gAt.y, s.x, s.y, 0);
        if (gThing < 0) gThing = -2;   /* asked, none */
    }
    out = s;
    return gThing >= 0 ? gThing : -1;
}
/* rough ground slows it down as much as it costs */
float slowed(Sq s) { return 1.f / std::clamp<int>(fn_80115CD8(lbl_803EC898, (signed char)s.x, (signed char)s.y), 1, 3); }
bool enemyHides(Sq to) {
    const Sq by[3] = {to, {to.x, gAt.y}, {gAt.x, to.y}};
    for (int i = 0; i < (to.x != gAt.x && to.y != gAt.y ? 3 : 1); i++)
        if (reach(by[i]) && (layer(0x300D, by[i]) & 1)) return true;
    return false;
}

void cursorOn(uint8_t* u) {
    const float x = px(u), y = py(u);
    Sq s = gAt;
    if (gStep && std::hypot(gNext.x + 0.5f - x, gNext.y + 0.5f - y) < std::hypot(gAt.x + 0.5f - x, gAt.y + 0.5f - y)) s = gNext;
    const float cx = gAim >= 0 ? gAimAt.x + 0.5f : x, cy = gAim >= 0 ? gAimAt.y + 0.5f : y;
    uint8_t* g = lbl_803CAB38;
    wr(g + 0x934, s.x + 0.5f), wr(g + 0x938, s.y + 0.5f);
    wr(g + 0x93C, x), wr(g + 0x940, y);
    wr(g + 0x944, cx), wr(g + 0x948, cy);
    wr(g + 0x94C, std::min(fn_801142F0(lbl_803EC898, x, y), rd<float>(lbl_803EC898 + 0x1D428)));
}

/* a decision in the middle of a square: 0 stay, 1 go to gNext */
bool decide(uint8_t* u, float x, float y) {
    const int was = gAim;
    const Sq wasAt = gAimAt;
    gAim = -1;
    Sq to, target;
    const bool free = lbl_803CA870[0x16] == 0;   /* the second move has no action */
    const bool step = choose(x, y, to);
    const bool here = free && stays(gAt);
    if (here && enemyThatWay(u, x, y, target) && !(step && hits(u, apart(to, target)))) {
        const int attack = was >= 0 && wasAt == target ? was : fe10_unit_command(gAt.x, gAt.y, target.x, target.y, 1);
        if (attack >= 0) gAim = attack, gAimAt = target;
    }
    if (gAim < 0) {
        if (step && enemyHides(to)) {
            gCaught = true;
            if (!(gAt == gFree)) return gNext = gFree, gStep = true;
            return false;
        }
        if (step && to == Sq(gAt.x + (std::fabs(x) >= kAim ? sign(x) : 0), gAt.y + (std::fabs(y) >= kAim ? sign(y) : 0))) return gNext = to, gStep = true;
        if (const int thing = here ? thingThatWay(x, y, target) : -1; thing >= 0) gAim = thing, gAimAt = target;
        else if (step) return gNext = to, gStep = true;
    }
    if (trace() && gAim >= 0 && (gAim != was || !(gAimAt == wasAt))) fprintf(stderr, "fe10-direct: aims at %d,%d, entry %d\n", gAimAt.x, gAimAt.y, gAim);
    return false;
}
void goHome(uint8_t* u) {
    motion(u, false);
    fn_800F39DC(u);
    letGo();
}
}  // namespace

extern "C" {

/* rC2 fn_80052834, instead of the cursor's own step: 0 the game's cursor and arrow, 1 neither, 2 the cursor on a target */
int fe10_direct_follow(void) {
    uint8_t* u = acting();
    const uint8_t* team = u ? (const uint8_t*)at32(u + 0xF4) : nullptr;
    const bool can = team && team[8] == 0 && lbl_803CAB38[0x11] == 0 && at32(u + 0xEC) && on() && !fe10_input_mouse_last() && !(lbl_804CB700 & 0x820);
    if (!can) {
        if (gUnit && gUnit == u) {   /* the mouse took over: from the unit's own square */
            goHome(u);
            for (int k : {0x934, 0x93C, 0x944}) wr(lbl_803CAB38 + k, home(u).x + 0.5f), wr(lbl_803CAB38 + k + 4, home(u).y + 0.5f);
        }
        letGo();
        gBackUnit = nullptr;
        return 0;
    }
    /* also when the map is another one since: rewind, a loaded save */
    const float far = gCaught && gStep ? 0.6f + std::hypot((float)(gNext.x - gAt.x), (float)(gNext.y - gAt.y)) : 1.6f;
    if (u != gUnit || std::hypot(px(u) - gAt.x - 0.5f, py(u) - gAt.y - 0.5f) > far) start(u);
    float x = 0, y = 0, left = gSpeed, slow = 1;
    const bool push = !gCaught && !(lbl_804CB700 & 0x80) && pushed(x, y);
    bool moved = false;
    if (push && gStep && (gNext.x - gAt.x) * x + (gNext.y - gAt.y) * y < -0.9f * std::hypot((float)(gNext.x - gAt.x), (float)(gNext.y - gAt.y)))
        std::swap(gAt, gNext);   /* back */
    for (int i = 0; i < 3 && left > 0; i++) {
        if (!gStep && !(push && decide(u, x, y))) break;
        const float tx = gNext.x + 0.5f, ty = gNext.y + 0.5f, dx = tx - px(u), dy = ty - py(u), way = std::hypot(dx, dy);
        slow = slowed(gNext);
        if (way > 0.001f) turn(u, tx, ty);
        if (way <= left * slow) {
            put(u, tx, ty);
            left -= way / slow;
            gAt = gNext, gStep = false;
            if (stays(gAt)) gFree = gAt;
        } else {
            put(u, px(u) + dx / way * left * slow, py(u) + dy / way * left * slow);
            left = 0;
        }
        moved = true;
    }
    motion(u, moved);
    if (gWalks) fn_800F3F14(u, gRate * std::max(slow, 0.6f));
    if (gAim >= 0) turn(u, gAimAt.x + 0.5f, gAimAt.y + 0.5f);
    cursorOn(u);
    if (gAim < 0) lbl_80413510[0x6D4] = 0;
    return gAim >= 0 ? 2 : 1;
}

/* rC2 fn_80052FC8, the buttons: 0 the game's, 1 done, 2 go on as after Confirm */
int fe10_direct_input(void) {
    if (!gUnit || !on() || acting() != gUnit) return 0;
    if (gCaught) return gStep ? 1 : 2;
    const uint32_t down = pad<uint32_t>(0x48);
    if (down & 0x400) return 0;
    if (gAim >= 0 && (down & 0x800)) {
        gAim = -1;
        fe10ui::sound("SFX_SYS_CANCEL1");
        return 1;
    }
    /* the game puts the cursor back on the unit's square and goes on */
    if ((down & 0x1000) || ((down & 0x800) && lbl_803CA870[0x16])) goHome(gUnit);
    return 0;
}

/* rC2 fn_8005386C, the walk after Confirm: the unit walked itself */
int fe10_direct_walked(const void* unit) { return unit && unit == gUnit; }
int fe10_direct_arrive(void* unit, void* proc) {
    uint8_t* u = (uint8_t*)unit;
    if (!u || u != gUnit) return 0;
    motion(u, false);
    if (gCaught) {   /* the game's own command for it: the mark, the sound, the turn is over, no menu */
        if (trace()) fprintf(stderr, "fe10-direct: to %d,%d, caught\n", gAt.x, gAt.y);
        fn_800453B4(lbl_803CA870, 0x25);
        gBackUnit = nullptr, gCaught = false;
    } else {
        gBackUnit = u, gBackFrom = home(u);
        gBackAt = {(int)rd<float>(lbl_803CAB38 + 0x934), (int)rd<float>(lbl_803CAB38 + 0x938)};
        if (gAim >= 0) fe10_unit_aim(gAim, gAimAt.x, gAimAt.y);
        if (trace()) fprintf(stderr, "fe10-direct: to %d,%d, entry %d\n", gBackAt.x, gBackAt.y, gAim);
    }
    letGo();
    static const uint8_t none[2] = {0x40, 0x40};   /* as Confirm on the unit's own square: the menu opens after a moment, not with this press */
    fn_80103410(u, none, 0x240, proc);
    return 1;
}

/* no unit is selected (unitmenu.cpp): where the last one was confirmed is forgotten. Kept, a unit that is on its old
   square again (rewind, a checkpoint, a restart) stood where it had acted as soon as it was selected */
void fe10_direct_forget(void) {
    gBackUnit = nullptr;
    letGo();
}

/* rC2 fn_800539F8: the move is given up */
void fe10_direct_cancel(void* unit) {
    gBackUnit = nullptr, gCaught = false;
    if (unit && unit == gUnit) goHome(gUnit);
    letGo();
}

}  // extern "C"
