/* Input layer of the port (docs/port/INPUT.md, plans/mod_menu_features.md 5, 13, 14).

   The game knows several controllers. The port plays it with a GameCube controller (input.game_pad =
   gamecube, the default) or a Wii Remote held sideways (wii). Keyboard, mouse, game controllers (Xbox,
   PlayStation, Switch Pro, MFi: everything SDL3 opens as a gamepad) and the touch overlay
   (touch.cpp) all drive one set of logical actions; the actions become the core-button mask
   that fe10_KPADRead (gx_aurora.cpp) hands to the game on channel 0; with the GameCube controller
   fe10_input_gamecube turns the mask into that controller's buttons (fe10_PADRead). Aurora's own default
   mapping (keyboard arrows = remote UP/DOWN, which is rotated for a sideways remote, and the
   GameCube pad) is switched off while this layer is on (settings.ini [input] layer = on).

   Actions: four screen directions, Confirm (Wii 2), Cancel (Wii 1), Wii A, Wii B, +, -,
   plus port actions: Turbo (item 5), Menu (mod menu), Texture flip (old F2), Fullscreen.
   Every action has a keyboard/mouse list and a controller list of bindings in settings.ini:

     [input]
     key.confirm = X, Space, Return       SDL scancode names (positions on a US keyboard; "Comma"
                                          and "Semicolon" for , and ;), plus Mouse Left/Right/
                                          Middle/X1/X2, Wheel Up/Down
     pad.confirm = south                  gamepad buttons (south east west north back guide start
                                          leftstick rightstick leftshoulder rightshoulder dpup
                                          dpdown dpleft dpright misc1 ...), axes leftx+ leftx-
                                          lefty+ lefty- rightx+ ... lefttrigger righttrigger;
                                          "a+b" = both held (chord)
     arrows = camera | cursor             what the pan_* actions (WASD) do on the map; in
                                          menus and everywhere else they are the directions
     game_pad = gamecube | wii            the controller the game sees; each has its own defaults for ours
     pad_layout = 2                       the pad lines are from the GameCube defaults (2026-12-30) on;
                                          with older ones migratePad() looks at them once
     layout = 3                           the key lines are from the strategy layout (2026-12-30) on;
                                          with an older one migrateKeys() looks at them once
     dpad = sideways | upright            how screen directions map onto the remote d-pad
     [speed]
     turbo_factor = 3                     2..4 (also 1.5), max = fast forward (muted)
     turbo_mode = toggle | hold           (default toggle)

   Threads: SDL events arrive on the main thread (fe10_gfx_pump -> fe10_input_event); the game
   thread reads the mask in fe10_KPADRead. One mutex guards the state. While the mod menu is
   open the game gets nothing; controller input then drives Dear ImGui's gamepad navigation. */
#include "fe10/testmap.h"
#include "fe10/input.h"
#include "fe10/keyicons.h"
#include "fe10/encounter.h"
#include "fe10/rewind.h"
#include "fe10/checkpoints.h"
#include "fe10/mods.h"
#include "fe10/gamemenu.h"
#include "fe10/setup.h"

#include <algorithm>
#include <imgui.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_touch.h>
#include <SDL3/SDL_video.h>

#include <aurora/aurora.h>
#include <aurora/gfx.h>

#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

extern "C" void fe10_os_set_turbo(float factor);   /* os_rvl.cpp */
extern "C" int fe10_filemenu_active(void);         /* rF fn_801945C0.cpp: title file menu shown */

namespace {

/* ---------------- actions ---------------- */
struct ActionInfo {
    const char* id;
    const char* label;
    const char* defKeys;   /* a strategy game's: WASD the camera, Q and E beside it, the mouse the cursor, arrow keys without it */
    const char* defPad;    /* the GameCube controller's layout: Z = RB, L = LT; what it has no button for lies on the others */
    const char* oldKeys;   /* the default keys before 2026-12-22 (settings.ini without a layout) */
    const char* keys2;     /* ... of layout 2 (2026-12-22): WASD the cursor, arrow keys the camera */
    const char* help;
    const char* wiiPad;    /* with the game's Wii Remote (the default until 2026-12-30); nullptr: the same */
};
const char* const kDirHelp = "Moves the cursor on the map and in menus.";
const char* const kPanHelp = "Moves the camera on the map; in menus it moves the cursor.";
const char* const kTestHelp = "Only on the Test Map, while no unit is selected (page Game Rules).";
const char* const kTurnHelp = "Turns and tilts the camera on the map.";
/* order = FE10_ACT_* in input.h */
const ActionInfo kActs[FE10_ACT_COUNT] = {
    {"up", "Cursor up", "Up", "dpup, lefty-", "Up, W", "W", kDirHelp},
    {"down", "Cursor down", "Down", "dpdown, lefty+", "Down, S", "S", kDirHelp},
    {"left", "Cursor left", "Left", "dpleft, leftx-", "Left, A", "A", kDirHelp},
    {"right", "Cursor right", "Right", "dpright, leftx+", "Right, D", "D", kDirHelp},
    {"confirm", "Confirm", "Mouse Left, Space, Return, Keypad Enter", "south", "Space, Return, Mouse Left", "X, Space, Return, Keypad Enter, Mouse Left",
     "Selects units and menu entries, goes on in talks."},
    {"cancel", "Back", "Mouse Right, Escape, Backspace", "east", "Escape, Backspace, Mouse Right", "Z, Backspace, Escape, Mouse Right",
     "Closes menus and goes back. Held on the map: the cursor moves faster."},
    {"wii_a", "Map menu", "M, Mouse X2", "rightshoulder", "Q", "M",
     "Opens the map menu.", "west"},
    {"wii_b", "Danger zone", "V", "leftshoulder", "E", "V",
     "Shows on the map where enemies can attack.", "north"},
    {"plus", "Start / skip", "P", "start", "P", "P", "Skips scenes and movies; on the map it shows the conditions."},
    {"minus", "Minus / GC R", "3", "", "M", "3",
     "The game has no use for it on the map. In the file menu it opens this menu.", "back"},
    {"turbo", "Turbo", "F", "righttrigger", "Tab", "Tab",
     "Speeds the game up (page Speed).", "rightshoulder"},
    {"menu", "Mod menu", "F1", "back, guide", "F1", "F1",
     "Opens and closes this menu.", "guide, back+start"},
    {"texflip", "HD textures on/off", "F2", "", "F2", "F2", "Switches between the original and the HD textures."},
    {"fullscreen", "Fullscreen", "F11", "", "F11", "F11", "Switches between fullscreen and window."},
    {"rewind", "Rewind", "R", "rightstick", "R", "R",
     "Undoes your last actions on the map (page Rewind and Checkpoints).", "leftshoulder"},
    {"next_unit", "Next unit", "Tab, Mouse X1", "west", "N", "C",
     "Jumps to the next unit that can still act. While a unit moves: back to it.", "righttrigger"},
    {"cam_left", "Turn camera left", "Q", "rightx-", "J", "J", kTurnHelp},
    {"cam_right", "Turn camera right", "E", "rightx+", "L", "L", kTurnHelp},
    {"cam_up", "Tilt camera up", "PageUp", "righty-", "I", "I", kTurnHelp},
    {"cam_down", "Tilt camera down", "PageDown", "righty+", "K", "K", kTurnHelp},
    {"cam_mode", "Camera distance", "Z", "lefttrigger", "U", "Q",
     "The game's own camera distances on the map, one after the other.", "rightstick"},
    {"status", "Status / help", "C, Mouse Middle", "north", "T", "E",
     "Status screen of the unit under the cursor; help texts in menus.", "lefttrigger"},
    {"pan_up", "Camera up", "W", "", "", "Up", kPanHelp},
    {"pan_down", "Camera down", "S", "", "", "Down", kPanHelp},
    {"pan_left", "Camera left", "A", "", "", "Left", kPanHelp},
    {"pan_right", "Camera right", "D", "", "", "Right", kPanHelp},
    {"checkpoint_save", "Save checkpoint", "F5", "", "F5", "F5", "Saves a checkpoint (page Rewind and Checkpoints)."},
    {"checkpoint_load", "Load checkpoint", "F9", "", "F9", "F9", "Loads the newest checkpoint at once, without asking."},
    {"zoom_in", "Zoom in", "Wheel Up, =", "", "", "", "Brings the map closer."},
    {"zoom_out", "Zoom out", "Wheel Down, -", "", "", "", "Shows more of the map."},
    {"test_char_prev", "Previous character", "5", "", "", "", kTestHelp},
    {"test_char_next", "Next character", "6", "leftstick", "", "", kTestHelp},
    {"test_class_prev", "Previous class", "7", "", "", "", kTestHelp},
    {"test_class_next", "Next class", "8", "", "", "", kTestHelp},
};
/* the order of the menu's list: what is used most comes first */
const int kOrder[] = {
    FE10_ACT_CONFIRM, FE10_ACT_CANCEL, FE10_ACT_NEXT_UNIT, FE10_ACT_STATUS, FE10_ACT_WII_A, FE10_ACT_WII_B,
    FE10_ACT_PLUS, FE10_ACT_CAM_MODE, FE10_ACT_UP, FE10_ACT_DOWN, FE10_ACT_LEFT, FE10_ACT_RIGHT,
    FE10_ACT_PAN_UP, FE10_ACT_PAN_DOWN, FE10_ACT_PAN_LEFT, FE10_ACT_PAN_RIGHT,
    FE10_ACT_ZOOM_IN, FE10_ACT_ZOOM_OUT, FE10_ACT_CAM_LEFT, FE10_ACT_CAM_RIGHT, FE10_ACT_CAM_UP, FE10_ACT_CAM_DOWN,
    FE10_ACT_TURBO, FE10_ACT_REWIND, FE10_ACT_CHECKPOINT_SAVE, FE10_ACT_CHECKPOINT_LOAD, FE10_ACT_MENU, FE10_ACT_FULLSCREEN, FE10_ACT_TEXFLIP, FE10_ACT_MINUS,
    FE10_ACT_TEST_CHAR_PREV, FE10_ACT_TEST_CHAR_NEXT, FE10_ACT_TEST_CLASS_PREV, FE10_ACT_TEST_CLASS_NEXT};
static_assert(sizeof kOrder / sizeof kOrder[0] == FE10_ACT_COUNT, "every action has a row");
bool isPan(int a) { return a >= FE10_ACT_PAN_UP && a <= FE10_ACT_PAN_RIGHT; }

/* one physical input */
struct In {
    enum Kind : uint8_t { Key, MouseBtn, Wheel, PadBtn, PadAxis } kind = Key;
    int code = 0;   /* scancode / SDL_BUTTON_* / wheel dir (+1 up, -1 down) / button / axis */
    int dir = 0;    /* axes: +1, -1, 0 = trigger (positive only) */
    bool operator==(const In& o) const { return kind == o.kind && code == o.code && dir == o.dir; }
};
using Chord = std::vector<In>;   /* all held */

struct PadState {
    bool btn[SDL_GAMEPAD_BUTTON_COUNT] = {};
    float axis[SDL_GAMEPAD_AXIS_COUNT] = {};
    std::string name;
    /* face buttons by label (input.pad_labels = label): the SDL position whose label is A / B /
       X / Y counts as the Xbox position of that letter (south / east / west / north). Nintendo
       controllers carry A on the right and B at the bottom, so there A = confirm, B = cancel. */
    int face[4] = {SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST,
                   SDL_GAMEPAD_BUTTON_NORTH};
    bool swapped = false;
    enum Style : uint8_t { Xbox, PlayStation, Nintendo } style = Xbox;   /* names in the menu's hint line */
    char label[4] = {'A', 'B', 'X', 'Y'};   /* printed on the button at SDL position 0..3; c o s t = shapes */
};

std::mutex gMtx;
std::vector<Chord> gBind[FE10_ACT_COUNT][2];   /* [action][0 keyboard/mouse, 1 controller] */
bool gKey[SDL_SCANCODE_COUNT];
bool gMouse[8];
uint64_t gWheelUntil[2];                      /* [0] up, [1] down: pulse end (ms) */
std::map<SDL_JoystickID, PadState> gPads;
enum { DEV_NONE, DEV_KEYS, DEV_PAD, DEV_TOUCH };
int gLastDev = DEV_NONE;                      /* what was used last (fe10_input_hint) */
SDL_JoystickID gLastPad;                      /* DEV_PAD: which one */
bool gHeld[FE10_ACT_COUNT];                   /* last evaluated (main thread) */
std::atomic<bool> gLayer{true};
std::atomic<bool> gCube{true};                /* input.game_pad: the game sees a GameCube controller */
std::atomic<bool> gTurboOn{false};
bool gTurboToggled;
bool gUpright;
bool gByLabel = true;   /* input.pad_labels = label | position */
float gTurboFactor = 3.f;
bool gTurboToggleMode;
bool gArrowsCamera = true;                    /* input.arrows = camera | cursor */
/* rebinding (menu "Change Control"): armed once everything is released, the first input is taken
   (or Escape / a click / 8 s cancel), then nobody gets any input until everything is released */
constexpr uint64_t kCaptureMs = 8000;
int gEdit = FE10_ACT_CONFIRM;                 /* the action the page "Change Control" shows */
bool gCapBusy;                                /* game, menu and port keys get nothing */
int gCapAction = -1;                          /* waiting for its input; -1 = over, until the release */
bool gCapArmed;
uint64_t gCapStart, gCapDoneMs;
int gCapDoneFrame;
std::string gCapNote;                         /* what the last change did: help of "Add a key or button" */
std::string gKeyName[SDL_SCANCODE_COUNT];     /* what is printed on the key (keyboard layout) */
std::atomic<bool> gWantFullscreen{false};
std::atomic<int> gZoomNotch{0};               /* wheel notches bound to Zoom in (-) / Zoom out (+) */
float gWheelRest;                             /* a touchpad's small steps add up to whole notches */
/* the pointer in the window (main thread, gMtx), for scrolling at its edges */
struct { float x = 0, y = 0, w = 0, h = 0, travel = 0; uint64_t since = 0; bool in = false, focus = true, full = false; } gPointer;
bool gMouseLeads;                             /* the mouse did it last, not a key for the cursor or a controller */

/* mod menu by holding a chord (pad.menu "back+start" = Select+Start, default): a multi-input
   binding of the Menu action toggles the menu only after it was held for input.menu_hold ms
   (default 500). The game never sees the chord's buttons: from the moment the whole chord is
   held until every one of its buttons is up again (latch), and for a short grace time after the
   first of them goes down (so pressing Select a moment before Start does not reach the game as
   a Minus press). Single bindings (F1, guide) toggle at once as before. */
struct ChordIn {
    In in;
    bool held = false;
    uint64_t downMs = 0;
    int downFrame = 0;
};
std::vector<ChordIn> gChordIns;   /* inputs of multi-input Menu bindings */
bool gChordHeld, gChordFired, gChordLatch, gMenuSingle;
uint64_t gChordSinceMs;
int gChordSinceFrame;
int gFrame;                       /* game frames (fe10_input_frame) */
/* map shortcuts (fe10_input_take_*): presses counted on the main thread, stamped with the game
   frame in fe10_input_frame, used by the free map cursor hook within one frame or dropped */
std::atomic<int> gNextUnitReq{0}, gBTapReq{0};
int gNextUnitFrame = -100, gBTapFrame = -100, gCurFrame;   /* game thread */
bool gBDown, gBOther;   /* Wii B held / another game button joined it (main thread, gMtx) */
int gHoldMs = 500;

uint64_t nowMs() { return SDL_GetTicks(); }

/* ---- names ---- */
struct NameMap { const char* name; int code; };
const NameMap kPadBtn[] = {
    {"south", SDL_GAMEPAD_BUTTON_SOUTH}, {"east", SDL_GAMEPAD_BUTTON_EAST}, {"west", SDL_GAMEPAD_BUTTON_WEST},
    {"north", SDL_GAMEPAD_BUTTON_NORTH}, {"back", SDL_GAMEPAD_BUTTON_BACK}, {"guide", SDL_GAMEPAD_BUTTON_GUIDE},
    {"start", SDL_GAMEPAD_BUTTON_START}, {"leftstick", SDL_GAMEPAD_BUTTON_LEFT_STICK},
    {"rightstick", SDL_GAMEPAD_BUTTON_RIGHT_STICK}, {"leftshoulder", SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},
    {"rightshoulder", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER}, {"dpup", SDL_GAMEPAD_BUTTON_DPAD_UP},
    {"dpdown", SDL_GAMEPAD_BUTTON_DPAD_DOWN}, {"dpleft", SDL_GAMEPAD_BUTTON_DPAD_LEFT},
    {"dpright", SDL_GAMEPAD_BUTTON_DPAD_RIGHT}, {"misc1", SDL_GAMEPAD_BUTTON_MISC1},
    {"paddle1", SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1}, {"paddle2", SDL_GAMEPAD_BUTTON_LEFT_PADDLE1},
    {"paddle3", SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2}, {"paddle4", SDL_GAMEPAD_BUTTON_LEFT_PADDLE2},
    {"touchpad", SDL_GAMEPAD_BUTTON_TOUCHPAD},
};
/* labels for the menu: Xbox / PlayStation names */
const NameMap kPadLabel[] = {
    {"A / Cross", SDL_GAMEPAD_BUTTON_SOUTH}, {"B / Circle", SDL_GAMEPAD_BUTTON_EAST},
    {"X / Square", SDL_GAMEPAD_BUTTON_WEST}, {"Y / Triangle", SDL_GAMEPAD_BUTTON_NORTH},
    {"View / Share", SDL_GAMEPAD_BUTTON_BACK}, {"Xbox / PS", SDL_GAMEPAD_BUTTON_GUIDE},
    {"Menu / Options", SDL_GAMEPAD_BUTTON_START}, {"L-Stick press", SDL_GAMEPAD_BUTTON_LEFT_STICK},
    {"R-Stick press", SDL_GAMEPAD_BUTTON_RIGHT_STICK}, {"LB / L1", SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},
    {"RB / R1", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER}, {"D-Pad Up", SDL_GAMEPAD_BUTTON_DPAD_UP},
    {"D-Pad Down", SDL_GAMEPAD_BUTTON_DPAD_DOWN}, {"D-Pad Left", SDL_GAMEPAD_BUTTON_DPAD_LEFT},
    {"D-Pad Right", SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
};
const NameMap kPadAxis[] = {
    {"leftx", SDL_GAMEPAD_AXIS_LEFTX}, {"lefty", SDL_GAMEPAD_AXIS_LEFTY}, {"rightx", SDL_GAMEPAD_AXIS_RIGHTX},
    {"righty", SDL_GAMEPAD_AXIS_RIGHTY}, {"lefttrigger", SDL_GAMEPAD_AXIS_LEFT_TRIGGER},
    {"righttrigger", SDL_GAMEPAD_AXIS_RIGHT_TRIGGER},
};

/* keys whose SDL name is a separator of the list or of settings.ini */
const NameMap kKeyAlias[] = {
    {"Comma", SDL_SCANCODE_COMMA}, {"Semicolon", SDL_SCANCODE_SEMICOLON}, {"Keypad Comma", SDL_SCANCODE_KP_COMMA}};

std::string trim(std::string s) {
    size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

bool parseIn(const std::string& t, In& in) {
    std::string s = trim(t);
    if (s.empty()) return false;
    std::string l = s;
    for (char& c : l) c = (char)tolower((unsigned char)c);
    if (l == "mouse left") return in = {In::MouseBtn, SDL_BUTTON_LEFT}, true;
    if (l == "mouse right") return in = {In::MouseBtn, SDL_BUTTON_RIGHT}, true;
    if (l == "mouse middle") return in = {In::MouseBtn, SDL_BUTTON_MIDDLE}, true;
    if (l == "mouse x1") return in = {In::MouseBtn, SDL_BUTTON_X1}, true;
    if (l == "mouse x2") return in = {In::MouseBtn, SDL_BUTTON_X2}, true;
    if (l == "wheel up") return in = {In::Wheel, 1}, true;
    if (l == "wheel down") return in = {In::Wheel, -1}, true;
    for (const NameMap& m : kPadBtn)
        if (l == m.name) return in = {In::PadBtn, m.code}, true;
    for (const NameMap& m : kPadAxis) {
        size_t n = strlen(m.name);
        if (l.compare(0, n, m.name) != 0) continue;
        if (l.size() == n) return in = {In::PadAxis, m.code, 0}, true;
        if (l.size() == n + 1 && (l[n] == '+' || l[n] == '-')) return in = {In::PadAxis, m.code, l[n] == '+' ? 1 : -1}, true;
    }
    for (const NameMap& m : kKeyAlias)
        if (SDL_strcasecmp(s.c_str(), m.name) == 0) return in = {In::Key, m.code}, true;
    SDL_Scancode sc = SDL_GetScancodeFromName(s.c_str());
    if (sc != SDL_SCANCODE_UNKNOWN) return in = {In::Key, (int)sc}, true;
    return false;
}

std::string inName(const In& in) {
    switch (in.kind) {
    case In::Key:
        for (const NameMap& m : kKeyAlias)
            if (m.code == in.code) return m.name;
        return SDL_GetScancodeName((SDL_Scancode)in.code);
    case In::MouseBtn:
        return in.code == SDL_BUTTON_LEFT ? "Mouse Left" : in.code == SDL_BUTTON_RIGHT ? "Mouse Right"
             : in.code == SDL_BUTTON_MIDDLE ? "Mouse Middle" : in.code == SDL_BUTTON_X1 ? "Mouse X1" : "Mouse X2";
    case In::Wheel: return in.code > 0 ? "Wheel Up" : "Wheel Down";
    case In::PadBtn:
        for (const NameMap& m : kPadBtn)
            if (m.code == in.code) return m.name;
        return "?";
    case In::PadAxis:
        for (const NameMap& m : kPadAxis)
            if (m.code == in.code) return std::string(m.name) + (in.dir > 0 ? "+" : in.dir < 0 ? "-" : "");
        return "?";
    }
    return "?";
}

/* human-readable (menu) */
std::string inLabel(const In& in) {
    switch (in.kind) {
    case In::Key: {
        if (in.code > 0 && in.code < SDL_SCANCODE_COUNT && !gKeyName[in.code].empty()) return gKeyName[in.code];
        const char* n = SDL_GetScancodeName((SDL_Scancode)in.code);
        return n && *n ? n : "?";
    }
    case In::MouseBtn:
        return in.code == SDL_BUTTON_LEFT ? "Mouse Left" : in.code == SDL_BUTTON_RIGHT ? "Mouse Right"
             : in.code == SDL_BUTTON_MIDDLE ? "Mouse Middle" : "Mouse Side Button";
    case In::Wheel: return in.code > 0 ? "Wheel Up" : "Wheel Down";
    case In::PadBtn:
        for (const NameMap& m : kPadLabel)
            if (m.code == in.code) return m.name;
        return inName(in);
    case In::PadAxis: {
        static const char* names[] = {"L-Stick", "L-Stick", "R-Stick", "R-Stick", "LT / L2", "RT / R2"};
        std::string s = in.code < 6 ? names[in.code] : "Axis";
        if (in.code <= SDL_GAMEPAD_AXIS_RIGHTY) {
            bool x = in.code == SDL_GAMEPAD_AXIS_LEFTX || in.code == SDL_GAMEPAD_AXIS_RIGHTX;
            s += x ? (in.dir > 0 ? " Right" : " Left") : (in.dir > 0 ? " Down" : " Up");
        }
        return s;
    }
    }
    return "?";
}

std::string chordName(const Chord& c, bool label) {
    std::string s;
    for (const In& in : c) s += (s.empty() ? "" : "+") + (label ? inLabel(in) : inName(in));
    return s;
}

std::string ownName(const Chord& c);   /* for the pages with the controls: a button by its name on the set shown, "Pad LB" */

std::vector<Chord> parseList(const std::string& v) {
    std::vector<Chord> out;
    size_t a = 0;
    while (a <= v.size()) {
        size_t b = v.find(',', a);
        if (b == std::string::npos) b = v.size();
        std::string item = v.substr(a, b - a);
        Chord ch;
        bool ok = true;
        In in;
        if (parseIn(item, in)) ch.push_back(in);   /* whole item, e.g. "Keypad +" or "leftx+" */
        else {
            /* chord "back+start"; an axis inside a chord keeps its sign: "leftx++start" */
            std::vector<std::string> tok;
            for (size_t p = 0;;) {
                size_t q = item.find('+', p);
                tok.push_back(item.substr(p, q == std::string::npos ? std::string::npos : q - p));
                if (q == std::string::npos) break;
                p = q + 1;
            }
            for (size_t i = 0; i < tok.size(); i++) {
                if (trim(tok[i]).empty()) continue;
                if (i + 1 < tok.size() && trim(tok[i + 1]).empty() && parseIn(tok[i] + "+", in) && in.kind == In::PadAxis) {
                    ch.push_back(in);
                    i++;
                } else if (parseIn(tok[i], in)) ch.push_back(in);
                else ok = false;
            }
        }
        if (ok && !ch.empty()) out.push_back(ch);
        a = b + 1;
    }
    return out;
}

std::string listName(const std::vector<Chord>& l) {
    std::string s;
    for (const Chord& c : l) s += (s.empty() ? "" : ", ") + chordName(c, false);
    return s;
}

std::string settingKey(int a, int col) { return std::string("input.") + (col ? "pad." : "key.") + kActs[a].id; }

const char* padList(int a, bool cube) { return cube || !kActs[a].wiiPad ? kActs[a].defPad : kActs[a].wiiPad; }
const char* defList(int a, int col) { return col ? padList(a, gCube) : kActs[a].defKeys; }
bool isKey(const Chord& c) { return c.size() == 1 && c[0].kind == In::Key; }
bool has(const std::vector<Chord>& v, const Chord& c) { return std::find(v.begin(), v.end(), c) != v.end(); }
void drop(std::vector<Chord>& v, const Chord& c) { v.erase(std::remove(v.begin(), v.end(), c), v.end()); }
std::vector<Chord> onlyKeys(const std::vector<Chord>& v, bool keys) {
    std::vector<Chord> o;
    for (const Chord& c : v)
        if (isKey(c) == keys) o.push_back(c);
    return o;
}
/* the action an input (or button pair) belongs to, -1 none */
int userOf(const Chord& c) {
    for (int a = 0; a < FE10_ACT_COUNT; a++)
        for (int col = 0; col < 2; col++)
            if (has(gBind[a][col], c)) return a;
    return -1;
}

/* all bindings into settings.ini; false = the file could not be written */
bool saveBindings() {
    for (int a = 0; a < FE10_ACT_COUNT; a++)
        for (int col = 0; col < 2; col++) fe10_setting_set(settingKey(a, col).c_str(), listName(gBind[a][col]).c_str());
    fe10_setting_set("input.layout", "3");
    fe10_setting_set("input.pad_layout", "2");
    return fe10_settings_save() != 0;
}

/* are all the controller's buttons a layout's defaults? */
bool padDefaults(bool cube) {
    for (int a = 0; a < FE10_ACT_COUNT; a++)
        if (gBind[a][1] != parseList(padList(a, cube))) return false;
    return true;
}
void setPadDefaults(bool cube) {
    for (int a = 0; a < FE10_ACT_COUNT; a++) gBind[a][1] = parseList(padList(a, cube));
}
/* settings.ini from before the GameCube layout: lines the player never changed (every save writes all of
   them) become the new ones. With a button of their own everything stays as it was, also the controller
   the game sees: its help bars name the buttons of that layout. Before the bindings are read. */
void migratePad() {
    if (fe10_setting_int("input.pad_layout", 1) >= 2) return;
    bool own = false, named = false;
    for (int a = 0; a < FE10_ACT_COUNT; a++)
        if (const char* v = fe10_setting(settingKey(a, 1).c_str(), nullptr)) named = true, own |= parseList(v) != parseList(padList(a, false));
    fe10_setting_set("input.pad_layout", "2");
    if (!named) return;
    if (own) {
        if (!fe10_setting("input.game_pad", nullptr)) fe10_setting_set("input.game_pad", "wii");
    } else {
        for (int a = 0; a < FE10_ACT_COUNT; a++) fe10_setting_set(settingKey(a, 1).c_str(), padList(a, true));
    }
    fprintf(stderr, "fe10: input: %s\n", own ? "own controller buttons kept, with the Wii Remote's layout" : "controller buttons -> GameCube layout");
    fe10_settings_save();
}

/* a settings.ini of an older layout (1: no layout line) that names keys. All still its own defaults:
   they become the new ones, mouse and controller parts stay. Any key the player changed: every key
   stays as it was, the new controls get what is free, and Escape goes to Back when it is free. The
   old file is kept as settings.ini.old. seen[a] = the file has a key line for the action. */
void migrateKeys(const bool* seen, int layout) {
    auto before = [layout](int a) { return layout < 2 ? kActs[a].oldKeys : kActs[a].keys2; };
    bool named = false, own = false;
    for (int a = 0; a < FE10_ACT_COUNT; a++) {
        if (!seen[a]) continue;
        named = true;
        own |= onlyKeys(gBind[a][0], true) != onlyKeys(parseList(before(a)), true);
    }
    if (!named) {   /* nothing but defaults: the new ones are loaded already. Marked (written with the
                       next save), so that lines added by hand later count as new ones */
        fe10_setting_set("input.layout", "3");
        return;
    }
    std::vector<Chord> used;
    for (int a = 0; a < FE10_ACT_COUNT; a++)
        if (seen[a]) used.insert(used.end(), gBind[a][0].begin(), gBind[a][0].end());
    for (int a = 0; a < FE10_ACT_COUNT; a++) {
        if (!own) {
            std::vector<Chord> v;
            for (const Chord& c : parseList(kActs[a].defKeys))
                if (isKey(c) || !has(used, c) || has(gBind[a][0], c)) v.push_back(c);   /* a mouse button only if no other line has it */
            for (const Chord& c : onlyKeys(gBind[a][0], false))
                if (seen[a] && !has(v, c)) v.push_back(c);
            gBind[a][0] = v;
        } else if (!seen[a]) {   /* played with the old default until now */
            const char* d = a == FE10_ACT_ZOOM_IN || a == FE10_ACT_ZOOM_OUT ? kActs[a].defKeys : isPan(a) ? kActs[a].keys2 : before(a);
            gBind[a][0].clear();
            for (const Chord& c : parseList(d))
                if (!has(used, c)) gBind[a][0].push_back(c), used.push_back(c);
        }
    }
    const Chord esc{In{In::Key, SDL_SCANCODE_ESCAPE}};
    if (own && userOf(esc) < 0) gBind[FE10_ACT_CANCEL][0].push_back(esc);
    fprintf(stderr, "fe10: input: %s layout %d%s\n", own ? "own keys kept, settings of" : "default keys of", layout, own ? "" : " -> strategy layout");
    if (fe10_settings_backup(".old")) saveBindings();
}

void loadBindings() {
    migratePad();
    gCube = strcmp(fe10_setting("input.game_pad", "gamecube"), "wii") != 0;
    bool seen[FE10_ACT_COUNT][2];
    std::vector<Chord> used;
    for (int a = 0; a < FE10_ACT_COUNT; a++)
        for (int col = 0; col < 2; col++) {
            const char* v = fe10_setting(settingKey(a, col).c_str(), nullptr);
            seen[a][col] = v != nullptr;
            gBind[a][col] = v ? parseList(v) : std::vector<Chord>();
            used.insert(used.end(), gBind[a][col].begin(), gBind[a][col].end());
        }
    /* no line: the default, less what other lines use; an empty line stays unbound */
    for (int a = 0; a < FE10_ACT_COUNT; a++)
        for (int col = 0; col < 2; col++)
            if (!seen[a][col])
                for (const Chord& c : parseList(defList(a, col)))
                    if (!has(used, c)) gBind[a][col].push_back(c);
    if (const int layout = fe10_setting_int("input.layout", 1); layout < 3) {
        bool keys[FE10_ACT_COUNT];
        for (int a = 0; a < FE10_ACT_COUNT; a++) keys[a] = seen[a][0];
        migrateKeys(keys, layout);
    }
    gArrowsCamera = strcmp(fe10_setting("input.arrows", "camera"), "cursor") != 0;
    gUpright = strcmp(fe10_setting("input.dpad", "sideways"), "upright") == 0;
    gLayer = fe10_setting_bool("input.layer", 1) != 0;
    gByLabel = strcmp(fe10_setting("input.pad_labels", "label"), "position") != 0;
    std::string f = fe10_setting("speed.turbo_factor", "3");
    gTurboFactor = f == "max" ? 0.f : (float)atof(f.c_str());
    if (gTurboFactor < 1.f && f != "max") gTurboFactor = 3.f;
    gTurboToggleMode = strcmp(fe10_setting("speed.turbo_mode", "toggle"), "hold") != 0;   /* default toggle (2026-12-20) */
    gHoldMs = fe10_setting_int("input.menu_hold", 500);
    if (gHoldMs < 0) gHoldMs = 0;
    gChordIns.clear();
    for (int col = 0; col < 2; col++)
        for (const Chord& c : gBind[FE10_ACT_MENU][col]) {
            if (c.size() < 2) continue;
            for (const In& in : c) {
                bool dup = false;
                for (const ChordIn& x : gChordIns) dup |= x.in == in;
                if (!dup) gChordIns.push_back({in});
            }
        }
}

/* ---- state ---- */
bool inHeld(const In& in) {
    switch (in.kind) {
    case In::Key: return in.code > 0 && in.code < SDL_SCANCODE_COUNT && gKey[in.code];
    case In::MouseBtn: return in.code > 0 && in.code < 8 && gMouse[in.code];
    case In::Wheel: return nowMs() < gWheelUntil[in.code > 0 ? 0 : 1];
    case In::PadBtn:
        for (auto& [id, p] : gPads)
            if (in.code >= 0 && in.code < SDL_GAMEPAD_BUTTON_COUNT && p.btn[in.code]) return true;
        return false;
    case In::PadAxis:
        for (auto& [id, p] : gPads) {
            if (in.code < 0 || in.code >= SDL_GAMEPAD_AXIS_COUNT) continue;
            float v = p.axis[in.code];
            if (in.dir == 0 ? v > 0.5f : v * (float)in.dir > 0.5f) return true;
        }
        return false;
    }
    return false;
}
bool actHeld(int a) {
    for (int col = 0; col < 2; col++)
        for (const Chord& c : gBind[a][col]) {
            bool all = !c.empty();
            for (const In& in : c) all &= inHeld(in);
            if (all) return true;
        }
    return false;
}

/* turbo factor 0 = "Max": fast forward (os_rvl.cpp), the game runs as fast as the host can
   compute and draw; FE10_FAST keeps it on regardless of the key */
std::atomic<float> gSceneSpeed{1.f};   /* mod menu Tempo: factor for the current scene (gameplay.cpp) */
/* Turbo pauses while a game button is held (2026-11-25: with turbo on, a short A press
   to advance a dialogue often counted twice). The game sees how long a button is held in its
   own frames: a 0.1 s tap is 6 frames at 1x but 18 at 3x, long enough for the talk window to
   finish the text and then take the still-held button as the next "advance". With the clock
   at 1x while any game button is down, every press lasts as many game frames as without
   turbo, so turbo never changes the controls; the game speeds up again on release. */
/* The same holds for the mod menu's scene tempo (windows / battle / enemy phase at 2x etc.,
   gSceneSpeed): it speeds up the talk windows with the turbo key off, so the pause applies to it
   too (2026-12-08: dialogue lines were still skipped twice). A mouse click counts as held while
   the game sees it (mouse.cpp turns it into a button press on the game thread, after the click's
   own event: updatePause() from fe10_input_port_buttons). */
bool gTurboPaused;   /* gMtx held */
/* A movie of the game runs (gameplay.cpp, once per game frame): turbo and the scene tempo pause
   until it ends (2026-12-23). Its sound always plays in real time and the pictures follow the
   sound, but everything that counts game frames beside it (the title of the chapter card, movies
   without sound) ran ahead, and at "Max" the movie rushed past. */
std::atomic<bool> gMovie{false};
bool gMousePressed;  /* gMtx held: the game sees the left click as a button right now */
void applyTurbo(bool on) {
    static const bool envFast = getenv("FE10_FAST") && atoi(getenv("FE10_FAST")) > 0;
    if (getenv("FE10_TRACE_TURBO")) fprintf(stderr, "fe10: turbo clock %s%s\n", on ? "on" : "off", gTurboPaused ? " (paused: button held)" : gMovie ? " (paused: movie)" : "");
    const bool fast = fe10_encounter_fast() && !gMovie;   /* Confirm held in a fight: meant, no pause */
    if (((gTurboPaused && !fast) || gMovie || fe10_encounter_paused()) && (on || gSceneSpeed.load() != 1.f)) {   /* also not the scene tempo: plain 1x */
        fe10_os_set_turbo(1.f);
        fe10_os_set_fast(envFast);
        return;
    }
    fe10_os_set_turbo(on && gTurboFactor >= 1.f ? (fast ? std::max(gTurboFactor, gSceneSpeed.load()) : gTurboFactor) : on ? 1.f : gSceneSpeed.load());
    fe10_os_set_fast((on && gTurboFactor < 1.f) || envFast);
}
void setTurbo(bool on) {
    if (gTurboOn.exchange(on) == on) return;
    applyTurbo(on);
    /* vsync would cap turbo at the display rate */
    aurora_enable_vsync(on ? false : fe10_vsync_on() != 0);
    if (on && gTurboFactor < 1.f) fprintf(stderr, "fe10: turbo on (max)\n");
    else fprintf(stderr, "fe10: turbo %s (%.1fx)\n", on ? "on" : "off", on ? gTurboFactor : 1.f);
}

/* turbo and scene tempo pause while a game button is held (applyTurbo); gMtx held */
void updatePause() {
    bool game = gMousePressed;
    for (int a = 0; a < FE10_ACT_COUNT; a++) game |= gHeld[a] && (a < FE10_ACT_TURBO || isPan(a));
    if (gCube) game |= gHeld[FE10_ACT_NEXT_UNIT] || gHeld[FE10_ACT_STATUS] || gHeld[FE10_ACT_CAM_MODE];   /* X, Y, L */
    static int enc;   /* a fight made faster or paused */
    const int e = fe10_encounter_fast() | fe10_encounter_paused() << 1;
    if (game != gTurboPaused || e != enc) {
        enc = e;
        gTurboPaused = game;
        applyTurbo(gTurboOn);
    }
}

/* one notch of the wheel, up (d > 0) or down (gMtx held): zoom counts the notches, any other control
   gets a short press for each; in lists and menus mouse.cpp makes it a d-pad step */
void wheelNotch(int d) {
    const int a = userOf(Chord{In{In::Wheel, d}});
    if (a == FE10_ACT_ZOOM_IN || a == FE10_ACT_ZOOM_OUT) gZoomNotch += a == FE10_ACT_ZOOM_OUT ? 1 : -1;
    else gWheelUntil[d > 0 ? 0 : 1] = nowMs() + 90;
    if (!fe10_mods_menu_open()) fe10_mouse_wheel(d);
}

/* after every event (main thread, gMtx held): edges of the port actions */
void evaluate() {
    bool menu = fe10_mods_menu_open();
    if (gLastDev == DEV_PAD) gMouseLeads = false;
    for (int a = 0; a <= FE10_ACT_CANCEL && gMouseLeads; a++)   /* a key that moves the cursor, confirms or goes back */
        for (const Chord& c : gBind[a][0]) gMouseLeads &= !(isKey(c) && inHeld(c[0]));
    for (int a = 0; a < FE10_ACT_COUNT; a++) {
        bool h = !gCapBusy && actHeld(a);
        bool rise = h && !gHeld[a];
        bool fall = !h && gHeld[a];
        gHeld[a] = h;
        switch (a) {
        case FE10_ACT_MENU: {
            bool single = false, multi = false;
            if (!gCapBusy)
                for (int col = 0; col < 2; col++)
                    for (const Chord& c : gBind[a][col]) {
                        bool all = !c.empty();
                        for (const In& in : c) all &= inHeld(in);
                        if (all) (c.size() > 1 ? multi : single) = true;
                    }
            if (single && !gMenuSingle) fe10_mods_menu_toggle();
            gMenuSingle = single;
            if (multi && !gChordHeld) {
                gChordHeld = true, gChordFired = false, gChordLatch = true;
                gChordSinceMs = nowMs(), gChordSinceFrame = gFrame;
            } else if (!multi) {
                gChordHeld = false;
            }
            break;
        }
        case FE10_ACT_TEXFLIP:
            if (rise) fe10_mods_flip_textures();
            break;
        case FE10_ACT_FULLSCREEN:
            if (rise) gWantFullscreen = true;
            break;
        case FE10_ACT_REWIND:   /* there is nothing to rewind on the test map: its button changes the class */
            if (rise && !menu) fe10_testmap_on() ? fe10_testmap_step(0, 1) : fe10_rewind_request();
            break;
        case FE10_ACT_TEST_CHAR_PREV:
        case FE10_ACT_TEST_CHAR_NEXT:
        case FE10_ACT_TEST_CLASS_PREV:
        case FE10_ACT_TEST_CLASS_NEXT:
            if (rise && !menu && !fe10_rewind_overlay_open() && fe10_testmap_on())
                fe10_testmap_step(a == FE10_ACT_TEST_CHAR_NEXT ? 1 : a == FE10_ACT_TEST_CHAR_PREV ? -1 : 0,
                                  a == FE10_ACT_TEST_CLASS_NEXT ? 1 : a == FE10_ACT_TEST_CLASS_PREV ? -1 : 0);
            break;
        case FE10_ACT_CHECKPOINT_SAVE:
        case FE10_ACT_CHECKPOINT_LOAD:
            if (rise && !menu) fe10_checkpoint_key(a == FE10_ACT_CHECKPOINT_LOAD);
            break;
        case FE10_ACT_NEXT_UNIT:
            if (rise && !menu && !fe10_rewind_overlay_open() && !gCube) gNextUnitReq++;   /* else the game's own X */
            break;
        case FE10_ACT_TURBO:
            if (gTurboToggleMode) {
                if (rise && !menu) gTurboToggled = !gTurboToggled;
            } else {
                gTurboToggled = h;
            }
            (void)fall;
            break;
        default: break;
        }
    }
    updatePause();
    setTurbo(gTurboToggled && !menu);
    /* Wii B (Y) tapped alone: on its own it does nothing on the map (it is the modifier of
       B+2 = next unit, B+1 = unit status, B+d-pad); released without any other game button
       having joined it, it toggles the danger zone (gameplay.cpp) */
    {
        bool b = gHeld[FE10_ACT_WII_B];
        bool other = gHeld[FE10_ACT_NEXT_UNIT];
        for (int a = FE10_ACT_CAM_LEFT; a < FE10_ACT_MASKED; a++) other |= gHeld[a];   /* camera, status */
        for (int a = 0; a < FE10_ACT_TURBO; a++)
            if (a != FE10_ACT_WII_B && gHeld[a]) other = true;
        bool blocked = menu || fe10_rewind_overlay_open();
        if (gCube) {   /* no button of the game's: at once */
            if (b && !gBDown && !blocked) gBTapReq++;
        } else if (b && !gBDown) gBOther = other || blocked;
        else if (b) gBOther |= other || blocked;
        else if (gBDown && !gBOther && !blocked) gBTapReq++;
        gBDown = b;
    }
    /* chord inputs: press times, latch release */
    bool any = false;
    for (ChordIn& c : gChordIns) {
        bool h = inHeld(c.in);
        if (h && !c.held) c.downMs = nowMs(), c.downFrame = gFrame;
        c.held = h;
        any |= h;
    }
    if (!any) gChordLatch = false;
}

/* the menu chord was held long enough (gMtx held; fast-forward test runs count frames) */
void chordTick() {
    if (!gChordHeld || gChordFired) return;
    bool done = fe10_os_fast() ? gFrame - gChordSinceFrame >= gHoldMs * 60 / 1000
                               : nowMs() - gChordSinceMs >= (uint64_t)gHoldMs;
    if (!done) return;
    gChordFired = true;
    fprintf(stderr, "fe10: menu chord held (%s)\n", fe10_mods_menu_open() ? "close" : "open");
    fe10_mods_menu_toggle();
}

/* actions the game must not see now because of the menu chord (gMtx held) */
uint32_t chordBlocked() {
    uint32_t blocked = 0;
    for (const ChordIn& c : gChordIns) {
        if (!c.held) continue;
        bool grace = fe10_os_fast() ? gFrame - c.downFrame < 8 : nowMs() - c.downMs < 150;
        if (!gChordLatch && !grace) continue;
        for (int a = 0; a < FE10_ACT_MASKED; a++)
            for (int col = 0; col < 2; col++)
                for (const Chord& ch : gBind[a][col])
                    for (const In& in : ch)
                        if (in == c.in) blocked |= 1u << a;
    }
    return blocked;
}

/* controller -> Dear ImGui gamepad navigation while the menu is open */
void imguiPadButton(int b, bool down) {
    if (!ImGui::GetCurrentContext()) return;
    static const struct { int b; ImGuiKey k; } map[] = {
        {SDL_GAMEPAD_BUTTON_SOUTH, ImGuiKey_GamepadFaceDown}, {SDL_GAMEPAD_BUTTON_EAST, ImGuiKey_GamepadFaceRight},
        {SDL_GAMEPAD_BUTTON_WEST, ImGuiKey_GamepadFaceLeft}, {SDL_GAMEPAD_BUTTON_NORTH, ImGuiKey_GamepadFaceUp},
        {SDL_GAMEPAD_BUTTON_DPAD_UP, ImGuiKey_GamepadDpadUp}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, ImGuiKey_GamepadDpadDown},
        {SDL_GAMEPAD_BUTTON_DPAD_LEFT, ImGuiKey_GamepadDpadLeft}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, ImGuiKey_GamepadDpadRight},
        {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, ImGuiKey_GamepadL1}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, ImGuiKey_GamepadR1},
        {SDL_GAMEPAD_BUTTON_START, ImGuiKey_GamepadStart}, {SDL_GAMEPAD_BUTTON_BACK, ImGuiKey_GamepadBack},
    };
    for (auto& m : map)
        if (m.b == b) ImGui::GetIO().AddKeyEvent(m.k, down);
}
void imguiPadAxis(int axis, float v) {
    if (!ImGui::GetCurrentContext()) return;
    ImGuiIO& io = ImGui::GetIO();
    auto an = [&](ImGuiKey neg, ImGuiKey pos) {
        io.AddKeyAnalogEvent(neg, v < -0.3f, v < -0.3f ? -v : 0.f);
        io.AddKeyAnalogEvent(pos, v > 0.3f, v > 0.3f ? v : 0.f);
    };
    if (axis == SDL_GAMEPAD_AXIS_LEFTX) an(ImGuiKey_GamepadLStickLeft, ImGuiKey_GamepadLStickRight);
    else if (axis == SDL_GAMEPAD_AXIS_LEFTY) an(ImGuiKey_GamepadLStickUp, ImGuiKey_GamepadLStickDown);
}

bool imguiWantsMouse() { return ImGui::GetCurrentContext() && fe10_mods_menu_open() && ImGui::GetIO().WantCaptureMouse; }

/* face button labels of a newly connected gamepad (see PadState::face) */
void readLabels(PadState& p, SDL_Gamepad* g) {
    p.swapped = false;
    for (int b = SDL_GAMEPAD_BUTTON_SOUTH; b <= SDL_GAMEPAD_BUTTON_NORTH; b++) p.face[b] = b, p.label[b] = "ABXY"[b];
    p.style = PadState::Xbox;
    if (!g) return;
    switch (SDL_GetGamepadType(g)) {
    case SDL_GAMEPAD_TYPE_PS3:
    case SDL_GAMEPAD_TYPE_PS4:
    case SDL_GAMEPAD_TYPE_PS5: p.style = PadState::PlayStation; break;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: p.style = PadState::Nintendo; break;
    default: break;
    }
    for (int b = SDL_GAMEPAD_BUTTON_SOUTH; b <= SDL_GAMEPAD_BUTTON_NORTH; b++) {
        int to = b;
        switch (SDL_GetGamepadButtonLabel(g, (SDL_GamepadButton)b)) {
        case SDL_GAMEPAD_BUTTON_LABEL_A: to = SDL_GAMEPAD_BUTTON_SOUTH, p.label[b] = 'A'; break;
        case SDL_GAMEPAD_BUTTON_LABEL_B: to = SDL_GAMEPAD_BUTTON_EAST, p.label[b] = 'B'; break;
        case SDL_GAMEPAD_BUTTON_LABEL_X: to = SDL_GAMEPAD_BUTTON_WEST, p.label[b] = 'X'; break;
        case SDL_GAMEPAD_BUTTON_LABEL_Y: to = SDL_GAMEPAD_BUTTON_NORTH, p.label[b] = 'Y'; break;
        /* PlayStation shapes, unknown: keep the position */
        case SDL_GAMEPAD_BUTTON_LABEL_CROSS: p.label[b] = 'c'; break;
        case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: p.label[b] = 'o'; break;
        case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: p.label[b] = 's'; break;
        case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: p.label[b] = 't'; break;
        default: break;
        }
        p.face[b] = to;
        p.swapped |= to != b;
    }
}
/* the button a binding sees for SDL position b of this pad */
int faceButton(const PadState& p, int b) {
    if (!gByLabel || b < SDL_GAMEPAD_BUTTON_SOUTH || b > SDL_GAMEPAD_BUTTON_NORTH) return b;
    return p.face[b];
}

/* ---- changing bindings (gMtx held) ---- */
/* without a key on these the menus could not be used by keyboard any more: confirm, back, this menu
   and every direction, which two controls can give (cursor and camera) */
size_t menuKeys(int a) {   /* how many keys do the menu job of action a; 99: it has none */
    const int d = a <= FE10_ACT_RIGHT ? a - FE10_ACT_UP : isPan(a) ? a - FE10_ACT_PAN_UP : -1;
    if (d >= 0) return onlyKeys(gBind[FE10_ACT_UP + d][0], true).size() + onlyKeys(gBind[FE10_ACT_PAN_UP + d][0], true).size();
    return a == FE10_ACT_CONFIRM || a == FE10_ACT_CANCEL || a == FE10_ACT_MENU ? onlyKeys(gBind[a][0], true).size() : 99;
}
bool lastKey(int a, const Chord& c) { return isKey(c) && menuKeys(a) == 1; }
bool fixedInput(const Chord& c) {
    return c.size() == 1 && c[0].kind == In::MouseBtn && (c[0].code == SDL_BUTTON_LEFT || c[0].code == SDL_BUTTON_RIGHT);
}
void saveNote() {
    if (!saveBindings()) gCapNote = "settings.ini could not be written: the change lasts until you quit.";
}
/* the new input goes to action a, away from the action that had it */
void assign(int a, const In& in) {
    const Chord c{in};
    const std::string n = ownName(c);
    /* a name settings.ini cannot hold (a key SDL has no name for) would be lost at the next start */
    if (parseList(chordName(c, false)) != std::vector<Chord>{c}) {
        gCapNote = "This key cannot be used.";
        return;
    }
    const int col = in.kind == In::PadBtn || in.kind == In::PadAxis;
    if (has(gBind[a][col], c)) {
        gCapNote = n + " is already set here.";
        return;
    }
    const int from = userOf(c);
    if (from >= 0 && lastKey(from, c)) {
        gCapNote = n + " is the only key for \"" + kActs[from].label + "\". Give that another key first.";
        return;
    }
    for (auto& cols : gBind) drop(cols[col], c);
    gBind[a][col].push_back(c);
    gCapNote = from >= 0 ? n + " added (was \"" + kActs[from].label + "\")." : n + " added.";
    fprintf(stderr, "fe10: input %s + %s\n", kActs[a].id, inName(in).c_str());
    saveNote();
}
const char* const kAddRow = "Add a key or button";
void startCapture(int a) {
    if (gCapBusy) return;
    gCapNote.clear();
    gCapAction = a, gCapArmed = false, gCapStart = nowMs();
    gCapBusy = true;
}
void captureDone() {
    gCapAction = -1;
    gCapDoneMs = nowMs(), gCapDoneFrame = gFrame;
    fe10_gamemenu_select(kAddRow);   /* the list may have a row more: never land on "Remove" */
}
/* any key, button or stick direction held right now */
bool heldInput(In& in) {
    for (int i = 1; i < SDL_SCANCODE_COUNT; i++)
        if (gKey[i]) return in = {In::Key, i}, true;
    for (int i = 1; i < 8; i++)
        if (gMouse[i]) return in = {In::MouseBtn, i}, true;
    for (auto& [id, p] : gPads) {
        for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++)
            if (p.btn[i]) return in = {In::PadBtn, i}, true;
        for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT; i++) {
            const bool trig = i == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || i == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
            if (trig ? p.axis[i] > 0.6f : std::fabs(p.axis[i]) > 0.6f)
                return in = {In::PadAxis, i, trig ? 0 : p.axis[i] > 0 ? 1 : -1}, true;
        }
    }
    return false;
}
/* after every input event and every frame while gCapBusy */
void captureStep() {
    if (!gCapBusy || gCapAction < 0) return;
    In in;
    const bool any = heldInput(in);
    if (!gCapArmed) {
        gCapArmed = !any;
    } else if (any) {
        if (in == In{In::Key, SDL_SCANCODE_ESCAPE} || fixedInput({in})) gCapNote = "Cancelled.";
        else assign(gCapAction, in);
        captureDone();
        return;
    }
    if (nowMs() - gCapStart > kCaptureMs) gCapNote = "No input.", captureDone();
}
/* game thread, once per frame: over when everything is up again (a drifting stick may never be) */
void captureFrame() {
    captureStep();
    In in;
    if (gCapBusy && gCapAction < 0 && gFrame - gCapDoneFrame >= 2 && (!heldInput(in) || nowMs() - gCapDoneMs > 3000)) gCapBusy = false;
}

/* back to the defaults, without inputs other actions use now */
void defaultFor(int a) {
    std::vector<Chord> v[2];
    std::string kept;
    for (int col = 0; col < 2; col++)
        for (const Chord& c : parseList(defList(a, col))) {
            const int u = userOf(c);
            if (u >= 0 && u != a) kept += (kept.empty() ? "" : ", ") + ownName(c);
            else v[col].push_back(c);
        }
    std::swap(gBind[a][0], v[0]);
    if (menuKeys(a) == 0) {
        std::swap(gBind[a][0], v[0]);
        gCapNote = "Its default keys are in use elsewhere: " + kept + ".";
        return;
    }
    gBind[a][1] = v[1];
    gCapNote = kept.empty() ? "Default set." : "Default set, without " + kept + " (in use elsewhere).";
    saveNote();
}
void removeInput(int a, const Chord& c) {
    for (auto& v : gBind[a]) drop(v, c);
    gCapNote = ownName(c) + " removed.";
    saveNote();
}
void resetAll() {
    for (int a = 0; a < FE10_ACT_COUNT; a++)
        for (int col = 0; col < 2; col++) gBind[a][col] = parseList(defList(a, col));
    gCapNote.clear();
    saveBindings();
}

/* the names printed on the keys (main thread: SDL's keymap). Keys are stored by position; the
   menu font has ASCII only */
void loadKeyNames() {
    static const struct { const char *u, *a; } kFold[] = {
        {"\u00c4", "Ae"}, {"\u00e4", "Ae"}, {"\u00d6", "Oe"}, {"\u00f6", "Oe"}, {"\u00dc", "Ue"}, {"\u00fc", "Ue"}, {"\u00df", "ss"}};
    for (int i = 1; i < SDL_SCANCODE_COUNT; i++) {
        const char* sc = SDL_GetScancodeName((SDL_Scancode)i);
        if (!sc || !*sc) continue;
        std::string k = SDL_GetKeyName(SDL_GetKeyFromScancode((SDL_Scancode)i, SDL_KMOD_NONE, false));
        for (auto& f : kFold)
            if (k == f.u) k = f.a;
        bool ascii = !k.empty();
        for (char c : k) ascii &= c >= 0x20 && c < 0x7F;
        gKeyName[i] = ascii ? k : sc;
    }
}

/* the bound inputs of an action as text (gMtx held; col 0 keyboard, 1 controller) */
std::string bindText(int a, int col) {
    std::string t;
    for (const Chord& c : gBind[a][col]) t += (t.empty() ? "" : ", ") + chordName(c, true);
    return t.empty() ? "-" : t;
}
} // namespace

extern "C" {

void fe10_input_init(void) {
    std::lock_guard lk{gMtx};
    loadBindings();
}

void fe10_input_event(const void* ev) {
    const SDL_Event* e = (const SDL_Event*)ev;
    if (getenv("FE10_TRACE_PADEV") && e->type >= 0x600 && e->type < 0x700) fprintf(stderr, "fe10: sdl event 0x%x\n", e->type);
    std::lock_guard lk{gMtx};
    static bool named;
    if (!named || e->type == SDL_EVENT_KEYMAP_CHANGED) named = true, loadKeyNames();
    bool menu = fe10_mods_menu_open();
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP: {
        int sc = e->key.scancode;
        bool down = e->type == SDL_EVENT_KEY_DOWN;
        if (sc <= 0 || sc >= SDL_SCANCODE_COUNT) break;
        if (!down) {
            gKey[sc] = false;
            break;
        }
        /* only a fresh press counts: a Return that switched fullscreen stays without effect until it
           is let go, also when Cmd / Alt goes up first */
        if (e->key.repeat) break;
        gLastDev = DEV_KEYS;
        const bool gui = (e->key.mod & SDL_KMOD_GUI) != 0, alt = (e->key.mod & SDL_KMOD_ALT) != 0;
        /* Cmd+F / Cmd+Return: fullscreen (Mac shortcuts); Alt+Return elsewhere */
        bool full = gui && (sc == SDL_SCANCODE_F || sc == SDL_SCANCODE_RETURN);
#if !defined(__APPLE__)
        full |= alt && sc == SDL_SCANCODE_RETURN;
#endif
        if (full && !gCapBusy) gWantFullscreen = true;
        if (gui || (alt && sc == SDL_SCANCODE_RETURN)) break;   /* the system's / the port's, not the game's */
        gKey[sc] = true;
        /* the Advanced View (the game-styled menu takes Escape as Back) */
        if (sc == SDL_SCANCODE_ESCAPE && !gCapBusy && menu && fe10_gamemenu_classic() && !fe10_modbuild_open())
            fe10_mods_menu_toggle();
        break;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        if (e->button.which == SDL_TOUCH_MOUSEID) return;   /* synthesized from touch (touch.cpp) */
        bool down = e->type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        gLastDev = DEV_KEYS;
        int b = e->button.button;
        if (gCapBusy) {
            if (b > 0 && b < 8) gMouse[b] = down;
            break;
        }
        if (down && imguiWantsMouse()) return;
        if (down) gMouseLeads = true;   /* also for a click where the pointer rests */
        if (b == SDL_BUTTON_LEFT && !menu) {   /* mouse.cpp: point at a tile or menu entry first */
            int ww = 0, wh = 0;
            if (SDL_Window* w = SDL_GetWindowFromID(e->button.windowID)) SDL_GetWindowSize(w, &ww, &wh);
            if (fe10_mouse_left(down, e->button.x, e->button.y, (float)ww, (float)wh)) {
                gMouse[b] = false;
                return;
            }
        }
        if (b == SDL_BUTTON_MIDDLE && !menu) {   /* on the map: a drag, or the binding's when it is let go */
            int ww = 0, wh = 0;
            if (SDL_Window* w = SDL_GetWindowFromID(e->button.windowID)) SDL_GetWindowSize(w, &ww, &wh);
            if (fe10_mouse_middle(down, e->button.x, e->button.y, (float)ww, (float)wh)) return;
        }
        if (b > 0 && b < 8) gMouse[b] = down;
        break;
    }
    case SDL_EVENT_WINDOW_MOUSE_LEAVE: gPointer.in = false; return;
    case SDL_EVENT_WINDOW_FOCUS_GAINED: gPointer.focus = true; return;
    case SDL_EVENT_MOUSE_MOTION: {
        if (e->motion.which == SDL_TOUCH_MOUSEID) return;
        fe10_pointer_update(menu && fe10_gamemenu_classic());   /* pointer.cpp: gauntlet over the game and the game-style menu */
        if (menu) return;
        int ww = 0, wh = 0;
        if (SDL_Window* w = SDL_GetWindowFromID(e->motion.windowID)) SDL_GetWindowSize(w, &ww, &wh);
        fe10_mouse_motion(e->motion.x, e->motion.y, (float)ww, (float)wh);
        if (gPointer.in) {   /* used, not just nudged */
            const uint64_t now = nowMs();
            if (now - gPointer.since > 400) gPointer.since = now, gPointer.travel = 0;
            gPointer.travel += std::fabs(e->motion.x - gPointer.x) + std::fabs(e->motion.y - gPointer.y);
            if (gPointer.travel > 24) gMouseLeads = true, gLastDev = DEV_KEYS;
        }
        gPointer.x = e->motion.x, gPointer.y = e->motion.y, gPointer.w = (float)ww, gPointer.h = (float)wh, gPointer.in = true;
        if (SDL_Window* w = SDL_GetWindowFromID(e->motion.windowID)) gPointer.full = (SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN) != 0;
        return;
    }
    case SDL_EVENT_MOUSE_WHEEL: {
        if (e->wheel.which == SDL_TOUCH_MOUSEID || (imguiWantsMouse() && !gCapBusy)) return;
        const float y = e->wheel.y * (e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.f : 1.f);
        if (y * gWheelRest < 0) gWheelRest = 0;
        gWheelRest += y;
        if (std::fabs(gWheelRest) < 1.f) return;
        const int d = gWheelRest > 0 ? 1 : -1;
        if (gCapBusy) {   /* "Change Control" waits for an input */
            gWheelRest = 0;
            if (gCapAction >= 0 && gCapArmed) assign(gCapAction, In{In::Wheel, d}), captureDone();
            return;
        }
        gMouseLeads = true, gLastDev = DEV_KEYS;
        for (; std::fabs(gWheelRest) >= 1.f; gWheelRest -= (float)d) wheelNotch(d);
        break;
    }
    case SDL_EVENT_GAMEPAD_ADDED: {
        PadState& p = gPads[e->gdevice.which];
        SDL_Gamepad* g = SDL_GetGamepadFromID(e->gdevice.which);
        if (g) p.name = SDL_GetGamepadName(g) ? SDL_GetGamepadName(g) : "";
        if (p.name.empty()) p.name = SDL_GetGamepadNameForID(e->gdevice.which) ? SDL_GetGamepadNameForID(e->gdevice.which) : "Controller";
        readLabels(p, g);
        fprintf(stderr, "fe10: controller connected: %s%s\n", p.name.c_str(),
                p.swapped ? " (A/B X/Y by label: Nintendo layout)" : "");
        break;
    }
    case SDL_EVENT_GAMEPAD_REMOVED:
        gPads.erase(e->gdevice.which);
        if (gLastDev == DEV_PAD && gLastPad == e->gdevice.which) gLastDev = DEV_NONE;
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP: {
        bool down = e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        int b = e->gbutton.button;
        if (b < 0 || b >= SDL_GAMEPAD_BUTTON_COUNT) return;
        PadState& p = gPads[e->gbutton.which];
        b = faceButton(p, b);
        p.btn[b] = down;
        if (down) gLastDev = DEV_PAD, gLastPad = e->gbutton.which;
        if (!down || (menu && !gCapBusy)) imguiPadButton(b, down);
        break;
    }
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
        int a = e->gaxis.axis;
        if (a < 0 || a >= SDL_GAMEPAD_AXIS_COUNT) return;
        float v = e->gaxis.value / 32767.f;
        if (v < -1.f) v = -1.f;
        gPads[e->gaxis.which].axis[a] = v;
        if (std::fabs(v) > 0.5f) gLastDev = DEV_PAD, gLastPad = e->gaxis.which;
        if (menu && !gCapBusy) imguiPadAxis(a, v);
        break;
    }
    case SDL_EVENT_FINGER_DOWN:
        gLastDev = DEV_TOUCH;
        return;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        gPointer.focus = false;
        memset(gKey, 0, sizeof gKey);
        memset(gMouse, 0, sizeof gMouse);
        break;
    default:
        return;
    }
    captureStep();
    evaluate();
}

/* FE10_INPUT_SIM="F:NAME[:N];..." (tests without a keyboard/controller): from frame F, the input
   NAME (binding syntax: "Space", "Tab", "south", "leftx+", "Mouse Left") is held for N frames
   (default 10), as if it came from a real device (fake controller id 0x7FFF) */
static std::string gSimKey;   /* the test driver's "key" command (bot.cpp, the same thread) */
static int gSimFrames;
void fe10_input_sim_key(const char* name, int frames) { gSimKey = name, gSimFrames = frames; }
static void simulateBot(void) {   /* inputs that overlap are held together (a trigger while the stick is held) */
    static std::vector<std::pair<In, int>> held;
    bool changed = false;
    auto set = [&](const In& in, bool on) {
        changed = true;
        const bool pad = in.kind == In::PadBtn || in.kind == In::PadAxis;
        if (in.kind == In::Key) gKey[in.code] = on;
        else if (in.kind == In::MouseBtn) gMouse[in.code] = on;
        else if (in.kind == In::PadBtn) gPads[0x7FFF].btn[in.code] = on;
        else if (in.kind == In::PadAxis) gPads[0x7FFF].axis[in.code] = on ? (in.dir < 0 ? -1.f : 1.f) : 0.f;
        if (on) gLastDev = pad ? DEV_PAD : DEV_KEYS, gLastPad = 0x7FFF;
    };
    In in;
    const bool more = !gSimKey.empty() && parseIn(gSimKey, in);
    gSimKey.clear();
    for (size_t i = 0; i < held.size(); i++)
        if (--held[i].second <= 0 || (more && held[i].first == in)) set(held[i].first, false), held.erase(held.begin() + (long)i--);
    if (more) set(in, true), held.push_back({in, gSimFrames});
    if (changed) evaluate();
}
static void simulate(int frame) {
    simulateBot();
    static const char* spec = getenv("FE10_INPUT_SIM");
    static int left[32];
    static In ins[32];
    if (!spec) return;
    int idx = 0;
    bool changed = false;
    for (const char* p = spec; *p && idx < 32; idx++) {
        int f = atoi(p);
        const char* c = strchr(p, ':');
        if (!c) break;
        const char* semi = strchr(p, ';');
        std::string rest(c + 1, semi ? (size_t)(semi - c - 1) : strlen(c + 1));
        int n = 10;
        size_t c2 = rest.rfind(':');
        if (c2 != std::string::npos) n = atoi(rest.c_str() + c2 + 1), rest = rest.substr(0, c2);
        auto set = [&](const In& in, bool on) {
            changed = true;
            const bool pad = in.kind == In::PadBtn || in.kind == In::PadAxis;
            if (on) gLastDev = pad ? DEV_PAD : DEV_KEYS, gLastPad = 0x7FFF;
            if (in.kind == In::Key) gKey[in.code] = on;
            else if (in.kind == In::MouseBtn) gMouse[in.code] = on;
            else if (in.kind == In::Wheel) { if (on) wheelNotch(in.code); }
            else if (in.kind == In::PadBtn) gPads[0x7FFF].btn[in.code] = on;
            else if (in.kind == In::PadAxis) gPads[0x7FFF].axis[in.code] = on ? (in.dir < 0 ? -1.f : 1.f) : 0.f;
        };
        if (frame == f && parseIn(rest, ins[idx])) {
            fprintf(stderr, "fe10: input sim %s for %d frames (frame %d)\n", rest.c_str(), n, frame);
            set(ins[idx], true);
            left[idx] = n;
        } else if (left[idx] > 0 && --left[idx] == 0) {
            set(ins[idx], false);
        }
        if (!semi) break;
        p = semi + 1;
    }
    if (changed) evaluate();
}

/* FE10_VPAD=switch|xbox|ps (tests of the label mapping without real hardware): attach an SDL
   virtual gamepad with the USB ids of a Switch Pro / Xbox / DualSense controller at frame 2.
   FE10_VPAD_PRESS="F:POS[:N];..." holds the gamepad button at SDL POSITION POS (south east west
   north start back ..., or a full axis such as righttrigger / leftx-) for N frames (default 10). The presses run through SDL's own gamepad
   events, so they hit the same label mapping as a real controller. */
static void virtualPad(int frame) {
    static const char* kind = getenv("FE10_VPAD");
    static const char* spec = getenv("FE10_VPAD_PRESS");
    static SDL_Joystick* joy;
    static int left[32], btn[32];
    if (!kind) return;
    if (frame == 2) {
        /* Aurora opens the gamepad subsystem only with a window; FE10_OFFSCREEN runs need it here */
        SDL_InitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD);
        SDL_VirtualJoystickDesc d;
        SDL_INIT_INTERFACE(&d);
        d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        bool sw = strcmp(kind, "switch") == 0;
        const bool ps = strcmp(kind, "ps") == 0;
        d.vendor_id = sw ? 0x057e : ps ? 0x054c : 0x045e;
        d.product_id = sw ? 0x2009 : ps ? 0x0ce6 : 0x0b12;
        d.naxes = SDL_GAMEPAD_AXIS_COUNT;
        d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        d.name = sw ? "Virtual Switch Pro Controller" : ps ? "Virtual DualSense Controller" : "Virtual Xbox Controller";
        SDL_JoystickID id = SDL_AttachVirtualJoystick(&d);
        joy = id ? SDL_OpenJoystick(id) : nullptr;
        fprintf(stderr, "fe10: virtual pad %s: %s (gamepad %d, type %d)\n", kind, joy ? "attached" : SDL_GetError(),
                id ? (int)SDL_IsGamepad(id) : -1, id ? (int)SDL_GetGamepadTypeForID(id) : -1);
    }
    if (!joy || !spec) return;
    int idx = 0;
    for (const char* p = spec; *p && idx < 32; idx++) {
        int f = atoi(p);
        const char* c = strchr(p, ':');
        if (!c) break;
        const char* semi = strchr(p, ';');
        std::string rest(c + 1, semi ? (size_t)(semi - c - 1) : strlen(c + 1));
        int n = 10;
        size_t c2 = rest.rfind(':');
        if (c2 != std::string::npos) n = atoi(rest.c_str() + c2 + 1), rest = rest.substr(0, c2);
        In in;
        if (frame == f && parseIn(rest, in) && (in.kind == In::PadBtn || in.kind == In::PadAxis)) {
            fprintf(stderr, "fe10: virtual pad press %s (frame %d)\n", rest.c_str(), frame);
            btn[idx] = in.kind == In::PadAxis ? 0x100 | in.code : in.code;   /* 0x100: axis */
            left[idx] = n;
            if (in.kind == In::PadAxis) SDL_SetJoystickVirtualAxis(joy, in.code, in.dir < 0 ? -32768 : 32767);
            else SDL_SetJoystickVirtualButton(joy, in.code, true);
        } else if (left[idx] > 0 && --left[idx] == 0) {
            if (btn[idx] & 0x100) SDL_SetJoystickVirtualAxis(joy, btn[idx] & 0xFF, 0);
            else SDL_SetJoystickVirtualButton(joy, btn[idx], false);
        }
        if (!semi) break;
        p = semi + 1;
    }
}

/* main thread, from SDL's event pump */
static void SDLCALL toggleFullscreen(void*) {
    if (SDL_Window* w = aurora_get_window()) {
        const bool on = !(SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN);
        SDL_SetWindowFullscreen(w, on);
        /* remembered for the next start (settings.ini [graphics] fullscreen, mod menu "Start in fullscreen") */
        fe10_setting_set("graphics.fullscreen", on ? "on" : "off");   /* as the menu and recomplauncher.json write it */
        fe10_settings_save();
    }
}

/* the pointer at the edge of the window moves the map (mouse.cpp fe10_mouse_edge). In fullscreen it is
   kept on this screen while the map is played, or it would slip to the next one */
static std::atomic<bool> gGrab{false};
static void SDLCALL grabMouse(void*) {   /* main thread */
    if (SDL_Window* w = aurora_get_window()) SDL_SetWindowMouseGrab(w, gGrab);
}
static void edgeScroll(void) {
    const bool on = fe10_mouse_enabled() && fe10_mouse_edge_on() && !fe10_mods_menu_open();
    const bool map = fe10_mouse_map_free() != 0;
    float ex = 0, ey = 0;
    bool hold;
    {
        std::lock_guard lk{gMtx};
        const auto& p = gPointer;
        const bool lead = on && gMouseLeads && p.focus;
        if (lead && p.in && p.w > 0 && p.h > 0) {
            const float z = p.full ? 3.f : std::max(8.f, p.h * 0.015f);
            ex = p.x < z ? -1.f : p.x >= p.w - z ? 1.f : 0.f;
            ey = p.y < z ? 1.f : p.y >= p.h - z ? -1.f : 0.f;
        }
        hold = lead && p.full && map;
    }
    fe10_mouse_edge(ex, ey);
    if (gGrab.exchange(hold) != hold) SDL_RunOnMainThread(grabMouse, nullptr, false);
}

/* game thread, once per frame (fe10_mods_frame): fullscreen requests, test input */
void fe10_input_frame(void) {
    static int sFrame;
    {
        std::lock_guard lk{gMtx};
        gFrame = sFrame + 1;
        simulate(++sFrame);
        chordTick();
        captureFrame();
    }
    if (gNextUnitReq.exchange(0)) gNextUnitFrame = sFrame;
    if (gBTapReq.exchange(0)) gBTapFrame = sFrame;
    gCurFrame = sFrame;
    fe10_mouse_frame();
    edgeScroll();
    if (sFrame == 10 && getenv("FE10_POINTER_DUMP")) fe10_pointer_update(0);   /* test: build the pointer once */
    virtualPad(sFrame);
    /* The toggle must run on the main thread: the game thread holds gGfx here, and Win32
       window changes from another thread wait for the window's thread, which may be waiting
       for gGfx in fe10_gfx_pump (deadlock, "not responding"). Queue it without waiting. */
    if (gWantFullscreen.exchange(false)) SDL_RunOnMainThread(toggleFullscreen, nullptr, false);
}

static int takeStamp(int& f) {
    if (gCurFrame - f > 1) return 0;
    f = -100;
    return 1;
}
int fe10_input_take_next_unit(void) {
    if (!takeStamp(gNextUnitFrame)) return 0;
    fprintf(stderr, "fe10: next unit (map)\n");
    return 1;
}
int fe10_input_take_b_tap(void) { return takeStamp(gBTapFrame); }

static uint32_t heldActions(void) {
    std::lock_guard lk{gMtx};
    uint32_t m = 0;
    if (gCapBusy) return 0;
    for (int a = 0; a < FE10_ACT_MASKED; a++)
        if (actHeld(a)) m |= 1u << a;
    return m;
}
/* for the port's menus: there the camera keys are the directions */
uint32_t fe10_input_actions(void) {
    uint32_t m = heldActions();
    return m | ((m >> FE10_ACT_PAN_UP) & 0xF) << FE10_ACT_UP;
}
static uint32_t gTapMask;   /* buttons drawn over the game (hud.cpp), gMtx held */
static int gTapUntil;
void fe10_input_tap(int a) {
    std::lock_guard lk{gMtx};
    switch (a) {
    case FE10_ACT_NEXT_UNIT: gNextUnitReq++; return;
    case FE10_ACT_WII_B: gBTapReq++; return;
    case FE10_ACT_TURBO: gTurboToggled = !gTurboToggled; setTurbo(gTurboToggled); return;
    default: gTapMask |= 1u << a, gTapUntil = gFrame + 3; return;
    }
}
int fe10_input_by_key(void) {
    std::lock_guard lk{gMtx};
    return gLastDev == DEV_KEYS || (gLastDev == DEV_NONE && !fe10_touch_enabled());
}
int fe10_input_mouse_last(void) { std::lock_guard lk{gMtx}; return gMouseLeads; }
int fe10_input_capturing(void) {
    std::lock_guard lk{gMtx};
    return gCapBusy ? 1 : 0;
}

/* the camera keys: the map's camera while the player has the map cursor, else the directions; one
   held from the map into a menu does nothing there until it is pressed again */
static uint32_t cameraKeys(uint32_t act) {
    static bool latch[4];
    const bool map = gArrowsCamera && fe10_mouse_map_free();
    float p[4] = {};
    for (int i = 0; i < 4; i++) {
        if (!(act & (1u << (FE10_ACT_PAN_UP + i)))) latch[i] = false;
        else if (map) latch[i] = true, p[i] = 1.f;
        else if (!latch[i]) act |= 1u << (FE10_ACT_UP + i);
    }
    fe10_mouse_pan(p[3] - p[2], p[0] - p[1]);
    return act;
}

/* map camera (fe10_input_camera): how far a camera action is pushed, 0..1. A single stick axis
   binding gives its own deflection (from a small dead zone on), anything else 1 while held. */
namespace {
std::atomic<int> gCamX{0}, gCamY{0}, gCamMode{0};
bool gCubeX, gCubeY;   /* the GameCube controller's X and Y (game thread) */
float camAmount(int a) {
    float best = 0.f;
    for (int col = 0; col < 2; col++)
        for (const Chord& c : gBind[a][col]) {
            if (c.size() == 1 && c[0].kind == In::PadAxis && c[0].dir != 0) {
                const In& in = c[0];
                if (in.code < 0 || in.code >= SDL_GAMEPAD_AXIS_COUNT) continue;
                for (auto& [id, p] : gPads) {
                    float v = p.axis[in.code] * (float)in.dir;
                    if (v > 0.2f) best = std::max(best, std::min(1.f, (v - 0.2f) / 0.6f));
                }
                continue;
            }
            bool all = !c.empty();
            for (const In& in : c) all &= inHeld(in);
            if (all) best = 1.f;
        }
    return best;
}
void updateCamera(uint32_t act, uint32_t blocked) {   /* gMtx held */
    if (gCapBusy) return;
    auto amt = [&](int a) { return (blocked & (1u << a)) ? 0.f : camAmount(a); };
    float x = amt(FE10_ACT_CAM_RIGHT) - amt(FE10_ACT_CAM_LEFT);
    float y = amt(FE10_ACT_CAM_UP) - amt(FE10_ACT_CAM_DOWN);
    gCamX = (int)(x * 127.f);
    gCamY = (int)(y * 127.f);
    gCamMode = (act >> FE10_ACT_CAM_MODE) & 1;
}
}

int fe10_input_camera(short* x, short* y, int* mode) {
    *x = (short)gCamX.load();
    *y = (short)gCamY.load();
    *mode = gCamMode.load();
    return *x || *y || *mode;
}

int fe10_input_cube(void) { return gLayer && gCube ? 1 : 0; }

/* the GameCube controller of channel 0 (PADStatus: button, stick, substick, both triggers) from the
   sideways remote's buttons (mouse, touch, test driver and our own controls all end there) and the
   buttons that only this controller has. Wii B is the shift key of the remote, as in its reader
   (rJ fn_8007C4B8.cpp) */
void fe10_input_gamecube(uint32_t m, uint16_t* button, signed char* subX, signed char* subY) {
    enum { LEFT = 1, RIGHT = 2, DOWN = 4, UP = 8, Z = 0x10, R = 0x20, L = 0x40, A = 0x100, B = 0x200, X = 0x400, Y = 0x800, START = 0x1000 };
    uint32_t b = 0;
    int x = gCamX, y = gCamY;
    if (m & FE10_BTN_B) {
        if (m & FE10_BTN_2) b |= X;
        if (m & FE10_BTN_1) b |= Y;
        if (m & FE10_BTN_A) b |= L;
        if (m & FE10_BTN_LEFT) y = -127;
        else if (m & FE10_BTN_RIGHT) y = 127;
        if (m & FE10_BTN_DOWN) x = 127;
        else if (m & FE10_BTN_UP) x = -127;
    } else {
        if (m & FE10_BTN_2) b |= A;
        if (m & FE10_BTN_1) b |= B;
        if (m & FE10_BTN_A) b |= Z;
        if (m & FE10_BTN_LEFT) b |= DOWN;
        if (m & FE10_BTN_RIGHT) b |= UP;
        if (m & FE10_BTN_UP) b |= LEFT;
        if (m & FE10_BTN_DOWN) b |= RIGHT;
    }
    if (m & FE10_BTN_PLUS) b |= START;
    if (m & FE10_BTN_MINUS) b |= R;
    if (gCubeX) b |= X;
    if (gCubeY) b |= Y;
    if (gCamMode) b |= L;
    *button = (uint16_t)b;
    /* as far as the remote's reader lets the camera go (its dead zone of 15 taken off, 44 at most): the
       GameCube reader would take 59, a third faster */
    auto stick = [](int v) { return (signed char)(v < 0 ? -std::clamp(-v - 15, 0, 44) : std::clamp(v - 15, 0, 44)); };
    *subX = stick(x), *subY = stick(y);
}

uint32_t fe10_input_port_buttons(void) {
    gCamX = 0, gCamY = 0, gCamMode = 0;
    gCubeX = false, gCubeY = false;
    fe10_mouse_pan(0, 0);
    uint32_t m = fe10_touch_buttons();
    /* nothing while the mod menu is open, and nothing until every button that was held when it
       closed is released (the Cancel / Confirm that closed it must not reach the game) */
    static bool sAfterMenu;
    if (fe10_mods_menu_open() || fe10_rewind_overlay_open()) {
        sAfterMenu = fe10_mods_menu_open();
        fe10_encounter_off();
        return 0;
    }
    if (sAfterMenu) {
        if (fe10_input_actions() & ((1u << FE10_ACT_TURBO) - 1 | 1u << FE10_ACT_NEXT_UNIT | 1u << FE10_ACT_STATUS)) return 0;
        sAfterMenu = false;
    }
    if (!gLayer) return m;
    {   /* a left click that mouse.cpp held back until the cursor was on the tile */
        std::lock_guard lk{gMtx};
        if (fe10_mouse_enabled()) {
            m |= fe10_mouse_pad();   /* gauntlet chase: d-pad presses */
            gMouse[SDL_BUTTON_LEFT] = fe10_mouse_left_held() != 0;
            gMousePressed = gMouse[SDL_BUTTON_LEFT];
            static bool mid;
            if (const bool m2 = fe10_mouse_middle_held() != 0; m2 != mid) gMouse[SDL_BUTTON_MIDDLE] = mid = m2, evaluate();
        } else {
            gMousePressed = false;
        }
        updatePause();
    }
    uint32_t act = heldActions();
    {
        std::lock_guard lk{gMtx};
        const uint32_t blocked = chordBlocked();
        act &= ~blocked;
        if (gFrame > gTapUntil) gTapMask = 0;
        act |= gTapMask;
        updateCamera(act, blocked);
        const int turn = (int)(gTapMask >> FE10_ACT_CAM_RIGHT & 1) - (int)(gTapMask >> FE10_ACT_CAM_LEFT & 1);
        if (turn) gCamX = turn * 127;
    }
    act = fe10_encounter_pad(cameraKeys(act));
    {   /* the wheel's notches, and a steady zoom while a key is held */
        const float n = (float)gZoomNotch.exchange(0) + 0.18f * (float)((int)(act >> FE10_ACT_ZOOM_OUT & 1) - (int)(act >> FE10_ACT_ZOOM_IN & 1));
        if (n != 0.f && (fe10_mouse_map_shown() || fe10_fight_cam())) fe10_mouse_zoom(n);
    }
    if (fe10_filemenu_active()) act &= ~(1u << FE10_ACT_MINUS);   /* opens the mod menu there (gamemenu.cpp) */
    bool up, down, left, right;
    up = act & (1u << FE10_ACT_UP), down = act & (1u << FE10_ACT_DOWN);
    left = act & (1u << FE10_ACT_LEFT), right = act & (1u << FE10_ACT_RIGHT);
    if (gUpright && !gCube) {
        if (up) m |= FE10_BTN_UP;
        if (down) m |= FE10_BTN_DOWN;
        if (left) m |= FE10_BTN_LEFT;
        if (right) m |= FE10_BTN_RIGHT;
    } else {   /* sideways: screen up = remote RIGHT, screen left = remote UP */
        if (up) m |= FE10_BTN_RIGHT;
        if (down) m |= FE10_BTN_LEFT;
        if (left) m |= FE10_BTN_UP;
        if (right) m |= FE10_BTN_DOWN;
    }
    static const struct { int a; uint32_t b; } btns[] = {
        {FE10_ACT_CONFIRM, FE10_BTN_2}, {FE10_ACT_CANCEL, FE10_BTN_1}, {FE10_ACT_WII_A, FE10_BTN_A},
        {FE10_ACT_WII_B, FE10_BTN_B}, {FE10_ACT_PLUS, FE10_BTN_PLUS}, {FE10_ACT_MINUS, FE10_BTN_MINUS},
    };
    for (auto& b : btns)
        if (act & (1u << b.a) && !(gCube && b.a == FE10_ACT_WII_B)) m |= b.b;
    if (gCube) {   /* X, Y: whole buttons, so that the ones above do not become others with them */
        gCubeX = act >> FE10_ACT_NEXT_UNIT & 1, gCubeY = act >> FE10_ACT_STATUS & 1;
        return m;
    }
    /* Unit status (LT): the game's own B + 1 (status of the unit under the map cursor, help in
       menus); with B held the 1 is not a cancel */
    if (act & (1u << FE10_ACT_STATUS)) m |= FE10_BTN_B | FE10_BTN_1;
    return m;
}

/* help bar (rF fn_801912E0): the Status action's button in place of the game's "B + 1" while it
   has a controller binding. Cell 0x48 of window/icon.cms = the Classic Controller's ZL, which the
   button-icons mod draws as LT / L2 / ZL (tools/mods/button_icons/mapping.tsv, role lt). */
const char* fe10_input_status_glyph(void) {
    std::lock_guard lk{gMtx};
    if (!gLayer || gCube) return nullptr;   /* the GameCube controller has a button for it */
    if (fe10_keyicons_shown()) return gBind[FE10_ACT_STATUS][0].empty() ? nullptr : "#P048";   /* its key stands there */
    for (const Chord& c : gBind[FE10_ACT_STATUS][1])
        if (c.size() == 1 && c[0].kind == In::PadAxis && c[0].code == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) return "#P048";
    return nullptr;
}

int fe10_input_virtual_remote(void) { return gLayer || fe10_touch_enabled(); }
int fe10_input_layer(void) { return gLayer ? 1 : 0; }
int fe10_input_turbo(void) { return gTurboOn ? 1 : 0; }
int fe10_input_sped_up(void) {
    static const bool envFast = getenv("FE10_FAST") && atoi(getenv("FE10_FAST")) > 0;
    return !envFast && !gMovie && (gTurboOn || gSceneSpeed.load() > 1.f) ? 1 : 0;
}
/* game thread, every frame: clock factor of the mod menu's per-scene tempo (battle, enemy
   phase, windows); the turbo key wins while it is held */
void fe10_input_set_scene_speed(float f) {
    if (gSceneSpeed.exchange(f) == f) return;
    if (getenv("FE10_TRACE_TALK")) fprintf(stderr, "fe10: scene speed %.1fx\n", f);
    std::lock_guard lk{gMtx};
    applyTurbo(gTurboOn);
}
void fe10_input_set_movie(int on) {
    if (gMovie.exchange(on != 0) == (on != 0)) return;
    if (getenv("FE10_TRACE_TURBO")) fprintf(stderr, "fe10: movie %s\n", on ? "starts" : "ends");
    std::lock_guard lk{gMtx};
    applyTurbo(gTurboOn);
}
float fe10_input_turbo_factor(void) { return gTurboFactor; }

/* ---- mod menu page "Controls" (mods.cpp calls this inside the ImGui window) ---- */
void fe10_input_menu(void) {
    std::lock_guard lk{gMtx};
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;

    bool layer = gLayer;
    if (ImGui::Checkbox("Custom bindings (instead of the Aurora defaults)", &layer)) {
        gLayer = layer;
        fe10_setting_set("input.layer", layer ? "on" : "off");
        fe10_settings_save();
    }
    {
        bool mouse = fe10_mouse_enabled() != 0, hover = fe10_mouse_hover() != 0;
        bool ch = ImGui::Checkbox("Mouse points at map tiles and menu entries", &mouse);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Left click moves the cursor to the tile or entry under the mouse and confirms.\n"
                              "Off: left click is just a button (Confirm).");
        ImGui::BeginDisabled(!mouse);
        ch |= ImGui::Checkbox("Cursor follows the mouse without clicking", &hover);
        ImGui::EndDisabled();
        if (ch) fe10_mouse_set(mouse, hover);
        bool g = fe10_pointer_mode() != FE10_POINTER_SYSTEM;
        if (ImGui::Checkbox("Gauntlet as mouse pointer", &g)) fe10_pointer_set(g ? FE10_POINTER_HD : FE10_POINTER_SYSTEM);
    }
    int dp = gUpright ? 1 : 0;
    ImGui::TextUnformatted("Directions:");
    ImGui::SameLine();
    if (ImGui::RadioButton("Wii Remote sideways", dp == 0)) dp = 0;
    ImGui::SameLine();
    if (ImGui::RadioButton("upright", dp == 1)) dp = 1;
    if ((dp == 1) != gUpright) {
        gUpright = dp == 1;
        fe10_setting_set("input.dpad", gUpright ? "upright" : "sideways");
        fe10_settings_save();
    }
    bool byLabel = gByLabel;
    if (ImGui::Checkbox("Nintendo controllers by label (A = Confirm, B = Cancel)", &byLabel)) {
        gByLabel = byLabel;
        fe10_setting_set("input.pad_labels", byLabel ? "label" : "position");
        fe10_settings_save();
        for (auto& [id, p] : gPads) memset(p.btn, 0, sizeof p.btn);
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("On: buttons labelled like on an Xbox controller (A/B/X/Y) do the same thing.\n"
                          "Off: by position (bottom button = Confirm, as on Xbox).\n"
                          "PlayStation controllers are not affected.");
    if (!gPads.empty()) {
        for (auto& [id, p] : gPads)
            ImGui::TextDisabled("Controller: %s%s", p.name.c_str(), p.swapped && gByLabel ? " (Nintendo labels)" : "");
    } else {
        ImGui::TextDisabled("No controller connected");
    }

    bool cam = gArrowsCamera;
    if (ImGui::Checkbox("Camera keys move the camera on the map (off: the cursor)", &cam)) {
        gArrowsCamera = cam;
        fe10_setting_set("input.arrows", cam ? "camera" : "cursor");
        fe10_settings_save();
    }
    if (ImGui::BeginTable("bind", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_BordersInnerV)) {
        ImGui::TableSetupColumn("Control", ImGuiTableColumnFlags_WidthFixed, 170.f);
        ImGui::TableSetupColumn("Keys and buttons (click one to remove it)");
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 110.f);
        ImGui::TableHeadersRow();
        for (int a : kOrder) {
            ImGui::PushID(a);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(kActs[a].label);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", kActs[a].help);
            ImGui::TableNextColumn();
            std::vector<Chord> all = gBind[a][0];
            all.insert(all.end(), gBind[a][1].begin(), gBind[a][1].end());
            const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
            for (size_t i = 0; i < all.size(); i++) {
                ImGui::PushID((int)i);
                const ImGuiStyle& st = ImGui::GetStyle();   /* the next line when it does not fit any more */
                if (i && ImGui::GetItemRectMax().x + st.ItemSpacing.x + st.FramePadding.x * 2 +
                                 ImGui::CalcTextSize(chordName(all[i], true).c_str()).x <= right)
                    ImGui::SameLine();
                ImGui::BeginDisabled(fixedInput(all[i]) || lastKey(a, all[i]) || gCapBusy);
                if (ImGui::SmallButton(chordName(all[i], true).c_str())) removeInput(a, all[i]);
                ImGui::EndDisabled();
                ImGui::PopID();
            }
            if (all.empty()) ImGui::TextUnformatted("-");
            ImGui::TableNextColumn();
            if (ImGui::SmallButton(gCapAction == a ? "Press it...###add" : "Add###add")) startCapture(a);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Click, then press the new key or button (Escape: cancel)");
            ImGui::SameLine();
            if (ImGui::SmallButton("Default") && !gCapBusy) defaultFor(a);
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if (!gCapNote.empty()) ImGui::TextUnformatted(gCapNote.c_str());
    if (ImGui::Button("Reset all controls") && !gCapBusy) resetAll();
#if defined(__APPLE__)
    ImGui::PushTextWrapPos();
    ImGui::TextDisabled("Cmd+F or Cmd+Return also switch fullscreen. In this menu: controller D-pad + A navigate.");
    ImGui::PopTextWrapPos();
#else
    ImGui::PushTextWrapPos();
    ImGui::TextDisabled("Alt+Return also switches fullscreen. In this menu: controller D-pad + A navigate.");
    ImGui::PopTextWrapPos();
#endif
}

/* ---- mod menu page "Speed" ---- */
void fe10_input_speed_menu(void) {
    std::lock_guard lk{gMtx};
    static const float kF[] = {1.5f, 2.f, 3.f, 4.f, 0.f};
    static const char* kN[] = {"1.5x", "2x", "3x", "4x", "Max"};
    ImGui::TextUnformatted("Turbo speed:");
    for (int i = 0; i < 5; i++) {
        ImGui::SameLine();
        if (ImGui::RadioButton(kN[i], std::fabs(gTurboFactor - kF[i]) < 0.01f)) {
            gTurboFactor = kF[i];
            char b[16];
            snprintf(b, sizeof b, "%g", kF[i]);
            fe10_setting_set("speed.turbo_factor", kF[i] < 1.f ? "max" : b);
            fe10_settings_save();
            if (gTurboOn) applyTurbo(true);
        }
    }
    ImGui::PushTextWrapPos();
    ImGui::TextDisabled("Max pushes your computer to its limit (full load, more heat and power use) and mutes the sound.");
    ImGui::PopTextWrapPos();
    int mode = gTurboToggleMode ? 1 : 0;
    ImGui::TextUnformatted("Turbo key:");
    ImGui::SameLine();
    std::string tip = "Keyboard: " + bindText(FE10_ACT_TURBO, 0) + ", controller: " + bindText(FE10_ACT_TURBO, 1) + " (change under Controls)";
    if (ImGui::RadioButton("Hold", mode == 0)) mode = 0;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tip.c_str());
    ImGui::SameLine();
    if (ImGui::RadioButton("Toggle", mode == 1)) mode = 1;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tip.c_str());
    if ((mode == 1) != gTurboToggleMode) {
        gTurboToggleMode = mode == 1;
        gTurboToggled = false;
        fe10_setting_set("speed.turbo_mode", gTurboToggleMode ? "toggle" : "hold");
        fe10_settings_save();
    }
}

} /* extern "C" */

/* ---------------- game-style menu pages (gamemenu.cpp) ---------------- */

extern "C" int fe10_input_chord_active(void) {
    std::lock_guard lk{gMtx};
    return gChordLatch ? 1 : 0;
}

extern "C" void fe10_input_reload(void) {
    std::lock_guard lk{gMtx};
    loadBindings();
    gTurboToggled = false;
    if (gTurboOn) applyTurbo(true);
}

namespace {
GRow reloading(GRow r) {
    auto s = r.set;
    r.set = [s](int i) {
        if (s) s(i);
        fe10_input_reload();
    };
    return r;
}
} // namespace

/* the bound inputs of an action as menu text (col 0 keyboard, 1 controller), e.g. for help lines */
std::string fe10_input_bind_text(int a, int col) {
    std::lock_guard lk{gMtx};
    return bindText(a, col);
}

/* ---- the hint line at the bottom of the game-style menu ---- */
namespace {
/* the controller whose buttons are shown: the one used last, else a connected one, else as an Xbox one */
const PadState& shownPad() {
    static const PadState kAny;
    if (auto it = gPads.find(gLastPad); it != gPads.end()) return it->second;
    return gPads.empty() ? kAny : gPads.begin()->second;
}
std::string padText(const In& in, PadState::Style st) {
    static const struct { In::Kind kind; int code; const char* name[3]; } kNames[] = {   /* Xbox, PlayStation, Nintendo */
        {In::PadBtn, SDL_GAMEPAD_BUTTON_BACK, {"View", "Share", "-"}},
        {In::PadBtn, SDL_GAMEPAD_BUTTON_START, {"Menu", "Options", "+"}},
        {In::PadBtn, SDL_GAMEPAD_BUTTON_GUIDE, {"Xbox", "PS", "Home"}},
        {In::PadBtn, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, {"LB", "L1", "L"}},
        {In::PadBtn, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, {"RB", "R1", "R"}},
        {In::PadAxis, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, {"LT", "L2", "ZL"}},
        {In::PadAxis, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, {"RT", "R2", "ZR"}},
    };
    for (auto& n : kNames)
        if (n.kind == in.kind && n.code == in.code) return n.name[st];
    return inLabel(in);
}
/* the letter or shape on the button a binding means (the reverse of faceButton) */
char faceLabel(const PadState& p, int code) {
    for (int b = SDL_GAMEPAD_BUTTON_SOUTH; b <= SDL_GAMEPAD_BUTTON_NORTH; b++)
        if (faceButton(p, b) == code) return p.label[b];
    return 0;
}
/* the button-icons mod's name for it (styles.tsv), by what is printed on it; "" without a picture */
std::string padPicture(const In& in, const PadState& p) {
    if (in.kind == In::PadBtn) {
        switch (faceLabel(p, in.code)) {
        case 'A': case 'c': return "pad/south";
        case 'B': case 'o': return "pad/east";
        case 'X': case 's': return "pad/west";
        case 'Y': case 't': return "pad/north";
        default: break;
        }
        switch (in.code) {
        case SDL_GAMEPAD_BUTTON_BACK: return "pad/back";
        case SDL_GAMEPAD_BUTTON_START: return "pad/start";
        case SDL_GAMEPAD_BUTTON_GUIDE: return "pad/guide";
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return "pad/lb";
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "pad/rb";
        case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "pad/rs_press";
        default: return "";
        }
    }
    if (in.kind == In::PadAxis && in.code == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) return "pad/lt";
    if (in.kind == In::PadAxis && in.code == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) return "pad/rt";
    return "";
}
GKey padKey(const Chord& c, const PadState& p) {
    GKey k;
    k.shape = GKey::Pill;
    if (c.size() == 1) k.picture = padPicture(c[0], p);
    for (const In& in : c) {
        const char l = in.kind == In::PadBtn ? faceLabel(p, in.code) : 0;
        if (l && c.size() == 1) {
            k.shape = l == 'c' ? GKey::Cross : l == 'o' ? GKey::Circle : l == 's' ? GKey::Square : l == 't' ? GKey::Triangle : GKey::Face;
            k.text = l;
            if (p.style == PadState::Xbox) k.color = l == 'A' ? 1 : l == 'B' ? 2 : l == 'X' ? 3 : 4;
            return k;
        }
        const std::string t = !l ? padText(in, p.style) : l == 'c' ? "Cross" : l == 'o' ? "Circle" : l == 's' ? "Square"
                            : l == 't' ? "Triangle" : std::string(1, l);
        k.text += (k.text.empty() ? "" : "+") + t;
    }
    return k;
}
std::string ownName(const Chord& c) {
    const PadState& p = shownPad();
    int set = p.style;   /* "Button set" of the page Customize Textures, on Automatic the controller's own */
    if (fe10_setting_bool("mods.button-icons", 1)) {
        const std::string v = fe10_setting("mods.button-icons.variant", "auto");
        set = v == "Xbox" ? PadState::Xbox : v == "PlayStation" ? PadState::PlayStation : v == "Switch" ? PadState::Nintendo : set;
    }
    static const struct { const char *role, *name[3]; } kFace[] = {
        {"pad/south", {"A", "Cross", "A"}}, {"pad/east", {"B", "Circle", "B"}}, {"pad/west", {"X", "Square", "X"}}, {"pad/north", {"Y", "Triangle", "Y"}}};
    std::string s;
    for (const In& in : c) {
        std::string n;
        if (in.kind == In::PadBtn || (in.kind == In::PadAxis && in.code > SDL_GAMEPAD_AXIS_RIGHTY)) {
            const std::string role = padPicture(in, p);
            for (auto& f : kFace)
                if (role == f.role) n = f.name[set];
            if (n.empty()) n = padText(in, (PadState::Style)set);
            if (n.compare(0, 5, "D-Pad") != 0 && n.compare(0, 7, "L-Stick") != 0 && n.compare(0, 7, "R-Stick") != 0) n = (s.empty() ? "Pad " : "") + n;
        } else {
            n = inLabel(in);
        }
        s += (s.empty() ? "" : "+") + n;
    }
    return s;
}
/* the same for the rows of the controls: every input by itself, and with its direction */
std::vector<GKey> padKeys(const Chord& c) {
    const PadState& p = shownPad();
    std::vector<GKey> out;
    for (const In& in : c) {
        GKey k = padKey({in}, p);
        if (in.kind == In::PadBtn && in.code >= SDL_GAMEPAD_BUTTON_DPAD_UP && in.code <= SDL_GAMEPAD_BUTTON_DPAD_RIGHT) {
            k.dir = in.code - SDL_GAMEPAD_BUTTON_DPAD_UP + 1;   /* up, down, left, right */
            k.shape = k.dir <= 2 ? GKey::DpadV : GKey::DpadH;
            k.picture = "pad/dpad";
        } else if (in.kind == In::PadAxis && in.code <= SDL_GAMEPAD_AXIS_RIGHTY) {
            const bool right = in.code >= SDL_GAMEPAD_AXIS_RIGHTX, x = in.code == SDL_GAMEPAD_AXIS_LEFTX || in.code == SDL_GAMEPAD_AXIS_RIGHTX;
            k.shape = GKey::Face;
            k.text = right ? "R" : "L";
            k.picture = right ? "pad/rs" : "pad/ls";
            if (in.dir) k.dir = x ? (in.dir > 0 ? 4 : 3) : (in.dir > 0 ? 2 : 1);
        } else if (in.kind == In::PadBtn && (in.code == SDL_GAMEPAD_BUTTON_LEFT_STICK || in.code == SDL_GAMEPAD_BUTTON_RIGHT_STICK)) {
            k.text = in.code == SDL_GAMEPAD_BUTTON_LEFT_STICK ? "L3" : "R3";
            if (in.code == SDL_GAMEPAD_BUTTON_LEFT_STICK) k.picture = "pad/ls";
        }
        k.plus = !out.empty();
        out.push_back(k);
    }
    return out;
}
GKey keyOf(const Chord& c) {
    GKey k;
    k.text = chordName(c, true);
    if (c.size() == 1) k.picture = k.text;
    return k;
}
} // namespace

std::vector<GKey> fe10_input_hint(int a, int b) {
    std::lock_guard lk{gMtx};
    std::vector<GKey> out;
    if (gLastDev == DEV_TOUCH || (gLastDev == DEV_NONE && fe10_touch_enabled())) return out;
    const PadState& p = shownPad();
    const Chord* first[2] = {};
    bool pad = gLastDev == DEV_PAD;
    if (pad && (gBind[a][1].empty() || (b >= 0 && gBind[b][1].empty()))) pad = false;   /* only on the keyboard */
    const int acts[2] = {a, b};
    for (int i = 0; i < 2; i++) {
        if (acts[i] < 0) continue;
        for (const Chord& c : gBind[acts[i]][pad ? 1 : 0])
            if (!first[i] || (!pad && !isKey(*first[i]) && isKey(c))) first[i] = &c;   /* a key before a mouse button */
    }
    if (pad && first[0] && first[1] && first[0]->size() == 1 && first[1]->size() == 1) {
        const In &x = first[0]->front(), &y = first[1]->front();
        auto is = [&](int m, int n) { return x.kind == In::PadBtn && y.kind == In::PadBtn && x.code == m && y.code == n; };
        GKey k;
        k.shape = GKey::Pill;
        if (is(SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN)) k.shape = GKey::DpadV;
        else if (is(SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) k.shape = GKey::DpadH;
        else if (x.kind == In::PadAxis && y.kind == In::PadAxis && x.code == y.code && x.code <= SDL_GAMEPAD_AXIS_RIGHTY) {
            k.text = x.code <= SDL_GAMEPAD_AXIS_LEFTY ? "L-Stick" : "R-Stick";
            k.picture = std::string(x.code <= SDL_GAMEPAD_AXIS_LEFTY ? "pad/ls" : "pad/rs") +
                        (x.code == SDL_GAMEPAD_AXIS_LEFTY || x.code == SDL_GAMEPAD_AXIS_RIGHTY ? "_v" : "_h");
        }
        if (k.shape == GKey::DpadV) k.picture = "pad/dpad_v";
        if (k.shape == GKey::DpadH) k.picture = "pad/dpad_h";
        if (k.shape != GKey::Pill || !k.text.empty()) return {k};
    }
    for (int i = 0; i < 2; i++) {
        if (acts[i] < 0) continue;
        GKey k;
        k.text = "-";
        if (first[i] && pad) k = padKey(*first[i], p);
        else if (first[i]) k = keyOf(*first[i]);
        out.push_back(k);
    }
    return out;
}
std::string fe10_input_name(int a) {
    std::string t;
    for (const GKey& k : fe10_input_hint(a, -1))
        t += (t.empty() ? "" : "+") + (k.shape == GKey::Cross ? "Cross" : k.shape == GKey::Circle ? "Circle" : k.shape == GKey::Square ? "Square"
                                       : k.shape == GKey::Triangle ? "Triangle" : k.text);
    return t.empty() ? kActs[a].label : t;
}

/* the first key of an action, "" without one */
std::string fe10_input_key_name(int a) {
    std::lock_guard lk{gMtx};
    for (const Chord& c : gBind[a][0])
        if (isKey(c)) return chordName(c, true);
    return "";
}

GKey fe10_input_key(int a) {
    std::lock_guard lk{gMtx};
    for (const Chord& c : gBind[a][0])
        if (isKey(c)) return keyOf(c);
    return {};
}

std::vector<GKey> fe10_input_pad_keys(int a) {
    std::lock_guard lk{gMtx};
    return gBind[a][1].empty() ? std::vector<GKey>{} : padKeys(gBind[a][1][0]);
}

/* what a prompt for an action shows on keyboard and mouse */
std::string fe10_input_prompt(int a) {
    const bool mouse = fe10_mouse_enabled() != 0;
    std::lock_guard lk{gMtx};
    std::string key, button;
    for (const Chord& c : gBind[a][0]) {
        if (c.size() != 1) continue;
        if (isKey(c)) {
            if (key.empty()) key = inLabel(c[0]);
        } else if (mouse && button.empty()) button = inLabel(c[0]);
    }
    return !button.empty() && (gMouseLeads || key.empty()) ? button : key;
}
/* the buttons of an action on the controller, by their names in the button-icons mod: `usual` when that is one
   of them, else its first binding with a picture (two buttons for a pair held together); none: no button */
std::vector<std::string> fe10_input_pad_roles(int a, const std::string& usual) {
    std::lock_guard lk{gMtx};
    const PadState& p = shownPad();
    std::vector<std::string> first;
    for (const Chord& c : gBind[a][1]) {
        std::vector<std::string> v;
        for (const In& in : c)
            if (const std::string t = padPicture(in, p); !t.empty()) v.push_back(t.substr(4));
        if (v.size() != c.size()) continue;
        if (v.size() == 1 && v[0] == usual) return v;
        if (first.empty()) first = v;
    }
    return first;
}
const char* fe10_input_pad_style(void) {
    std::lock_guard lk{gMtx};
    const auto st = shownPad().style;
    return st == PadState::PlayStation ? "PlayStation" : st == PadState::Nintendo ? "Switch" : "Xbox";
}

void fe10_rows_turbo(GRows& r) {
    float f;
    {
        std::lock_guard lk{gMtx};
        f = gTurboFactor;
    }
    /* Max is offered in the Advanced View only */
    const std::vector<GMore> more = f < 0.01f ? std::vector<GMore>{{"max", "Max"}} : std::vector<GMore>{};
    r.push_back(reloading(grow_choice_more("Turbo speed", "speed.turbo_factor", {"1.5", "2", "3", "4"}, {"1.5x", "2x", "3x", "4x"},
                                           "How fast the game runs while turbo is on.", "max", more)));
    static const float kF[] = {1.5f, 2.f, 3.f, 4.f, 0.f};
    for (int i = 0; i < (int)r.back().names.size(); i++)
        if (std::fabs(f - kF[i]) < 0.01f) r.back().cur = i;
    r.push_back(reloading(grow_choice("Turbo key", "speed.turbo_mode", {"toggle", "hold"}, {"Toggle", "Hold"},
                                      "Hold: turbo while the button is held. Toggle: press once to switch on, again to switch "
                                      "off. Keyboard: " + fe10_input_bind_text(FE10_ACT_TURBO, 0) +
                                          ", controller: " + fe10_input_bind_text(FE10_ACT_TURBO, 1) + ".",
                                      "toggle")));
}

/* the keys of four controls (up, down, left, right) in one word: "WASD", "Arrow keys" (gMtx held) */
static std::string keySet(int a) {
    static const int kArrows[4] = {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT};
    std::string all, first;
    bool arrows = true, letters = true;
    for (int i : {0, 2, 1, 3}) {
        const std::vector<Chord> k = onlyKeys(gBind[a + i][0], true);
        const std::string n = k.empty() ? "" : chordName(k[0], true);
        arrows &= !k.empty() && k[0][0].code == kArrows[i];
        letters &= n.size() == 1;
        if (first.empty()) first = n;
        all += n;
    }
    return arrows ? "Arrow keys" : letters ? all : first.empty() ? "No keys" : first + " ...";
}
/* the camera's keys and the cursor's; choosing the other ones exchanges the two in settings.ini, and
   everything that names a key follows. The controller stays as it is */
static GRow cameraKeysRow(void) {
    std::lock_guard lk{gMtx};
    auto firstKey = [](int a) {
        const std::vector<Chord> k = onlyKeys(gBind[a][0], true);
        return k.empty() ? (int)SDL_SCANCODE_COUNT : k[0][0].code;
    };
    const bool swapped = firstKey(FE10_ACT_UP) < firstKey(FE10_ACT_PAN_UP);   /* the names keep their order */
    GRow r;
    r.kind = GRow::Choice;
    r.label = "Camera keys (map)";
    r.names = {keySet(swapped ? FE10_ACT_UP : FE10_ACT_PAN_UP), keySet(swapped ? FE10_ACT_PAN_UP : FE10_ACT_UP), "Off"};
    r.cur = gArrowsCamera ? swapped : 2;
    r.set = [swapped](int v) {
        std::lock_guard lk{gMtx};
        gArrowsCamera = v != 2;
        fe10_setting_set("input.arrows", gArrowsCamera ? "camera" : "cursor");
        if (v != 2 && v != (int)swapped)
            for (int i = 0; i < 4; i++) {
                auto &cam = gBind[FE10_ACT_PAN_UP + i][0], &cur = gBind[FE10_ACT_UP + i][0];
                std::vector<Chord> a = onlyKeys(cur, true), b = onlyKeys(cam, true);
                for (const Chord& c : onlyKeys(cam, false)) a.push_back(c);
                for (const Chord& c : onlyKeys(cur, false)) b.push_back(c);
                cam = a, cur = b;
            }
        saveBindings();
    };
    r.help = "They move the view and leave the cursor where it is; the other ones move the cursor. Off: both move the cursor. "
             "In menus both always do.";
    return r;
}

/* part of the page "Interface" (mods.cpp) */
void fe10_rows_interface_buttons(GRows& r) {
    const bool mouse = fe10_mouse_enabled();
    r.push_back(grow_toggle("On-screen buttons", "input.buttons",
                            "Buttons for the mouse at the bottom of the map: next unit, danger zone, end turn, camera ... with "
                            "their keys. A controller hides them.", 1));
    r.back().enabled = mouse;
    r.push_back(grow_choice("Unit commands", "input.unit_menu", {"beside", "game"}, {"Beside the unit", "Game's own"},
                            "Beside the unit: with the mouse its commands are there as soon as you select it. Game's own: "
                            "the menu of the original, after the move.", "beside"));
    r.back().enabled = mouse;
}

void fe10_rows_controls(GRows& r) {
    r.push_back(grow_toggle("Direct movement", "input.direct_move",
                            "With a controller or the keys, a selected unit walks at once where you steer it. Off: you point at "
                            "a square with the cursor, as in the original.", 1));
    GRow m;
    m.kind = GRow::Toggle;
    m.names = {"Off", "On"};
    const bool mouse = fe10_mouse_enabled();
    GRow w = m;
    w.label = "Scroll at the edges";
    w.cur = fe10_mouse_edge_on() ? 1 : 0;
    w.enabled = mouse;
    w.set = [](int v) { fe10_mouse_edge_set(v); };
    w.help = "The mouse at the edge of the window moves the map. In fullscreen it stays on this screen while you play a map.";
    r.push_back(w);
    r.push_back(grow_choice("Camera speed", "input.camera_speed", {"slow", "normal", "fast"}, {"Slow", "Normal", "Fast"},
                            "How fast the camera keys and the edges of the window move the map.", "fast"));
    r.push_back(cameraKeysRow());
    {
        GRow l = reloading(grow_choice("Nintendo layout by label", "input.pad_labels", {"position", "label"}, {"Off", "On"},
                                       "On: A confirms and B cancels on a Switch controller too, as printed. "
                                       "Off: the bottom button confirms, as on Xbox.", "label"));
        l.set = [s = l.set](int i) {
            s(i);
            std::lock_guard lk{gMtx};
            for (auto& [id, p] : gPads) memset(p.btn, 0, sizeof p.btn);
        };
        r.push_back(l);
    }
    r.push_back(grow_section("Keys and buttons...", "Keys and Buttons", "Every control with its keys and buttons. Confirm on one changes it."));
    m.label = "Mouse control";
    m.cur = mouse ? 1 : 0;
    m.set = [](int v) { fe10_mouse_set(v, fe10_mouse_hover()); };
    m.help = "Left click moves the cursor to the tile or entry under the mouse and confirms. Off: left click is just Confirm.";
    r.push_back(m);
    GRow h = m;
    h.label = "Cursor follows mouse";
    h.cur = fe10_mouse_hover() ? 1 : 0;
    h.enabled = mouse;
    h.set = [](int v) { fe10_mouse_set(fe10_mouse_enabled(), v); };
    h.help = "The map cursor and menu hand follow the mouse without clicking.";
    h.indent = 1;
    r.push_back(h);
    {
        GRow g;
        g.kind = GRow::Choice;
        g.label = "Controller layout";
        g.names = {"GameCube", "Wii Remote"};
        g.cur = gCube ? 0 : 1;
        g.enabled = gLayer;
        g.set = [](int v) {
            {
                std::lock_guard lk{gMtx};
                if (padDefaults(gCube)) setPadDefaults(v == 0);   /* the player's own buttons stay */
                gCube = v == 0;
                fe10_setting_set("input.game_pad", v == 0 ? "gamecube" : "wii");
                saveBindings();
            }
            fe10_input_reload();
        };
        g.help = "The controller the game thinks you hold: its help bars and buttons follow. GameCube fits today's controllers. "
                 "Buttons you changed yourself stay.";
        r.push_back(g);
    }
    if (!gCube) {
        r.push_back(reloading(grow_choice("Directions", "input.dpad", {"sideways", "upright"}, {"Sideways", "Upright"},
                                          "How screen directions map onto the Wii Remote's D-pad (sideways is the game's default).")));
        r.back().indent = 1;
    }
    r.push_back(reloading(grow_toggle("Custom bindings", "input.layer",
                                      "On: the bindings of this menu. Off: Aurora's own default mapping.", 1)));
    std::lock_guard lk{gMtx};
    if (gPads.empty()) r.push_back(grow_info("No controller connected."));
    for (auto& [id, p] : gPads)
        if (id != 0x7FFF) r.push_back(grow_info("Controller: " + p.name + (p.swapped && gByLabel ? " (Nintendo labels)" : "")));
    std::string mk = bindText(FE10_ACT_MENU, 0), mp = bindText(FE10_ACT_MENU, 1);
    r.push_back(grow_info("This menu: " + mk + " / controller " + mp + " (button pairs: hold half a second)."));
}

/* page "Keys and Buttons": every control with its inputs; Confirm opens "Change Control" */
/* one control with its inputs; Confirm opens it on the page "Change Control" (gMtx held) */
static GRow controlRow(int a) {
    GRow g;
    g.kind = GRow::Section;
    g.label = kActs[a].label;
    std::string v;
    for (int col = 0; col < 2; col++)
        for (const Chord& c : gBind[a][col]) v += (v.empty() ? "" : ", ") + ownName(c);
    if (v.empty()) v = "-";
    g.help = std::string(kActs[a].help) + " Now: " + v + ".";
    g.inputs = true;
    for (const Chord& c : gBind[a][0]) g.keys.push_back(keyOf(c));
    for (const Chord& c : gBind[a][1])
        for (const GKey& k : padKeys(c)) g.buttons.push_back(k);
    g.act = [a] {
        {
            std::lock_guard lk2{gMtx};
            gEdit = a;
            gCapNote.clear();
        }
        fe10_gamemenu_go("Change Control");
        fe10_gamemenu_select(kAddRow);
    };
    return g;
}
GRow fe10_input_control_row(int action) {
    std::lock_guard lk{gMtx};
    return controlRow(action);
}
void fe10_rows_bindings(GRows& r) {
    std::lock_guard lk{gMtx};
    for (int a : kOrder) r.push_back(controlRow(a));
    static uint64_t asked;
    GRow d = grow_action("Reset all controls", [] {
        const bool sure = asked && nowMs() - asked < 5000;
        asked = sure ? 0 : nowMs();
        if (!sure) return;
        {
            std::lock_guard lk2{gMtx};
            resetAll();
        }
        fe10_input_reload();
        fe10_menu_sound("SFX_SYS_SELECT1");
    }, "Every key and button back to the defaults. Asks once more.");
    if (asked && nowMs() - asked < 5000) d.names = {"Sure? Again"};
    r.push_back(d);
}

/* page "Change Control": the inputs of one control, one row each */
void fe10_rows_control_edit(GRows& r) {
    std::lock_guard lk{gMtx};
    const int a = gEdit;
    r.push_back(grow_info(kActs[a].label));
    for (int col = 0; col < 2; col++)
        for (const Chord& c : gBind[a][col]) {
            GRow g = grow_action(ownName(c), [a, c] {
                std::lock_guard lk2{gMtx};
                removeInput(a, c);
                fe10_gamemenu_select(kAddRow);
            }, "Confirm takes it away from this control.");
            g.keys = col ? padKeys(c) : std::vector<GKey>{keyOf(c)};
            g.names = {"Remove"};
            if (fixedInput(c)) g.enabled = false, g.names = {"Fixed"}, g.help = "Left and right click stay as they are.";
            else if (lastKey(a, c)) g.enabled = false, g.names = {"Needed"}, g.help = "The menus need a key here. Add another one first.";
            r.push_back(g);
        }
    GRow add = grow_action(kAddRow, [a] {
        std::lock_guard lk2{gMtx};
        startCapture(a);
    }, "Confirm, then press the new key, controller button or extra mouse button. If another control has it, it moves here.");
    if (!gCapNote.empty()) add.help = gCapNote;   /* what the last change did; every change selects this row */
    if (gCapAction >= 0) {
        add.names = {"Press it now"};
        add.help = "Press the new key or button now. Escape or a click cancels.";
    }
    r.push_back(add);
    r.push_back(grow_action("Default for this control", [a] {
        std::lock_guard lk2{gMtx};
        defaultFor(a);
        fe10_gamemenu_select(kAddRow);
    }, "Back to the port's own keys and buttons for this control."));
}
