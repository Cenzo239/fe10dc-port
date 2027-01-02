/* Test Map, the core (docs/port/TEST_MAP.md, fe10/testmap.h). */
#include "fe10/testmap.h"
#include "fe10/endian.h"
#include "fe10/mods.h"
#include "fe10/rewind.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>
#ifdef _WIN32
#include <process.h>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <csignal>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

void fe10_dvd_add_virtual(const std::string& path, std::vector<uint8_t>&& data);   /* dvd_rvl.cpp */

extern "C" {
extern uintptr_t fe10_win;
void* fe10_alloc(size_t size, size_t align);   /* os_min.cpp: zeroed memory inside the game window */

extern uint8_t lbl_803CAB38[];   /* GameData */
extern uint8_t lbl_803EC898[];   /* map data */
extern uint8_t lbl_80429400[];   /* save header */
extern uint8_t lbl_803832E0[];   /* the main process's script */
extern uint8_t* lbl_804CB814;    /* the lists of units, 0xC each: head, tail, ...; 4 = unused records */
extern void* lbl_804CA4E0;       /* skill: Ike's and Sothe's first outfit */

void* fn_80083B84(void* script);
void fn_80083DC4(void* proc, int label);
void fn_8023FC00(void);
void fn_80245D00(void* header, uint8_t slotKind, uint8_t lang, uint8_t slot);
void fn_80061584(void* gameData, uint8_t chapter);
void fn_80114D00(void* map);
void fn_8012D78C(void);          /* release every unit's model */
void fn_8012D620(void);          /* build them */
void fn_8012D908(void);          /* stand them on their tiles */
char* fn_800D0864(const char* id);

void* fn_8010B1D8(const char* pid);
void* fn_8010B200(const char* jid);
void* fn_8010B228(const char* iid);
void fn_8010B478(void* rec);
void fn_8012CBF0(void);          /* every unit record unused (a new game) */
void fn_8011FE74(void* u, uint32_t list);
void fn_8011D580(void* u, void* rec);
void fn_80129214(void* u, void* rec);     /* set the AI */
void fn_801288D4(void* u);                /* take the other form */
int16_t fn_801237EC(void* u);             /* maximum HP */
void fn_80110BFC(void* slot, const char* iid);
int fn_8012A0F4(void* u, void* slot);
int fn_8012B120(void* u, void* item);     /* can equip or use it */
void fn_80111B34(void* slot);
void fn_80111C24(void* slot, int);
void fn_8011A36C(void* skills);
int fn_8011B77C(void* skills, void* sid);
void fn_8010889C(void* status);          /* none any more */
extern void *lbl_804CA5E8, *lbl_804CA690;   /* SID_ASTRA, SID_ADEPT */
void fn_8011B060(void* skills, void* sid, uint8_t uses, uint8_t flags);
}

namespace {

/* ------------------------------------------------------------------ the run of its own */

bool gOn;
std::string gHome;
constexpr char kPrefix[] = "radiant-dawn-test-map-";

const char* env(const char* k) {
    const char* v = getenv(k);
    return v ? v : "";
}
void put(const char* k, const std::string& v) {
#ifdef _WIN32
    _putenv_s(k, v.c_str());
#else
    setenv(k, v.c_str(), 1);
#endif
}
void drop(const char* k) {
#ifdef _WIN32
    _putenv_s(k, "");
#else
    unsetenv(k);
#endif
}
fs::path tempDir() {
    std::error_code ec;
    fs::path t = fs::temp_directory_path(ec);
    return ec ? fs::path(gHome) : t;
}
long pid() {
#ifdef _WIN32
    return (long)_getpid();
#else
    return (long)getpid();
#endif
}
bool alive(long p) {
#ifdef _WIN32
    HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)p);
    if (!h) return GetLastError() == ERROR_ACCESS_DENIED;
    const bool on = WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
    CloseHandle(h);
    return on;
#else
    return kill((pid_t)p, 0) == 0 || errno == EPERM;
#endif
}
/* scratch folders whose program has ended; the newest shader cache among them goes to `keep` */
void clean(const fs::path& keep) {
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(tempDir(), ec)) {
        const std::string n = e.path().filename().string();
        if (n.rfind(kPrefix, 0) != 0 || e.path() == keep) continue;
        const long p = atol(n.c_str() + sizeof kPrefix - 1);
        if (p <= 0 || alive(p) || fs::is_symlink(e.symlink_status(ec))) continue;
        std::error_code e2;
        if (!keep.empty() && !fs::exists(keep / "cache", e2)) fs::rename(e.path() / "cache", keep / "cache", e2);
        fs::remove_all(e.path(), e2);
    }
}

/* the scratch folder of this run, and the variables that lead there */
void prepare() {
    std::error_code ec;
    const fs::path home = gHome, dir = tempDir() / (kPrefix + std::to_string(pid()));
    fs::remove_all(dir, ec);
    fs::create_directories(dir / "nand", ec);
    clean(dir);
    if (!fs::exists(dir / "cache", ec)) fs::copy(home / "cache", dir / "cache", fs::copy_options::recursive, ec);
    for (const char* f : {"input.json", "imgui.ini"}) fs::copy_file(home / f, dir / f, ec);
    put("FE10_TESTMAP_NAND", env("FE10_NAND_DIR"));
    put("FE10_TESTMAP_HOME", gHome);
    put("FE10_USER_DIR", dir.string());
    put("FE10_NAND_DIR", (dir / "nand").string());
    fprintf(stderr, "fe10-testmap: scratch folder %s\n", dir.string().c_str());
}
}  // namespace

extern "C" {
int fe10_testmap_on(void) { return gOn; }
const char* fe10_shared_dir(void) { return gOn ? gHome.c_str() : fe10_user_dir(); }

void fe10_testmap_init(void) {
    gOn = !strcmp(env("FE10_TESTMAP"), "1");
    if (!gOn) return;
    gHome = env("FE10_TESTMAP_HOME");
    if (gHome.empty()) {   /* tests: FE10_TESTMAP=1 from outside */
        gHome = env("FE10_USER_DIR");
        if (gHome.empty()) {
            fprintf(stderr, "fe10-testmap: FE10_TESTMAP=1 needs FE10_USER_DIR\n");
            gOn = false;
            return;
        }
        prepare();
    }
}
void fe10_testmap_enter(void) {
    if (gOn) return;
    fprintf(stderr, "fe10-testmap: enter\n");
    gHome = fe10_user_dir();
    fe10_settings_save();
    prepare();
    put("FE10_TESTMAP", "1");
}
void fe10_testmap_leave(void) {
    if (!gOn) return;
    fprintf(stderr, "fe10-testmap: leave\n");
    put("FE10_USER_DIR", gHome);
    if (*env("FE10_TESTMAP_NAND")) put("FE10_NAND_DIR", env("FE10_TESTMAP_NAND"));
    else drop("FE10_NAND_DIR");
    for (const char* k : {"FE10_TESTMAP", "FE10_TESTMAP_HOME", "FE10_TESTMAP_NAND"}) drop(k);
}
}

/* ------------------------------------------------------------------ the characters */

namespace {

/* the playable characters, roughly in the order they join: everybody in FE10Epilogue.bin, and the Black Knight */
const char* const kChars[] = {
    "MICAIAH", "EDDIE", "LEONARDO", "NOYCE", "SOTHE", "LAURA", "ELAICE", "BRAD", "MEG", "OLUGH", "JILL", "ZIHARK",
    "FRIEDA", "TAURONEO", "NIKE", "RAFIEL", "PELLEAS", "DARKKNIGHT", "ERINCIA", "LUCHINO", "GEOFFRAY", "ULYSSES",
    "NEALUCHI", "LEARNE", "MARCIA", "HAAR", "CHAP", "NEPHENEE", "HEATHER", "KEVIN", "STELLA", "MAKAROV", "RETHE", "MORDY",
    "IKE", "TIAMAT", "SENERIO", "MIST", "LOFA", "BOLE", "OSCAR", "KILROY", "CHINON", "GATRIE", "WAYU", "LAY", "KISA", "LIRE",
    "RIEUSION", "JANAFF", "VULCI", "CALILL", "TOPUCK", "MWARIM", "WUHALADA", "SOANEVALCKE", "TANIS", "SIGRUN",
    "NAESALA", "TIBARN", "VOLKE", "SKRIMIR", "SANAKI", "KURTHNAGA", "ENA", "CAINEGHIS", "GIFFCA", "LENING", "OLIVER",
    "NASIR", "GORT", "VIZE", "ERLAN"};
constexpr int kNumChars = sizeof kChars / sizeof kChars[0];

struct Cls {
    uint8_t* job;
    uint8_t* human = nullptr;   /* a laguz' other form: the class it is taken from */
    bool laguz = false;
    std::string name;
};
struct Char {
    uint8_t* person = nullptr;
    std::string name;
    std::vector<Cls> cls;
};
std::vector<Char> gChars;

uint8_t* P(const void* field) {
    const uint32_t v = *(const uint32_t*)field;
    return v ? (uint8_t*)(fe10_win + v) : nullptr;
}
const char* S(const void* field) {
    const uint8_t* p = P(field);
    return p ? (const char*)p : "";
}
char* winStr(const std::string& s) {
    char* d = (char*)fe10_alloc(s.size() + 1, 4);
    memcpy(d, s.c_str(), s.size() + 1);
    return d;
}
uint32_t winRef(const char* s) { return s && *s ? fe10_c32(winStr(s)) : 0; }

/* text of a message as UTF-8 */
std::string text(const char* id) {
    std::string g;
    const unsigned char* t = (const unsigned char*)fn_800D0864(id);
    for (; t && *t >= 0x20; t++) {
        if (*t < 0x7F) g += (char)*t;
        else if (*t >= 0xA0) g += (char)(0xC0 | *t >> 6), g += (char)(0x80 | (*t & 0x3F));
    }
    return g;
}

/* class record: +4 name, +0x14 the next class and +0x18 the other form (their records), +0xB4 a laguz' mastery skill */
constexpr int JOB_NAME = 4, JOB_NEXT = 0x14, JOB_ALT = 0x18, JOB_MASTERY = 0xB4, PERSON_JOB = 0x14;
bool hasSkill(const uint8_t* skillList, const char* sid);

void buildChars() {
    if (!gChars.empty()) return;
    gChars.resize(kNumChars);
    for (int i = 0; i < kNumChars; i++) {
        Char& c = gChars[i];
        c.person = (uint8_t*)fn_8010B1D8(winStr(std::string("PID_") + kChars[i]));
        if (!c.person) continue;
        c.name = text(S(c.person + 4));
        std::vector<uint8_t*> seen;
        for (uint8_t* j = (uint8_t*)fn_8010B200(S(c.person + PERSON_JOB)); j && std::find(seen.begin(), seen.end(), j) == seen.end();) {
            seen.push_back(j);
            Cls a;
            a.job = j;
            a.name = text(S(j + JOB_NAME));
            a.laguz = P(j + JOB_ALT) != nullptr;
            c.cls.push_back(a);
            uint8_t* alt = P(j + JOB_ALT);
            if (alt && std::find(seen.begin(), seen.end(), alt) == seen.end()) {
                seen.push_back(alt);
                Cls b;
                b.job = alt, b.human = j;
                b.name = a.name + " (transformed)";   /* the class names of these forms are not always telling */
                c.cls.push_back(b);
            }
            j = P(j + JOB_NEXT);
        }
        for (size_t k = 1; k < c.cls.size(); k++)   /* the same name twice: number them */
            for (size_t m = 0; m < k; m++)
                if (c.cls[k].name == c.cls[m].name) { c.cls[k].name += " 2"; break; }
    }
}

/* ------------------------------------------------------------------ units */

constexpr int UNIT = 0x3F0, INV = 0x1BC, SLOT = 0x28, SKILLS = 0x12C, RANKS = 0x2D4;
constexpr int kMaxHp = 80, kHit = 8, kAllyHp = 30;

enum Role { NONE, DUMMY, DODGER, ARMOR, HITTER, MISSER, WEAKLING };
struct Foe {
    const char *name, *help;
    Role role;
    const char *jid, *iid;
    int x, y;
};
/* all are armed: the game never shows the battle scene for a fight with somebody unarmed (rB fn_8002C86C) */
const Foe kFoes[] = {
    {"Dummy", "You always hit. Never strikes back.", DUMMY, "JID_SOLDIER", "IID_IRONLANCE", 34, 38},
    {"Dodger", "You always miss. Never strikes back.", DODGER, "JID_BLADE", "IID_IRONSWORD", 31, 40},
    {"Armor", "You hit for no damage. Never strikes back.", ARMOR, "JID_LANCEARMOR", "IID_IRONLANCE", 36, 41},
    {"Hitter 1", "Strikes back at 1 range and always hits.", HITTER, "JID_SOLDIER", "IID_IRONLANCE", 32, 36},
    {"Hitter 2", "Strikes back at 2 range and always hits.", HITTER, "JID_ARCHER", "IID_IRONBOW", 33, 33},
    {"Misser 1", "Strikes back at 1 range and always misses.", MISSER, "JID_SOLDIER", "IID_IRONLANCE", 29, 37},
    {"Misser 2", "Strikes back at 2 range and always misses.", MISSER, "JID_ARCHER", "IID_IRONBOW", 29, 33},
    {"Weakling 1", "Strikes back at 1 range for no damage.", WEAKLING, "JID_SOLDIER", "IID_IRONLANCE", 26, 36},
    {"Weakling 2", "Strikes back at 2 range for no damage.", WEAKLING, "JID_ARCHER", "IID_IRONBOW", 25, 33},
};
bool harmless(Role r) { return r == DUMMY || r == DODGER || r == ARMOR; }   /* never strikes */
constexpr int kNumFoes = sizeof kFoes / sizeof kFoes[0], kStartX = 34, kStartY = 41, kAllyX = 32, kAllyY = 43;
uint8_t *gMe, *gAlly, *gFoe[kNumFoes];
int gChar, gCls;
bool gAttack;
std::atomic<int> gWantChar{-1}, gWantCls{-1}, gStepChar{0}, gStepCls{0};
std::string gDoneSkills;
unsigned gFights;   /* of this character in this class */

/* the record a unit is made from, as the placement files give it (rP fn_8010BCBC) */
struct Rec {
    uint16_t serial, flags;
    uint32_t pid, jid;
    uint8_t army, gauge, x0, y0, x1, y1, pad12[2];
    uint32_t items[7], skills[5];
    uint32_t attack, move, heal, moveType, retreat;
    int8_t stats[8];
    uint8_t level, b61, b62, b63, affinity, b65, b66, b67;
};
static_assert(sizeof(Rec) == 0x68, "placement record");

void setAi(Rec& r, bool attack) {
    static const uint32_t no = winRef("SEQ_NOATTACK"), yes = winRef("SEQ_NOMOVEATTACK100"), stay = winRef("SEQ_NOMOVE"),
                          heal = winRef("SEQ_NOHEAL"), normal = winRef("MTYPE_NORMAL");
    r.attack = attack ? yes : no;
    r.move = stay, r.heal = heal, r.moveType = normal, r.retreat = stay;
}
Rec record(const uint8_t* person, const uint8_t* job, int army, int x, int y) {
    Rec r;
    memset(&r, 0, sizeof r);
    fn_8010B478(&r);
    r.pid = *(const uint32_t*)person, r.jid = *(const uint32_t*)job;
    r.army = (uint8_t)army;
    r.x0 = r.x1 = (uint8_t)x, r.y0 = r.y1 = (uint8_t)y;
    r.level = 10;
    r.affinity = 0xFF;   /* the person's own */
    setAi(r, false);
    return r;
}
uint8_t* newUnit(int list) {
    uint8_t* u = P(lbl_804CB814 + 4 * 0xC);
    if (u) fn_8011FE74(u, (uint32_t)list);
    return u;
}
/* a person of our own: the game shows an unknown message id as it is, so the name can be the text */
uint8_t* ownPerson(const char* name, const char* help) {
    const uint8_t* p = (const uint8_t*)fn_8010B1D8(winStr("PID_BEGNIONSOLDIER"));
    uint8_t* q = (uint8_t*)fe10_alloc(0x140, 8);
    memcpy(q, p, 0x140);
    *(uint32_t*)(q + 4) = winRef(name);
    *(uint32_t*)(q + 8) = winRef(help);
    return q;
}
void give(uint8_t* u, const char* iid) {
    alignas(8) uint8_t s[SLOT] = {};
    uint8_t* it = (uint8_t*)fn_8010B228(winStr(iid));
    if (!it || *(uint32_t*)(u + INV + 6 * SLOT)) return;
    for (int k = 0; k < 7; k++)
        if (P(u + INV + k * SLOT) == it) return;
    if (!fn_8012B120(u, it)) return;
    fn_80111B34(s);
    fn_80110BFC(s, iid);
    fn_8012A0F4(u, s);
    fn_80111C24(s, -1);
}
/* for every weapon type the class can use, its best first: a weapon for 1 range and one for 2 */
void weapons(uint8_t* u) {
    static const struct { const char* sid; const char* iid; } own[] = {
        {"SID_EQ_A", "IID_RAGNELL"}, {"SID_EQ_B", "IID_FLORETE"}, {"SID_EQ_C", "IID_AMITE"},
        {"SID_EQ_D", "IID_THANY"}, {"SID_EQ_E", "IID_CYMBELINE"}, {"SID_EQ_F", "IID_CREIDDYLED"},
        {"SID_EQ_G", "IID_CALADBORG"}, {"SID_EQ_H", "IID_LUGHNASAD"}, {"SID_EQ_I", "IID_TARVOS"}};
    static const char* const kind[12][2] = {
        {"IID_IRONSWORD", "IID_WINDSWORD"}, {"IID_IRONLANCE", "IID_HANDSPEAR"}, {"IID_IRONAXE", "IID_HANDAXE"},
        {"IID_IRONBOW", "IID_BOWGUN"}, {"IID_IRONDAGGER", "IID_IRONKNIFE"}, {nullptr, nullptr},
        {"IID_FIRE", nullptr}, {"IID_THUNDER", nullptr}, {"IID_WIND", nullptr}, {"IID_LIGHT", nullptr},
        {"IID_WORM", nullptr}, {"IID_LIVE", "IID_REBLOW"}};
    const uint8_t* job = P(u + 0xF0);
    for (int i = 0; i < 12; i++) *(int16_t*)(u + RANKS + i * 2) = 331;
    std::vector<int> order;
    for (int i = 0; i < 12; i++)
        if (*(const int16_t*)(job + 0xD0 + i * 2) > 0 && kind[i][0]) order.push_back(i);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        if ((a == 11) != (b == 11)) return b == 11;
        return *(const int16_t*)(job + 0xD0 + a * 2) > *(const int16_t*)(job + 0xD0 + b * 2);
    });
    const char* pid = S(P(u + 0xEC));
    for (const auto& o : own)
        if (hasSkill(u + SKILLS, o.sid)) give(u, o.iid);
    if (!strcmp(pid, "PID_DARKKNIGHT")) give(u, "IID_ETTARD");
    for (int i : order)
        for (const char* iid : kind[i])
            if (iid) give(u, iid);
}

/* a skill's record lies as in the file: big-endian */
const char* skillId(const uint8_t* slot) { return *(const uint32_t*)slot ? (const char*)fe10_p32(fe10_ld32(P(slot))) : ""; }
bool hasSkill(const uint8_t* list, const char* sid) {
    for (int i = 0; i < 18; i++)
        if (!strcmp(skillId(list + i * 8), sid)) return true;
    return false;
}
/* what a unit needs to be its class: everything else goes while the switch "Skills" is off */
bool keepSkill(const char* sid) {
    static const char* const keep[] = {
        "SID_ANIMALIZE", "SID_CANTO", "SID_EQBALLISTA", "SID_EVENT_CC", "SID_EXPANDRANGEO_1", "SID_FLY", "SID_GALLDRER",
        "SID_HIGHER", "SID_HIGHEST", "SID_KING", "SID_LYCANTHROPE", "SID_MAGE", "SID_SHOOT", "SID_STEAL", "SID_TACKLE",
        "SID_THUNT", "SID_HERO", "SID_BOSS", "SID_KEY50", "SID_KEYFREE", "SID_LIVE_PARTY"};
    if (!strncmp(sid, "SID_EQ_", 7)) return true;
    if (lbl_804CA4E0 && !strcmp(sid, (const char*)lbl_804CA4E0)) return true;
    for (const char* k : keep)
        if (!strcmp(k, sid)) return true;
    return false;
}
bool skillsOn() { return fe10_setting_bool("testmap.skills", 0) != 0; }
void filterSkills(uint8_t* u) {
    if (skillsOn()) return;
    bool any = false;
    for (int i = 0; i < 18; i++) {
        uint8_t* s = u + SKILLS + i * 8;
        if (*(uint32_t*)s && !keepSkill(skillId(s))) *(uint32_t*)s = 0, any = true;
    }
    if (any) fn_8011A36C(u + SKILLS);
}

/* laguz can always transform; with a full gauge anybody else could, too */
void fullGauge() { gMe[0x100] = gChars[gChar].cls[0].laguz ? 30 : 0; }

/* the wounded ally stands on its tile again (it may have been rescued or shoved), or next to it */
void makeAlly(uint8_t* person, int x, int y) {
    Rec r = record(person, (const uint8_t*)fn_8010B200(winStr("JID_SOLDIER")), 0, x, y);
    fn_8011D580(gAlly, &r);
    *(uint32_t*)(gAlly + 0xEC) = fe10_c32(person);
}

/* the player's unit as character c in class k, on tile x, y. Its model must be released */
void makeMe(int c, int k, int x, int y) {
    const Char& ch = gChars[c];
    const Cls& cl = ch.cls[k];
    memset(gMe + INV, 0, 7 * SLOT);
    Rec r = record(ch.person, cl.human ? cl.human : cl.job, 0, x, y);
    fn_8011D580(gMe, &r);
    if (!strcmp(kChars[c], "IKE") || !strcmp(kChars[c], "SOTHE"))
        if (k == 0) fn_8011B060(gMe + SKILLS, lbl_804CA4E0, 0, 0);   /* the clothes of their first class */
    weapons(gMe);
    /* a laguz learns the mastery of its class by the game's own command, from level 30 (rF fn_801C7750, fn_801C77DC);
       the kings know it. For beorc it is a skill of the last class */
    if (void* sid = P((const uint8_t*)P(gMe + 0xF0) + JOB_MASTERY); sid && !fn_8011B77C(gMe + SKILLS, sid)) fn_8011B060(gMe + SKILLS, sid, 0, 0);
    if (cl.human) fn_801288D4(gMe);
    filterSkills(gMe);
    gChar = c, gCls = k;
    gMe[0xFE] = 10;
    gMe[0xFF] = 0xFF;    /* no experience */
    fullGauge();
    gMe[0x114] = kMaxHp;
    gDoneSkills = skillsOn() ? "on" : "off";
    gFights = 0;
}
void setFoeAi(bool attack) {
    for (int i = 0; i < kNumFoes; i++) {
        Rec r = record(P(gFoe[i] + 0xEC), P(gFoe[i] + 0xF0), 1, kFoes[i].x, kFoes[i].y);
        setAi(r, attack && !harmless(kFoes[i].role));
        fn_80129214(gFoe[i], &r);
    }
    gAttack = attack;
}
bool attackOn() { return fe10_setting_bool("testmap.attack", 0) != 0; }

/* FE10_TRACE_TESTMAP=1: the list of characters, who the unit is, and every strike */
bool trace() {
    static const bool on = getenv("FE10_TRACE_TESTMAP") != nullptr;
    return on;
}
void report() {
    if (!trace()) return;
    fprintf(stderr, "fe10-testmap: %s (%s), %s (%s), items", kChars[gChar], gChars[gChar].name.c_str(), S(P(gMe + 0xF0)),
            gChars[gChar].cls[gCls].name.c_str());
    for (int k = 0; k < 7; k++)
        if (*(uint32_t*)(gMe + INV + k * SLOT)) fprintf(stderr, " %s%s", S(P(gMe + INV + k * SLOT)) + 4, gMe[INV + k * SLOT + 5] & 0x80 ? "*" : "");
    fprintf(stderr, "; skills");
    for (int i = 0; i < 18; i++)
        if (*(uint32_t*)(gMe + SKILLS + i * 8)) fprintf(stderr, " %s", skillId(gMe + SKILLS + i * 8) + 4);
    fprintf(stderr, "; hp %d/%d\n", (int8_t)gMe[0x114], fn_801237EC(gMe));
}

int findChar(const char* name) {
    for (int i = 0; i < kNumChars; i++)
        if (!strcmp(kChars[i], name)) return i;
    return -1;
}
int findClass(int c, const char* jid) {
    for (size_t k = 0; k < gChars[c].cls.size(); k++)
        if (!strcmp(S(gChars[c].cls[k].job), jid)) return (int)k;
    return -1;
}

/* before every player action: nobody is hurt, tired, asleep or out of place */
void refresh() {
    *(uint32_t*)(gMe + 0x10C) &= ~1u;      /* can act again */
    *(uint32_t*)(gAlly + 0x10C) |= 1u;     /* has always acted: galdr can wake it, the player cannot move it */
    fullGauge();
    filterSkills(gMe);
    for (uint8_t* u : {gMe, gAlly}) u[0xFF] = 0xFF;
    gMe[0x114] = kMaxHp, gAlly[0x114] = kAllyHp;
    for (uint8_t* u : gFoe) u[0x114] = kMaxHp, fn_8010889C(u + 0x110);   /* asleep, stunned, ... by a skill */
    fn_8010889C(gMe + 0x110);
    for (int i = -1; i < kNumFoes; i++) {   /* weapons do not wear out */
        uint8_t* u = i < 0 ? gMe : gFoe[i];
        for (int k = 0; k < 7; k++)
            if (const uint8_t* it = P(u + INV + k * SLOT)) u[INV + k * SLOT + 4] = it[0x1B];
        if (i < 0) continue;
        if (!*(uint32_t*)(u + INV)) give(u, kFoes[i].iid);   /* the skill Corrosion has broken it */
        if (*(uint32_t*)(u + INV)) u[INV + 5] |= 0x80;       /* armed again after the skill Disarm */
    }
    /* transformed or changed back by the game's own command: the page shows the form it has now */
    const uint8_t* job = P(gMe + 0xF0);
    for (size_t k = 0; k < gChars[gChar].cls.size(); k++)
        if (gChars[gChar].cls[k].job == job) gCls = (int)k;
}

Role roleOf(const uint8_t* real) {
    for (int i = 0; i < kNumFoes; i++)
        if (real == gFoe[i]) return kFoes[i].role;
    return NONE;
}
/* what happens when A strikes D: hits?, damage, critical? false = not one of the fixed fights */
bool outcome(const uint8_t* a, const uint8_t* d, bool& hit, int& damage, bool& crit) {
    const char* c = fe10_setting("testmap.crit", "off");
    const bool both = !strcmp(c, "both");
    if (a == gMe && roleOf(d)) {
        const Role r = roleOf(d);
        hit = r != DODGER, damage = r == ARMOR ? 0 : kHit;
        crit = both || !strcmp(c, "me");
        return true;
    }
    if (roleOf(a) && (d == gMe || d == gAlly)) {
        const Role r = roleOf(a);
        hit = r == HITTER || r == WEAKLING, damage = r == HITTER ? kHit : 0;
        crit = both || !strcmp(c, "enemies");
        return true;
    }
    return false;
}
/* a combatant of the battle is a copy; +0x3F0 is the unit itself */
const uint8_t* realUnit(const void* bu) { return P((const uint8_t*)bu + UNIT); }
}  // namespace

extern "C" {

/* ------------------------------------------------------------------ hooks of the game */

int fe10_testmap_boot(void) {
    if (!gOn) return 0;
    fn_80083DC4(fn_80083B84(lbl_803832E0), 0x21);   /* as after a load in the file menu */
    return 1;
}

int fe10_testmap_dispatch(void) {
    if (!gOn) return 0;
    fprintf(stderr, "fe10-testmap: entering the map\n");
    fn_8023FC00();
    fn_80245D00(lbl_80429400, 1, 0, 0);
    fn_8012CBF0();
    lbl_80429400[0x36] = 7;              /* chapter 1-6 */
    lbl_80429400[0x37] = 8;              /* as from a battle save: straight to the map */
    lbl_80429400[0x44] = (uint8_t)((lbl_80429400[0x44] & ~3) | 1);   /* a trial map: the game offers no saves */
    fn_80061584(lbl_803CAB38, 7);
    strcpy((char*)lbl_803CAB38 + 0x914, "bmap0107");
    lbl_803CAB38[0x9A] = kStartX, lbl_803CAB38[0x9B] = kStartY;   /* cursor */
    return 1;
}

int fe10_testmap_units(void) {
    if (!gOn) return 0;
    buildChars();
    lbl_803CAB38[0x9A] = kStartX, lbl_803CAB38[0x9B] = kStartY;
    for (int i = 0; i < kNumFoes; i++) {
        const Foe& f = kFoes[i];
        uint8_t* p = ownPerson(f.name, f.help);
        Rec r = record(p, (const uint8_t*)fn_8010B200(winStr(f.jid)), 1, f.x, f.y);
        uint8_t* u = gFoe[i] = newUnit(1);
        fn_8011D580(u, &r);
        *(uint32_t*)(u + 0xEC) = fe10_c32(p);
        give(u, f.iid);
    }
    {
        uint8_t* p = ownPerson("Wounded Ally", "For staves and galdrar. Never heals for good.");
        gMe = newUnit(0);   /* first in the list */
        gAlly = newUnit(0);
        makeAlly(p, kAllyX, kAllyY);
    }
    int c = findChar(fe10_setting("testmap.character", "MICAIAH"));
    if (c < 0) c = 0;
    const int k = findClass(c, fe10_setting("testmap.class", ""));
    makeMe(c, k < 0 ? 0 : k, kStartX, kStartY);
    setFoeAi(attackOn());
    refresh();
    for (int i = 0; trace() && i < (int)gChars.size(); i++) {
        fprintf(stderr, "fe10-testmap: character %d %s:", i, gChars[i].name.c_str());
        for (const Cls& x : gChars[i].cls) fprintf(stderr, " %s%s (%s),", S(x.job), x.human ? "*" : "", x.name.c_str());
        fprintf(stderr, "\n");
    }
    report();
    return 1;
}

/* an empty container of event scripts (docs/formats/maps_events.md 4) */
const char* fe10_testmap_script(void) {
    if (!gOn) return nullptr;
    static bool made;
    if (!made) {
        made = true;
        std::vector<uint8_t> f(0x40, 0);
        memcpy(&f[0], "cmb", 4);
        memcpy(&f[4], "testmap.cmb", 12);
        const uint32_t date = 0x20061024, strings = 0x2C, functions = 0x30;
        memcpy(&f[0x18], &date, 4), memcpy(&f[0x24], &strings, 4), memcpy(&f[0x28], &functions, 4);
        fe10_dvd_add_virtual("scripts/own~/testmap.cmb", std::move(f));
    }
    return "scripts/own~/testmap.cmb";   /* "~/": a virtual file (dvd_rvl.cpp lookup) */
}

/* the same maximum for every unit: what its items add to the HP of its class makes up the rest */
int fe10_testmap_hp(void* u) {
    static bool inside;
    if (inside) return 0;
    inside = true;
    const int own = fn_801237EC(u);
    inside = false;
    return kMaxHp - own;
}

int fe10_testmap_harmless(const void* bu) { return gOn && gMe && harmless(roleOf(realUnit(bu))); }

/* attack +0x448, defence +0x44A, hit +0x452, critical +0x458 */
void fe10_testmap_calc(void* a, void* d) {
    if (!gOn || !gMe || !a || !d) return;
    bool hit, crit;
    int dmg;
    for (int i = 0; i < 2; i++, std::swap(a, d)) {
        if (!outcome(realUnit(a), realUnit(d), hit, dmg, crit)) continue;
        uint8_t *x = (uint8_t*)a, *y = (uint8_t*)d;
        *(int16_t*)(x + 0x448) = (int16_t)(*(int16_t*)(y + 0x44A) + dmg);
        *(int16_t*)(x + 0x452) = hit ? 100 : 0;
        *(int16_t*)(x + 0x458) = crit ? 100 : 0;
    }
}
/* Skills = On: a chance skill of the player's unit always sets in, whatever its stats; its other conditions stay (the blow
   hits, next to the enemy, ...). Only Adept and Astra hide each other: Astra in the 1st, 3rd, ... fight, Adept in the others.
   -1: the game rolls */
int fe10_testmap_proc(const void* bu, const void* sid) {
    if (!gOn || !gMe || !skillsOn() || realUnit(bu) != gMe) return -1;
    const bool both = fn_8011B77C(gMe + SKILLS, lbl_804CA5E8) && fn_8011B77C(gMe + SKILLS, lbl_804CA690);
    const int yes = !both || (sid != lbl_804CA5E8 && sid != lbl_804CA690) || (sid == lbl_804CA5E8) == (gFights % 2 == 1);
    if (trace()) fprintf(stderr, "fe10-testmap: skill %s: %s\n", (const char*)sid, yes ? "yes" : "not this time");
    return yes;
}
void fe10_testmap_fight(const void* a, const void* b) {
    if (gOn && gMe && (realUnit(a) == gMe || realUnit(b) == gMe)) gFights++;
}
/* code 0x6E hit, 0x6F critical, 0x70 miss. Also after the skills: the result stays, nobody dies */
void fe10_testmap_strike(void* a, void* d, int* damage, int* code) {
    if (!gOn || !gMe) return;
    bool hit, crit;
    int dmg;
    if (outcome(realUnit(a), realUnit(d), hit, dmg, crit)) {
        if (!hit) *code = 0x70;
        if (!hit || !dmg) *damage = 0;
    }
    const int hp = (int8_t)((const uint8_t*)d)[0x114];
    if (*damage >= hp) *damage = std::max(0, hp - 1);
    if (trace()) fprintf(stderr, "fe10-testmap: strike %s -> %s: %s %d\n", S(P((uint8_t*)a + 0xEC) + 4), S(P((uint8_t*)d + 0xEC) + 4),
            *code == 0x70 ? "miss" : *code == 0x6F ? "critical" : "hit", *damage);
}

/* ------------------------------------------------------------------ every frame */

int fe10_testmap_ready(void) { return gOn && gMe && fe10_map_free_cursor(); }
int fe10_testmap_chars(void) { return (int)gChars.size(); }
const char* fe10_testmap_char_name(int i) { return gChars[i].name.c_str(); }
int fe10_testmap_char(void) { return gWantChar >= 0 ? gWantChar.load() : gChar; }
int fe10_testmap_classes(int c) { return (int)gChars[c].cls.size(); }
const char* fe10_testmap_class_name(int c, int i) { return gChars[c].cls[i].name.c_str(); }
int fe10_testmap_class(void) { return gWantChar >= 0 ? gWantCls.load() : gCls; }
void fe10_testmap_set(int c, int k) {
    if (c < 0 || c >= (int)gChars.size()) return;
    gWantCls = std::clamp(k, 0, (int)gChars[c].cls.size() - 1);
    gWantChar = c;
    fe10_setting_set("testmap.character", kChars[c]);
    fe10_setting_set("testmap.class", S(gChars[c].cls[gWantCls].job));
    fe10_settings_save();
}
void fe10_testmap_step(int dChar, int dClass) { gStepChar += dChar, gStepCls += dClass; }

void fe10_testmap_frame(void) {
    if (!gOn || !gMe) return;
    const int dc = gStepChar.exchange(0), dk = gStepCls.exchange(0);
    if (!fe10_testmap_ready()) return;   /* the keys count only with the free cursor */
    if (dc || dk) {
        const int n = (int)gChars.size(), c = ((fe10_testmap_char() + dc) % n + n) % n, m = fe10_testmap_classes(c);
        fe10_testmap_set(c, dc ? 0 : ((fe10_testmap_class() + dk) % m + m) % m);
    }
    const bool skills = gDoneSkills != (skillsOn() ? "on" : "off");
    if (gWantChar >= 0 || skills) {
        const int c = fe10_testmap_char(), k = fe10_testmap_class();
        fn_8012D78C();
        const int x = (int8_t)gMe[0x102], y = (int8_t)gMe[0x103];
        makeMe(c, k, x, y);
        if (*(uint32_t*)(gAlly + 0x10C) & 4) makeAlly(P(gAlly + 0xEC), kAllyX, x == kAllyX && y == kAllyY ? kAllyY - 1 : kAllyY);   /* it was being carried */
        gWantChar = -1;
        fn_80114D00(lbl_803EC898);
        fn_8012D620();
        fn_8012D908();
        report();
    }
    if (attackOn() != gAttack) setFoeAi(attackOn());
    refresh();
}
}
