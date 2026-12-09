#include "game/auto/m2c_prelude.h"
#pragma use_lmw_stmw on
#if TARGET_PC
FE10_PROTO void * fn_801038D0(void *, void *);
#else
M2C_UNK fn_801038D0();
#endif
extern u8 lbl_803CA870[0x130];

#if TARGET_PC
void fn_80049E2C(s8 *arg0) /* host: the running Proc* (process-script callback) */
#else
void fn_80049E2C(s32 arg0)
#endif
{
#if TARGET_PC
    fn_801038D0(fe10_p32((u32)M2C_FIELD(lbl_803CA870, s32 *, 0)), arg0);
#else
    fn_801038D0(M2C_FIELD(lbl_803CA870, s32 *, 0), arg0);
#endif
}

