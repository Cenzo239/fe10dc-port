#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO int fn_800F0994(char *, ...);
FE10_PROTO void * fn_80102928(void *, int, int, unsigned short, void *);
#else
s32 fn_800F0994();
M2C_UNK fn_80102928();
#endif
extern u8 lbl_80367D50[0x140];

void fn_80100C20(s8 *arg0) {
    s32 temp_r31;

    temp_r31 = M2C_FIELD(arg0, s32 *, 0x30);
#if TARGET_PC
    fn_80102928(fe10_i2p(temp_r31), fn_800F0994(lbl_80367D50 + 0x33, lbl_80367D50), 8, 0, 0);
#else
    fn_80102928(temp_r31, fn_800F0994(lbl_80367D50 + 0x33, lbl_80367D50), 8, 0, 0);
#endif
}
