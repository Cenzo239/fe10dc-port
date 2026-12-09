#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void fn_8017D1DC(unsigned char *);
#else
M2C_UNK fn_8017D1DC(s32);
#endif

#if TARGET_PC
void fn_8017D7D8(s8 *arg0) /* host: the running Proc* (process-script callback) */
#else
void fn_8017D7D8(s32 arg0)
#endif
{
    fn_8017D1DC(arg0);
}
