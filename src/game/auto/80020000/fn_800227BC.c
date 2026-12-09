#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void fn_80083B58(int);
void fe10_idle_pass(void);   /* port/rvl-extra/os_rvl.cpp: FE10_FAST may skip ahead once per pass */
#else
M2C_UNK fn_80083B58();
#endif

void fn_800227BC(void) {
loop_1:
    fn_80083B58(9);
#if TARGET_PC
    fe10_idle_pass();
#endif
    goto loop_1;
}
