/* hud.cpp: buttons on the map for the mouse, so that everything the map takes from other keys can be
   clicked (docs/port/INPUT.md "Mouse"). After KronoFox's for the Path of Radiance port.

     [input] buttons = on | off

   Only while keyboard and mouse are used. A button does what its key does, and shows that key. The places
   go to mouse.cpp (fe10_mouse_zones): a click there is no click on the map.
   FE10_HUD=1: also in scripted runs (they stay as they were otherwise).
   All on the game thread, once per frame (mods.cpp fe10_mods_frame). */
#include "fe10/checkpoints.h"
#include "fe10/encounter.h"
#include "fe10/input.h"
#include "fe10/mods.h"
#include "fe10/rewind.h"
#include "fe10/ui.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

extern "C" void* fn_800677E4(void);   /* the unit under the map cursor */
extern "C" int fe10_proc_running(uint32_t script);   /* leave.cpp */

namespace {
using namespace fe10ui;
constexpr float kPlate = 19, kGap = 3, kEdge = 9, kText = 0.62f, kCap = 12.5f, kPad = 7;
constexpr uint32_t kPreparations = 0x8037E248;   /* the process of the battle preparations (restart.cpp) */

enum Id { kNext = 1, kStatus, kConditions, kMap, kEnd, kBack, kDanger, kRewind, kSave, kLoad, kTurbo, kMods, kTurnL, kTurnR, kZoomOut, kZoomIn, kSpeed, kPause, kSkip };
struct Button {
    int id;
    std::string label;
    int action;   /* its key is shown; -1 none */
    bool on = false, enabled = true;
};
int gOver, gClicked, gHeld;
int gFrame, gRowAt = -1000;   /* when buttons of the map were there */
int gHelpAt = -1000;          /* ... and a help bar of the game */
std::vector<float> gRects;
std::vector<int> gIds;

int64_t ms() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
bool allowed() {
    static const char* const env = getenv("FE10_HUD");
    static const bool on = env ? *env != '0' : !getenv("FE10_BOT") && !getenv("FE10_OFFSCREEN") && !getenv("FE10_SHOT");
    return on;
}

float inner(const Button& b, float x, float y, bool draw) {
    const float x0 = x;
    if (b.action >= 0)
        if (const float w = key(b.action, x, y + (kPlate - kCap) * 0.5f, kCap, draw); w > 0) x += w + 3;
    if (draw) text(x, y + (kPlate - lineH(kText)) * 0.5f, kText, b.label, !b.enabled ? kGrey : b.on ? kGold : kWhite);
    return x + textW(b.label, kText) - x0;
}
bool plaque(const Button& b, float x, float y, float w) {
    const bool click = fe10_hud_zone(b.id, x, y, x + w, y + kPlate), over = gOver == b.id && b.enabled, down = over && gHeld == b.id;
    rect(x, y, x + w, y + kPlate, down ? rgba(20, 14, 10, 225) : over ? rgba(96, 62, 34, 225) : b.on ? rgba(70, 46, 24, 215) : rgba(26, 20, 16, 200), 4);
    border(x, y, x + w, y + kPlate, over ? rgba(255, 236, 170) : rgba(186, 156, 96, b.enabled ? 230 : 120), 4, 1);
    if (!b.label.empty()) inner(b, x + (w - inner(b, 0, 0, false)) * 0.5f, y + (down ? 0.7f : 0), true);
    if (click && !b.enabled) sound("SFX_SYS_ERROR1");
    return click && b.enabled;
}
/* a row that ends at x1; the id clicked, or 0 */
int row(const std::vector<Button>& v, float x1, float y, float* x0 = nullptr) {
    int hit = 0;
    gRowAt = gFrame;
    float x = x1;
    for (size_t i = v.size(); i-- > 0;) {
        const float w = std::max(40.f, inner(v[i], 0, 0, false) + 2 * kPad);
        x -= w;
        if (plaque(v[i], x, y, w)) hit = v[i].id;
        x -= kGap;
    }
    if (x0) *x0 = x;
    return hit;
}
/* the camera's four: they work as long as they are held */
void camera(float x1, float y) {
    static const int ids[4] = {kTurnL, kTurnR, kZoomOut, kZoomIn};
    float x = x1 - 4 * (kPlate + 2);
    for (int i = 0; i < 4; i++, x += kPlate + 2) {
        plaque({ids[i], "", -1}, x, y, kPlate);
        const float cx = x + kPlate * 0.5f, cy = y + kPlate * 0.5f;
        if (i >= 2) {
            line(cx - 3.6f, cy, cx + 3.6f, cy, 1.4f, kWhite);
            if (i == 3) line(cx, cy - 3.6f, cx, cy + 3.6f, 1.4f, kWhite);
        } else {   /* a turned arrow: up, over, down */
            const float s = i ? 1.f : -1.f;
            line(cx - 3.4f * s, cy + 3.4f, cx - 3.4f * s, cy - 1, 1.4f, kWhite);
            line(cx - 3.4f * s, cy - 1, cx, cy - 3.6f, 1.4f, kWhite);
            line(cx, cy - 3.6f, cx + 3.4f * s, cy - 1, 1.4f, kWhite);
            line(cx + 3.4f * s, cy - 1, cx + 3.4f * s, cy + 3, 1.4f, kWhite);
            line(cx + 1 * s, cy + 0.8f, cx + 3.4f * s, cy + 3.4f, 1.4f, kWhite);
            line(cx + 5.8f * s, cy + 0.8f, cx + 3.4f * s, cy + 3.4f, 1.4f, kWhite);
        }
        if (gHeld != ids[i] || gOver != ids[i]) continue;
        if (i < 2) fe10_input_tap(i ? FE10_ACT_CAM_RIGHT : FE10_ACT_CAM_LEFT);
        else fe10_input_tap(i == 2 ? FE10_ACT_ZOOM_OUT : FE10_ACT_ZOOM_IN);
    }
}

void map() {
    static int64_t sure;
    const bool free = fe10_mouse_map_free(), moving = fe10_unitmenu_moving(), shown = fe10_mouse_map_shown();
    if (!free || moving) sure = 0;
    const float x1 = width() - kEdge, y = kH - kEdge - kPlate;
    if (!shown) {   /* the unit's menu over the map */
        if (fe10_unitmenu_window() && fe10_mouse_map_seen() && row({{kBack, "Back", FE10_ACT_CANCEL}}, x1, y)) fe10_input_tap(FE10_ACT_CANCEL);
        return;
    }
    const bool danger = fe10_setting_bool("map.danger_zone", 0) != 0;
    std::vector<Button> v, w;
    const bool prep = fe10_proc_running(kPreparations);   /* its map view: nobody has a turn yet */
    if (free && !moving && prep) {
        v.push_back({kStatus, "Status", FE10_ACT_STATUS, false, fn_800677E4() != nullptr});
        v.push_back({kDanger, "Danger Zone", FE10_ACT_WII_B, danger});
        v.push_back({kMap, "Menu", FE10_ACT_WII_A});   /* back to the menu; Cancel does nothing here */
    } else if (free && !moving) {
        v.push_back({kNext, "Next Unit", FE10_ACT_NEXT_UNIT});
        v.push_back({kStatus, "Status", FE10_ACT_STATUS, false, fn_800677E4() != nullptr});
        v.push_back({kDanger, "Danger Zone", FE10_ACT_WII_B, danger});
        if (fe10_rewind_enabled()) v.push_back({kRewind, "Rewind", FE10_ACT_REWIND, false, fe10_rewind_count() > 1});
        v.push_back({kMap, "Map Menu", FE10_ACT_WII_A});
        v.push_back({kEnd, ms() < sure ? "End Turn?" : "End Turn", -1, ms() < sure});
    } else {
        if (moving) v.push_back({kStatus, "Status", FE10_ACT_STATUS});
        v.push_back({kBack, "Back", FE10_ACT_CANCEL});
    }
    int hit = row(v, x1, y);
    if (free) {
        const float y2 = y - kPlate - kGap;
        if (!moving && !prep) {
            w.push_back({kConditions, "Conditions", FE10_ACT_PLUS});
            if (fe10_checkpoints_enabled()) {
                w.push_back({kSave, "Save", FE10_ACT_CHECKPOINT_SAVE, false, fe10_checkpoint_ready() != 0});
                w.push_back({kLoad, "Load", FE10_ACT_CHECKPOINT_LOAD});
            }
        }
        w.push_back({kTurbo, "Turbo", FE10_ACT_TURBO, fe10_input_turbo() != 0});
        w.push_back({kMods, "Mods", FE10_ACT_MENU});
        float x0;
        if (const int h = row(w, x1, y2, &x0)) hit = h;
        camera(x0 - 1, y2);
    }
    if (hit && hit != kEnd) sure = 0;
    switch (hit) {
    case kNext: fe10_input_tap(FE10_ACT_NEXT_UNIT); break;
    case kStatus: if (moving) fe10_unitmenu_look(); fe10_input_tap(FE10_ACT_STATUS); break;
    case kConditions: fe10_input_tap(FE10_ACT_PLUS); break;
    case kMap: fe10_input_tap(FE10_ACT_WII_A); break;
    case kBack: fe10_input_tap(FE10_ACT_CANCEL); break;
    case kDanger: fe10_input_tap(FE10_ACT_WII_B); break;
    case kRewind: fe10_rewind_request(); break;
    case kSave: fe10_checkpoint_key(0); break;
    case kLoad: fe10_checkpoint_key(1); break;
    case kTurbo: fe10_input_tap(FE10_ACT_TURBO); sound("SFX_SYS_SELECT1"); break;
    case kMods: fe10_mods_menu_toggle(); break;
    case kEnd:
        if (ms() >= sure) {
            sure = ms() + 3000;
            sound("SFX_SYS_SELECT1");
        } else {
            sure = 0;
            fe10_map_menu_end();
            fe10_input_tap(FE10_ACT_WII_A);
        }
        break;
    }
}
/* under the line of the game's help bar (its darkened strip goes on to the picture's edge): the port's own
   buttons that do something now. What the game itself uses stands in its line */
void help() {
    if (gFrame - gHelpAt > 2) return;
    struct Hint { int action, with; const char* label; bool on; };
    std::vector<Hint> v;
    const bool pad = !fe10_input_by_key();
    if (fe10_mouse_map_free()) {
        if (!fe10_unitmenu_moving()) v.push_back({FE10_ACT_WII_B, -1, "Danger Zone", fe10_setting_bool("map.danger_zone", 0) != 0});
        v.push_back({FE10_ACT_CAM_MODE, -1, "Zoom", false});
        if (pad) v.push_back({FE10_ACT_CAM_LEFT, FE10_ACT_CAM_RIGHT, "Camera", false});
        if (!fe10_unitmenu_moving() && !fe10_proc_running(kPreparations) && fe10_rewind_enabled() && fe10_rewind_count() > 1)
            v.push_back({FE10_ACT_REWIND, -1, "Rewind", false});
    }
    v.push_back({FE10_ACT_TURBO, -1, "Turbo", fe10_input_turbo() != 0});
    v.push_back({FE10_ACT_MENU, -1, "Mod Menu", false});
    v.erase(std::remove_if(v.begin(), v.end(), [](const Hint& h) { return key(h.action, 0, 0, 13, false, h.with) <= 0; }), v.end());
    float k = 1, w = 0;
    const auto measure = [&] {
        w = -11 * k;
        for (const Hint& h : v) w += key(h.action, 0, 0, 13 * k, false, h.with) + 3 * k + textW(h.label, 0.6f * k) + 11 * k;
    };
    measure();
    if (w > width() - 12) k = (width() - 12) / w, measure();
    float x = (width() - w) * 0.5f;
    const float mid = 438;
    for (const Hint& h : v) {
        x += key(h.action, x, mid - 6.5f * k, 13 * k, true, h.with) + 3 * k;
        text(x, mid - lineH(0.6f * k) * 0.5f, 0.6f * k, h.label, h.on ? kGold : kWhite);
        x += textW(h.label, 0.6f * k) + 11 * k;
    }
}
/* a fight: speed and pause, with the mouse also Skip, with a controller the port's other buttons */
void battle(bool mouse) {
    if (!fe10_encounter_on() || !fe10_setting_bool("speed.display", 1)) return;
    const float f = (float)atof(fe10_setting("speed.hold", "3"));
    const bool fast = fe10_encounter_fast(), paused = fe10_encounter_paused(), pad = !fe10_input_by_key(), all = mouse || pad;
    std::vector<Button> v;
    char t[24];
    snprintf(t, sizeof t, "Speed %gx", fast ? f : 1.f);
    if (f > 1.f && (all || fast)) v.push_back({kSpeed, t, all ? FE10_ACT_CONFIRM : -1, fast});
    if (all ? fe10_setting_bool("speed.pause", 1) != 0 : paused) v.push_back({kPause, !all ? "Paused" : paused ? "Resume" : "Pause", all ? fe10_encounter_pause_action() : -1, paused});
    if (mouse) v.push_back({kSkip, "Skip", FE10_ACT_PLUS});
    if (pad) v.push_back({kTurbo, "Turbo", FE10_ACT_TURBO, fe10_input_turbo() != 0}), v.push_back({kMods, "Mod Menu", FE10_ACT_MENU});
    switch (row(v, width() - kEdge, kH - kEdge - kPlate)) {
    case kSpeed: fe10_encounter_click(0); sound("SFX_SYS_SELECT1"); break;
    case kPause: fe10_encounter_click(1); break;
    case kSkip: if (!paused) fe10_input_tap(FE10_ACT_PLUS); break;
    }
}
}  // namespace

bool fe10_hud_zone(int id, float x0, float y0, float x1, float y1) {
    const float W = width();
    gRects.insert(gRects.end(), {x0 / W, y0 / kH, x1 / W, y1 / kH});
    gIds.push_back(id);
    return gClicked == id;
}

/* the game's help bars (fn_801C6D9C, fn_801D5BB0) stay away while buttons, which show the same keys, stand
   in their place */
extern "C" int fe10_hud_no_help(void) {
    if (fe10_input_by_key() && gFrame - gRowAt <= 3) return 1;
    gHelpAt = gFrame;
    return 0;
}

extern "C" void fe10_hud_frame(int drawUi) {
    gFrame += drawUi != 0;   /* pictures left out (turbo) do not count */
    fe10_unitmenu_frame();
    gRects.clear(), gIds.clear();
    gClicked = fe10_mouse_zone_click(), gOver = fe10_mouse_zone_at(), gHeld = fe10_mouse_zone_held();
    if (drawUi && allowed() && !fe10_mods_menu_open() && !fe10_rewind_overlay_open() && !fe10_checkpoint_overlay_open() && begin()) {
        const bool mouse = fe10_mouse_enabled() && fe10_input_by_key();
        if (mouse) {
            fe10_unitmenu_draw(gOver, gClicked);
            if (fe10_setting_bool("input.buttons", 1)) map();
        }
        help();
        fe10_forecast_draw(gOver, gClicked);
        battle(mouse && fe10_setting_bool("input.buttons", 1));
    }
    fe10_mouse_zones(gRects.data(), gIds.data(), (int)gIds.size());
}
