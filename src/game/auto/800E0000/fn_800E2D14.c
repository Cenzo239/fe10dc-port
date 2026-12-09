#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO int fn_800E272C(char *);
#define fn_800E272C(s) fn_800E272C((char *)fe10_p32((u32)(s)))   /* FE10_PROTO: name address in an s32 */
#else
s32 fn_800E272C();
#endif

s32 fn_800E2D14(s8 *arg0) {
    s32 var_r3;
    s8 *temp_r3;

#if TARGET_PC
    temp_r3 = ((s8 *)fe10_p32(M2C_FIELD(((s8 *)fe10_p32(M2C_FIELD(arg0, u32 *, 0x30))), u32 *, 0xC4)));
#else
    temp_r3 = M2C_FIELD(M2C_FIELD(arg0, s8 **, 0x30), s8 **, 0xC4);
#endif
    if (temp_r3 == NULL) {
        var_r3 = 0;
    } else {
#if TARGET_PC
        var_r3 = (s32)fe10_ld32(temp_r3 + 4);   /* ModelDef name (FE10Data file data: big-endian) */
#else
        var_r3 = M2C_FIELD(temp_r3, s32 *, 4);
#endif
    }
    if (fn_800E272C(var_r3) == 0) {
        return 1;
    }
    return 0;
}
