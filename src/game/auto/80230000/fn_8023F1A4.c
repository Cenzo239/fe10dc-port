#include "game/auto/m2c_prelude.h"
#if TARGET_PC
/* Host: the name is a pointer and the loaded data is returned (tail call). */
#ifdef FE10_M1_LOADER
void* fn_8023BF78(const char*, s32);
#else
FE10_PROTO u32 fn_8023BF78(const char*, s32);   /* fe10_host: the game's loader returns the 32-bit data address */
#endif

void* fn_8023F1A4(const char* arg0, s32 arg1) {
#ifdef FE10_M1_LOADER
    return fn_8023BF78(arg0, arg1);
#else
    return fe10_p32(fn_8023BF78(arg0, arg1));
#endif
}
#else
M2C_UNK fn_8023BF78(s32, s32);

void fn_8023F1A4(s32 arg0, s32 arg1) {
    fn_8023BF78(arg0, arg1);
}
#endif
