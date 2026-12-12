#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void * fn_80076F54(char *);
FE10_PROTO char * fn_800D0864(char *);
#else
s32 fn_80076F54();
s32 fn_800D0864(s32);
#endif

s32
#if TARGET_PC
*
#endif
fn_8010F5E0(s8 *arg0) {
#if TARGET_PC
    if (fn_80076F54(((s8 *)fe10_p32((u32)M2C_FIELD(arg0, s32 *, 4)))) != 0) {
#else
    if (fn_80076F54(M2C_FIELD(arg0, s32 *, 4)) != 0) {
#endif
#if TARGET_PC
        return fn_800D0864(fe10_p32((u32)M2C_FIELD(arg0, s32 *, 4)));
#else
        return fn_800D0864(M2C_FIELD(arg0, s32 *, 4));
#endif
    }
    return FE10_I2P(M2C_FIELD(arg0, s32 *, 0));
}
