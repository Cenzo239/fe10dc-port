/* fe10/stathelp.h: status screen, help with the unit's own numbers and the biorhythm's bonus
   (port/rvl-extra/stathelp.cpp) */
#ifndef FE10_STATHELP_H
#define FE10_STATHELP_H

#ifdef __cplusplus
extern "C" {
#endif
void fe10_stathelp_unit(void* unit);
const char* fe10_stathelp_text(const char* id);
float fe10_help_scale(void);           /* ui.help_size */
float fe10_menu_pointer_scale(void);   /* ui.pointer_size */
void fe10_biorhythm_line(void* unit, float x, float y);
#ifdef __cplusplus
}
#include "fe10/gamemenu.h"
void fe10_rows_info(GRows& r);
#endif
#endif
