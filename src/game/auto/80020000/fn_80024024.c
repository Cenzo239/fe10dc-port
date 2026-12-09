#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void fn_801911D4(void *);
FE10_PROTO void fn_801E5880(void *);
#else
M2C_UNK fn_801911D4();
M2C_UNK fn_801E5880(s32);
#endif

void fn_80024024(s32 arg0) {
#if TARGET_PC
    fn_801E5880(fe10_i2p(arg0));
#else
    fn_801E5880(arg0);
#endif
#if TARGET_PC
    fn_801911D4(fe10_i2p(arg0));
#else
    fn_801911D4(arg0);
#endif
}
