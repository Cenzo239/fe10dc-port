#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void fn_800180F0(void *);
FE10_PROTO void fn_8001A610(void *);
FE10_PROTO void fn_8001AFE0(char *);
FE10_PROTO void fn_8001B134(unsigned char *);
FE10_PROTO void fn_8001B254(void *);
#else
M2C_UNK fn_800180F0();
M2C_UNK fn_8001A610();
M2C_UNK fn_8001AFE0();
M2C_UNK fn_8001B134();
M2C_UNK fn_8001B254();
#endif
M2C_UNK fn_8007E154();
M2C_UNK fn_8007E164();
#if TARGET_PC
FE10_PROTO void fn_8007E174(void *, unsigned short);
FE10_PROTO void fn_8007E4E4(float, float, float, float);
FE10_PROTO void fn_8007E7DC(unsigned char);
FE10_PROTO void fn_800800D4(unsigned int);
#else
M2C_UNK fn_8007E174();
void fn_8007E4E4(s32, f32, f32, f32, f32); /* prototyped: with float literals for the labels (the build's rw=), an unprototyped call would pass them as double constants */
M2C_UNK fn_8007E7DC();
M2C_UNK fn_800800D4();
#endif
M2C_UNK fn_80080308();
#if TARGET_PC
FE10_PROTO void fn_80080910(const void *, const void *);
#else
M2C_UNK fn_80080910();
#endif
extern u8 fn_800E3594[0x80];
extern f32 lbl_804CD8D8;
extern f32 lbl_804CD8FC;

void fn_800E56B8(s8 *arg0) {
    s32 temp_r3;
#if TARGET_PC
    s8 *temp_r31; /* host: a GActor pointer (32-bit slot) */
#else
    s32 temp_r31;
#endif
    s8 *temp_r4;
    s32 temp_r5;

#if TARGET_PC
    temp_r4 = ((s8 *)fe10_p32(M2C_FIELD(arg0, u32 *, 0x30)));
#else
    temp_r4 = M2C_FIELD(arg0, s8 **, 0x30);
#endif
#if TARGET_PC
    temp_r31 = (s8 *)fe10_p32(M2C_FIELD(temp_r4, u32 *, 0));
#else
    temp_r31 = M2C_FIELD(temp_r4, s32 *, 0);
#endif
    if (temp_r31 != 0) {
        temp_r5 = M2C_FIELD(temp_r4, s32 *, 0x18);
#if TARGET_PC
        if (!(temp_r5 & 8) && !(fe10_ld16((u8 *)fe10_p32(M2C_FIELD(temp_r4, u32 *, 0xC4)) + 8) & 7))   /* ModelDef flags: big-endian */
#else
        if (!(temp_r5 & 8) && !(M2C_FIELD(M2C_FIELD(temp_r4, s8 **, 0xC4), u16 *, 8) & 7))
#endif
        {
            if (temp_r5 & 0x100) {
                fn_8001B254(temp_r31);
            }
            fn_800180F0(temp_r31);
            fn_8001AFE0(temp_r31);
            fn_8001A610(temp_r31);
            fn_8001B134(temp_r31);
            return;
        }
        fn_8007E154();
#if TARGET_PC
        temp_r3 = M2C_FIELD(((s8 *)fe10_p32(M2C_FIELD(arg0, u32 *, 0x30))), s16 *, 8);
#else
        temp_r3 = M2C_FIELD(M2C_FIELD(arg0, s8 **, 0x30), s16 *, 8);
#endif
#if TARGET_PC   /* f1..f4 of the original: 0, 0, priority, 1.0 (r3 was a leftover) */
        fn_8007E4E4(lbl_804CD8D8, lbl_804CD8D8, (f32) temp_r3, lbl_804CD8FC);
#else
        fn_8007E4E4(temp_r3, lbl_804CD8D8, lbl_804CD8D8, (f32) temp_r3, lbl_804CD8FC);
#endif
        fn_8007E174(0, 0x410);
        fn_8007E7DC(0xFF);
        fn_8007E164();
        fn_800800D4(0xB);
#if TARGET_PC
        fn_80080910(fn_800E3594, temp_r31);
#else
        fn_80080910(fn_800E3594, temp_r31);
#endif
        fn_80080308();
    }
}
