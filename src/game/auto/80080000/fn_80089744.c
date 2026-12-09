#include "game/auto/m2c_prelude.h"
#pragma use_lmw_stmw on
#if TARGET_PC
FE10_PROTO void * fn_80076F54(char *, ...);
FE10_PROTO void fn_80083DC4(void *, int);
#else
s32 fn_80076F54();
M2C_UNK fn_80083DC4();
#endif

s32 fn_80089744(s8 *arg0) {
    u32 temp_r4;
    s32 v;
    s16 h;
    s8 *temp_r5;

#if TARGET_PC
    temp_r5 = ((s8 *)fe10_p32(M2C_FIELD(arg0, u32 *, 4)));
#else
    temp_r5 = M2C_FIELD(arg0, s8 **, 4);
#endif
    v = M2C_FIELD(temp_r5, s32 *, 4);
    temp_r4 = (u32) M2C_FIELD(temp_r5, u32 *, 0) >> 0x10U;
    h = (s16) temp_r4;
#if TARGET_PC
    M2C_FIELD(arg0, u32 *, 4) = fe10_c32((const void*)((s8 *) (temp_r5 + 8)));
#else
    M2C_FIELD(arg0, s8 **, 4) = (s8 *) (temp_r5 + 8);
#endif
#if TARGET_PC
    if (fn_80076F54(fe10_i2p(v), temp_r4, temp_r5) != 0) {
#else
    if (fn_80076F54(v, temp_r4, temp_r5) != 0) {
#endif
        fn_80083DC4(arg0, (u8) h);
    }
    return 1;
}

