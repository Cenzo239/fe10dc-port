#include "game/auto/m2c_prelude.h"
M2C_UNK fn_80110D38(void *);

s32 fn_80110BB4(s8 *arg0, s8 *arg1) {
    fn_80110D38(arg0);
#if TARGET_PC
    M2C_FIELD(arg0, u32 *, 0) = fe10_c32((const void*)(arg1));
#else
    M2C_FIELD(arg0, s8 **, 0) = arg1;
#endif
    M2C_FIELD(arg0, u8 *, 4) = (u8) M2C_FIELD(arg1, u8 *, 0x1B);
    return 1;
}
