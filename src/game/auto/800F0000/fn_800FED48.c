#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void fn_800FFC58(void *);
#else
M2C_UNK fn_800FFC58(s32);
#endif

#if TARGET_PC
void fn_800FED48(s8 *arg0) /* host: the running Proc* (process-script callback) */
#else
void fn_800FED48(s32 arg0)
#endif
{
    fn_800FFC58(arg0);
}
