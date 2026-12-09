#include "game/auto/m2c_prelude.h"
s32 fn_8007857C();
#if TARGET_PC
FE10_PROTO int fn_800785FC(char *, unsigned int);
#else
M2C_UNK fn_800785FC();
#endif

s32 fn_80089668(s8 *arg0) {
    s32 temp_r31;
    s32 var_r4;
    s8 *temp_r5;

#if TARGET_PC
    temp_r5 = ((s8 *)fe10_p32(M2C_FIELD(arg0, u32 *, 4)));
#else
    temp_r5 = M2C_FIELD(arg0, s8 **, 4);
#endif
    var_r4 = M2C_FIELD(temp_r5, s32 *, 8);
    temp_r31 = M2C_FIELD(temp_r5, s32 *, 4);
#if TARGET_PC
    M2C_FIELD(arg0, u32 *, 4) = fe10_c32((const void*)((s8 *) (temp_r5 + 0xC)));
#else
    M2C_FIELD(arg0, s8 **, 4) = (s8 *) (temp_r5 + 0xC);
#endif
    if (var_r4 < 0) {
        var_r4 = fn_8007857C();
    }
#if TARGET_PC
    fn_800785FC((char *)fe10_p32((u32)temp_r31), var_r4); /* script argument word: window address */
#else
    fn_800785FC(temp_r31, var_r4);
#endif
    return 1;
}
