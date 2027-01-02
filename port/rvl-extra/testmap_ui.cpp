/* Test Map: its page in the mod menu, the row that leads there, and its windows
   (docs/port/TEST_MAP.md, fe10/testmap.h). */
#include "fe10/testmap.h"
#include "fe10/gamemenu.h"
#include "fe10/input.h"
#include "fe10/mods.h"
#include "fe10/rewind.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>

extern "C" void fe10_restart_game(void);   /* savetransfer.cpp */

namespace {
enum Win { CLOSED, ENTER, CHARS, CLASSES };
std::atomic<int> gWin{CLOSED};
std::atomic<bool> gSwallow{false};
int gWant, gWait;        /* the window to open once the menu is closed */
int gSel, gAnim, gShown = -1;
int gRepeat = -1, gRepeatFrames;
uint32_t gPrev;
std::string gText;       /* the line at the top, for 2 seconds whatever the game's speed */
int gTextFrames;
std::chrono::steady_clock::time_point gTextUntil;
void say(const std::string& s) {
    gText = s, gTextFrames = 0, gTextUntil = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    fprintf(stderr, "fe10-testmap: line: %s\n", s.c_str());
}
std::atomic<bool> gLeave{false};

void open(int w) {
    gSel = w == CHARS ? fe10_testmap_char() : w == CLASSES ? fe10_testmap_class() : 0;
    gAnim = 0;
    gPrev = fe10_input_actions();   /* the button that opened it is not a press inside */
    gWin = w;
    fe10_menu_sound("SFX_SYS_WINDOW_OPEN1");
}
void close() {
    gWin = CLOSED;
    gSwallow = true;
}
int rows() { return gWin == ENTER ? 2 : gWin == CHARS ? fe10_testmap_chars() : fe10_testmap_classes(fe10_testmap_char()); }
void confirm() {
    fe10_menu_sound(gWin == ENTER && !gSel ? "SFX_SYS_CANCEL1" : "SFX_SYS_SELECT1");
    const int w = gWin;
    close();
    if (w == CHARS) fe10_testmap_set(gSel, 0);
    else if (w == CLASSES) fe10_testmap_set(fe10_testmap_char(), gSel);
    else if (gSel) {
        fe10_testmap_enter();
        fe10_restart_game();
    }
}
void draw() {
    if (gWin == CLOSED) {
        if (std::chrono::steady_clock::now() < gTextUntil) fe10_gamemenu_message(gText, gTextFrames++);
        return;
    }
    GPopup p;
    p.anim = gAnim;
    p.sel = gSel;
    if (gWin == ENTER) {
        p.title = "Go to the Test Map?";
        p.width = 500;
        p.rows = 2;
        p.items = {{"No", "", false}, {"Yes", "", false}};
        p.notes = {"Spoilers: shows every character who ever joins.",
                   "The game restarts. Save your progress first.", "Your save files are not changed."};
        p.warnNote = 0;
    } else {
        p.title = gWin == CHARS ? "Character" : "Class";
        p.width = 340;
        p.rows = 9;
        for (int i = 0; i < rows(); i++)
            p.items.push_back({gWin == CHARS ? fe10_testmap_char_name(i) : fe10_testmap_class_name(fe10_testmap_char(), i), "", false});
    }
    p.hints = {{0, "Select"}, {2, "Back"}, {3, "Confirm"}};
    const GPopupResult r = fe10_gamemenu_popup(p);
    if (r.wheel) {
        const int s = std::clamp(gSel + r.wheel, 0, rows() - 1);
        if (s != gSel) gSel = s, fe10_menu_sound("SFX_SYS_CURSOR_WINDOW_MOVE1");
    }
    if (r.clicked >= 0 && r.clicked < rows()) {   /* a second click on the selected row confirms */
        if (r.clicked == gSel) confirm();
        else gSel = r.clicked, fe10_menu_sound("SFX_SYS_CURSOR_WINDOW_MOVE1");
    }
}
void ask(int w) {
    if (fe10_mods_menu_open()) fe10_mods_menu_toggle();
    gWant = w, gWait = 120;
}
}  // namespace

extern "C" {
void fe10_testmap_leave_request(void) { gLeave = true; }
int fe10_testmap_skills(void) { return fe10_setting_bool("testmap.skills", 0) != 0; }
int fe10_testmap_scene(void) { return !strcmp(fe10_setting("testmap.battles", "map"), "3d"); }
int fe10_testmap_button(int which) {
    if (!fe10_testmap_on()) return 0;
    if (which == 2) {
        const bool scene = !fe10_testmap_scene();
        fe10_setting_set("testmap.battles", scene ? "3d" : "map");
        fe10_settings_save();
        fe10_menu_sound("SFX_SYS_SELECT1");
        say(scene ? "Fights: 3D Scene" : "Fights: Map");
        return 1;
    }
    if (which) {
        fe10_testmap_step(-1, 0);
        return 1;
    }
    const bool on = !fe10_testmap_skills();
    fe10_setting_set("testmap.skills", on ? "on" : "off");   /* fe10_testmap_frame sees the change */
    fe10_settings_save();
    fe10_menu_sound("SFX_SYS_SELECT1");
    say(on ? "Skills: On" : "Skills: Off");
    return 1;
}
int fe10_testmap_overlay_open(void) { return gWin != CLOSED || gSwallow; }

void fe10_testmap_ui_frame(int drawUi) {
    const uint32_t now = fe10_input_actions();
    if (gSwallow && now == 0) gSwallow = false;
    if (gWait > 0 && gWin == CLOSED && !fe10_mods_menu_open()) {
        gWait--;
        if (gWant == ENTER || fe10_testmap_ready()) gWait = 0, open(gWant);
    }
    if (gWin != CLOSED && !fe10_mods_menu_open()) {
        auto edge = [&](int a) { return (now & (1u << a)) && !(gPrev & (1u << a)); };
        int dir = 0;   /* with auto-repeat for held directions */
        for (int a : {FE10_ACT_UP, FE10_ACT_DOWN}) {
            const int d = a == FE10_ACT_UP ? -1 : 1;
            if (edge(a)) gRepeat = a, gRepeatFrames = 0, dir = d;
            else if (gRepeat == a && (now & (1u << a)) && ++gRepeatFrames >= 20 && gRepeatFrames % 5 == 0) dir = d;
        }
        if (edge(FE10_ACT_LEFT)) dir = gWin == ENTER ? -1 : -9;
        if (edge(FE10_ACT_RIGHT)) dir = gWin == ENTER ? 1 : 9;
        if (dir) {
            const int n = rows(), old = gSel;
            gSel = dir == 1 || dir == -1 ? (gSel + dir + n) % n : std::clamp(gSel + dir, 0, n - 1);
            if (gSel != old) fe10_menu_sound("SFX_SYS_CURSOR_WINDOW_MOVE1");
        }
        if (edge(FE10_ACT_CANCEL)) fe10_menu_sound("SFX_SYS_CANCEL1"), close();
        else if (edge(FE10_ACT_CONFIRM)) confirm();
        gAnim++;
    }
    gPrev = now;
    if (gLeave) {
        fe10_testmap_leave();
        fe10_restart_game();
    }
    fe10_testmap_frame();
    if (fe10_testmap_on() && fe10_testmap_chars() && fe10_testmap_ready()) {   /* who it is now */
        const int id = fe10_testmap_char() * 64 + fe10_testmap_class();
        if (id != gShown) {
            if (gShown >= 0) say(std::string(fe10_testmap_char_name(fe10_testmap_char())) + ", " + fe10_testmap_class_name(fe10_testmap_char(), fe10_testmap_class()));
            gShown = id;
        }
    }
    if (drawUi) draw();
}
}

/* ------------------------------------------------------------------ mod menu */

void fe10_rows_testmap_enter(GRows& r) {
    if (fe10_testmap_on()) return;
    r.push_back(grow_head("For trying things out"));
    GRow g = grow_action("Test Map", [] { ask(ENTER); },
                         "Spoilers! Any character in any class against enemies that do not move, to look at the animations. "
                         "Asks first. Your save files are not changed.");
    g.indent = 1;
    r.push_back(g);
}

void fe10_rows_testmap(GRows& r) {
    if (!fe10_testmap_on() || !fe10_testmap_chars()) {
        r.push_back(grow_info("Only on the Test Map."));
        return;
    }
    const int c = fe10_testmap_char();
    const std::string when = " Taken over on the map, while no unit is selected.";
    GRow ch;
    ch.kind = GRow::Choice;
    ch.label = "Character";
    for (int i = 0; i < fe10_testmap_chars(); i++) ch.names.push_back(fe10_testmap_char_name(i));
    ch.cur = c;
    ch.set = [](int i) { fe10_testmap_set(i, 0); };
    ch.help = "Who your unit is." + when;
    r.push_back(ch);
    GRow cl;
    cl.kind = GRow::Choice;
    cl.label = "Class";
    for (int i = 0; i < fe10_testmap_classes(c); i++) cl.names.push_back(fe10_testmap_class_name(c, i));
    cl.cur = fe10_testmap_class();
    cl.set = [c](int i) { fe10_testmap_set(c, i); };
    cl.help = "Every class from the one the character joins in, with fitting weapons." + when;
    r.push_back(cl);
    GRow a = grow_action("Choose the character", [] { ask(CHARS); }, "All characters in a list.");
    a.indent = 1;
    r.push_back(a);
    GRow b = grow_action("Choose the class", [] { ask(CLASSES); }, "All classes of this character in a list.");
    b.indent = 1;
    r.push_back(b);
    r.push_back(grow_choice("Fights", "testmap.battles", {"map", "3d"}, {"On the map", "3D Scene"},
                            "Where you see the fights that your unit starts.", "map"));
    r.push_back(grow_choice("Critical hits", "testmap.crit", {"off", "me", "enemies", "both"}, {"Off", "Me", "Enemies", "Both"},
                            "Whose hits are critical, always. A miss stays a miss.", "off"));
    r.push_back(grow_toggle("Skills", "testmap.skills",
                            "On: the character's and the class's own skills work, and those with a chance always set in. Off: none of them."));
    r.push_back(grow_toggle("Enemies attack", "testmap.attack",
                            "On: in their phase, Hitter, Misser and Weakling attack your unit when it stands in range. They never move."));
    r.push_back(grow_head("On the map, while no unit is selected"));
    const struct { const char* what; int pad, key; } kKeys[] = {
        {"Skills on / off", FE10_ACT_NEXT_UNIT, FE10_ACT_NEXT_UNIT}, {"Fights: map / 3D scene", FE10_ACT_PLUS, FE10_ACT_PLUS}, {"Previous character", FE10_ACT_WII_B, FE10_ACT_TEST_CHAR_PREV},
        {"Next character", FE10_ACT_TEST_CHAR_NEXT, FE10_ACT_TEST_CHAR_NEXT}, {"Previous class", -1, FE10_ACT_TEST_CLASS_PREV},
        {"Next class", FE10_ACT_REWIND, FE10_ACT_TEST_CLASS_NEXT}};
    for (auto& k : kKeys) {
        GRow i = grow_info(k.what);
        i.inputs = true, i.indent = 1;
        if (GKey c = fe10_input_key(k.key); !c.text.empty()) i.keys = {c};
        if (k.pad >= 0) i.buttons = fe10_input_pad_keys(k.pad);
        r.push_back(i);
    }
    r.push_back(grow_action("Leave Test Map", [] {
        fe10_menu_sound("SFX_SYS_SELECT1");
        gLeave = true;
    }, "Restarts the game: back to the title screen and your own saves."));
}
