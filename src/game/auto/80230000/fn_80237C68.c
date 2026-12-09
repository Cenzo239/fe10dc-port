#include "game/auto/m2c_prelude.h"
M2C_UNK fn_8031D34C();
extern u8 lbl_804209E0[0x20];

s32 fn_80237C68(void) {
#if TARGET_PC   /* OSReceiveMessage stores a host pointer (8 bytes); the low word is the Wii address */
    intptr_t sp8;
#else
    s32 sp8;
#endif

    fn_8031D34C(lbl_804209E0, &sp8, 1);
    return sp8;
}
