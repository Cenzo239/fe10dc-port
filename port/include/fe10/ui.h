/* fe10/ui.h: drawing over the game with its own art (gamemenu.cpp), and what is made of it: the buttons
   for the mouse (hud.cpp) and the commands beside a selected unit (unitmenu.cpp). Game thread. C++
   Picture units: the picture is width() x 448 (4:3: 597, 16:9: 796). */
#ifndef FE10_UI_H
#define FE10_UI_H

#include <cstdint>
#include <string>

namespace fe10ui {
constexpr uint32_t rgba(int r, int g, int b, int a = 255) { return (uint32_t)a << 24 | (uint32_t)b << 16 | (uint32_t)g << 8 | (uint32_t)r; }
constexpr uint32_t kWhite = rgba(255, 255, 255), kGold = rgba(246, 226, 160), kGrey = rgba(150, 146, 150);
constexpr float kH = 448;

bool begin();   /* false: nothing can be drawn now */
float width();
float lineH(float sc);
float textW(const std::string& s, float sc);
void text(float x, float y, float sc, const std::string& s, uint32_t col);
void rect(float x0, float y0, float x1, float y1, uint32_t col, float round = 0);
void line(float x0, float y0, float x1, float y1, float thick, uint32_t col);
void border(float x0, float y0, float x1, float y1, uint32_t col, float round, float thick);
void bar(float x0, float y0, float x1, float y1, uint32_t col);         /* the highlight of a chosen row */
void window(float x0, float y0, float x1, float y1, float sc);          /* the map menu's; its line is 20 * sc inside */
float key(int action, float x, float y, float h, bool draw, int with = -1);   /* the key or button bound to it (a stick: both ways), of the device used last; its width, 0 without one */
void sound(const char* name);                                           /* SFX_SYS_... */
}  // namespace fe10ui

/* a button of the screen drawn now: registers its place, says whether it was clicked (hud.cpp) */
bool fe10_hud_zone(int id, float x0, float y0, float x1, float y1);

extern "C" {
void fe10_hud_frame(int drawUi);              /* hud.cpp: every frame (mods.cpp) */
int fe10_hud_no_help(void);                   /* a help bar of the game is about to be drawn; 1: not now */
const char* fe10_hud_help(const char* s, const char** second, float* scale, int room);   /* its text, with the port's buttons */

/* unitmenu.cpp */
void fe10_unitmenu_frame(void);               /* every frame */
int fe10_unitmenu_now(void);                  /* ... their number */
void fe10_squares_frame(void);                /* forecast.cpp */
void fe10_unitmenu_draw(int over, int click); /* the button (id) under the pointer / clicked */
void fe10_unitmenu_paint(void);               /* rF fn_801912E0: the list, drawn by the game */
int fe10_unitmenu_shown(void);
int fe10_unitmenu_window(void);               /* a menu window of the game is there */
int fe10_unitmenu_moving(void);               /* a unit chooses where to go */
void fe10_unitmenu_look(void);                /* ... the cursor back on it */
void fe10_map_menu_end(void);                 /* the next map menu chooses End itself */

/* game hooks (#if TARGET_PC in src/) */
int fe10_unit_move_tick(void* proc);          /* rC2 fn_80052FC8, every frame of choosing where to go; 1 = done here */
void* fe10_unit_switch(void);                 /* rC2 fn_80052B64: a unit to select next, or null */
void fe10_menu_opened(void* menu);            /* rK fn_800D5448 */
void fe10_menu_drawn(void* menu);             /* rK fn_800D45A8, before it is drawn */
int fe10_unit_auto(void);                     /* rC2 fn_80053298: the menu about to open does so, without a sound */
int fe10_menu_skips(void* menu);              /* rK fn_800D5448: it acts by itself, without a sound */
int fe10_menu_auto(void* menu);               /* rK fn_800D4FAC: 1 choose the entry the cursor is on, 2 go back */
void* fe10_unit_target(void* list, void* first); /* rK fn_800D042C: the entry the target choice starts on */
int fe10_unit_command(int x, int y, int tx, int ty, int enemy);   /* the menu entry that works on (tx, ty) for the selected unit on (x, y): Attack, or one for things; -1 none */
void fe10_unit_aim(int entry, int tx, int ty);   /* the next unit menu chooses it, the target choice starts there */

/* directmove.cpp, the unit walks at once */
int fe10_direct_follow(void);                 /* rC2 fn_80052834: 0 the game's cursor and arrow, 1 neither, 2 the cursor only */
int fe10_direct_input(void);                  /* rC2 fn_80052FC8: 0 the game's, 1 done, 2 go on as after Confirm */
int fe10_direct_walked(const void* unit);     /* rC2 fn_8005386C */
int fe10_direct_arrive(void* unit, void* proc);
void fe10_direct_cancel(void* unit);          /* rC2 fn_800539F8 */
void fe10_direct_forget(void);                /* no unit is selected */

/* forecast.cpp, the weapon choice in the battle forecast */
void fe10_forecast_draw(int over, int click); /* hud.cpp, every frame */
void fe10_forecast_menu(void* menu);          /* rK fn_800D5448 */
int fe10_forecast_skips(void* menu);          /* rK fn_800D5448: it acts by itself, without a sound */
int fe10_forecast_auto(void* menu);           /* rK fn_800D4FAC: 1 choose the entry the cursor is on, 2 go back */
void fe10_forecast_targets(void);             /* rB fn_8003F6BC, the targets are in the list */
void fe10_forecast_foe(const void* choice, const void* proc);   /* rB fn_8004046C, before the forecast is worked out */
int fe10_forecast_action(int next);     /* FE10_ACT_*: the control for the next or the previous weapon */
int fe10_forecast_input(const void* choice, const void* proc);  /* rK fn_800D025C; 1: work it out again */
void fe10_forecast_end(const void* choice, int result);         /* ... 5 chosen, 9 back */
int fe10_forecast_weapon(void* slot, int x, int y, const char* name);  /* rB fn_8003DD6C: 1 the name is drawn, with its uses */
void fe10_forecast_shown(const void* proc, int x, int y, int alpha);   /* rB fn_800405A4 */
int fe10_unit_reaches(int x, int y);          /* rC fn_8004FFF8.cpp: the selected unit has a weapon for the enemy there */
}
#endif
