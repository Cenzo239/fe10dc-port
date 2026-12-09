#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void fn_8023F4EC(char *);
#else
M2C_UNK fn_8023F4EC(s32);
#endif

s32 fn_800A2B74(s32 arg0) {
#if TARGET_PC
    fn_8023F4EC(fe10_i2p(arg0));
#else
    fn_8023F4EC(arg0);
#endif
    return 1;
}
