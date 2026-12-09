#include "game/auto/m2c_prelude.h"
M2C_UNK fn_80228D38(s32);

#if TARGET_PC
void fn_801D33B0(s8 *arg0) /* host: the running Proc* (process-script callback) */
#else
void fn_801D33B0(s32 arg0)
#endif
{
    fn_80228D38(arg0);
}
