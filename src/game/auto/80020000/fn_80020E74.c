#include "game/auto/m2c_prelude.h"
#if TARGET_PC
extern u32 lbl_804CB0A8;   /* 32-bit slot (fn_80020E7C stores the window offset) */
#else
extern s32 lbl_804CB0A8;
#endif

s32
#if TARGET_PC
*
#endif
fn_80020E74(void) {
#if TARGET_PC
    return (u8*)fe10_p32(lbl_804CB0A8);
#else
    return lbl_804CB0A8;
#endif
}
