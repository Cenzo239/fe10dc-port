#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void * fn_800D5448(void *, void *, int);
#else
M2C_UNK fn_800D5448();
#endif
extern u8 lbl_803CAA44[0xc];

#if TARGET_PC
void fn_8004A9C8(s8 *arg0) /* host: the running Proc* (process-script callback) */
#else
void fn_8004A9C8(s32 arg0)
#endif
{
    fn_800D5448(lbl_803CAA44, arg0, 0);
}
