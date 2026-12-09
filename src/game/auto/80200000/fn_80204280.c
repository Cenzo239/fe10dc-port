#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void fn_801E58A0(void *);
#else
M2C_UNK fn_801E58A0(s32);
#endif

void fn_80204280(s32 arg0) {
#if TARGET_PC
    fn_801E58A0(fe10_i2p(arg0));
#else
    fn_801E58A0(arg0);
#endif
}
