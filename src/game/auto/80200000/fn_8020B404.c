#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void fn_801E58A0(void *);
#else
M2C_UNK fn_801E58A0(s32);
#endif

#if TARGET_PC
void fn_8020B404(s8 *arg0) /* host: the running Proc* (process-script callback) */
#else
void fn_8020B404(s32 arg0)
#endif
{
    fn_801E58A0(arg0);
}
