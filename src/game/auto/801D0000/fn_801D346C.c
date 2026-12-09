#include "game/auto/m2c_prelude.h"
M2C_UNK fn_80221EBC(s32);

#if TARGET_PC
void fn_801D346C(s8 *arg0) /* host: the running Proc* (process-script callback) */
#else
void fn_801D346C(s32 arg0)
#endif
{
    fn_80221EBC(arg0);
}
