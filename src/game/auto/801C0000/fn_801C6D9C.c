#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void fn_801BDF20(char *, s32, s32, s32);
#else
M2C_UNK fn_801BDF20(s32, s32, s32, s32);
#endif

#if TARGET_PC
int fe10_hud_no_help(void);
#endif
void fn_801C6D9C(
#if TARGET_PC
s8 *arg0, s32 arg1, s32 arg2, s32 arg3
#else
s32 arg0, s32 arg1, s32 arg2, s32 arg3
#endif
) {
#if TARGET_PC   /* the mouse's buttons are there instead (port/rvl-extra/hud.cpp) */
    if (fe10_hud_no_help()) return;
#endif
    fn_801BDF20(arg0, arg1, arg2, arg3);
}
