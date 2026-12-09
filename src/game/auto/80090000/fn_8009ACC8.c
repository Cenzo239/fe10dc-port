#include "game/auto/m2c_prelude.h"
#pragma use_lmw_stmw on
s8 * fn_8024BCA0();
#if TARGET_PC
FE10_PROTO void fn_8026D01C(void **, unsigned char *);
FE10_PROTO unsigned char * fn_8026D02C(void *, unsigned char *);
#else
M2C_UNK fn_8026D01C();
s8 * fn_8026D02C();
#endif

s32 fn_8009ACC8(s32 arg0) {
#if TARGET_PC
    void* sp8[2];   /* host: fn_8026D01C fills a {header, items} pair of host pointers (16 bytes, Wii 8) */
#else
    M2C_UNK sp8;
#endif
    s8 *temp_r3;
    s8 *temp_r3_2;

    temp_r3_2 = fn_8024BCA0();
    if (!(M2C_FIELD(temp_r3_2, s32 *, 0x40) & 1)) {
        return 0;
    }
#if TARGET_PC
    fn_8026D01C(sp8, (unsigned char *)(temp_r3_2 + 0x70));
#else
    fn_8026D01C(&sp8, temp_r3_2 + 0x70);
#endif
#if TARGET_PC
    temp_r3 = fn_8026D02C(sp8, fe10_i2p(arg0));
#else
    temp_r3 = fn_8026D02C(&sp8, arg0);
#endif
    if (temp_r3 != NULL) {
        return *temp_r3;
    }
    return 0;
}

