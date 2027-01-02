/* Test Map (docs/port/TEST_MAP.md): one unit of the player's that can be any playable character in
   any class, and enemies whose fights always end the same way, on the open ground of chapter 1-6.

   It is a run of the program of its own: entering and leaving restart the game. While it runs, the
   user folder and the save folder are a scratch folder in the system's temporary folder; only
   settings.ini, the mods and the crash reports are the player's own. Nothing of it is remembered
   outside the process, so the next start is the normal game whatever happens.

   Core: testmap.cpp (fe10_host_rt). Menu page, questions and lists: testmap_ui.cpp (fe10_gfx). */
#ifndef FE10_TESTMAP_H
#define FE10_TESTMAP_H

#ifdef __cplusplus
extern "C" {
#endif

/* ---- start and end ---- */
void fe10_testmap_init(void);            /* host_main.cpp, before the user folder is used */
int fe10_testmap_on(void);               /* 1: this run is the test map */
const char* fe10_shared_dir(void);       /* the player's own user folder, also on the test map */
void fe10_testmap_enter(void);           /* the next fe10_restart_game() starts the test map */
void fe10_testmap_leave(void);           /* ... the normal game */

/* ---- game hooks (TARGET_PC blocks) ---- */
int fe10_testmap_boot(void);             /* rK fn_800CD9AC: 1 = straight to the map, no title screen */
int fe10_testmap_dispatch(void);         /* restart.cpp fe10_restart_dispatch: 1 = the test map is set up */
int fe10_testmap_units(void);            /* rT fn_80044588: 1 = the units are placed, no save is read */
const char* fe10_testmap_script(void);   /* rD fn_80092A00: a script without events instead of the chapter's */
int fe10_testmap_hp(void* u);            /* rH fn_801243F4: what the items add to the maximum HP */
int fe10_testmap_harmless(const void* bu);  /* rB fn_8002ED4C: 1 = this enemy never strikes, though it is armed */
void fe10_testmap_calc(void* a, void* d);   /* rB fn_800282A0: the two sides of a fight, forecast and strike */
void fe10_testmap_strike(void* a, void* d, int* damage, int* code);   /* rB fn_8002A780 */

/* ---- state, game thread ---- */
void fe10_testmap_frame(void);
int fe10_testmap_ready(void);            /* free map cursor: the unit can be changed now */
int fe10_testmap_chars(void);
const char* fe10_testmap_char_name(int i);
int fe10_testmap_char(void);
int fe10_testmap_classes(int character);
const char* fe10_testmap_class_name(int character, int i);
int fe10_testmap_class(void);
void fe10_testmap_set(int character, int cls);   /* taken over at the next free cursor */
void fe10_testmap_step(int dChar, int dClass);   /* any thread: the keys */

/* ---- windows (testmap_ui.cpp) ---- */
void fe10_testmap_ui_frame(int drawUi);
int fe10_testmap_button(int which);      /* rC2 fn_80052B64, free cursor: 0 = the Next unit control was pressed, here it
                                            switches the skills; 1 = Danger zone, here the previous character;
                                            2 = Start / skip (conditions), here fights on the map or in the scene.
                                            1 = done, 0 = not on the test map, the game goes on as always */
int fe10_testmap_skills(void);           /* the switch "Skills" */
int fe10_testmap_scene(void);            /* "Fights": 1 = the battle scene */
void fe10_testmap_leave_request(void);   /* leave at the next frame */
int fe10_testmap_overlay_open(void);

#ifdef __cplusplus
}
#endif
#endif
