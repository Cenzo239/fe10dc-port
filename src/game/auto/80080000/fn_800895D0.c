#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void fn_800C835C(int, int);
#else
M2C_UNK fn_800C835C();
#endif

s32 fn_800895D0(s8 *arg0) {
    s8 *temp_r4;

#if TARGET_PC
    temp_r4 = ((s8 *)fe10_p32(M2C_FIELD(arg0, u32 *, 4)));
#else
    temp_r4 = M2C_FIELD(arg0, s8 **, 4);
#endif
    fn_800C835C((u8) ((u32) M2C_FIELD(temp_r4, u32 *, 0) >> 0x10U), M2C_FIELD(temp_r4, s32 *, 4));
#if TARGET_PC
    M2C_FIELD(arg0, u32 *, 4) = fe10_c32((const void*)((s8 *) (((s8 *)fe10_p32(M2C_FIELD(arg0, u32 *, 4))) + 8)));
#else
    M2C_FIELD(arg0, s8 **, 4) = (s8 *) (M2C_FIELD(arg0, s8 **, 4) + 8);
#endif
    return 1;
}
