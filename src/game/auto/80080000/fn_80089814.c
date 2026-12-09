#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void * fn_80076F54(char *, ...);
FE10_PROTO void fn_8009E554(void *, void *);
#else
s32 fn_80076F54();
M2C_UNK fn_8009E554();
#endif

s32 fn_80089814(s8 *arg0) {
    s32 temp_r31;
    s8 *temp_r4;

#if TARGET_PC
    temp_r4 = ((s8 *)fe10_p32(M2C_FIELD(arg0, u32 *, 4)));
#else
    temp_r4 = M2C_FIELD(arg0, s8 **, 4);
#endif
    temp_r31 = M2C_FIELD(temp_r4, s32 *, 4);
#if TARGET_PC
    M2C_FIELD(arg0, u32 *, 4) = fe10_c32((const void*)((s8 *) (temp_r4 + 8)));
#else
    M2C_FIELD(arg0, s8 **, 4) = (s8 *) (temp_r4 + 8);
#endif
#if TARGET_PC
    if (fn_80076F54(fe10_i2p(temp_r31), temp_r4) == 0) {
#else
    if (fn_80076F54(temp_r31, temp_r4) == 0) {
#endif
        return 1;
    }
#if TARGET_PC
    fn_8009E554(fe10_i2p(temp_r31), arg0);
#else
    fn_8009E554(temp_r31, arg0);
#endif
    return 0;
}
