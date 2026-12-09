#include "game/auto/m2c_prelude.h"
#pragma use_lmw_stmw on
#if TARGET_PC
FE10_PROTO void fn_80026C44(void *, void *, void *);
FE10_PROTO void fn_8002C0EC(void *, char);
FE10_PROTO void fn_8006C794(void *);
FE10_PROTO void fn_800E8BE8(char, char, void *);
FE10_PROTO void fn_80114D00(void *);
FE10_PROTO void fn_80126EB0(void *, char, char);
#else
M2C_UNK fn_80026C44();
M2C_UNK fn_8002C0EC();
M2C_UNK fn_8006C794();
M2C_UNK fn_800E8BE8();
M2C_UNK fn_80114D00();
M2C_UNK fn_80126EB0();
#endif
extern u8 lbl_803C8E80[0x1648];
struct S870 { s32 a; s32 b; u8 pad[6]; u8 c; u8 pad1[4]; s8 d; s8 e; u8 pad2[0x11a]; };
extern struct S870 lbl_803CA870;
extern u8 lbl_803EC898[0x15867];

s32 fn_801C94C8(s32 arg0) {
#if TARGET_PC
    fn_80126EB0(fe10_i2p(lbl_803CA870.b), lbl_803CA870.d, (s8) M2C_FIELD(&lbl_803CA870, u8 *, 0x14));
#else
    fn_80126EB0(lbl_803CA870.b, lbl_803CA870.d, (s8) M2C_FIELD(&lbl_803CA870, u8 *, 0x14));
#endif
    fn_80114D00(lbl_803EC898);
#if TARGET_PC
    fn_80026C44(lbl_803C8E80, fe10_i2p(lbl_803CA870.a), fe10_i2p(lbl_803CA870.b));
#else
    fn_80026C44(lbl_803C8E80, lbl_803CA870.a, lbl_803CA870.b);
#endif
    fn_8002C0EC(lbl_803C8E80, (s8) lbl_803CA870.c);
    fn_8006C794(lbl_803C8E80);
#if TARGET_PC
    fn_800E8BE8(lbl_803CA870.d, lbl_803CA870.e, fe10_i2p(arg0));
#else
    fn_800E8BE8(lbl_803CA870.d, lbl_803CA870.e, arg0);
#endif
    return 0;
}

