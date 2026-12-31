/* stathelp.cpp: status screen, help on a value (Wii 1 / the help key on it): how it is made up for the unit
   shown, in place of the general text; and beside the biorhythm what it gives today. After KronoFox's for
   the Path of Radiance port, with this game's own calculation:

     fn_8002F220 (attack, attack speed, hit, avoid, critical, dodge), fn_8002FC64 (support),
     fn_8002C774 (a second strike from 4 attack speed more), fn_80107864 (biorhythm)

     info.stat_help = on | off     on
     info.biorhythm = on | off     on
     ui.help_size = 60 .. 100      100    the help window, in percent of the console's
     ui.pointer_size = 60 .. 200   100    the gauntlet of the menus, in percent

   The game's help window holds three lines of 63 bytes (fn_801A2268). A text that does not fit is cut at
   a term; what the terms do not explain is named "other", so a sum is never wrong. A message id not known
   here keeps the game's text. FE10_TRACE_HELP=1 prints the ids and texts. Game thread. */
#include "fe10/endian.h"
#include "fe10/host.h"
#include "fe10/mods.h"
#include "fe10/gamemenu.h"
#include "fe10/stathelp.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

extern "C" {
extern uint8_t lbl_803C8E80[];   /* battle: the unit shown, a copy with what is calculated from +0x448 on */
char* fn_800D0864(const char* id);
int fn_800CA3DC(const char* s, int n, float scale);
void fn_800CB3A8(float scale, float angle, int16_t x, int16_t y, uint8_t col, int d, int e, const char* fmt, ...);
char* fn_80110F08(void* slot);      /* its name */
int16_t fn_8012386C(void* u);   /* strength */
int16_t fn_80123998(void* u);   /* magic */
int16_t fn_80123AC4(void* u);   /* skill */
int16_t fn_80123BF0(void* u);   /* speed */
int16_t fn_80123D1C(void* u);   /* luck */
int16_t fn_80123DC4(void* u);   /* defense */
int16_t fn_80123EF0(void* u);   /* resistance */
int8_t fn_8012401C(void* u);    /* build */
int8_t fn_80124144(void* u);    /* weight */
int8_t fn_80122E40(void* u);    /* movement */
uint8_t fn_80126B0C(void* u);   /* experience, 0xFF: none */
uint8_t fn_80110DA8(void* slot);   /* might, hit, critical, weight of an item, forged or not */
uint8_t fn_80110E00(void* slot);
uint8_t fn_80110E58(void* slot);
uint8_t fn_80110EB0(void* slot);
int fn_80110758(uint32_t kind);    /* magic */
float fn_80127868(void* u);        /* biorhythm */
void fn_80107864(void* out, void* skills, float bio);
int fn_8011B77C(void* skills, void* id);
void* fn_801116B8(void* slot);         /* an item's flags */
void fn_8002FC64(void* unit, void* bonus, int force);           /* support; +4 attack, defense, hit, avoid */
void fn_80119424(void* bonus, uint32_t affinity, uint32_t map);   /* the unit's affinity in this chapter */
int8_t fn_80112CD4(void* u, int k);   /* bond, beside the partner */
int fn_80124BC0(void* u, void* o);    /* enemies with Daunt nearby */
void* fn_80127B68(void* u);           /* the commander */
int16_t fn_8010EF98(int);
int fn_801C61F4(void* page, int i);   /* the page has this value */
extern uint8_t lbl_8038A038[];        /* status screen: the hand's places, x, y (big-endian) */
int fe10_mouse_point(float* x, float* y, const float* m);
int fe10_mouse_where(float* x, float* y);
int fe10_input_mouse_last(void);
extern uint8_t lbl_803CAB38[];        /* chapter; +0x92 its affinity */
extern void *lbl_804CA584, *lbl_804CA5D8, *lbl_804CA5D4, *lbl_804CA5D0, *lbl_804CA5CC, *lbl_804CA5C8, *lbl_804CA638, *lbl_804CA634;
}

namespace {
constexpr float kHandRow = 12;   /* the hand's place -> the middle of its row */
uint8_t* gUnit;       /* the status screen's */
std::string gText;

template <class T> T rd(const uint8_t* p) { T v; memcpy(&v, p, sizeof v); return v; }
uint8_t* ptr(const uint8_t* p) { const uint32_t v = rd<uint32_t>(p); return v ? (uint8_t*)fe10_p32(v) : nullptr; }
std::string num(int v) { return std::to_string(v); }
std::string plus(int v) { return (v < 0 ? "-" : "+") + num(std::abs(v)); }

struct Term { std::string name; int v; bool always; int times = 1; };
/* "Hit 95 = Iron Sword 80 + 2 x Skill 6 + Luck 3" */
std::string sum(const std::string& what, int total, std::initializer_list<Term> terms) {
    std::string t = what + " " + num(total) + " =";
    int left = total;
    bool first = true;
    auto add = [&](const std::string& n, int v, int times) {
        t += v < 0 ? " - " : first ? " " : " + ";
        if (times > 1) t += num(times) + " x ";
        t += n + " " + num(std::abs(v)), first = false;
    };
    for (const Term& m : terms) {
        left -= m.v * m.times;
        if (m.v || m.always) add(m.name, m.v, m.times);
    }
    if (left) add("other", left, 1);
    return t;
}

bool is(const char* k, std::initializer_list<const char*> names) {
    return std::any_of(names.begin(), names.end(), [&](const char* n) { return !strcmp(k, n); });
}

std::string statText(const char* k) {
    uint8_t* const u = gUnit;
    const uint8_t* const job = ptr(u + 0xF0);
    if (!job) return "";
    const int str = fn_8012386C(u), mag = fn_80123998(u), skl = fn_80123AC4(u), spd = fn_80123BF0(u), lck = fn_80123D1C(u);
    auto most = [&](int i, int now) {
        const int top = (int8_t)job[0x104 + i];
        return "\nHighest in this class: " + num(top) + (now > top ? " (now +" + num(now - top) + " by a bonus)" : "");
    };

    /* the page's own numbers, if they are this unit's */
    uint8_t* const b = lbl_803C8E80;
    const bool known = ptr(b + 0xEC) == ptr(u + 0xEC);
    uint8_t* const slot = b + 0x3F4;
    uint8_t* const w = known && (int8_t)b[0x47C] > 0 && !b[0x47D] ? ptr(slot) : nullptr;
    uint8_t* const base = known ? ptr(b + 0x41C) : nullptr;
    const std::string wn = w ? fn_80110F08(slot) : "", bn = base ? fn_80110F08(b + 0x41C) : "";
    const bool magic = w && fn_80110758(w[0x13]);
    const int wt = base ? fn_80110EB0(b + 0x41C) : 0, slow = std::max(0, wt - str), as = std::max(0, spd - slow);
    int8_t bio[8] = {};
    fn_80107864(bio, u + 0x12C, fn_80127868(u));

    /* what the game adds from outside: fn_8002FAB0, fn_8002FB78, the end of fn_8002F220 */
    int8_t sup[10] = {}, aff[10] = {};
    int lead = 0, daunt = 0, bond = 0, critSkill = 0, alert = 0, insight = 0;
    if (known) {
        fn_8002FC64(b, sup, 0);
        const int8_t own = (int8_t)b[0x118];
        fn_80119424(aff, own == -1 ? ptr(b + 0xEC)[0xE1] : (uint8_t)own, lbl_803CAB38[0x92]);
        auto has = [&](void* id) { return fn_8011B77C(b + 0x12C, id); };
        if (const int c = has(lbl_804CA584)) critSkill += fn_8010EF98(c);
        critSkill += (has(lbl_804CA5D8) ? 25 : 0) + (has(lbl_804CA5D4) ? 20 : 0) + (has(lbl_804CA5D0) ? 15 : 0) +
                     (has(lbl_804CA5CC) ? 10 : 0) + (has(lbl_804CA5C8) ? 5 : 0);
        if (!(rd<uint32_t>(b + 0x108) & 0x800)) {
            if (void* on = ptr(b + 0x3F0)) bond = fn_80112CD4(on, 0);
            alert = has(lbl_804CA638) ? 20 : 0, insight = has(lbl_804CA634) ? 20 : 0;
            daunt = 5 * std::max(0, fn_80124BC0(b, nullptr));
            const uint8_t* const side = ptr(b + 0xF4);
            if (side && side[8] != 5 && side[8] != 6)
                if (uint8_t* c = (uint8_t*)fn_80127B68(b)) lead = 5 * (int8_t)ptr(c + 0xEC)[0x21];
        }
    }
    const uint64_t kind = w ? *(fe10_wii_u64*)fn_801116B8(slot) : 0;
    const bool fixed = (kind & 0x4000) || (w && w[0x12] == 0xD);   /* a crossbow: no strength */

    if (is(k, {"STR"})) {
        std::string t = "Adds to attack with weapons\nCarries weapons up to weight " + num(str);
        if (slow) return t + "\n" + bn + " weighs " + num(wt) + ": attack speed -" + num(slow);
        return t + most(1, str);
    }
    if (is(k, {"MPOW", "MAG"})) return "Adds to attack with magic" + most(2, mag);
    if (is(k, {"TECH", "SKILL"})) return "Hit " + plus(2 * skl) + ", critical " + plus(skl / 2) + "\nMakes skills work more often" + most(3, skl);
    if (is(k, {"QUICK", "SPD"})) return "Attack speed " + num(as) + ", avoid " + plus(2 * as) + most(4, spd);
    if (is(k, {"ATSPD"}) && known) {
        const int v = rd<int16_t>(b + 0x44C);
        std::string t = slow ? "Attack speed " + num(v) + " = Speed " + num(spd) + " - " + num(slow) + " (weapon " + num(wt) + ", Str " + num(str) + ")"
                             : sum("Attack speed", v, {{"Speed", spd, true}});
        if (v >= 4) t += "\nStrikes twice against " + num(v - 4) + " or less";
        return t + "\nStruck twice by " + num(v + 4) + " or more";
    }
    if (is(k, {"LUCK"})) return "Hit " + plus(lck) + ", avoid " + plus(lck) + ", dodge " + plus(lck) + most(5, lck);
    /* terrain and support help too, the page shows the value without them */
    auto shield = [&](const char* what, int v, int terrain, int i) {
        const int land = known ? (int8_t)b[terrain] : 0, more = sup[5] + aff[5];
        const int guard = known && terrain == 0x464 && rd<uint16_t>(b + 0x110) & 1 ? 10 : 0;
        std::string t = what + num(v + land + more + guard);
        if (land || more || guard) t += " = " + num(v) + (land ? " + terrain " + num(land) : "") + (more ? " + support " + num(more) : "") + (guard ? " + guard 10" : "");
        return t + most(i, v);
    };
    if (is(k, {"DEF"})) return shield("Damage from weapons -", fn_80123DC4(u), 0x464, 6);
    if (is(k, {"MDEF", "RES"})) return shield("Damage from magic -", fn_80123EF0(u), 0x465, 7);
    if (is(k, {"ATK"}) && w)
        return sum("Attack", rd<int16_t>(b + 0x448), {{magic ? "Magic" : "Strength", fixed ? 0 : magic ? mag : str, !fixed}, {wn, fn_80110DA8(slot), true}, {"support", sup[4], false}, {"affinity", aff[4], false}}) +
               (fixed ? "\nStrength does not count for this weapon" : "") +
               "\nDamage = attack - enemy " + (magic ? "resistance" : "defense");
    if (is(k, {"HIT"}) && w)
        return sum("Hit", rd<int16_t>(b + 0x44E), {{wn, fn_80110E00(slot), true}, {"Skill", skl, true, 2}, {"Luck", lck, true}, {"biorhythm", bio[2], false}, {"support", sup[6], false}, {"affinity", aff[6], false}, {"commander", lead, false}, {"skill", insight, false}, {"Daunt", -daunt, false}}) +
               "\nChance = hit - enemy avoid";
    if (is(k, {"AVO"}) && known) {
        const int v = rd<int16_t>(b + 0x450);
        if (rd<uint16_t>(b + 0x110) >> 7 & 7) return "Avoid " + num(v) + ": this condition makes dodging hard";
        return sum("Avoid", v, {{"attack speed", as, true, 2}, {"Luck", lck, true}, {"terrain", (int8_t)b[0x466], false}, {"biorhythm", bio[3], false}, {"support", sup[7], false}, {"affinity", aff[7], false}, {"commander", lead, false}, {"skill", alert, false}}) +
               "\nEnemy's chance = their hit - " + num(v);
    }
    if (is(k, {"CRIT"}) && w && kind & 0x8000 && !rd<int16_t>(b + 0x454)) return "Critical 0: this weapon has no critical hits";
    if (is(k, {"CRIT"}) && w)
        return sum("Critical", rd<int16_t>(b + 0x454), {{wn, fn_80110E58(slot), true}, {"half of Skill", skl / 2, true}, {"biorhythm", bio[4], false}, {"skill", critSkill, false}, {"bond", bond, false}, {"Daunt", -daunt, false}}) +
               "\nChance = critical - enemy dodge\nDamage x 3";
    if (is(k, {"CAVO", "CRIAVO"}) && known) {
        const int v = rd<int16_t>(b + 0x456);
        return sum("Dodge", v, {{"Luck", lck, true}, {"skill", alert, false}}) + "\nEnemy's critical chance = theirs - " + num(v);
    }
    if (is(k, {"EX", "EXP"})) {
        const int ex = fn_80126B0C(u), lv = (int8_t)u[0xFE];
        if (ex >= 100) return "";
        return (lv < 20 ? "Level " + num(lv + 1) : std::string("Next level")) + " in " + num(100 - ex) + " more";
    }
    if (is(k, {"BIO", "BIORHYTHM"})) return "Now: hit " + plus(bio[2]) + ", avoid " + plus(bio[3]) + (bio[4] ? ", critical " + plus(bio[4]) : "") + (bio[5] ? "\nChance of skills " + plus(bio[5]) : "") + "\nChanges every turn on the map";
    return "";
}

/* what the window can show: false if not even its first line fits */
bool fit(std::string& t) {
    std::vector<std::string> in, out;
    for (size_t a = 0;;) {
        const size_t e = t.find('\n', a);
        in.push_back(t.substr(a, e == std::string::npos ? e : e - a));
        if (e == std::string::npos) break;
        a = e + 1;
    }
    auto ok = [](const std::string& s) { return s.size() < 0x40 && fn_800CA3DC(s.c_str(), -1, 1.0f) <= 540; };
    for (std::string s : in) {
        while (!ok(s)) {
            size_t c = s.size();
            std::string head;
            do {
                const size_t p = std::max(c ? s.rfind(" + ", c - 1) + 1 : 0, c ? s.rfind(" - ", c - 1) + 1 : 0);
                if (!p) return false;
                c = p - 1, head = s.substr(0, c);
            } while (!ok(head));
            out.push_back(head), s = " " + s.substr(c);
        }
        out.push_back(s);
    }
    t.clear();
    for (size_t i = 0; i < out.size() && i < 3; i++) t += (i ? "\n" : "") + out[i];
    return true;
}
}  // namespace

extern "C" {
/* fn_801C63F0: the help set until the call with null is the status screen's, about this unit */
void fe10_stathelp_unit(void* unit) { gUnit = (uint8_t*)unit; }

/* fn_801A1DCC: the text for a message id, null = the game's */
const char* fe10_stathelp_text(const char* id) {
    if (!gUnit || !id) return nullptr;
    const bool ours = !strncmp(id, "MH_", 3) && fe10_setting_bool("info.stat_help", 1);
    gText = ours ? statText(id + 3) : "";
    if (!gText.empty() && !fit(gText)) gText.clear();
    if (getenv("FE10_TRACE_HELP")) fprintf(stderr, "fe10-help: %s: %s\n", id, gText.empty() ? "(the game's)" : gText.c_str());
    return gText.empty() ? nullptr : gText.c_str();
}

/* fn_801BD070, fn_801BCD90: the value of the page the mouse is on, -1 = none. moved: only for a new
   position or a click. The hand's places lie at the left of the values, 27 for each page. */
int fe10_stathelp_point(void* page, int moved) {
    float x = 0, y = 0;
    if (!(moved ? fe10_mouse_point(&x, &y, nullptr) : fe10_input_mouse_last() && fe10_mouse_where(&x, &y))) return -1;
    const uint8_t* const d = (const uint8_t*)page;
    int best = -1;
    float least = 1e9f;
    for (int i = 0; i < 27; i++) {
        const uint8_t* const e = lbl_8038A038 + ((int8_t)d[0x0A] * 27 + i) * 0x14;
        const float ex = *(const FE10_BEF32*)e, ey = *(const FE10_BEF32*)(e + 4);
        const float right = x - ex, down = std::fabs(y - (ey + kHandRow));
        if ((!ex && !ey) || right < -8 || right > 320 || !fn_801C61F4(page, i)) continue;
        const uint8_t* const id = ptr(e + 0x10);
        if (id && !strcmp((const char*)id, "MH_BIO") && y > ey && y < 420) return i;   /* the whole curve */
        if (down > 18) continue;
        if (const float far = right + 8 * down; far < least) least = far, best = i;
    }
    return best;
}

/* the help window (fn_801A1DCC, fn_801A1F64, fn_8019FFE4, fn_8019FF0C) and the gauntlet (fn_800712E8, fn_800715B0) */
float fe10_help_scale(void) { return std::clamp(fe10_setting_int("ui.help_size", 100), 50, 100) / 100.f; }
float fe10_menu_pointer_scale(void) { return std::clamp(fe10_setting_int("ui.pointer_size", 100), 60, 200) / 100.f; }

/* fn_801C5874: under the state of the biorhythm, centred on x */
void fe10_biorhythm_line(void* unit, float x, float y) {
    if (!unit || !fe10_setting_bool("info.biorhythm", 1)) return;
    int8_t v[8] = {};
    fn_80107864(v, (uint8_t*)unit + 0x12C, fn_80127868(unit));
    std::string t = fn_800D0864("MP_HIT");   /* the text function may keep one buffer */
    t += " " + plus(v[2]) + "  ";
    t += fn_800D0864("MP_AVO");
    t += " " + plus(v[3]);
    fn_800CB3A8(1.0f, 0.0f, (int16_t)(x - fn_800CA3DC(t.c_str(), -1, 1.0f) / 2), (int16_t)y, 1, 1, 0, "%s", t.c_str());
}
}  // extern "C"

void fe10_rows_info(GRows& r) {
    r.push_back(grow_toggle("Biorhythm bonus", "info.biorhythm", "Status screen: the hit and avoid the biorhythm gives today.", 1));
    r.push_back(grow_toggle("Help with numbers", "info.stat_help", "Status screen: the help on a value shows how it is made up for this unit.", 1));
}
