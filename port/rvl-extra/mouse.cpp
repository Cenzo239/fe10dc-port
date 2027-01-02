/* Mouse pointing for the map and the map menus (docs/port/INPUT.md "Mouse").

   Map: the tile highlight pass of the map (rL fn_8013F3D8) draws every tile as a quad in world
   space, tile (x, y) = [x, x+1] x [y, y+1] at the heights of the map grid (fn_801146A8 corner,
   fn_80114728 centre), with the camera's view matrix and GX projection. fe10_mouse_map_drawn
   (called there) keeps a copy of view, projection and viewport. The cursor code (rH
   fn_80131DE4) asks fe10_mouse_cursor for a tile: the mouse position goes through the same
   transform backwards (every tile's quad is projected and hit-tested, nearest wins).

   - hover: when the mouse moved, the cursor jumps to the tile under it (settings.ini
     [input] mouse_hover = on|off).
   - left click on the map: the cursor jumps to the tile, then the click reaches the game as
     the button bound to "Mouse Left" (default Confirm = Wii 2) one frame later, so the game
     selects what is under the mouse. Outside the map (no cursor control: menus, dialogs) the
     click is a plain button press.
   - map menus (rK MenuProc: unit commands, map menu): fe10_mouse_menu moves the menu cursor to
     the entry under the mouse (hover) before the click confirms it.
   - camera keys and the pointer at the edge of the window (fe10_mouse_edge, [input] mouse_edge =
     on|off) move the camera target while the cursor stays; the middle button held and moved
     drags the map (a short click of it is its binding's); the wheel zooms (fe10_mouse_zoom)
     between the game's own camera distances and a little beyond, the ground under the pointer
     stays there. The strategy-game controls follow KronoFox's for the Path of Radiance port.
   [input] mouse = on|off switches all of it; off = the old behaviour (click = button only).

   Threads: SDL events on the main thread (fe10_mouse_motion, fe10_mouse_left), everything else
   on the game thread. One mutex. */
#include "fe10/input.h"
#include "fe10/vcall.h"
#include "fe10/mods.h"

#include <aurora/math.hpp>
#include <dolphin/gx.h>
#include <aurora/aurora.h>
#include <dolphin/gx/GXAurora.h>

#include <algorithm>
#ifndef _WIN32
#include <dlfcn.h>
#endif
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

namespace aurora::vi {
Vec2<uint32_t> configured_fb_size() noexcept;
}

extern "C" {
float fn_801146A8(void* map, int x, int y, int corner);   /* tile corner height (rH) */
uint8_t fn_80118098(void* map, signed char x, signed char y); /* tile terrain id; 0xA7 blocks the cursor */
extern uint8_t lbl_803EC898[];                            /* Map: w, h, x0 y0 x1 y1 */
extern uint8_t lbl_803CAB38[];                            /* GameData: cursor target +0x934/+0x938 */
extern uint8_t lbl_803CA870[];                            /* UnitCmdState (rC): action id +0x0C */
extern uint32_t lbl_804CB700;                             /* map state flags (0x80 cursor locked, 0x400 restricted, 0x20 / 0x800 see demo()) */
extern uint8_t lbl_803E7320[];                            /* tile list of the current map selection (rK) */
void fn_80062230(void* gameData, float x, float y);       /* sets the camera target (+0x93C/+0x940) and its height (+0x94C) */
void* fn_8000F470(void);                                  /* map camera: +0x108 its yaw in degrees */
void* fn_8012FCD0(void);                                  /* the map camera's control: see Cam */
void fn_8012F58C(void* cam);                              /* its mode (0..2) from its distance */
void* fn_8013B9A8(void);                                  /* the map */
extern signed char lbl_804CB83A, lbl_804CB83B;            /* its fog's start and end, in tiles */
extern uint8_t lbl_804CB820;                              /* 0: the player's camera, else a scene's */
int fe10_proc_running(uint32_t script);                   /* leave.cpp */
void* fn_800CFCB4(void* list, signed char x, signed char y); /* its entry for a tile, or null */
}

namespace {

std::mutex gM;
bool gEnabled = true, gHover = true, gEdge = true, gLoaded;
const bool gTrace = getenv("FE10_TRACE_MOUSE") != nullptr;

/* main thread: last position, normalised to the content frame (0..1; outside = off the picture) */
float gU = -1, gV = -1;
float gFlatU = -1, gFlatV = -1;   /* the same on the flat screen: the buttons over the game are not bent by the CRT filter */
unsigned gMoveSerial, gUsedSerial;   /* one serial for map and menus: a move is used once */

/* buttons drawn over the game: the pointer on one points at nothing below it */
struct Zone { float x0, y0, x1, y1; int id; } gZone[64];
int gZones, gZoneClick, gZoneDown;
int zoneAt(float u, float v) {
    for (int i = gZones - 1; i >= 0; i--)
        if (u >= gZone[i].x0 && u < gZone[i].x1 && v >= gZone[i].y0 && v < gZone[i].y1) return gZone[i].id;
    return 0;
}

/* game thread */
int gFrame;
int gCamFrame = -1000, gHookFrame = -1000, gMenuFrame = -1000;
float gView[3][4], gProj[7], gVp[6], gFbW = 608, gFbH = 456;
/* the mouse placed the cursor: camera target kept in gCam (x, y, height) */
bool gOwn;
float gCam[3], gLastX, gLastY;
/* camera keys (the arrow keys, input.cpp cameraKeys): they move the camera target over the map in
   the screen's directions while the cursor stays. The view stays there until the cursor changes
   its cell, or until a button is pressed while the cursor is out of the picture: then the game's
   camera glides back to it. */
bool gPanned;               /* gOwn, and the camera keys moved it: no sliding back to the cursor */
bool gByMouse;              /* the mouse was the last to place the cursor: it follows the tile under the
                               resting pointer while the map glides */
float gPanX, gPanY;         /* -1..1, right / up on the picture */
int gFreeFrame = -1000;     /* the player moves the map cursor (free or move target, not target choice) */
int gFollowFrame = -1000;   /* the camera keys moved the view: the pointer is over another tile */

float gEdgeX, gEdgeY;       /* the pointer at the edge of the window, -1..1, right / up */
/* the middle button on the map: Armed until it moves (Drag), is held still (Held: its binding's)
   or is let go (its binding's, for some frames) */
enum { kMidOff, kMidArmed, kMidDrag, kMidHeld } gMid = kMidOff;
float gMidU, gMidV;
int gMidFrame, gMidClick = -1000;
/* a point of the ground that stays under the pointer: while dragging, and for the length of a zoom */
struct { bool on; float x, y, z, u, v; int until; } gAnchor;
/* the game's map camera control (rH fn_8012F640 lets the values follow their targets) */
struct Cam {
    uint32_t view;
    float toYaw, toTilt, toDist;   /* targets: second stick, camera mode button */
    float yaw, tilt, dist;
    int32_t mode;
    uint8_t pad[0x38 - 0x20];
    float at[3];                   /* the point it looks at, follows GameData +0x93C */
    float step(int i) { return fe10_vcall<float>(this, 0x6C, 0x18, i); }   /* distances of the camera mode button, 0..3 */
};

/* click: Pending (waiting for the cursor hook) -> Ready (cursor placed) -> Press (button held) */
enum { kIdle, kPending, kReady, kPress } gClick = kIdle;
bool gPhysDown;
int gClickFrame, gPressFrame;
float gClickU, gClickV;

/* menu gauntlet chase (fe10_mouse_hand / fe10_mouse_pad) */
struct Hand { float x, y; int born; };
Hand gCur[4], gPrev[4];     /* gauntlets drawn in frame gCurFrame / the frame before (2D, 608 x 448) */
int gCurN, gPrevN, gCurFrame = -1000, gPrevFrame = -1000;
Hand gHand;                 /* the active gauntlet */
int gHandFrame = -1000;     /* last frame any gauntlet was drawn */
int gHandsSeen;             /* gauntlets on screen right now */
struct Chase {
    bool on, click, horiz;
    float tx, ty;
    int dir, pressFrame;    /* -1 up/left, 1 down/right, 0 no press out */
    float atPress, last;    /* position along the axis */
    int stillFrame;
} gChase;
float gRow = 0, gCol = 0;   /* learnt row height / column width, 0 = unknown */
/* indexed chase: screens that know their own cells (trade: side x slot) report the cursor
   cell and the cell under the mouse; d-pad presses walk the cursor there */
struct Idx {
    bool on, click;
    int ta, tb, ca, cb, frame;
    int dir, pressFrame, atA, atB;   /* dir 0 up 1 down 2 left 3 right, -1 none */
} gIdx = {false, false, 0, 0, 0, 0, -1000, -1, 0, 0, 0};
int gOptFrame = -1000;
int gEdgeDir = -1, gEdgeFrame = -1000;   /* edge click: screen left/right press */
int gWheelDir = -1, gWheelFrame = -1000; /* wheel notch: screen up/down press */      /* the options list was drawn (rF fn_8018732C) */
int gStepFrame = -1000;     /* a click on an option value: one press right from here */
int gStepDir = 1;           /* that press: 1 = screen right, -1 = screen left */
bool gBlocked;              /* the last press did not move the gauntlet (a number prompt, a
                               dialog over the list): no chase until the gauntlet moves */
Hand gBlockAt;
void handTrace(const char* what) {
    if (gTrace)
        fprintf(stderr, "fe10: mouse hand %s: hand %.0f,%.0f target %.0f,%.0f %s row %.0f col %.0f, %d on screen (frame %d)\n", what,
                gHand.x, gHand.y, gChase.tx, gChase.ty, gChase.horiz ? "horizontal" : "vertical", gRow, gCol, gHandsSeen, gFrame);
}

void load() {
    if (gLoaded) return;
    gLoaded = true;
    gEnabled = fe10_setting_bool("input.mouse", 1) != 0;
    gHover = fe10_setting_bool("input.mouse_hover", 1) != 0;
    gEdge = fe10_setting_bool("input.mouse_edge", 1) != 0;
}
float cursorX() { return *(float*)(lbl_803CAB38 + 0x934); }
float cursorY() { return *(float*)(lbl_803CAB38 + 0x938); }
/* the camera while the player has it; scenes move their own */
Cam* mapCam() { return lbl_804CB820 ? nullptr : (Cam*)fn_8012FCD0(); }
constexpr float kNearest = 0.7f, kFurthest = 1.6f;   /* x the game's own nearest and furthest distance */
float gZoomDist;   /* the player's last choice, and the number of the game's own distance it belongs to */
int gZoomMode;
bool gZoomGame;
constexpr float kTurn = 45.f;   /* one step of turning the camera */
bool gTurned;      /* a scene has turned the camera from the player's direction to the front */
float gTurnedTo;   /* that direction */
/* every frame: an event script that moves the camera (one that only talks or sets something leaves the view alone) */
void sceneCamera() {
    constexpr uint32_t kEventScript = 0x80381B80;   /* rD fn_8009E5B8: there as long as the script runs */
    static bool was;
    static float from[3];
    const float* at = (const float*)(lbl_803CAB38 + 0x93C);
    const bool event = fe10_proc_running(kEventScript);
    Cam* c = mapCam();
    if (event && !was) from[0] = at[0], from[1] = at[1], from[2] = c ? c->toYaw : 0.f;
    was = event;
    if (!event || !c || std::fabs(from[2]) <= kTurn + 1.f) return;
    const bool own = c->toYaw != from[2];   /* the script has turned it itself */
    if (!own && std::fabs(at[0] - from[0]) + std::fabs(at[1] - from[1]) < 2.f) return;
    const float to = fe10_camera_scene(from[2]);
    if (!own) c->toYaw = to;
    if (gTrace) fprintf(stderr, "fe10: camera to the front for a scene (from %.0f%s, frame %d)\n", from[2], own ? ", its own" : "", gFrame);
    from[2] = 0.f;
}
/* the nearest and furthest distance of the game's camera mode button */
void camSteps(Cam* c, float& lo, float& hi) {
    lo = 1e9f, hi = 0.f;
    for (int i = 0; i < 4; i++) {
        const float d = c->step(i);
        lo = std::min(lo, d), hi = std::max(hi, d);
    }
}

/* window position (points) -> content frame, like Aurora's aspect-fit presentation */
void toContent(float x, float y, float winW, float winH, float& u, float& v) {
    uint32_t rw = 0, rh = 0;
    AuroraGetRenderSize(&rw, &rh);
    float ca = rw && rh ? (float)rw / (float)rh : winW / winH;
    float wa = winW / winH;
    float fx = 1, fy = 1;
    if (wa > ca) fx = ca / wa;
    else fy = wa / ca;
    u = (x / winW - (1 - fx) * 0.5f) / fx;
    v = (y / winH - (1 - fy) * 0.5f) / fy;
    gFlatU = u, gFlatV = v;
    aurora_crt_point(&u, &v);
}

/* world -> logical frame buffer pixels; false behind the camera */
bool project(float x, float y, float z, float& sx, float& sy, float& depth) {
    float ex = gView[0][0] * x + gView[0][1] * y + gView[0][2] * z + gView[0][3];
    float ey = gView[1][0] * x + gView[1][1] * y + gView[1][2] * z + gView[1][3];
    float ez = gView[2][0] * x + gView[2][1] * y + gView[2][2] * z + gView[2][3];
    float cx, cy, w;
    if (gProj[0] == 0.f) {   /* perspective */
        cx = gProj[1] * ex + gProj[2] * ez;
        cy = gProj[3] * ey + gProj[4] * ez;
        w = -ez;
        if (w < 1e-4f) return false;
    } else {
        cx = gProj[1] * ex + gProj[2];
        cy = gProj[3] * ey + gProj[4];
        w = 1.f;
    }
    sx = gVp[0] + (cx / w + 1.f) * 0.5f * gVp[2];
    sy = gVp[1] + (1.f - cy / w) * 0.5f * gVp[3];
    depth = -ez;
    return true;
}

float cross(float ax, float ay, float bx, float by, float px, float py) { return (bx - ax) * (py - ay) - (by - ay) * (px - ax); }
bool inTri(float px, float py, const float* a, const float* b, const float* c) {
    float d1 = cross(a[0], a[1], b[0], b[1], px, py);
    float d2 = cross(b[0], b[1], c[0], c[1], px, py);
    float d3 = cross(c[0], c[1], a[0], a[1], px, py);
    bool neg = d1 < 0 || d2 < 0 || d3 < 0, pos = d1 > 0 || d2 > 0 || d3 > 0;
    return !(neg && pos);
}

/* the point of the plane z under content position (u, v): project() backwards; false above the horizon */
bool ground(float u, float v, float z, float& x, float& y) {
    if (gProj[0] != 0.f || gVp[2] == 0.f || gVp[3] == 0.f) return false;
    const float nx = (u * gFbW - gVp[0]) / gVp[2] * 2.f - 1.f, ny = 1.f - (v * gFbH - gVp[1]) / gVp[3] * 2.f;
    float a[2], b[2], c[2];
    for (int i = 0; i < 2; i++) {
        const float p = gProj[1 + 2 * i], q = gProj[2 + 2 * i] + (i ? ny : nx);
        const float *r = gView[i], *f = gView[2];
        a[i] = p * r[0] + q * f[0], b[i] = p * r[1] + q * f[1], c[i] = -(p * (r[2] * z + r[3]) + q * (f[2] * z + f[3]));
    }
    const float det = a[0] * b[1] - a[1] * b[0];
    if (std::fabs(det) < 1e-6f) return false;
    x = (c[0] * b[1] - c[1] * b[0]) / det, y = (a[0] * c[1] - a[1] * c[0]) / det;
    return gView[2][0] * x + gView[2][1] * y + gView[2][2] * z + gView[2][3] < -1e-3f;
}

/* tile under content position (u, v); false when none */
bool pick(float u, float v, int& tx, int& ty) {
    if (u < 0 || u > 1 || v < 0 || v > 1) return false;
    float px = u * gFbW, py = v * gFbH;
    int32_t w = *(int32_t*)lbl_803EC898, h = *(int32_t*)(lbl_803EC898 + 4);
    signed char* b = (signed char*)lbl_803EC898 + 8;   /* x0 y0 x1 y1 */
    int x0 = b[0], y0 = b[1], x1 = b[2], y1 = b[3];
    if (w <= 0 || w > 64 || h <= 0 || h > 64) return false;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > w) x1 = w;
    if (y1 > h) y1 = h;
    float best = 1e30f;
    bool hit = false;
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            float s[4][2], d[4];
            static const int ox[4] = {0, 1, 0, 1}, oy[4] = {0, 0, 1, 1};
            bool ok = true;
            for (int k = 0; k < 4 && ok; k++)
                ok = project((float)(x + ox[k]), (float)(y + oy[k]), fn_801146A8(lbl_803EC898, x, y, k), s[k][0], s[k][1], d[k]);
            if (!ok) continue;
            if (!inTri(px, py, s[0], s[1], s[3]) && !inTri(px, py, s[0], s[3], s[2])) continue;
            float dd = d[0] + d[1] + d[2] + d[3];
            if (dd < best) best = dd, tx = x, ty = y, hit = true;
        }
    return hit;
}

/* keep the ground now at (u, v) under the pointer for `frames` */
bool anchor(float u, float v, int frames) {
    int tx, ty;
    if (gFrame - gCamFrame > 3) return false;
    if (!pick(u, v, tx, ty)) tx = std::clamp((int)cursorX(), 0, 63), ty = std::clamp((int)cursorY(), 0, 63);
    const float z = fn_801146A8(lbl_803EC898, tx, ty, 0);
    float x, y;
    if (!ground(u, v, z, x, y)) return false;
    gAnchor = {true, x, y, z, u, v, gFrame + frames};
    return true;
}
void midButton(bool down, float u, float v) {
    if (down) {
        gMid = kMidArmed, gMidU = u, gMidV = v, gMidFrame = gFrame, gMidClick = -1000;
    } else {
        if (gMid == kMidArmed) gMidClick = gFrame;
        gMid = kMidOff;
    }
}
void midMoved() {
    if (gMid != kMidArmed || std::fabs(gU - gMidU) * 4.f + std::fabs(gV - gMidV) * 3.f <= 0.04f) return;   /* 6 lines of 448 */
    gMid = kMidDrag;
    if (gTrace) fprintf(stderr, "fe10: mouse drags the map from %.3f,%.3f (frame %d)\n", gMidU, gMidV, gFrame);
}

void parseSim(int frame) {
    /* FE10_MOUSE_SIM="F:U,V[:c];..." from frame F the mouse is at content position U,V
       (0..1 of the picture); ":c" also clicks (held 4 frames), ":u"/":d" turns the wheel one notch in
       menus (on the map: FE10_INPUT_SIM "F:Wheel Up"), ":m"/":r" presses / releases the middle button.
       At 0 or 1 the mouse is at the edge of the window */
    static const char* spec = getenv("FE10_MOUSE_SIM");
    static int releaseAt = -1;
    if (!spec) return;
    if (frame == releaseAt) gPhysDown = false, releaseAt = -1;
    for (const char* p = spec; *p;) {
        int f = atoi(p);
        const char* c = strchr(p, ':');
        const char* e = strchr(p, ';');
        if (!e) e = p + strlen(p);
        if (c && c < e && f == frame) {
            float u = 0, v = 0;
            char cl = 0;
            sscanf(c + 1, "%f,%f:%c", &u, &v, &cl);
            gU = gFlatU = u, gV = gFlatV = v;
            gMoveSerial++;
            midMoved();
            gEdgeX = u <= 0.f ? -1.f : u >= 1.f ? 1.f : 0.f, gEdgeY = v <= 0.f ? 1.f : v >= 1.f ? -1.f : 0.f;
            if (cl == 'm' && gFrame - gFreeFrame <= 2) midButton(true, u, v);
            if (cl == 'r') midButton(false, u, v);
            fprintf(stderr, "fe10: mouse sim %.3f,%.3f%s (frame %d)\n", u, v, cl == 'c' ? " click" : "", frame);
            if ((cl == 'u' || cl == 'd') && gEnabled && gFrame - gHookFrame > 2) gWheelDir = cl == 'u' ? 0 : 1, gWheelFrame = gFrame;   /* wheel notch */
            if (const int z = cl == 'c' && gEnabled ? zoneAt(u, v) : 0) {
                gZoneClick = z;
            } else if (cl == 'c' && gEnabled) {
                gPhysDown = true;
                gClick = kPending, gClickFrame = gFrame, gClickU = u, gClickV = v;
                releaseAt = frame + 4;
            }
        }
        p = *e ? e + 1 : e;
    }
}

} // namespace

extern "C" {

/* ---- main thread (input.cpp) ---- */
void fe10_mouse_motion(float x, float y, float winW, float winH) {
    if (winW <= 0 || winH <= 0) return;
    std::lock_guard lk{gM};
    float u, v;
    toContent(x, y, winW, winH, u, v);
    if (u == gU && v == gV) return;
    gU = u, gV = v;
    gMoveSerial++;
    midMoved();
}

/* the pointer is at the edge of the window: right / up, -1..1 (game thread, every frame) */
void fe10_mouse_edge(float x, float y) {
    if (getenv("FE10_MOUSE_SIM")) return;
    std::lock_guard lk{gM};
    gEdgeX = x, gEdgeY = y;
}

/* middle button; 1 = handled here (a drag or a late click, fe10_mouse_middle_held) */
int fe10_mouse_middle(int down, float x, float y, float winW, float winH) {
    std::lock_guard lk{gM};
    load();
    if (!down) {
        const bool own = gMid != kMidOff;
        midButton(false, 0, 0);
        return own;
    }
    if (!gEnabled || gFrame - gFreeFrame > 2 || winW <= 0 || winH <= 0) return 0;
    float u, v;
    toContent(x, y, winW, winH, u, v);
    gU = u, gV = v;
    midButton(true, u, v);
    return 1;
}

/* left button; true = handled here (input.cpp then leaves its own button state alone) */
int fe10_mouse_left(int down, float x, float y, float winW, float winH) {
    std::lock_guard lk{gM};
    load();
    if (!gEnabled) return 0;
    if (down && winW > 0 && winH > 0) {
        float u, v;
        toContent(x, y, winW, winH, u, v);
        if (const int z = zoneAt(gFlatU, gFlatV)) {   /* a button over the game: not the game's click */
            gU = u, gV = v;
            gZoneClick = gZoneDown = z;
            return 1;
        }
        gZoneDown = 0;
        gPhysDown = true;
        gClickU = u, gClickV = v;
        gU = gClickU, gV = gClickV;
        gClick = kPending;
        gClickFrame = gFrame;
    } else {
        gPhysDown = down != 0;
        gZoneDown = 0;
    }
    return 1;
}

void fe10_mouse_zones(const float* r, const int* ids, int n) {
    std::lock_guard lk{gM};
    gZones = std::min(n, 64);
    for (int i = 0; i < gZones; i++) gZone[i] = {r[i * 4], r[i * 4 + 1], r[i * 4 + 2], r[i * 4 + 3], ids[i]};
}
int fe10_mouse_zone_at(void) { std::lock_guard lk{gM}; return gEnabled ? zoneAt(gFlatU, gFlatV) : 0; }
int fe10_mouse_zone_held(void) { std::lock_guard lk{gM}; return gZoneDown; }
int fe10_mouse_zone_click(void) {
    std::lock_guard lk{gM};
    const int z = gZoneClick;
    gZoneClick = 0;
    if (z && gTrace) fprintf(stderr, "fe10: mouse button %d clicked (frame %d)\n", z, gFrame);
    return z;
}
void fe10_mouse_cursor_set(void) {
    std::lock_guard lk{gM};
    gLastX = *(float*)(lbl_803CAB38 + 0x934), gLastY = *(float*)(lbl_803CAB38 + 0x938);
}
int fe10_mouse_map_seen(void) { std::lock_guard lk{gM}; return gFrame - gCamFrame <= 3; }

/* ---- game thread ---- */
void fe10_mouse_frame(void) {
    std::lock_guard lk{gM};
    load();
    gFrame++;
    parseSim(gFrame);
    sceneCamera();
}

/* is "Mouse Left" held as far as the bindings are concerned (fe10_input_port_buttons) */
int fe10_mouse_left_held(void) {
    std::lock_guard lk{gM};
    if (!gEnabled) return 0;
    switch (gClick) {
    case kIdle: return 0;
    case kPending:
        /* nobody places a cursor (menus, dialogs) or the hook missed it: plain click */
        if (gFrame - gHookFrame > 1 && gFrame - gMenuFrame > 1 && gFrame - gHandFrame > 3) {
            /* ... except on the left/right edge of the picture: the page arrows of the status
               screen and other pagers (d-pad left/right) */
            if (gClickU < 0.08f || gClickU > 0.92f) {
                gEdgeDir = gClickU < 0.5f ? 2 : 3, gEdgeFrame = gFrame;
                gClick = kIdle;
                if (gTrace) fprintf(stderr, "fe10: mouse edge click -> %s (frame %d)\n", gEdgeDir == 2 ? "left" : "right", gFrame);
                return 0;
            }
            gClick = kReady;
        }
        else if (gFrame - gClickFrame > 4) gClick = kReady;
        else return 0;
        [[fallthrough]];
    case kReady:
        gClick = kPress, gPressFrame = gFrame;
        gUsedSerial = gMoveSerial;   /* the click position is used up */
        if (gTrace) fprintf(stderr, "fe10: mouse click -> button (frame %d)\n", gFrame);
        return 1;
    case kPress:
        if (!gPhysDown && gFrame - gPressFrame >= 2) { gClick = kIdle; return 0; }
        return 1;
    }
    return 0;
}

/* the middle button for the bindings (game thread): let go without a drag, or held still */
int fe10_mouse_middle_held(void) {
    std::lock_guard lk{gM};
    if (gMid == kMidArmed && gFrame - gMidFrame > 30) gMid = kMidHeld;
    return gMid == kMidHeld || gFrame - gMidClick < 4;
}

/* ---- the menu gauntlet (rO fn_800712E8 / fn_800715B0, used by most 2D menus: base, shops,
   battle preparations, ...). Those menus have no common entry layout, but they all draw the
   gauntlet at the entry they point at. Hover/click "chases" the gauntlet: one d-pad press up or
   down at a time until it points at the row under the mouse (row height learnt from the
   gauntlet's own steps), then a click confirms. ---- */
void fe10_mouse_hand(int x, int y, const float* m) {
    if (x < -500 || y < -500) return;   /* parked off screen (-1000) */
    std::lock_guard lk{gM};
    float X = (float)x, Y = (float)y + 15.f;   /* the middle of the row the gauntlet points at (shop list, base submenu) */
    if (m) {
        float tx = m[0] * X + m[1] * Y + m[3], ty = m[4] * X + m[5] * Y + m[7];
        X = tx, Y = ty;
    }
    if (gCurFrame != gFrame) {
        if (gCurFrame == gFrame - 1) memcpy(gPrev, gCur, sizeof gCur), gPrevN = gCurN, gPrevFrame = gCurFrame;
        gCurN = 0, gCurFrame = gFrame;
    }
    if (gCurN >= 4) return;
    /* the same gauntlet as last frame (it slides a few units per frame): keep its age */
    int born = gFrame;
    for (int i = 0; i < gPrevN; i++)
        if (gPrevFrame >= gFrame - 2 && std::fabs(gPrev[i].x - X) < 40 && std::fabs(gPrev[i].y - Y) < 40) born = gPrev[i].born;
    if (gTrace && born == gFrame) {
#ifdef _WIN32
        void* ra = __builtin_return_address(1);
        fprintf(stderr, "fe10: mouse hand new at %.0f,%.0f (raw %d,%d, frame %d) from %p\n", X, Y, x, y, gFrame, ra);
#else
        Dl_info di{};
        void* ra = __builtin_return_address(1);   /* who drew the gauntlet (fn_800712E8's caller) */
        fprintf(stderr, "fe10: mouse hand new at %.0f,%.0f (raw %d,%d, frame %d) from %s\n", X, Y, x, y, gFrame,
                dladdr(ra, &di) && di.dli_sname ? di.dli_sname : "?");
#endif
    }
    gCur[gCurN++] = {X, Y, born};
    gHandFrame = gFrame;
}

/* the newest gauntlet of the last drawn frame (2D, y = middle of its row); 0 = none */
int fe10_mouse_hand_pos(float* x, float* y) {
    std::lock_guard lk{gM};
    const Hand* hs = gCurFrame < gFrame ? gCur : gPrev;
    int n = gCurFrame < gFrame ? gCurN : gPrevN;
    int hf = gCurFrame < gFrame ? gCurFrame : gPrevFrame;
    if (n == 0 || gFrame - hf > 2) return 0;
    int ai = 0;
    for (int i = 1; i < n; i++)
        if (hs[i].born >= hs[ai].born) ai = i;
    *x = hs[ai].x, *y = hs[ai].y;
    return 1;
}

/* ---- map selections without cursor control (attack/staff/trade target, rescue, ...): the d-pad
   jumps the map cursor between the candidates. A click (or, once a press has moved the cursor
   in this mode, a hover) on a tile presses the d-pad toward it, one press at a time, until the
   cursor is on that tile; then the click confirms. When a press does not move the cursor (a
   talk scene on the map) the click is a plain Confirm. ---- */
}   /* extern "C" */
namespace {
struct Cycle {
    bool on, click, ok;     /* ok: a press moved the cursor in this mode */
    int tx, ty, presses, dir, pressFrame;
    float cx, cy;           /* cursor when the press went out */
} gCyc;
/* A tutorial demonstration runs (rD fn_800A24F8 sets 0x890): its script plays the pad itself
   (TutPadActor, rD fn_800A26B0: 0x20 set, the lock 0x80 cleared, the real pad wiped every frame).
   The mouse does not go through the pad when it places a cursor, so it would move the script's
   cursor and menus: the next scripted press then lands somewhere else and the game can hang.
   Until the demonstration is over nothing is pointed at; a click is the plain button (texts). */
bool demo() {
    if (!(lbl_804CB700 & 0x820)) return false;
    gUsedSerial = gMoveSerial;
    if (gClick == kPending) gClick = kReady, gClickFrame = gFrame;
    gChase.on = gCyc.on = gIdx.on = gOwn = gPanned = gByMouse = false;   /* gOwn: the camera is the script's */
    return true;
}

/* an action of the unit is being made. The battle preparations and the base keep their own command in the
   same byte (0x80..0x87) and leave it there when the chapter starts, until the first menu clears it */
bool action() { return lbl_803CA870[0xC] && lbl_803CA870[0xC] < 0x80; }

uint32_t cycBtn(int dir) {   /* 0 up 1 down 2 left 3 right (screen) -> sideways remote */
    static const uint32_t b[4] = {FE10_BTN_RIGHT, FE10_BTN_LEFT, FE10_BTN_UP, FE10_BTN_DOWN};
    return b[dir & 3];
}
extern "C" uint8_t lbl_80413510[];   /* map cursor work: +0x6D5 cursor model shown */
uint32_t cycle() {
    int tx, ty;
    if (!lbl_80413510[0x6D5] || !action()) {   /* no map cursor or no action picked (talk, scenes): plain clicks */
        if (gClick == kPending) gClick = kReady;
        gCyc.on = gCyc.ok = false;
        return 0;
    }
    if (gClick == kPending) {
        gUsedSerial = gMoveSerial;
        if (!pick(gClickU, gClickV, tx, ty)) {
            gClick = kReady;   /* not on the map: plain click */
            return 0;
        }
        if ((int)cursorX() == tx && (int)cursorY() == ty) {
            gClick = kReady;   /* already there */
            return 0;
        }
        gCyc = {true, true, gCyc.ok, tx, ty, 0, -1, 0, 0, 0};
        gClick = kIdle;
        if (gTrace) fprintf(stderr, "fe10: mouse cycle click to %d,%d from %d,%d (frame %d)\n", tx, ty, (int)cursorX(), (int)cursorY(), gFrame);
    } else if (gHover && gCyc.ok && gMoveSerial != gUsedSerial && !gCyc.click) {
        gUsedSerial = gMoveSerial;
        if (pick(gU, gV, tx, ty) && !((int)cursorX() == tx && (int)cursorY() == ty)) {
            bool ok = gCyc.ok;
            gCyc = {true, false, ok, tx, ty, 0, -1, 0, 0, 0};
        }
    }
    if (!gCyc.on) return 0;
    if (gCyc.dir >= 0) {   /* a press is out */
        if (gFrame - gCyc.pressFrame < 3) return cycBtn(gCyc.dir);
        bool moved = cursorX() != gCyc.cx || cursorY() != gCyc.cy;
        if (!moved && gFrame - gCyc.pressFrame < 15) return 0;
        gCyc.dir = -1;
        if (!moved) {   /* the d-pad does nothing here (talk, a scene) */
            if (gTrace) fprintf(stderr, "fe10: mouse cycle: cursor did not move, %s (frame %d)\n", gCyc.click ? "plain click" : "stop", gFrame);
            /* nothing moved yet in this mode (a talk scene over the map): the click is the button;
               after a press that did move (a target list with one candidate left): nothing */
            if (gCyc.click && !gCyc.ok) gClick = kReady, gClickFrame = gFrame;
            gCyc.on = false;
            return 0;
        }
        gCyc.ok = true;
        if ((int)cursorX() == gCyc.tx && (int)cursorY() == gCyc.ty) {
            if (gTrace) fprintf(stderr, "fe10: mouse cycle: on %d,%d after %d presses (frame %d)\n", gCyc.tx, gCyc.ty, gCyc.presses, gFrame);
            if (gCyc.click) gClick = kReady, gClickFrame = gFrame;
            gCyc.on = false;
            return 0;
        }
        if (gFrame - gCyc.pressFrame > 15) {}   /* moved late: fine */
    }
    if (gCyc.presses >= 12) {   /* not a candidate: give up, swallow the click */
        if (gTrace) fprintf(stderr, "fe10: mouse cycle: %d,%d not reachable (frame %d)\n", gCyc.tx, gCyc.ty, gFrame);
        gCyc.on = false;
        return 0;
    }
    /* the direction of the target on screen, seen from the cursor */
    float sx0, sy0, sx1, sy1, d;
    int cx = (int)cursorX(), cy = (int)cursorY();
    if (cx < 0 || cy < 0 || cx > 63 || cy > 63 ||
        !project(cx + 0.5f, cy + 0.5f, fn_801146A8(lbl_803EC898, cx, cy, 0), sx0, sy0, d) ||
        !project(gCyc.tx + 0.5f, gCyc.ty + 0.5f, fn_801146A8(lbl_803EC898, gCyc.tx, gCyc.ty, 0), sx1, sy1, d)) {
        gCyc.on = false;
        return 0;
    }
    float dx = sx1 - sx0, dy = sy1 - sy0;
    int dir = std::fabs(dy) >= std::fabs(dx) ? (dy < 0 ? 0 : 1) : (dx < 0 ? 2 : 3);
    /* a press that cycles past the target comes back the other way: alternate after 4 */
    if (gCyc.presses >= 4 && (gCyc.presses & 1)) dir ^= 1;
    gCyc.dir = dir;
    gCyc.presses++;
    gCyc.pressFrame = gFrame;
    gCyc.cx = cursorX(), gCyc.cy = cursorY();
    return cycBtn(dir);
}
}   /* namespace */
extern "C" {

/* rI list/grid widget (fn_801E82D4 draw, focused widget only): cell origin x0, y0, cell size
   cw x rh, cols per row, first visible row top, n cells, vis visible rows, all in the 2D space of
   the rJ matrix m60. Returns the cell under the mouse when it moved / was clicked, else -1. */
static int gridAt(int x0, int y0, int cw, int rh, int cols, int top, int n, int vis, const float* m, int* lx);

/* a waiting click in the 2D space of the rJ matrix m (may be null); gM is held */
static bool clickPoint(const float* m, float& X, float& Y) {
    if (!gEnabled || gClick != kPending || demo()) return false;
    X = gClickU * 608.f, Y = gClickV * 448.f;
    if (!m) return true;
    const float det = m[0] * m[5] - m[1] * m[4], dx = X - m[3], dy = Y - m[7];
    if (std::fabs(det) < 1e-6f) return false;
    X = (m[5] * dx - m[1] * dy) / det, Y = (-m[4] * dx + m[0] * dy) / det;
    return true;
}
/* a click in this rectangle: taken, the screen does what it means */
int fe10_mouse_click_at(int x0, int y0, int x1, int y1) {
    std::lock_guard lk{gM};
    float X, Y;
    if (!clickPoint(nullptr, X, Y) || X < x0 || X >= x1 || Y < y0 || Y >= y1) return 0;
    gClick = kIdle;
    return 1;
}

/* The strips of kinds over the item lists (rI fn_802114BC, fn_80204EB4, fn_80205258, fn_801FFCBC): n icons, 20 wide, from the origin
   of their 2D space; left / right change the kind. The list's draw can come first and would drop a click
   beside its rows, so it asks the strip of the last frame. A click walks there, one press at a time. */
static struct { const void* o; float m[12]; int n, sel, frame = -1000, target = -1, left; } gTabs;
static bool tabClick() {
    float X, Y;
    if (gFrame - gTabs.frame > 1 || !clickPoint(gTabs.m, X, Y)) return false;
    const int i = (int)std::floor(X / 20.f);
    if (Y < -2 || Y >= 20 || i < 0 || i >= gTabs.n) return false;
    if (gTrace) fprintf(stderr, "fe10: mouse kind %d -> %d of %d (frame %d)\n", gTabs.sel, i, gTabs.n, gFrame);
    gTabs.target = i, gTabs.left = 2 * gTabs.n, gClick = kIdle;
    return true;
}
void fe10_mouse_tabs(const void* o, int n, int sel, const float* m) {
    std::lock_guard lk{gM};
    if (gTabs.o != o || gFrame - gTabs.frame > 40) gTabs.target = -1;   /* the next kind's list slides in without the strip */
    gTabs.o = o, gTabs.n = n, gTabs.sel = sel, gTabs.frame = gFrame;
    memcpy(gTabs.m, m, sizeof gTabs.m);
    tabClick();
    if (gTabs.target < 0 || gFrame - gStepFrame < 8) return;
    if (gTabs.target == sel || gTabs.left-- <= 0) {
        gTabs.target = -1;
        return;
    }
    gStepFrame = gFrame, gStepDir = gTabs.target < sel ? -1 : 1;
}
int fe10_mouse_grid(const void* o, int x0, int y0, int cw, int rh, int cols, int top, int n, int vis, const float* m) {
    (void)o;
    return gridAt(x0, y0, cw, rh, cols, top, n, vis, m, nullptr);
}
/* lx: x of a click relative to x0 (else -1) */
static int gridAt(int x0, int y0, int cw, int rh, int cols, int top, int n, int vis, const float* m, int* lx) {
    std::lock_guard lk{gM};
    if (lx) *lx = -1;
    gMenuFrame = gFrame;   /* no gauntlet chase over this widget */
    if (!gEnabled || cw <= 0 || rh <= 0 || cols <= 0 || n <= 0 || demo()) return -1;
    bool click = gClick == kPending;
    if (!click && !(gHover && gMoveSerial != gUsedSerial)) return -1;
    gUsedSerial = gMoveSerial;
    float X = (click ? gClickU : gU) * 608.f, Y = (click ? gClickV : gV) * 448.f;
    if (m) {
        float det = m[0] * m[5] - m[1] * m[4];
        if (std::fabs(det) < 1e-6f) return -1;
        float dx = X - m[3], dy = Y - m[7];
        X = (m[5] * dx - m[1] * dy) / det;
        Y = (-m[4] * dx + m[0] * dy) / det;
    }
    /* the gauntlet sits left of the cell: count a little margin there as the cell */
    float fx = (X - x0 + 24.f) / cw, fy = (Y - y0) / rh;
    int col = (int)std::floor(fx), row = (int)std::floor(fy);
    int idx = -1;
    if (fx >= 0 && fy >= 0 && col < cols && (vis <= 0 || row < vis)) idx = (top + row) * cols + col;
    if (idx >= n) idx = -1;
    if (gTrace) fprintf(stderr, "fe10: mouse grid local %.0f,%.0f cell %d (%dx%d at %d,%d, %d cols, top %d, %d cells, %d rows)%s (frame %d)\n", X, Y, idx, cw, rh, x0, y0,
                        cols, top, n, vis, click ? " click" : "", gFrame);
    if (click && idx < 0 && tabClick()) return -1;
    if (click) gClick = idx >= 0 ? kReady : kIdle, gClickFrame = gFrame;   /* beside the cells: nothing */
    if (click && lx) *lx = (int)(X - x0);
    return idx;
}

/* rI grids: the draw finds the cell, the next input step (fn_801E8680) sets it, so the screen
   notices the move like a d-pad step; a grid without that input step gets it from its draw */
static struct { const void* o; int t, frame; } gGridPend;
void fe10_mouse_grid_defer(const void* o, int t) { std::lock_guard lk{gM}; gGridPend = {o, t, gFrame}; }
int fe10_mouse_grid_take(const void* o) {
    std::lock_guard lk{gM};
    if (gGridPend.o != o) return -1;
    gGridPend.o = nullptr;
    return gGridPend.t;
}
int fe10_mouse_grid_stale(const void* o) {
    std::lock_guard lk{gM};
    if (gGridPend.o != o || gFrame - gGridPend.frame < 2) return -1;
    gGridPend.o = nullptr;
    return gGridPend.t;
}

/* lists that know their own rows (direct pointing, no d-pad presses): rows at local y0 + r * rh
   (r = 0 .. vis - 1), x0 .. x0 + w (plus the gauntlet margin left of it), 2D space of the rJ matrix
   m (may be null). Returns the visible row under the mouse when it moved or clicked there, else -1;
   the caller moves its cursor there in the same frame. A click on a row then reaches the game as
   Confirm, a click beside the rows is dropped. */
int fe10_mouse_rows(int x0, int y0, int w, int rh, int vis, const float* m) {
    return gridAt(x0, y0, w, rh, 1, 0, vis, vis, m, nullptr);
}
int fe10_mouse_rows_at(int x0, int y0, int w, int rh, int vis, const float* m, int* lx) {
    return gridAt(x0, y0, w, rh, 1, 0, vis, vis, m, lx);
}
/* the click was on a value (options): one screen-right press instead of Confirm */
void fe10_mouse_step_right(void) {
    std::lock_guard lk{gM};
    gClick = kIdle;
    gStepFrame = gFrame, gStepDir = 1;
}
/* trace line for a game-side hook */
void fe10_mouse_log(const char* what, int a, int b, int c, int d) {
    if (gTrace) fprintf(stderr, "fe10: mouse %s %d %d %d %d (frame %d)\n", what, a, b, c, d, gFrame);
}
/* a click on a left/right arrow: one screen-left (dir < 0) or screen-right press */
void fe10_mouse_step(int dir) {
    std::lock_guard lk{gM};
    gClick = kIdle;
    gStepFrame = gFrame, gStepDir = dir < 0 ? -1 : 1;
}
/* one screen-up (dir < 0) or screen-down press (tabs that only the d-pad switches) */
void fe10_mouse_step_v(int dir) {
    std::lock_guard lk{gM};
    if (gFrame - gStepFrame < 8) return;   /* one press at a time */
    gClick = kIdle;
    gStepFrame = gFrame, gStepDir = dir < 0 ? -2 : 2;
}

void fe10_mouse_option_row(void) {
    std::lock_guard lk{gM};
    gOptFrame = gFrame;
}

/* mouse in the 2D space of a screen (rJ matrix m60, may be null): 1 = it moved (hover), 2 = clicked,
   0 = nothing new. A click is taken (the screen then reports where it went with fe10_mouse_index). */
int fe10_mouse_point(float* x, float* y, const float* m) {
    std::lock_guard lk{gM};
    gMenuFrame = gFrame;
    if (!gEnabled || demo()) return 0;
    bool click = gClick == kPending;
    if (!click && !(gHover && gMoveSerial != gUsedSerial)) return 0;
    gUsedSerial = gMoveSerial;
    float X = (click ? gClickU : gU) * 608.f, Y = (click ? gClickV : gV) * 448.f;
    if (m) {
        float det = m[0] * m[5] - m[1] * m[4];
        if (std::fabs(det) < 1e-6f) return 0;
        float dx = X - m[3], dy = Y - m[7];
        X = (m[5] * dx - m[1] * dy) / det;
        Y = (-m[4] * dx + m[0] * dy) / det;
    }
    *x = X, *y = Y;
    if (click) gClick = kIdle;
    return click ? 2 : 1;
}

/* where the mouse is in that space, whether it moved or not; 0 = not used */
int fe10_mouse_where(float* x, float* y) {
    std::lock_guard lk{gM};
    if (!gEnabled || demo() || gU < 0) return 0;
    gUsedSerial = gMoveSerial;
    *x = gU * 608.f, *y = gV * 448.f;
    return 1;
}

/* main thread: a wheel notch (d > 0 up). Lists, menus, the next unit on the status screen:
   one d-pad step. Not on the map with cursor control (it would move the map cursor). */
void fe10_mouse_wheel(int d) {
    std::lock_guard lk{gM};
    if (!gEnabled || gFrame - gHookFrame <= 2) return;
    gWheelDir = d > 0 ? 0 : 1, gWheelFrame = gFrame;
}

/* a screen placed its cursor at the click itself: the click becomes the button now */
void fe10_mouse_confirm(void) {
    std::lock_guard lk{gM};
    gClick = kReady, gClickFrame = gFrame;
}

/* the screen's cursor cell (ca, cb: column, row) every frame, and when fe10_mouse_point said so
   (mr 1/2) the cell under the mouse (ta < 0: none) */
void fe10_mouse_index(int ca, int cb, int ta, int tb, int mr) {
    std::lock_guard lk{gM};
    gMenuFrame = gFrame;
    gIdx.ca = ca, gIdx.cb = cb, gIdx.frame = gFrame;
    if (!mr) return;
    if (ta < 0) {   /* beside the cells: a click does nothing, a hover stops */
        if (mr == 1 && !gIdx.click) gIdx.on = false;
        return;
    }
    if (gIdx.on && gIdx.click && mr == 1) return;   /* a click walk is out */
    gIdx.on = true, gIdx.click = mr == 2, gIdx.ta = ta, gIdx.tb = tb;
    if (gTrace) fprintf(stderr, "fe10: mouse cell %d,%d -> %d,%d%s (frame %d)\n", ca, cb, ta, tb, mr == 2 ? " click" : "", gFrame);
}

uint32_t idxPad() {
    if (!gIdx.on || gFrame - gIdx.frame > 2) {
        gIdx.on = false;
        return 0;
    }
    if (gIdx.dir >= 0) {
        if (gFrame - gIdx.pressFrame < 3) return cycBtn(gIdx.dir);
        bool moved = gIdx.ca != gIdx.atA || gIdx.cb != gIdx.atB;
        if (!moved && gFrame - gIdx.pressFrame < 15) return 0;
        gIdx.dir = -1;
        if (!moved) {
            if (gTrace) fprintf(stderr, "fe10: mouse cell walk stuck at %d,%d (frame %d)\n", gIdx.ca, gIdx.cb, gFrame);
            gIdx.on = false;
            return 0;
        }
    }
    if (gIdx.ca == gIdx.ta && gIdx.cb == gIdx.tb) {
        if (gIdx.click) gClick = kReady, gClickFrame = gFrame;
        gIdx.on = false;
        return 0;
    }
    gIdx.dir = gIdx.ca != gIdx.ta ? (gIdx.ta < gIdx.ca ? 2 : 3) : (gIdx.tb < gIdx.cb ? 0 : 1);
    gIdx.pressFrame = gFrame, gIdx.atA = gIdx.ca, gIdx.atB = gIdx.cb;
    return cycBtn(gIdx.dir);
}

/* game thread, every KPAD read: d-pad presses of the gauntlet chase (Wii sideways mask) */
uint32_t fe10_mouse_pad(void) {
    std::lock_guard lk{gM};
    if (!gEnabled || demo()) return 0;
    if (gFrame - gEdgeFrame < 3) return cycBtn(gEdgeDir);
    if (gFrame - gWheelFrame < 3) return cycBtn(gWheelDir);
    if (gFrame - gStepFrame < 3)
        return gStepDir == 2 ? FE10_BTN_LEFT : gStepDir == -2 ? FE10_BTN_RIGHT : gStepDir < 0 ? FE10_BTN_UP : FE10_BTN_DOWN;   /* a click on a value: screen right/left, held 3 frames */
    if (gFrame - gIdx.frame <= 2) return idxPad();
    /* the gauntlets of the last complete frame */
    const Hand* hs = gCurFrame < gFrame ? gCur : gPrev;
    int n = gCurFrame < gFrame ? gCurN : gPrevN;
    int hf = gCurFrame < gFrame ? gCurFrame : gPrevFrame;
    bool other = gFrame - gHookFrame <= 1 || gFrame - gMenuFrame <= 1;   /* map cursor / rK menus */
    if (gFrame - hf > 2 || n == 0 || other) {
        if (gChase.on && gChase.click) gClick = kReady;
        gChase.on = false;
        gHandsSeen = 0;
        if (!other && gFrame - gCamFrame <= 3) return cycle();   /* map without cursor control */
        gCyc.on = gCyc.ok = false;
        return 0;
    }
    gCyc.on = gCyc.ok = false;
    gHandsSeen = n;
    /* the active gauntlet: the one the chase follows, else the newest (a dialog over a list) */
    int ai = -1;
    if (gChase.on) {
        float best = 80;
        for (int i = 0; i < n; i++) {
            float d = std::fabs(hs[i].x - gHand.x) + std::fabs(hs[i].y - gHand.y);
            if (d < best) best = d, ai = i;
        }
    }
    if (ai < 0) {
        ai = 0;
        for (int i = 1; i < n; i++)
            if (hs[i].born >= hs[ai].born) ai = i;
    }
    gHand = hs[ai];
    bool newest = true;
    for (int i = 0; i < n; i++)
        if (i != ai && hs[i].born > gHand.born) newest = false;
    /* mouse position in 2D space */
    auto to2d = [&](float u, float v, float& X, float& Y) {
        X = u * gFbW * 608.f / gFbW;
        Y = v * gFbH * 448.f / gFbH;
    };
    auto start = [&](float X, float Y, bool click) -> bool {
        float dy = Y - gHand.y, dx = X - gHand.x;
        float half = (gRow > 0 ? gRow : 24.f) * 0.5f;
        /* a second gauntlet = a choice over a list (Buy | Quit): side by side when the mouse is on
           the gauntlet's line, but beside it */
        bool horiz = n >= 2 && newest && std::fabs(dy) <= std::min(half, 16.f) && (dx > 50 || dx < -20);
        if (!horiz && X < gHand.x - 60) return false;   /* left of a list: not on it */
        gChase = {true, click, horiz, X, Y, 0, 0, 0, 0, 0};
        return true;
    };
    if (gBlocked && (std::fabs(gHand.x - gBlockAt.x) > 0.5f || std::fabs(gHand.y - gBlockAt.y) > 0.5f)) gBlocked = false;
    if (gBlocked) {   /* plain clicks, no presses */
        if (gClick == kPending) gClick = kReady;
        gUsedSerial = gMoveSerial;
        return 0;
    }
    if (gClick == kPending) {
        float X, Y;
        to2d(gClickU, gClickV, X, Y);
        gUsedSerial = gMoveSerial;
        if (gTrace) fprintf(stderr, "fe10: mouse hand click at %.0f,%.0f, %d on screen, active %.0f,%.0f%s (frame %d)\n", X, Y, n, gHand.x, gHand.y, newest ? " newest" : "", gFrame);
        if (!start(X, Y, true)) {   /* not on the list: plain click */
            gClick = kReady;
            return 0;
        }
        gClick = kIdle;   /* the chase gives the click back when it is there */
        handTrace("click");
    } else if (gHover && gMoveSerial != gUsedSerial && !gChase.click) {
        float X, Y;
        to2d(gU, gV, X, Y);
        gUsedSerial = gMoveSerial;
        if (gChase.on && !gChase.horiz) gChase.tx = X, gChase.ty = Y;
        else if (!gChase.on) start(X, Y, false);
    }
    if (!gChase.on) return 0;
    {
        bool hz = gChase.horiz;
        float pos = hz ? gHand.x : gHand.y;
        auto btn = [&](int dir) -> uint32_t {   /* sideways remote: screen up = RIGHT, left = UP */
            return hz ? (dir < 0 ? FE10_BTN_UP : FE10_BTN_DOWN) : (dir < 0 ? FE10_BTN_RIGHT : FE10_BTN_LEFT);
        };
        if (gChase.dir) {   /* a press is out: hold it 3 frames, then wait until the gauntlet stops sliding */
            if (gFrame - gChase.pressFrame < 3) return btn(gChase.dir);
            if (std::fabs(pos - gChase.last) > 0.5f) gChase.last = pos, gChase.stillFrame = gFrame;
            if (gFrame - gChase.stillFrame < 3 && gFrame - gChase.pressFrame < 40) return 0;
            float d = pos - gChase.atPress;
            if (std::fabs(d) < 1.f) {
                handTrace("stuck");   /* end of the list, or the press changed something else */
                gBlocked = true, gBlockAt = gHand;
                if (gChase.click) gClick = kIdle;   /* never confirm an entry the mouse is not on */
                gChase.on = false;
                return 0;
            }
            if ((d > 0) != (gChase.dir > 0)) {
                handTrace("wrapped");
                if (gChase.click) gClick = kIdle;
                gChase.on = false;
                return 0;
            }
            (hz ? gCol : gRow) = std::fabs(d);
            gChase.dir = 0;
        }
        int dir = 0;
        if (hz) {
            float col = gCol > 0 ? gCol : 80.f;   /* the gauntlet sits left of its option */
            if (gChase.tx < gHand.x - 20) dir = -1;
            else if (gChase.tx >= gHand.x + col - 20) dir = 1;
        } else {
            float d = gChase.ty - gHand.y, half = (gRow > 0 ? gRow : 24.f) * 0.5f;
            if (std::fabs(d) > half) dir = d < 0 ? -1 : 1;
        }
        if (!dir) {
            handTrace("there");
            if (gChase.click && gFrame - gOptFrame <= 3 && gChase.tx > 250.f) {
                gStepFrame = gFrame, gStepDir = 1;   /* options: a click on the values = next value */
                gChase.on = false;
                return 0;
            }
            if (gChase.click) gClick = kReady, gClickFrame = gFrame;
            gChase.on = false;
            return 0;
        }
        gChase.dir = dir;
        gChase.pressFrame = gChase.stillFrame = gFrame;
        gChase.atPress = gChase.last = pos;
        return btn(dir);
    }
}

/* rK fn_800CFEC0 (map selection) runs the cursor update between fe10_mouse_select(1) and (0) */
static bool gSelect;
void fe10_mouse_select(int on) { std::lock_guard lk{gM}; gSelect = on != 0; }

/* bmlineup.cpp: a map position as a fraction of the picture (camera of the last drawn map) */
bool fe10_mouse_project(float x, float y, float z, float* u, float* v) {
    std::lock_guard lk{gM};
    float sx, sy, d;
    if (gCamFrame < 0 || !gFbW || !gFbH || !project(x, y, z, sx, sy, d)) return false;
    *u = sx / gFbW, *v = sy / gFbH;
    return true;
}

/* rL fn_8013F3D8 (map tile pass, while the map camera is current) */
void fe10_mouse_map_drawn(const float* view) {
    std::lock_guard lk{gM};
    memcpy(gView, view, sizeof gView);
    GXGetProjectionv(gProj);
    GXGetViewportv(gVp);
    auto fb = aurora::vi::configured_fb_size();
    if (fb.x && fb.y) gFbW = (float)fb.x, gFbH = (float)fb.y;
    if (gTrace && gCamFrame < 0)
        fprintf(stderr, "fe10: mouse map camera: vp %.0f,%.0f %.0fx%.0f fb %.0fx%.0f proj %s\n", gVp[0], gVp[1], gVp[2], gVp[3],
                gFbW, gFbH, gProj[0] == 0.f ? "perspective" : "ortho");
    gCamFrame = gFrame;
    if (gTrace && gFrame % 20 == 0) {   /* where the cursor tile lands on the picture, the camera target */
        float cx = *(float*)(lbl_803CAB38 + 0x934), cy = *(float*)(lbl_803CAB38 + 0x938), sx, sy, d;
        int ix = (int)cx, iy = (int)cy;
        if (ix >= 0 && iy >= 0 && ix < 64 && iy < 64 &&
            project(ix + 0.5f, iy + 0.5f, (fn_801146A8(lbl_803EC898, ix, iy, 0) + fn_801146A8(lbl_803EC898, ix, iy, 3)) * 0.5f, sx, sy, d))
            fprintf(stderr, "fe10: mouse frame %d cursor %d,%d at content %.3f,%.3f camera %.2f,%.2f flags %#x hook %d cmd %02x %02x %02x %02x yaw %.1f scene %d\n", gFrame, ix, iy, sx / gFbW, sy / gFbH, *(float*)(lbl_803CAB38 + 0x93C), *(float*)(lbl_803CAB38 + 0x940), lbl_804CB700, gFrame - gHookFrame, lbl_803CA870[0xC], lbl_803CA870[0xD], lbl_803CA870[0xE], lbl_803CA870[0xF],
                    *(const float*)((const uint8_t*)fn_8000F470() + 0x108), lbl_804CB820);
    }
}

/* rH fn_80131DE4 (map cursor, cursor under player control): new cursor target in *x, *y (tile
   centre) or 0 */
int fe10_mouse_cursor(float cx, float cy, float* x, float* y) {
    std::lock_guard lk{gM};
    if (gPanned && gFrame - gHookFrame > 1) {   /* back from a menu, a battle, the enemy's phase */
        const float* t = (const float*)(lbl_803CAB38 + 0x93C);
        if (std::fabs(t[0] - gCam[0]) + std::fabs(t[1] - gCam[1]) > 0.01f) gOwn = gPanned = false;   /* the game moved the camera */
    }
    gHookFrame = gFrame;
    /* d-pad / stick moved it: the game's camera again (after the camera keys the game may still be
       centring the cursor in its cell) */
    const bool cell = (int)cx != (int)gLastX || (int)cy != (int)gLastY;
    if (gPanned || !gOwn ? cell : cx != gLastX || cy != gLastY) gByMouse = gOwn = gPanned = false;
    const bool target = gSelect || ((lbl_804CB700 & 0x400) && action());
    const bool script = demo();
    if (!target && !script) gFreeFrame = gFrame;
    if (Cam* c = mapCam(); c && gTurned && !script && !fe10_proc_running(0x80381B80)) {
        if (gTrace) fprintf(stderr, "fe10: camera back to the player's %.0f (frame %d)\n", gTurnedTo, gFrame);
        c->toYaw = gTurnedTo, gTurned = false;
    }
    static float camWas[3];
    if (const Cam* c = mapCam();
        c && std::fabs(c->toYaw - camWas[0]) + std::fabs(c->toTilt - camWas[1]) + std::fabs(c->toDist - camWas[2]) > 0.05f) {
        camWas[0] = c->toYaw, camWas[1] = c->toTilt, camWas[2] = c->toDist;   /* turned, tilted, zoomed */
        gFollowFrame = gFrame;
    }
    if (gByMouse && gFrame - gFollowFrame <= 60) gMoveSerial++;   /* the map slides under the pointer (the camera eases out for about a second) */
    if (!gEnabled || gFrame - gCamFrame > 3 || script) return 0;
    int tx, ty;
    if (gClick == kPending) {
        gClick = kReady, gClickFrame = gFrame;
        gUsedSerial = gMoveSerial;
        if (!pick(gClickU, gClickV, tx, ty) || fn_80118098(lbl_803EC898, (signed char)tx, (signed char)ty) == 0xA7) {
            gClick = kIdle;   /* off the map: swallow the click */
            if (gTrace) fprintf(stderr, "fe10: mouse click off the map, ignored (frame %d)\n", gFrame);
            return 0;
        }
    } else if (gHover && gMoveSerial != gUsedSerial) {
        gUsedSerial = gMoveSerial;
        if (zoneAt(gFlatU, gFlatV) || !pick(gU, gV, tx, ty)) return 0;
    } else {
        return 0;
    }
    if (fn_80118098(lbl_803EC898, (signed char)tx, (signed char)ty) == 0xA7) return 0;
    /* a map selection (rK fn_800CFEC0: attack / staff / trade / rescue / drop target, ...): only the
       tiles in its list lbl_803E7320 */
    if (gSelect && !fn_800CFCB4(lbl_803E7320, (signed char)tx, (signed char)ty)) {
        if (gTrace) fprintf(stderr, "fe10: mouse selection: %d,%d is not a choice (frame %d)\n", tx, ty, gFrame);
        if (gClick == kReady && gClickFrame == gFrame) gClick = kIdle;   /* a click there does nothing */
        return 0;
    }
    /* choosing a target (an action picked, UnitCmdState +0x0C; range shown, flag 0x400): only
       tiles with a unit (map unit layer +0x0D), the game's d-pad jumps between those too */
    if (!gSelect && (lbl_804CB700 & 0x400) && action() && !lbl_803EC898[0x0D + tx + ty * 64]) {
        if (gTrace) fprintf(stderr, "fe10: mouse target mode: no unit on %d,%d (frame %d)\n", tx, ty, gFrame);
        if (gClick == kReady && gClickFrame == gFrame) gClick = kIdle;   /* a click there does nothing */
        return 0;
    }
    if ((int)cx == tx && (int)cy == ty) {
        if (!gOwn) gLastX = cx, gLastY = cy;
        gByMouse = true;
        return 0;
    }
    if (gTrace) fprintf(stderr, "fe10: mouse cursor %d,%d -> %d,%d flags %#x (frame %d)\n", (int)cx, (int)cy, tx, ty, lbl_804CB700, gFrame);
    *x = tx + 0.5f;
    *y = ty + 0.5f;
    if (!gOwn) {   /* keep the camera where it is (the game centres it on the cursor) */
        memcpy(gCam, lbl_803CAB38 + 0x93C, 8);
        memcpy(gCam + 2, lbl_803CAB38 + 0x94C, 4);
        gOwn = true;
    }
    gLastX = *x, gLastY = *y;
    gByMouse = true, gPanned = false;
    return 1;
}

/* end of rH fn_80131DE4: while the mouse placed the cursor, the camera target (GameData
   +0x93C/+0x940, height +0x94C; rH fn_8012FCD8 follows it) stays put; only when the cursor gets
   close to the edge of the picture it slides toward the cursor (edge scrolling). The camera keys
   move it here. held = the game's pad bits held now */
void fe10_mouse_cursor_after(int held) {
    std::lock_guard lk{gM};
    const bool free = gFreeFrame == gFrame, drag = free && gMid == kMidDrag;
    const float px = std::clamp(gPanX + (gEnabled && gEdge ? gEdgeX : 0.f), -1.f, 1.f);
    const float py = std::clamp(gPanY + (gEnabled && gEdge ? gEdgeY : 0.f), -1.f, 1.f);
    const bool keys = free && (px != 0 || py != 0);
    Cam* cam = mapCam();
    constexpr int kDrag = 2000000;   /* frames: until the button is let go */
    if (drag && !(gAnchor.on && gAnchor.until > gFrame + kDrag / 2) && !anchor(gMidU, gMidV, kDrag)) gMid = kMidOff;
    if (gAnchor.on && (keys || !free || (gMid == kMidDrag ? false : gFrame > gAnchor.until || gU != gAnchor.u || gV != gAnchor.v)))
        gAnchor.on = false;
    const bool pan = keys || gAnchor.on;
    if (!gOwn && !pan) return;
    float* tgt = (float*)(lbl_803CAB38 + 0x93C);
    float cx = *(float*)(lbl_803CAB38 + 0x944), cy = *(float*)(lbl_803CAB38 + 0x948);
    if (pan) {
        if (!gOwn) {
            gCam[0] = tgt[0], gCam[1] = tgt[1], gCam[2] = tgt[4];
            gLastX = cursorX(), gLastY = cursorY();
            gOwn = true;
        }
        if (!gPanned && gTrace) fprintf(stderr, "fe10: camera keys from %.1f,%.1f (frame %d)\n", gCam[0], gCam[1], gFrame);
        gPanned = true;
        gFollowFrame = gFrame;
        float gx, gy;
        if (keys) {
            /* as fast on the picture as the stick moves the cursor, turned with the camera as rH fn_80131DE4 does */
            const float yaw = -*(const float*)((const uint8_t*)fn_8000F470() + 0x108) * 0.017453292f;
            const char* sp = fe10_setting("input.camera_speed", "fast");
            const float speed = !strcmp(sp, "slow") ? 0.6f : !strcmp(sp, "normal") ? 1.f : 1.6f;
            float lo = 0.f, hi = 0.f;
            if (cam) camSteps(cam, lo, hi);
            const float far = lo > 0.f ? std::clamp(cam->dist / lo, 0.7f, 4.f) : 1.f;
            const float k = speed * far * 0.22f / std::max(1.f, std::sqrt(px * px + py * py));
            gCam[0] += k * (std::cos(yaw) * px - std::sin(yaw) * py);
            gCam[1] -= k * (std::sin(yaw) * px + std::cos(yaw) * py);
        } else if (cam && gFrame - gCamFrame <= 3 && ground(gU, gV, gAnchor.z, gx, gy)) {
            gCam[0] = cam->at[0] + std::clamp(gAnchor.x - gx, -4.f, 4.f);
            gCam[1] = cam->at[1] + std::clamp(gAnchor.y - gy, -4.f, 4.f);
        }
        const signed char* b = (const signed char*)lbl_803EC898 + 8;   /* x0 y0 x1 y1 */
        gCam[0] = std::clamp(gCam[0], (float)b[0], std::max((float)b[0], b[2] - 0.01f));
        gCam[1] = std::clamp(gCam[1], (float)b[1], std::max((float)b[1], b[3] - 0.01f));
        fn_80062230(lbl_803CAB38, gCam[0], gCam[1]);
        gCam[2] = tgt[4];
        if (!keys && cam) cam->at[0] = gCam[0], cam->at[1] = gCam[1];   /* in the hand: no gliding */
    }
    float sx, sy, d;
    bool seen = false;   /* the cursor is on the picture */
    int ix = (int)cx, iy = (int)cy;
    if (gFrame - gCamFrame <= 3 && ix >= 0 && iy >= 0 && ix < 64 && iy < 64 &&
        project(cx, cy, fn_801146A8(lbl_803EC898, ix, iy, 0), sx, sy, d)) {
        float u = sx / gFbW, v = sy / gFbH;
        seen = u >= 0 && u <= 1 && v >= 0 && v <= 1;
        const float k = gPanned || gEdge ? 0.f : 0.12f;   /* tiles per frame; with edge scrolling the pointer does it */
        float dx = cx - gCam[0], dy = cy - gCam[1];
        if ((u < 0.12f && dx < 0) || (u > 0.88f && dx > 0)) gCam[0] += dx < -k ? -k : dx > k ? k : dx;
        if ((v < 0.18f && dy < 0) || (v > 0.82f && dy > 0)) gCam[1] += dy < -k ? -k : dy > k ? k : dy;
    }
    if (gPanned && !pan && !seen && (held & ~0xF)) {   /* a button for a cursor out of sight: back to it */
        if (gTrace) fprintf(stderr, "fe10: camera back to the cursor (frame %d)\n", gFrame);
        gOwn = gPanned = gByMouse = false;
        return;
    }
    tgt[0] = gCam[0];
    tgt[1] = gCam[1];
    tgt[4] = gCam[2];
}

/* input.cpp: the camera keys, every pad read */
void fe10_mouse_pan(float x, float y) { std::lock_guard lk{gM}; gPanX = x, gPanY = y; }
/* the map camera nearer (d < 0) or further away; 1 = one notch of the wheel. The game's own
   distances (camera mode button) are eight notches apart */
void fe10_mouse_zoom(float d) {
    std::lock_guard lk{gM};
    Cam* c = mapCam();
    if (!c || d == 0 || gFrame - gHookFrame > 3) return;
    float lo, hi;
    camSteps(c, lo, hi);
    if (!(lo > 0.f) || hi <= lo) return;
    const float to = std::clamp(c->toDist + d * (hi - lo) / 8.f, lo * kNearest, hi * kFurthest);
    if (to == c->toDist) return;
    if (gTrace) fprintf(stderr, "fe10: zoom %.2f -> %.2f (own steps %.2f..%.2f, frame %d)\n", c->toDist, to, lo, hi, gFrame);
    c->toDist = to;
    fn_8012F58C(c);   /* where the camera mode button goes on from */
    gZoomDist = to, gZoomMode = c->mode;
    if (gByMouse && gMid != kMidDrag) {
        if (gAnchor.on) gAnchor.until = gFrame + 40;
        else anchor(gU, gV, 40);
    }
}
/* rH fn_80131628 / fn_80131828, the camera mode button: the next distance further away, after the last the nearest.
   The game's own ones, one nearer than those and one further away: as far as the wheel goes */
void fe10_zoom_step(void* cam) {
    std::lock_guard lk{gM};
    Cam* c = (Cam*)cam;
    float lo, hi;
    camSteps(c, lo, hi);
    const float all[6] = {lo * kNearest, c->step(0), c->step(1), c->step(2), c->step(3), hi * kFurthest};
    float to = 1e9f;
    for (float d : all)
        if (d > c->toDist + 0.5f) to = std::min(to, d);
    if (to > 1e8f) to = all[0];
    if (gTrace) fprintf(stderr, "fe10: zoom step %.2f -> %.2f (own %.2f %.2f %.2f %.2f, frame %d)\n", c->toDist, to, all[1], all[2], all[3], all[4], gFrame);
    c->toDist = to;
    fn_8012F58C(c);
    gZoomDist = to, gZoomMode = c->mode;
}
/* rH fn_80131828, turning the map camera: on by 45 degrees in either direction, all the way round (the game has only
   the three from the front). Held, it goes on turning. The target stays within -180..180, the camera's own value
   goes along, so that it never turns back the long way */
void fe10_camera_turn(void* cam, int press, int held) {
    static int way, frames;
    Cam* c = (Cam*)cam;
    if (press || held != way) way = held, frames = 0;
    else if (held && ++frames >= 30) frames = 15, press = held;
    if (!press) return;
    const float at = c->toYaw / kTurn;   /* a scene may leave any direction */
    c->toYaw = (press > 0 ? std::floor(at + 0.01f) + 1.f : std::ceil(at - 0.01f) - 1.f) * kTurn;
    if (c->toYaw > 180.f) c->toYaw -= 360.f, c->yaw -= 360.f;
    else if (c->toYaw <= -180.f) c->toYaw += 360.f, c->yaw += 360.f;
    if (gTrace) fprintf(stderr, "fe10: camera turn %.0f (from %.1f, frame %d)\n", c->toYaw, c->yaw, gFrame);
}
/* the d-pad moves along the map's squares: up is the map's direction that goes up on the picture. The game's own three
   directions keep the map's north, as they always did; half way between two squares' directions the one nearer to it */
uint32_t fe10_camera_pad(uint32_t d) {
    enum { LEFT = 1, RIGHT = 2, DOWN = 4, UP = 8 };
    const Cam* c = mapCam();
    if (!c || !(d & 0xF)) return d & 0xF;
    const float yaw = std::remainder(c->toYaw, 360.f);
    int q = (int)std::ceil((std::fabs(yaw) - 45.01f) / 90.f);
    if (q <= 0) return d & 0xF;
    if (yaw < 0.f) q = 4 - q;
    for (; q > 0; q--)
        d = (d & UP ? RIGHT : 0) | (d & RIGHT ? DOWN : 0) | (d & DOWN ? LEFT : 0) | (d & LEFT ? UP : 0);
    return d;
}
/* Scenes are made for the game's three directions. Where one shows something, the camera goes back to the front first if
   the player looks from further round, and the player's direction comes back with the map cursor.
   rH fn_8013067C: a scene with its own camera begins, where the player's is turned to */
float fe10_camera_scene(float yaw) {
    if (std::fabs(yaw) <= kTurn + 1.f) return yaw;
    if (!gTurned) gTurned = true, gTurnedTo = yaw;
    return 0.f;
}
/* rH fn_80130468: it ends, the map's camera goes on from where it was */
float fe10_camera_scene_end(float yaw) { return std::clamp(std::remainder(yaw, 360.f), -kTurn, kTurn); }
/* lids.cpp: the map is being shown from a direction that the game itself does not have */
int fe10_camera_behind(void) {
    static int frame = -1, behind;
    if (frame != gFrame) {
        const Cam* c = mapCam();
        frame = gFrame, behind = c && std::fabs(std::remainder(c->yaw, 360.f)) > kTurn + 1.f && !fe10_proc_running(0x8038224C);   /* the 3D battle scene */
    }
    return behind;
}
/* over a rewind */
void fe10_camera_get(float* yaw, float* tilt) {
    const Cam* c = mapCam();
    *yaw = c ? c->toYaw : 1e9f, *tilt = c ? c->toTilt : 0.f;
}
void fe10_camera_put(float yaw, float tilt) {
    Cam* c = mapCam();
    if (!c || yaw > 1e8f) return;
    c->toYaw = c->yaw = yaw, c->toTilt = c->tilt = tilt;
}
/* rA fn_800109B8: how much further away the fog of the map begins, in world units. It is measured from the camera and
   set up for the game's own distances: from further away the whole map would darken in it */
float fe10_zoom_fog(const void* fog) {
    const float* range = (const float*)fog + 1;   /* start, end */
    const uint8_t* map = (const uint8_t*)fn_8013B9A8();
    Cam* c = mapCam();
    if (!map || !c) return 0.f;
    const float tile = 5.f * *(const float*)(map + 0xD0);
    if (range[0] != lbl_804CB83A * tile || range[1] != lbl_804CB83B * tile) return 0.f;   /* not the map's fog */
    float lo, hi;
    camSteps(c, lo, hi);
    return std::max(c->dist - hi, 0.f) * tile;
}
/* over a rewind */
float fe10_zoom_get(void) {
    Cam* c = mapCam();
    return c ? c->toDist : 0.f;
}
void fe10_zoom_put(float dist) {
    Cam* c = mapCam();
    if (!c || dist <= 0.f) return;
    c->toDist = c->dist = dist;
    fn_8012F58C(c);
}
/* the close view of an animation: the next one is the game's own distance */
void fe10_zoom_game(void) { gZoomGame = true; }
/* the player's choice ends: a new chapter, a restart, a loaded checkpoint. Openings are made for the map's own distance */
void fe10_zoom_forget(void) { gZoomDist = 0.f, gTurned = false; }
/* rL fn_80134B80: a map gets its distance, a new one as well as the same one after a 3D battle */
void fe10_zoom_map(void) {
    static int chapter;
    if (chapter != lbl_803CAB38[0x10]) fe10_zoom_forget();
    chapter = lbl_803CAB38[0x10];
}
/* rH fn_8012F5CC puts one of the game's own distances back by its number, all that fights on the map, the enemy phase
   and battle saves keep of it: where the player has zoomed within that one, it is the player's again */
float fe10_zoom_own(int mode, float dist) {
    if (gZoomGame) return gZoomGame = false, dist;
    return gZoomDist > 0.f && gZoomMode == mode ? gZoomDist : dist;
}
/* the map cursor is there, free or choosing a target: the camera can be zoomed */
int fe10_mouse_map_shown(void) { std::lock_guard lk{gM}; return gFrame - gHookFrame <= 3 && !demo(); }
/* the player is moving the map cursor: the camera keys are the camera's */
int fe10_mouse_map_free(void) { std::lock_guard lk{gM}; return gFrame - gFreeFrame <= 3; }

/* rK menus (fn_800D4FAC, every frame while a menu is active): the menu's position x, y (top
   left, 2D space 608 x 448 = rJ fn_8007EA48 ortho inside the GX viewport; these menus are
   placed in frame buffer coordinates also in 16:9, checked on the unit command and map menu)
   -> mouse in menu coordinates.
   1 = the mouse moved (hover), 2 = clicked, 0 = nothing new */
int fe10_mouse_menu_local(int x, int y, float* lx, float* ly) {
    std::lock_guard lk{gM};
    gMenuFrame = gFrame;
    if (!gEnabled || demo()) return 0;
    bool click = gClick == kPending;
    if (!click && (!(gHover && gMoveSerial != gUsedSerial) || zoneAt(gFlatU, gFlatV))) return 0;
    gUsedSerial = gMoveSerial;
    float u = click ? gClickU : gU, v = click ? gClickV : gV;
    if (click) gClick = kReady;
    float vpX = 0, vpY = 0, vpW = 608, vpH = 448;
    if (gCamFrame > -1000 && gVp[2] > 0 && gVp[3] > 0) vpX = gVp[0], vpY = gVp[1], vpW = gVp[2], vpH = gVp[3];
    float X = (u * gFbW - vpX) * 608.f / vpW;
    float Y = (v * gFbH - vpY) * 448.f / vpH;
    *lx = X - x;
    *ly = Y - y;
    if (gTrace) fprintf(stderr, "fe10: mouse menu at %d,%d local %.0f,%.0f%s (frame %d)\n", x, y, *lx, *ly, click ? " click" : "", gFrame);
    return click ? 2 : 1;
}
void fe10_mouse_menu_entry(int i, int x, int y, int rowH, int w, int hit) {
    if (gTrace) fprintf(stderr, "fe10: mouse menu entry %d at %d,%d (row %d, width %d)%s\n", i, x, y, rowH, w, hit ? " <- mouse" : "");
}
/* rI fn_801DF814 drew the cursor of a menu whose labels are centred on the entry x (Yes / No) */
static int gCentredFrame = -1000;
void fe10_mouse_menu_centered(void) { std::lock_guard lk{gM}; gCentredFrame = gFrame; }
int fe10_mouse_menu_is_centered(void) { std::lock_guard lk{gM}; return gFrame - gCentredFrame <= 2; }

/* a screen with its own pointing is up but has nothing under the mouse this frame (an unfocused
   list under a prompt): no gauntlet chase, clicks are plain buttons */
void fe10_mouse_other(void) { std::lock_guard lk{gM}; gMenuFrame = gFrame; }

/* a click in a menu hit no entry: swallow it */
void fe10_mouse_menu_miss(void) {
    std::lock_guard lk{gM};
    if (gClick == kReady) gClick = kIdle;
}

/* mod menu page "Controls" */
int fe10_mouse_enabled(void) { std::lock_guard lk{gM}; load(); return gEnabled; }
int fe10_mouse_hover(void) { std::lock_guard lk{gM}; load(); return gHover; }
int fe10_mouse_edge_on(void) { std::lock_guard lk{gM}; load(); return gEdge; }
void fe10_mouse_edge_set(int on) {
    std::lock_guard lk{gM};
    load();
    gEdge = on != 0;
    fe10_setting_set("input.mouse_edge", gEdge ? "on" : "off");
    fe10_settings_save();
}
void fe10_mouse_set(int enabled, int hover) {
    std::lock_guard lk{gM};
    load();
    gEnabled = enabled != 0, gHover = hover != 0;
    fe10_setting_set("input.mouse", gEnabled ? "on" : "off");
    fe10_setting_set("input.mouse_hover", gHover ? "on" : "off");
    fe10_settings_save();
    if (!gEnabled) gClick = kIdle;
}

} // extern "C"
