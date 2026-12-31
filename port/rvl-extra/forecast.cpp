/* forecast.cpp: the weapon is chosen in the battle forecast (docs/port/MODS.md). After the weapon choice of
   the Path of Radiance port, which follows ATMachine/Forerunner's Four Riders.

     battle.forecast_weapons = off | direct | menu     direct

   direct: Attack goes to the choice of the enemy at once: the game's weapon menu opens unseen and chooses the
   equipped weapon if it reaches an enemy, else the first that does. menu: the weapon menu comes before it as
   ever. Then, in the forecast:
   - Every enemy that some weapon reaches from here can be chosen; where the one in hand does not reach,
     another takes its place.
   - Wii A (X) the next weapon that reaches this enemy, Wii B (Y) the one before; with the mouse the arrows
     beside it. Of several alike (three Iron Swords) only one: the others would change nothing to be seen.
   - Back: the inventory is as it was before Attack. Confirm: as after the weapon menu, the weapon is equipped
     and first.
   Equipping moves a weapon to the front, so the inventory is kept when this begins and put back before every
   change: the order to go through stays the same. A slot holds the data of a forged weapon itself.
   The squares in reach: the unit's menu shows them at Attack, the weapon menu at a weapon, the choice of the
   enemy again, and every time they grow anew. Where the weapon menu is skipped they stay as they are from the
   first to the last (fe10_squares_*), on the way there and on the way back.
   Behind the weapon's name stands what the weapon menu would have shown: the uses left and all ("24/50"), in
   its colours; as there, nothing for a weapon that never breaks.
   Left to the game: no forecast (options), attacks on things (command 0x28), no weapon that reaches.
   Game thread. FE10_TRACE_FORECAST=1 logs. FE10_BOT runs have it off without FE10_FORECAST=1. */
#include "fe10/vcall.h"   /* before the C++ headers: libstdc++ takes the name __is_pointer */
#include "fe10/endian.h"
#include "fe10/host.h"
#include "fe10/input.h"
#include "fe10/mods.h"
#include "fe10/ui.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

extern "C" {
extern uint8_t lbl_803CA870[];    /* the action: +0 unit, +0xC command */
extern uint8_t lbl_803E7320[];    /* target list: count, current, entries of 0x24 bytes from +8 */
extern uint8_t lbl_803CA7C0[];    /* the target choice of Attack */
extern uint8_t lbl_803CAA20[];    /* the unit menu */
extern uint8_t lbl_803CAB38[];    /* game data */
extern uint8_t lbl_803EC898[];    /* map */
extern uint8_t* lbl_803CA6E0[16]; /* the headings at the right ... */
extern int lbl_804CB180;          /* ... and how many */
extern uint32_t lbl_804CB700;     /* 0x80 input locked, 0x820 a tutorial demonstration plays the pad, 0x400 squares in reach are shown */
int fn_8004D1F4(void* menu, void* proc, uint32_t slot);   /* the state function of the weapon menu's entries */
void* fn_80085EF8(uint8_t id);                            /* menu item process */
void fn_8012A088(void* unit, int slot);                   /* equips */
signed char fn_80127520(void* unit);                      /* the equipped weapon's slot, -1 none */
const char* fn_80110F08(void* slot);                      /* its name */
uint64_t* fn_801116B8(void* slot);                        /* what kind of item */
int fn_800CA3DC(const char* s, int font, float scale);    /* a text's width */
void fn_800CB3A8(float scale, float slant, int16_t x, int16_t y, int colour, int, int, const char* fmt, ...);
void fn_80039AE4(void* unit, void* item);                 /* targets and squares of one weapon */
void* fn_800CFC50(void* list, signed char x, signed char y, uint8_t unit, void* more);
uint32_t* fn_80060728(void* gameData);                    /* the options; bits 8-9 the forecast (Wii order), 2 off */
void fn_80114B44(void* map, int layer, int value);        /* fills a work layer */
void fn_8013F204(void);                                   /* the squares in reach away */
int fe10_weapon_can(void* unit, int slot);                /* rC fn_8004FFF8.cpp: a weapon the unit can use */
int fe10_weapon_fixed(void* unit);                        /* rH fn_80129CB8.cpp: a laguz strikes with what it has */
}

namespace {
constexpr int kSlots = 7, kInv = 0x1BC, kSlot = 0x28, kEntry = 0x24, kMax = 120, kList = 0x1208, kMap = 0x26240;

struct Foe { int8_t x, y; uint8_t id; uint32_t more; int reach; };   /* reach: a bit for every slot */
/* Auto: the hidden weapon menu has chosen; Menu: the weapon menu is open; Back: the choice was left */
enum State { Off, Auto, Menu, Choice, Back } gState;
uint8_t* gUnit;
uint8_t gInv[kSlots][kSlot];
int gNow, gWant;            /* the weapon in hand; the one chosen last */
int gCommand;
std::vector<Foe> gFoes;
uint8_t* gMenu;             /* the weapon menu that acts by itself */
uint32_t gMenuDef;          /* its definition: the next menu can get the same memory */
int gAct;                   /* 1 choose, 2 back, 3 has chosen */
struct { int x, y, alpha, frame; bool choice; } gShown = {0, 0, 0, -10, false};
int gFrame, gTurn;          /* a click on an arrow */
uint32_t gHeld;
/* the squares in reach outlast a menu that is not seen: held since, and whether somebody shows them now */
struct { bool held, want, menu; int since; std::vector<uint8_t> map; } gSquares;

uint32_t word(const void* p, int off) {
    uint32_t d;
    memcpy(&d, (const uint8_t*)p + off, 4);
    return d;
}
void* at32(const void* p, int off = 0) {
    const uint32_t v = word(p, off);
    return v ? fe10_p32(v) : nullptr;
}
int mode() {
    static const bool bot = getenv("FE10_BOT") && !getenv("FE10_FORECAST");
    if (bot) return 0;
    const char* v = fe10_setting("battle.forecast_weapons", "direct");
    return strcmp(v, "direct") == 0 ? 1 : strcmp(v, "menu") == 0 ? 2 : 0;
}
bool trace() {
    static const bool t = getenv("FE10_TRACE_FORECAST") != nullptr;
    return t;
}
uint8_t* acting() { return (uint8_t*)at32(lbl_803CA870); }
int option() { return (int)(*fn_80060728(lbl_803CAB38) >> 22 & 3); }   /* host bit order (rB fn_8003DD6C) */
uint8_t* slotOf(int n) { return gUnit + kInv + n * kSlot; }
void keepInventory() { memcpy(gInv, gUnit + kInv, sizeof gInv); }
void putBack() { memcpy(gUnit + kInv, gInv, sizeof gInv); }
std::string inHand() {
    const int n = fn_80127520(gUnit);
    const char* s = n >= 0 ? fn_80110F08(slotOf(n)) : nullptr;
    return s ? s : "nothing";
}

/* the same weapon: the item and what a forge gives it (+5 bits, the lowest seven here; +6 name, +0x1E..+0x21
   might to weight). The copies of the game leave what stands behind the end of a name */
bool same(const uint8_t* a, const uint8_t* b) {
    return word(a, 0) && word(a, 0) == word(b, 0) && !((a[5] ^ b[5]) & 0x7F) && strncmp((const char*)a + 6, (const char*)b + 6, 0x18) == 0 &&
           memcmp(a + 0x1E, b + 0x1E, 4) == 0;
}
bool equip(int n) {
    putBack();
    if (fe10_weapon_fixed(gUnit)) return gNow = n, true;
    fn_8012A088(gUnit, n);
    const int now = fn_80127520(gUnit);
    if (now < 0 || !same(slotOf(now), gInv[n])) return putBack(), false;
    gNow = n;
    return true;
}
/* the heading under "Attack" (rB fn_800310E4: texts of up to 46 characters at +0x5C) names the weapon */
void heading(const std::string& was) {
    const std::string now = inHand();
    for (int i = lbl_804CB180 - 1; i >= 0; i--) {
        char* text = (char*)lbl_803CA6E0[i] + 0x5C;
        if (was != text) continue;
        snprintf(text, 0x2F, "%s", now.c_str());
        return;
    }
}
/* in the forecast; the choice points into the list, so that has to stay. The squares are those of the weapon */
void change(int n) {
    const int was = gNow;
    const std::string name = inHand();
    if (!equip(n)) return (void)equip(was);
    heading(name);
    static uint8_t list[kList];
    memcpy(list, lbl_803E7320, kList);
    fn_80039AE4(gUnit, at32(gInv[n]));
    memcpy(lbl_803E7320, list, kList);
    if (trace()) fprintf(stderr, "fe10-forecast: weapon %d %s\n", n, inHand().c_str());
}
const Foe* chosen(const void* proc) {
    const int8_t* e = proc ? (const int8_t*)at32(proc, 0x40) : nullptr;
    if (!e) return nullptr;
    for (const Foe& f : gFoes)
        if (f.x == e[0] && f.y == e[1]) return &f;
    return nullptr;
}
bool ours(const void* choice) { return gState == Choice && choice == (const void*)lbl_803CA7C0 && acting() == gUnit; }
int first(int bits) {
    for (int n = 0; n < kSlots; n++)
        if (bits >> n & 1) return n;
    return -1;
}
/* the weapons to go through for an enemy: the one in hand, and one of every other kind */
int kinds(int reach) {
    int bits = reach & 1 << gNow;
    for (int n = 0; n < kSlots; n++) {
        if (!(reach >> n & 1)) continue;
        bool seen = false;
        for (int o = 0; o < kSlots; o++) seen |= (bits >> o & 1) && same(gInv[o], gInv[n]);
        if (!seen) bits |= 1 << n;
    }
    return bits;
}
/* who can be attacked with what; the slots that reach somebody. The menu shows the squares of its entry from
   the map's work layers, so those are put back */
int ask() {
    gFoes.clear();
    std::vector<uint8_t> map(lbl_803EC898, lbl_803EC898 + kMap), list(lbl_803E7320, lbl_803E7320 + kList);
    const bool fixed = fe10_weapon_fixed(gUnit) != 0;
    const int hand = fn_80127520(gUnit);
    int can = 0;
    for (int n = 0; n < kSlots; n++) {
        if ((fixed && n != hand) || !fe10_weapon_can(gUnit, n)) continue;
        fn_80039AE4(gUnit, at32(gInv[n]));
        const int count = (int)word(lbl_803E7320, 0);
        for (int i = 0; i < count && i < kMax; i++) {
            const uint8_t* e = lbl_803E7320 + 8 + i * kEntry;
            can |= 1 << n;
            auto f = std::find_if(gFoes.begin(), gFoes.end(), [&](const Foe& o) { return o.x == (int8_t)e[0] && o.y == (int8_t)e[1]; });
            if (f != gFoes.end()) f->reach |= 1 << n;
            else if (gFoes.size() < kMax) gFoes.push_back({(int8_t)e[0], (int8_t)e[1], e[2], word(e, 4), 1 << n});
        }
    }
    memcpy(lbl_803EC898, map.data(), kMap);
    memcpy(lbl_803E7320, list.data(), kList);
    return can;
}
/* menu process (rK menu.h): +0x3C definition, +0x40 item ids, +0xA4 count, +0xA6 cursor, +0xA8 shown;
   item process: +0x34 item, +0x39 state, +0x3A index in the definition */
const uint8_t* itemAt(const uint8_t* m, int i) { return (const uint8_t*)fn_80085EF8(m[0x40 + i]); }
bool isWeaponMenu(const uint8_t* m) {
    if ((int8_t)m[0xA4] <= 0) return false;
    const uint8_t* it = itemAt(m, 0);
    const void* item = it ? at32(it, 0x34) : nullptr;
    const uint32_t vt = item ? word(item, 0) : 0;
    return vt && (fe10_vslot(vt, 0x24) == (void*)fn_8004D1F4 || fe10_vslot(vt, 0x28) == (void*)fn_8004D1F4);
}
int entryOf(const uint8_t* m, int slot) {
    for (int i = 0; i < (int8_t)m[0xA4]; i++)
        if (const uint8_t* it = itemAt(m, i); it && it[0x3A] == slot && it[0x39] != 2) return i;
    return -1;
}
void holdSquares() {
    if (gSquares.held || !(lbl_804CB700 & 0x400)) return;
    gSquares.held = gSquares.want = true, gSquares.since = fe10_unitmenu_now();
}
void letSquaresGo() {
    gSquares.held = false;
    if (!gSquares.want) fn_8013F204();
}
void act(uint8_t* m, int what) {
    gMenu = m, gMenuDef = word(m, 0x3C), gAct = what;
    m[0xA8] = 0;
}
}  // namespace

extern "C" {

/* rK fn_800D5448, a menu was opened */
void fe10_forecast_menu(void* menu) {
    uint8_t* m = (uint8_t*)menu;
    gMenu = nullptr, gAct = 0;
    const State was = gState;
    gState = Off;
    if (!isWeaponMenu(m)) return;
    uint8_t* u = acting();
    const int how = mode();
    if (was == Back && u == gUnit && how == 1) return act(m, 2);
    gCommand = lbl_803CA870[0xC];
    if (!how || !u || (gCommand != 0xF && gCommand != 0x15) || option() == 2 || (lbl_804CB700 & 0x820)) return;
    gUnit = u;
    keepInventory();
    const int can = ask();
    if (!can) return;
    if (how == 2) return (void)(gState = Menu);
    const int hand = fn_80127520(u), n = hand >= 0 && (can >> hand & 1) ? hand : first(can), entry = entryOf(m, n);
    if (entry < 0) return;
    gNow = gWant = n, gState = Auto, gTurn = 0;
    act(m, 1);
    if (trace()) fprintf(stderr, "fe10-forecast: %d enemies, slot %d first\n", (int)gFoes.size(), n);
}

/* rK fn_800D4FAC, a menu has the input: 1 choose the entry the cursor is on, 2 go back */
int fe10_forecast_auto(void* menu) {
    uint8_t* m = (uint8_t*)menu;
    if (!gAct || m != gMenu || word(m, 0x3C) != gMenuDef) return 0;
    const int a = gAct;
    if (a == 1) {
        const int entry = entryOf(m, gNow);
        if (entry >= 0) return m[0xA6] = m[0xA7] = (uint8_t)entry, gAct = 3, 1;
    }
    gAct = 0, gMenu = nullptr;
    const bool back = a == 2 || gState == Back;   /* it has the input again: back from the choice */
    gState = Off;
    if (back) return 2;
    m[0xA8] = 1;
    return 0;
}

/* this menu acts by itself and is not seen */
int fe10_forecast_skips(void* menu) { return gAct && menu == gMenu; }

/* rL fn_8013F1C4, fn_8013F204: the squares in reach are shown, are put away. 1: they stay as they are */
int fe10_squares_on(void) {
    if (!gSquares.held) return 0;
    gSquares.want = true;
    if (!gSquares.menu) gSquares.held = false;   /* the choice of the enemy, or of where to go */
    return 1;
}
int fe10_squares_off(void) {
    if (!gSquares.held) return 0;
    gSquares.want = false;
    return 1;
}
/* rK fn_800D5448, a menu opens, and has opened. 1: it is not seen, what its entry shows has to go */
void fe10_squares_menu(void) {
    gSquares.menu = true;
    if (gSquares.held) gSquares.map.assign(lbl_803EC898, lbl_803EC898 + kMap);
}
int fe10_squares_menu_open(int seen) {
    gSquares.menu = false;
    if (!gSquares.held) return !seen;
    if (seen) return letSquaresGo(), 0;
    memcpy(lbl_803EC898, gSquares.map.data(), kMap);
    gSquares.want = false;
    return 0;
}
/* rK fn_800D4FAC, an entry was chosen: Attack in the unit's menu, and the weapon menu will not be seen */
void fe10_squares_chosen(void* menu) {
    const uint32_t def = word(menu, 0x3C);
    const int command = lbl_803CA870[0xC];
    if (def && fe10_p32(def) == (void*)lbl_803CAA20 && (command == 0xF || command == 0x15) && mode() == 1 && option() != 2 && !(lbl_804CB700 & 0x820)) holdSquares();
}
/* every frame: nobody showed them again */
void fe10_squares_frame(void) {
    if (gSquares.held && fe10_unitmenu_now() - gSquares.since > 40) letSquaresGo();
}

/* rB fn_8003F6BC, the list holds the targets of the weapon in hand: those of the others behind them */
void fe10_forecast_targets(void) {
    if (gState == Off) return;
    const State was = gState;
    gState = Off;
    if (acting() != gUnit || lbl_803CA870[0xC] != gCommand || (was != Auto && was != Menu)) return;
    const int now = fn_80127520(gUnit);
    if (now < 0) return;
    if (was == Menu) {   /* where the weapon chosen there was */
        int n = -1;
        for (int i = 0; i < kSlots; i++)
            if (same(slotOf(now), gInv[i]) && (n < 0 || (slotOf(now)[4] == gInv[i][4] && gInv[n][4] != gInv[i][4]))) n = i;
        if (n < 0) return;
        gNow = gWant = n;
    } else if (!same(slotOf(now), gInv[gNow])) {
        return;
    }
    gState = Choice, gTurn = 0;
    if (gSquares.held) {   /* still those of all weapons: from here on those of this one, as the weapon menu has them */
        fn_80114B44(lbl_803EC898, 6, -1);
        fn_80114B44(lbl_803EC898, 9, 0);
        fn_80039AE4(gUnit, at32(slotOf(now)));
    }
    gHeld = ~0u;   /* what is held now is not pressed here */
    for (const Foe& f : gFoes)
        if (!(f.reach >> gNow & 1) && (int)word(lbl_803E7320, 0) < kMax) fn_800CFC50(lbl_803E7320, f.x, f.y, f.id, f.more ? fe10_p32(f.more) : nullptr);
}

/* rB fn_8004046C, before the forecast is worked out: a weapon that reaches this enemy */
void fe10_forecast_foe(const void* choice, const void* proc) {
    const Foe* f = ours(choice) ? chosen(proc) : nullptr;
    if (!f) return;
    const int n = f->reach >> gWant & 1 ? gWant : first(f->reach);
    if (n >= 0 && n != gNow) change(n);
}

/* the control for the next (1) and the previous weapon: RB and LB on a controller with the GameCube layout */
int fe10_forecast_action(int next) { return next ? FE10_ACT_WII_A : FE10_ACT_WII_B; }

/* rK fn_800D025C, every step of a target choice that takes input: 1 the forecast has to be worked out again */
int fe10_forecast_input(const void* choice, const void* proc) {
    const uint32_t now = fe10_input_actions(), down = now & ~gHeld;
    gHeld = now;
    if (!ours(choice)) return 0;
    const int turn = down & 1u << fe10_forecast_action(1) ? 1 : down & 1u << fe10_forecast_action(0) ? -1 : gTurn;
    gTurn = 0;
    const Foe* f = turn ? chosen(proc) : nullptr;
    if (!f) return 0;
    const int bits = kinds(f->reach);
    for (int k = 1; k < kSlots; k++) {
        const int n = (gNow + k * (turn + kSlots)) % kSlots;
        if (!(bits >> n & 1)) continue;
        gWant = n;
        change(n);
        fe10ui::sound("SFX_SYS_CURSOR_WINDOW_MOVE1");
        return 1;
    }
    return 0;
}

/* ... and how it ended: 5 chosen, 9 back */
void fe10_forecast_end(const void* choice, int result) {
    if (!(result & 1) || choice != (const void*)lbl_803CA7C0 || gState != Choice) return;
    gState = Off;
    if (!(result & 8) || acting() != gUnit) return;
    putBack();
    if (trace()) fprintf(stderr, "fe10-forecast: back, %s in hand\n", inHand().c_str());
    gState = mode() == 1 ? Back : mode() == 2 ? Menu : Off;
    if (gState == Back) holdSquares();
}

/* rB fn_800405A4: the forecast is drawn there */
void fe10_forecast_shown(const void* proc, int x, int y, int alpha) {
    const Foe* f = ours(lbl_803CA7C0) && option() != 2 ? chosen(proc) : nullptr;
    const int bits = f ? kinds(f->reach) : 0;
    gShown = {x, y, alpha & 0xFF, gFrame, (bits & (bits - 1)) != 0};
}

/* rB fn_8003DD6C: the name of the player's weapon, at x, y in the window. 1: drawn here, with its uses */
int fe10_forecast_weapon(void* slot, int x, int y, const char* name) {
    const uint8_t* s = (const uint8_t*)slot;
    const uint8_t* item = (const uint8_t*)at32(s);
    /* never breaks: as in the item lists (rP fn_80107AE0); +5 bit 0x10 is f10 in host bit order */
    if (!mode() || !item || !name || (*fn_801116B8(slot) & 0x0001000000000040ull) || s[5] & 0x10) return 0;
    char left[8], all[8];
    snprintf(left, sizeof left, "%d/", s[4]), snprintf(all, sizeof all, "%d", item[0x1B]);
    float number = 0.8f, atLeft, atAll, size;
    for (const float w = fn_800CA3DC(name, -1, 1);; number = 0.66f) {   /* a very long name: both give way */
        atAll = 176 - fn_800CA3DC(all, -1, number);   /* the window's frame begins at 184 */
        atLeft = atAll - fn_800CA3DC(left, -1, number);
        size = std::min(1.f, (atLeft - 5 - x) / w);
        if (size > 0.75f || number < 0.8f) break;
    }
    fn_800CB3A8(size, 0, x, y + (1 - size) * 11, 1, 1, 0, "%s", name);
    fn_800CB3A8(number, 0, atLeft, y + (1 - number) * 15, 1, 1, 0, "%s", left);
    fn_800CB3A8(number, 0, atAll, y + (1 - number) * 15, 0xC, 1, 0, "%s", all);
    return 1;
}

/* hud.cpp, every picture: an arrow and a button at both ends of the weapon's row */
void fe10_forecast_draw(int over, int click) {
    using namespace fe10ui;
    if (gFrame++ - gShown.frame > 1 || !gShown.choice || gState != Choice) return;
    const float k = width() / 608, x0 = (gShown.x + 0x1C) * k, x1 = x0 + 192 * k;
    const float y = gShown.y + (option() == 0 ? 0x50 + 0x24 : 0x56) + 10, slide = (gFrame / 4 % 12 < 6 ? gFrame / 4 % 6 : 6 - gFrame / 4 % 6) * 0.35f;
    for (int i = 0; i < 2; i++) {
        const float s = i ? 1.f : -1.f, at = i ? x1 : x0, tip = at + s * (8 + slide), base = at + s * (3 + slide);
        const uint32_t col = over == 900 + i ? rgba(255, 255, 255, gShown.alpha) : rgba(246, 226, 130, gShown.alpha);
        line(base, y - 6, tip, y, 2.4f, col);
        line(tip, y, base, y + 6, 2.4f, col);
        const int control = fe10_forecast_action(i);
        const float w = key(control, 0, 0, 13, false);
        /* a wide key name has no room between the window and the picture's edge: under the arrow then */
        const bool under = !i && w > at - 11;
        const float kx = i ? at + 14 : under ? 3 : std::max(2.f, at - 14 - w), ky = under ? y + 10 : y - 6.5f;
        if (gShown.alpha > 200) key(control, kx, ky, 13, true);
        fe10_hud_zone(900 + i, std::min(kx, at) - 2, y - 11, std::max(under ? 0.f : kx + w, at) + 2, under ? ky + 15 : y + 11);
        if (click == 900 + i) gTurn = i ? 1 : -1;
    }
}

}  // extern "C"
