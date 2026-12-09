#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void fn_8017504C(void *);
#else
M2C_UNK fn_8017504C(s32);
#endif

#if TARGET_PC
void fn_801658A0(s8 *arg0) /* host: the running Proc* (process-script callback) */
#else
void fn_801658A0(s32 arg0)
#endif
{
    fn_8017504C(arg0);
}
