/* fe10/encounter.h: hold Confirm = faster, Wii A (X) = pause, during a fight or a staff
   (port/rvl-extra/encounter.cpp) */
#ifndef FE10_ENCOUNTER_H
#define FE10_ENCOUNTER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
uint32_t fe10_encounter_pad(uint32_t actions);   /* bits FE10_ACT_* the game is about to get -> without the pause button */
void fe10_encounter_off(void);                   /* the mod menu or an overlay has the input */
void fe10_encounter_wait(void);                  /* right after a picture (VIFlush): stays here while paused */
int fe10_encounter_on(void);                     /* a fight or a staff the buttons work in */
int fe10_encounter_fast(void);
int fe10_encounter_paused(void);
int fe10_encounter_pause_action(void);           /* FE10_ACT_* of the pause button, of the device used last */
int fe10_encounter_keep(void);                   /* frame boundary: does the next frame start with this picture? */
void fe10_encounter_click(int pause);            /* the mouse: 0 faster until clicked again, 1 pause */
float fe10_encounter_factor(void);               /* clock factor asked for, 1 = none */
int fe10_talk_running(void);                     /* gameplay.cpp: a conversation is on screen */
int fe10_enemy_phase(void);                      /* gameplay.cpp: another army moves on the map */
#ifdef __cplusplus
}
#include "fe10/gamemenu.h"
void fe10_rows_encounter(GRows& r);
#endif
#endif
