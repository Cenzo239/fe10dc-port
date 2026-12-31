/* Window "Restart Chapter" (docs/port/RESTART.md): opened from the map menu entry (rewind_ui.cpp
   builds the list) or the mod menu's Rewind page. First the place to go back to, then Yes / No.
   While it is open (and until every button is released after it) the game gets no input. */
#include "fe10/restart.h"
#include "fe10/checkpoints.h"
#include "fe10/input.h"
#include "fe10/mods.h"
#include "fe10/gamemenu.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {
std::atomic<bool> gOpen{false}, gSwallow{false};
int gWait;               /* frames a request may wait for the free cursor */
int gPoint = -1;         /* chosen place; -1 = still choosing */
int gSel, gListSel, gAnim, gToast;
uint32_t gPrev;
int gFrame, gOverFrame = -10, gOverFor;   /* the Game Over screen: last seen, for how many frames */
bool gOver, gToTitle;                     /* the window stands on it; the player chose the title */
constexpr int kTitle = FE10_RESTART_COUNT, kOverWait = 60;
std::string gText;
std::vector<int> gList;

struct Place { const char* name; const char* note; const char* ask; };
const Place kPlaces[FE10_RESTART_COUNT + 1] = {
    {"Preparations", "Units and items as you left them there.", "Restart from the preparations?"},
    {"Base", "Units and items as you left them there.", "Go back to the base?"},
    {"Chapter start", "Everything as it was when the chapter began.", "Restart from the chapter start?"},
    {"Back to the title screen", "Leaves the chapter, as the game does after a Game Over.", ""},
};
void toast(const char* s) {
    gText = s;
    gToast = 210;
    fprintf(stderr, "fe10-restart: %s\n", s);
}
void close() {
    gOpen = false;
    gSwallow = true;
}
void open() {
    gList.clear();
    for (int i = 0; i < FE10_RESTART_COUNT; i++)
        if (fe10_restart_have(i)) gList.push_back(i);
    if (gList.empty()) {
        toast("This chapter cannot be restarted from this save");
        return;
    }
    if (gOver) gList.push_back(kTitle);
    gPoint = -1;
    gSel = gListSel = gAnim = 0;
    gPrev = fe10_input_actions();   /* the button that opened it is not a press inside */
    gOpen = true;
    fe10_menu_sound("SFX_SYS_WINDOW_OPEN1");
}
int rows() { return gPoint < 0 ? (int)gList.size() : 2; }
void confirm() {
    if (gOver) {   /* the battle is lost already: nothing to ask */
        fe10_menu_sound("SFX_SYS_SELECT1");
        if (gList[gSel] == kTitle || !fe10_restart_go_gameover(gList[gSel])) gToTitle = true;
        close();
    } else if (gPoint < 0) {
        gListSel = gSel;
        gPoint = gList[gSel];
        gSel = 0;   /* No */
        fe10_menu_sound("SFX_SYS_SELECT1");
    } else if (gSel == 0) {
        gPoint = -1;
        gSel = gListSel;
        fe10_menu_sound("SFX_SYS_CANCEL1");
    } else {
        fe10_menu_sound("SFX_SYS_SELECT1");
        if (!fe10_restart_go(gPoint)) toast("Restart failed");
        close();
    }
}
void cancel() {
    if (gOver) {   /* only goes to the last entry, Confirm takes it */
        if (gSel != rows() - 1) gSel = rows() - 1, fe10_menu_sound("SFX_SYS_CURSOR_WINDOW_MOVE1");
        return;
    }
    fe10_menu_sound("SFX_SYS_CANCEL1");
    if (gPoint >= 0) gPoint = -1, gSel = gListSel;
    else close();
}
void draw() {
    if (!gOpen) {
        if (gToast > 0) fe10_gamemenu_message(gText, 210 - gToast, true), gToast--;
        return;
    }
    GPopup p;
    p.anim = gAnim;
    p.sel = gSel;
    p.rows = gOver ? 4 : 3;
    p.width = 470;
    if (gPoint < 0) {
        p.title = "Restart Chapter";
        for (int i : gList) p.items.push_back({kPlaces[i].name, "", false});
        p.notes = {kPlaces[gList[gSel]].note, "Your save files are not changed."};
        p.hints = {{0, "Select"}, {2, "Back"}, {3, "Confirm"}};
    } else {
        p.title = kPlaces[gPoint].ask;
        p.items = {{"No", "", false}, {"Yes", "", false}};
        p.notes = {"This battle's progress will be lost.", "Your save files are not changed."};
        p.warnNote = 0;
        p.hints = {{0, "Select"}, {2, "Back"}, {3, "Confirm"}};
    }
    GPopupResult r = fe10_gamemenu_popup(p);
    if (r.wheel) {
        int s = std::clamp(gSel + r.wheel, 0, rows() - 1);
        if (s != gSel) gSel = s, fe10_menu_sound("SFX_SYS_CURSOR_WINDOW_MOVE1");
    }
    if (r.clicked >= 0 && r.clicked < rows()) {   /* a second click on the selected row confirms */
        if (r.clicked == gSel) confirm();
        else gSel = r.clicked, fe10_menu_sound("SFX_SYS_CURSOR_WINDOW_MOVE1");
    }
}
}  // namespace

extern "C" {
void fe10_restart_request(void) { gWait = 120; }
int fe10_restart_overlay_open(void) { return gOpen || gSwallow; }

/* restart.gameover (default on): after a moment the window opens on the Game Over screen */
int fe10_restart_gameover(void) {
    static bool offer;
    if (gFrame - gOverFrame > 2) {
        static const bool bot = getenv("FE10_BOT") && !getenv("FE10_TEST_GAMEOVER");   /* it plays the original's screen */
        gOverFor = 0, gToTitle = false, offer = false;
        for (int i = 0; i < FE10_RESTART_COUNT && !bot; i++) offer |= fe10_restart_have(i) != 0;
        offer = offer && fe10_setting_bool("restart.gameover", 1);
        fprintf(stderr, "fe10-restart: Game Over screen%s\n", offer ? ", offers a restart" : "");
    }
    if (gFrame != gOverFrame) gOverFor++;
    gOverFrame = gFrame;
    if (fe10_leave_active() || fe10_restart_leaving()) return 1;
    if (!offer) return 0;
    if (gToTitle) return 2;
    if (gOverFor >= kOverWait && !gOpen) gOver = true, open();
    return 1;
}

void fe10_restart_ui_frame(int drawUi) {
    fe10_restart_frame();
    gFrame++;
    const bool screen = gFrame - gOverFrame <= 2;
    uint32_t now = fe10_input_actions();
    if (gSwallow && now == 0) gSwallow = false;
    if (gWait > 0 && !gOpen && !fe10_mods_menu_open()) {
        gWait--;
        if (fe10_restart_ready()) gWait = 0, gOver = false, open();
        else if (!gWait) toast("Restart works only in the player phase with no unit selected");
    }
    if (gOpen) {
        auto edge = [&](int a) { return (now & (1u << a)) && !(gPrev & (1u << a)); };
        if (gOver ? !screen : !fe10_restart_ready()) {
            close();
        } else if (!fe10_mods_menu_open()) {
            int n = rows(), old = gSel;
            if (edge(FE10_ACT_DOWN) || edge(FE10_ACT_RIGHT)) gSel = (gSel + 1) % n;
            if (edge(FE10_ACT_UP) || edge(FE10_ACT_LEFT)) gSel = (gSel + n - 1) % n;
            if (gSel != old) fe10_menu_sound("SFX_SYS_CURSOR_WINDOW_MOVE1");
            if (edge(FE10_ACT_CANCEL)) cancel();
            else if (edge(FE10_ACT_CONFIRM)) confirm();
        }
        gAnim++;
    }
    gPrev = now;
    if (drawUi) draw();
}
}
