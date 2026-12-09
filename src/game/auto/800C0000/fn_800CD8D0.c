#include "game/auto/m2c_prelude.h"
M2C_UNK fn_8004AB04(s32);

#if TARGET_PC
void fn_800CD8D0(s8 *arg0) /* host: the running Proc* (process-script callback) */
#else
void fn_800CD8D0(s32 arg0)
#endif
{
    fn_8004AB04(arg0);
}
