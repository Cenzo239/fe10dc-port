#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void fn_800893C4(void *);
FE10_PROTO void fn_801E5880(void *);
#else
M2C_UNK fn_800893C4();
M2C_UNK fn_801E5880();
#endif

void fn_801D33B4(s8 *arg0) {
#if TARGET_PC
    fn_800893C4(fe10_p32((u32)M2C_FIELD(arg0, s32 *, 0x4C)));
#else
    fn_800893C4(M2C_FIELD(arg0, s32 *, 0x4C));
#endif
    fn_801E5880(arg0);
}
