#include "game/auto/m2c_prelude.h"
#pragma use_lmw_stmw on
#if TARGET_PC
FE10_PROTO void fn_80031C38(void *, void *, ...);
FE10_PROTO unsigned char * fn_80044FD0(char *);
FE10_PROTO void fn_801282F0(void *, char *);
FE10_PROTO int fn_8012A7B8(void *, int);
#else
M2C_UNK fn_80031C38();
s32 * fn_80044FD0();
M2C_UNK fn_801282F0();
M2C_UNK fn_8012A7B8();
#endif
extern u8 lbl_803C8E80[0x1648];
struct S870 { s32 a; u8 pad[10]; s8 b; u8 pad2[0x121]; };
extern struct S870 lbl_803CA870;

s32 fn_801C7378(s32 arg0) {
    s32 temp_r30;

#if TARGET_PC   /* first word of the item record: 32-bit item data pointer */
    temp_r30 = *(s32*)fn_80044FD0((char*)&lbl_803CA870);
#else
    temp_r30 = *fn_80044FD0(&lbl_803CA870);
#endif
#if TARGET_PC
    fn_801282F0(fe10_i2p(lbl_803CA870.a), fe10_i2p(temp_r30 + 0x22));
#else
    fn_801282F0(lbl_803CA870.a, temp_r30 + 0x22);
#endif
#if TARGET_PC
    fn_8012A7B8(fe10_i2p(lbl_803CA870.a), lbl_803CA870.b);
#else
    fn_8012A7B8(lbl_803CA870.a, lbl_803CA870.b);
#endif
    M2C_FIELD(lbl_803C8E80, s32 *, 0x15EC) = (s32) (M2C_FIELD(lbl_803C8E80, s32 *, 0x15EC) | 0x2000);
#if TARGET_PC
    fn_80031C38(fe10_i2p(temp_r30), fe10_i2p(arg0), lbl_803C8E80);
#else
    fn_80031C38(temp_r30, arg0, lbl_803C8E80);
#endif
    return 1;
}

