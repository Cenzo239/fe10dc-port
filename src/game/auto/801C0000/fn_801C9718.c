#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void fn_8003D638(void *);
#else
M2C_UNK fn_8003D638(s32);
#endif

void fn_801C9718(s32 arg0) {
#if TARGET_PC
    fn_8003D638(fe10_i2p(arg0));
#else
    fn_8003D638(arg0);
#endif
}
