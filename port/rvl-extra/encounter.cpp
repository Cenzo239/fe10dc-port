/* encounter.cpp: fast-forward and pause during a fight or a staff, in 3D or on the map, as in the newer
   Fire Emblem games: hold Confirm (A) = faster, Wii A (X) = pause and go on. After KronoFox's for the
   Path of Radiance port.

     speed.hold = 1 | 2 | 3 | 4     3     clock factor while Confirm is held (1 = off)
     speed.pause = on | off         on    Wii A pauses
     speed.display = on | off       on    speed and buttons at the bottom right of a fight (hud.cpp)

   The two are read from the actions the game is about to get (input.cpp), so they follow the player's
   bindings. The game has no use for them there: Confirm still reaches it (it closes the EXP window), a
   press of Wii A that pauses does not. Confirm counts as held after kHold: a tap that closes a window
   must not last three times as many game frames. A press that is older than the fight does not count: the
   Confirm that started it from the forecast would speed it up from its first picture. In the other
   armies' phases it does, there one holds on for the next fight.

   A pause stops the game thread between two pictures, inside VIFlush. That picture stays: frames begun
   meanwhile do not clear it (Aurora patch 0016), and one more frame boundary at the end gives the game its
   cleared one back. Sound, window and mod menu go on. */
#include "fe10/encounter.h"
#include "fe10/input.h"
#include "fe10/mods.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

extern "C" {
int fe10_proc_running(uint32_t script);   /* leave.cpp */
void fe10_vi_wait(void);                  /* os_rvl.cpp */
uint32_t fe10_input_port_buttons(void);
extern uint8_t lbl_803CAB38[];           /* +0x11 the side whose phase it is */
void fe10_gfx_frame(void);               /* gx_aurora.cpp */
}

namespace {
constexpr auto kHold = std::chrono::milliseconds(150);
constexpr uint32_t kBattleSeq = 0x8037AF80, kStaffSeq = 0x8037AE90, kBattle3D = 0x8038224C;   /* E_BattleSeq, E_RodSeq: attacks and staves with their windows; the 3D scene */
constexpr uint32_t kConfirm = 1u << FE10_ACT_CONFIRM;
/* pause: X on a controller, which is another action in the GameCube layout; the map menu's key */
int pauseAction() { return fe10_input_cube() && !fe10_input_by_key() ? FE10_ACT_NEXT_UNIT : FE10_ACT_WII_A; }
std::atomic<bool> gOn{false}, gFast{false}, gPaused{false};
std::atomic<bool> gStay{false};   /* clicked faster: stays so for the next fights too */
std::atomic<bool> gPauseClick{false};
bool gKept;   /* the open frame still holds the last picture */

/* a conversation in the middle of a fight has its own use for the buttons */
bool encounter() { return (fe10_proc_running(kBattleSeq) || fe10_proc_running(kStaffSeq) || fe10_proc_running(kBattle3D)) && !fe10_talk_running(); }
float hold() { return (float)atof(fe10_setting("speed.hold", "3")); }
void pause(bool on) {
    if (gPaused.exchange(on) != on && getenv("FE10_TRACE_ENCOUNTER")) fprintf(stderr, "fe10-encounter: %s\n", on ? "paused" : "goes on");
}
}  // namespace

extern "C" {
int fe10_encounter_on(void) { return gOn; }
int fe10_encounter_fast(void) { return gFast; }
int fe10_encounter_paused(void) { return gPaused; }
int fe10_encounter_pause_action(void) { return pauseAction(); }
int fe10_encounter_keep(void) { return gKept = gPaused; }
float fe10_encounter_factor(void) { return gFast ? hold() : 1.f; }
void fe10_encounter_click(int p) {
    if (!gOn) return;
    if (p) gPauseClick = true;   /* with the next read of the buttons */
    else gStay = !gStay;
}
void fe10_encounter_off(void) { gOn = gFast = false, pause(false); }

uint32_t fe10_encounter_pad(uint32_t act) {
    using clk = std::chrono::steady_clock;
    static bool was, ours, held, counts;
    const uint32_t kPause = 1u << pauseAction();
    static clk::time_point since;
    const bool on = encounter(), a = act & kConfirm, x = act & kPause;
    const auto now = clk::now();
    gOn = on;
    if (!a) since = now, counts = false;
    else if (!held) counts = on || lbl_803CAB38[0x11] != 0;
    held = a;
    const bool fast = on && (gStay || (counts && now - since >= kHold)) && hold() > 1.f;
    if (gFast.exchange(fast) != fast && getenv("FE10_TRACE_ENCOUNTER")) fprintf(stderr, "fe10-encounter: %gx\n", fast ? hold() : 1.f);
    if (x && !was && on && fe10_setting_bool("speed.pause", 1)) ours = true, pause(!gPaused);
    if (gPauseClick.exchange(false) && on) pause(!gPaused);
    if (!x) ours = false;
    was = x;
    if (!on) pause(false);
    return ours ? act & ~kPause : act;
}

void fe10_encounter_wait(void) {
    static bool inside;   /* the frames below come here again */
    if (inside || !gPaused) return;
    inside = true;
    while (gPaused) {
        fe10_gfx_frame();
        fe10_vi_wait();
        fe10_input_port_buttons();
    }
    if (gKept) fe10_gfx_frame();
    inside = false;
}
}  // extern "C"

void fe10_rows_encounter(GRows& r) {
    r.push_back(grow_choice("Hold " + fe10_input_name(FE10_ACT_CONFIRM) + " in battle", "speed.hold", {"1", "2", "3", "4"}, {"Off", "2x", "3x", "4x"},
                            "Speed of fights and staves while " + fe10_input_name(FE10_ACT_CONFIRM) + " is held.", "3"));
    r.push_back(grow_toggle(fe10_input_name(pauseAction()) + " pauses battle", "speed.pause", "It stops a fight, pressed again it goes on.", 1));
    r.push_back(grow_toggle("Battle speed display", "speed.display", "The speed and its buttons, bottom right in battle.", 1));
}
