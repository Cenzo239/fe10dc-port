#include "game/auto/m2c_prelude.h"
M2C_UNK fn_8017D428(s32);

#if TARGET_PC
void fn_8017D7DC(s8 *arg0) /* host: the running Proc* (process-script callback) */
#else
void fn_8017D7DC(s32 arg0)
#endif
{
    fn_8017D428(arg0);
}
