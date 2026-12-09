#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void fn_80114D00(void *);
FE10_PROTO void fn_8011E294(void *, void *);
#else
M2C_UNK fn_80114D00();
M2C_UNK fn_8011E294();
#endif
extern u8 lbl_803EC898[0x15867];

void fn_800E0A08(s8 *arg0) {
#if TARGET_PC
    fn_8011E294(fe10_p32((u32)M2C_FIELD(arg0, s32 *, 0x58)), fe10_p32((u32)M2C_FIELD(arg0, s32 *, 0x5C)));
#else
    fn_8011E294(M2C_FIELD(arg0, s32 *, 0x58), M2C_FIELD(arg0, s32 *, 0x5C));
#endif
    fn_80114D00(lbl_803EC898);
}
