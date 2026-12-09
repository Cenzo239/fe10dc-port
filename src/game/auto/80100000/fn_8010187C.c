#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void fn_800F3F08(void *, int);
FE10_PROTO void fn_800F4B94(void *, int);
#else
M2C_UNK fn_800F3F08();
M2C_UNK fn_800F4B94();
#endif

void fn_8010187C(s8 *arg0) {
#if TARGET_PC
    fn_800F4B94(fe10_p32((u32)M2C_FIELD(arg0, s32 *, 0x34)), -1);
#else
    fn_800F4B94(M2C_FIELD(arg0, s32 *, 0x34), -1);
#endif
#if TARGET_PC
    fn_800F3F08(fe10_p32((u32)M2C_FIELD(arg0, s32 *, 0x34)), 0);
#else
    fn_800F3F08(M2C_FIELD(arg0, s32 *, 0x34), 0);
#endif
}
