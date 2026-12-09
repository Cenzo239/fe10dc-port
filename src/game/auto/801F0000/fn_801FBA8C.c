#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void * fn_801038D0(void *, void *);
FE10_PROTO int fn_8012CA88(void *);
#else
M2C_UNK fn_801038D0();
s32 fn_8012CA88();
#endif
extern u8 lbl_803CA870[0x130];

#if TARGET_PC
void fn_801FBA8C(s8 *arg0) /* host: the running Proc* (process-script callback) */
#else
void fn_801FBA8C(s32 arg0)
#endif
{
    s8 *temp_r31;
    s8 *temp_r30;

#if TARGET_PC
    temp_r30 = ((s8 *)fe10_p32(M2C_FIELD(lbl_803CA870, u32 *, 0)));
#else
    temp_r30 = M2C_FIELD(lbl_803CA870, s8 **, 0);
#endif
#if TARGET_PC
    temp_r31 = ((s8 *)fe10_p32(M2C_FIELD(lbl_803CA870, u32 *, 4)));
#else
    temp_r31 = M2C_FIELD(lbl_803CA870, s8 **, 4);
#endif
    if ((temp_r30 != NULL) && (M2C_FIELD(temp_r30, s32 *, 0x10C) & 0x800000) && (fn_8012CA88(temp_r30) == 0)) {
        fn_801038D0(temp_r30, arg0);
    }
    if ((temp_r31 != NULL) && (M2C_FIELD(temp_r31, s32 *, 0x10C) & 0x800000) && (fn_8012CA88(temp_r31) == 0)) {
        fn_801038D0(temp_r31, arg0);
    }
}
