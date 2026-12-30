/* stathelp.cpp: status screen, help on a value (Wii 1 / the help key on it): how it is made up for the unit
   shown, in place of the general text; and beside the biorhythm what it gives today. After KronoFox's for
   the Path of Radiance port, with this game's own calculation:

     fn_8002F220 (attack, attack speed, hit, avoid, critical, dodge), fn_8002FC64 (support),
     fn_8002C774 (a second strike from 4 attack speed more), fn_80107864 (biorhythm)

     info.stat_help = on | off     on
     info.biorhythm = on | off     on

   The game's help window holds three lines of 63 bytes (fn_801A2268). A text that does not fit is cut at
   a term; what the terms do not explain is named "other", so a sum is never wrong. A message id not known
   here keeps the game's text. FE10_TRACE_HELP=1 prints the ids and texts. Game thread. */
#include "fe10/endian.h"
#include "fe10/host.h"
#include "fe10/mods.h"
#include "fe10/gamemenu.h"
#include "fe10/stathelp.h"

#include <algorithm>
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
char* fn_8010F628(void* itemData);      /* its name */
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
}

namespace {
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
    auto most = [&](int i) { return "\nHighest in this class: " + num((int8_t)job[0x104 + i]); };

    /* the page's own numbers, if they are this unit's */
    uint8_t* const b = lbl_803C8E80;
    const bool known = ptr(b + 0xEC) == ptr(u + 0xEC);
    uint8_t* const slot = b + 0x3F4;
    uint8_t* const w = known && (int8_t)b[0x47C] > 0 && !b[0x47D] ? ptr(slot) : nullptr;
    uint8_t* const base = known ? ptr(b + 0x41C) : nullptr;
    const std::string wn = w ? fn_8010F628(w) : "", bn = base ? fn_8010F628(base) : "";
    const bool magic = w && fn_80110758(w[0x13]);
    const int wt = base ? fn_80110EB0(b + 0x41C) : 0, slow = std::max(0, wt - str), as = std::max(0, spd - slow);
    int8_t bio[8] = {};
    fn_80107864(bio, u + 0x12C, fn_80127868(u));

    if (is(k, {"STR"})) {
        std::string t = "Adds to attack with weapons\nCarries weapons up to weight " + num(str);
        if (slow) return t + "\n" + bn + " weighs " + num(wt) + ": attack speed -" + num(slow);
        return t + most(1);
    }
    if (is(k, {"MPOW", "MAG"})) return "Adds to attack with magic" + most(2);
    if (is(k, {"TECH", "SKILL"})) return "Hit " + plus(2 * skl) + ", critical " + plus(skl / 2) + "\nMakes skills work more often" + most(3);
    if (is(k, {"QUICK", "SPD"})) return "Attack speed " + num(as) + ", avoid " + plus(2 * as) + most(4);
    if (is(k, {"ATSPD"}) && known) {
        const int v = rd<int16_t>(b + 0x44C);
        std::string t = slow ? "Attack speed " + num(v) + " = Speed " + num(spd) + " - " + num(slow) + " (weapon " + num(wt) + ", Str " + num(str) + ")"
                             : sum("Attack speed", v, {{"Speed", spd, true}});
        if (v >= 4) t += "\nStrikes twice against " + num(v - 4) + " or less";
        return t + "\nStruck twice by " + num(v + 4) + " or more";
    }
    if (is(k, {"LUCK"})) return "Hit " + plus(lck) + ", avoid " + plus(lck) + ", dodge " + plus(lck) + most(5);
    if (is(k, {"DEF"})) return "Damage from weapons -" + num(fn_80123DC4(u)) + most(6);
    if (is(k, {"MDEF", "RES"})) return "Damage from magic -" + num(fn_80123EF0(u)) + most(7);
    if (is(k, {"ATK"}) && w)
        return sum("Attack", rd<int16_t>(b + 0x448), {{magic ? "Magic" : "Strength", magic ? mag : str, true}, {wn, fn_80110DA8(slot), true}}) +
               "\nDamage = attack - enemy " + (magic ? "resistance" : "defense");
    if (is(k, {"HIT"}) && w)
        return sum("Hit", rd<int16_t>(b + 0x44E), {{wn, fn_80110E00(slot), true}, {"Skill", skl, true, 2}, {"Luck", lck, true}, {"biorhythm", bio[2], false}}) +
               "\nChance = hit - enemy avoid";
    if (is(k, {"AVO"}) && known) {
        const int v = rd<int16_t>(b + 0x450);
        return sum("Avoid", v, {{"attack speed", as, true, 2}, {"Luck", lck, true}, {"terrain", (int8_t)b[0x466], false}, {"biorhythm", bio[3], false}}) +
               "\nEnemy's chance = their hit - " + num(v);
    }
    if (is(k, {"CRIT"}) && w)
        return sum("Critical", rd<int16_t>(b + 0x454), {{wn, fn_80110E58(slot), true}, {"half of Skill", skl / 2, true}, {"biorhythm", bio[4], false}}) +
               "\nChance = critical - enemy dodge\nDamage x 3";
    if (is(k, {"CAVO", "CRIAVO"}) && known) {
        const int v = rd<int16_t>(b + 0x456);
        return sum("Dodge", v, {{"Luck", lck, true}}) + "\nEnemy's critical chance = theirs - " + num(v);
    }
    if (is(k, {"EX", "EXP"})) {
        const int ex = fn_80126B0C(u), lv = (int8_t)u[0xFE];
        return ex >= 100 || lv >= 20 ? "" : "Level " + num(lv + 1) + " in " + num(100 - ex) + " more";
    }
    if (is(k, {"BIO", "BIORHYTHM"})) return "Now: hit " + plus(bio[2]) + ", avoid " + plus(bio[3]) + (bio[4] ? ", critical " + plus(bio[4]) : "") + "\nChanges a little every turn";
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
    r.push_back(grow_toggle("Help with numbers", "info.stat_help", "Status screen: the help on a value shows how it is made up for this unit.", 1));
    r.push_back(grow_toggle("Biorhythm bonus", "info.biorhythm", "Status screen: the hit and avoid the biorhythm gives today.", 1));
}
