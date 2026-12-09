#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void * fn_80234888(void *);
#else
M2C_UNK fn_80234888(s32);
#endif

#if TARGET_PC
void fn_801D34E8(s8 *arg0) /* host: the running Proc* (process-script callback) */
#else
void fn_801D34E8(s32 arg0)
#endif
{
    fn_80234888(arg0);
}
