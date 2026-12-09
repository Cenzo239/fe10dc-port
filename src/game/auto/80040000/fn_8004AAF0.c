#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void * fn_800D5448(void *, void *, int);
#else
M2C_UNK fn_800D5448();
#endif
extern u8 lbl_803CAAA4[0xc];

void fn_8004AAF0(s32 arg0) {
#if TARGET_PC   /* the parent process arrives as an s32: map it */
    fn_800D5448(lbl_803CAAA4, fe10_p32((u32)arg0), 0);
#else
    fn_800D5448(lbl_803CAAA4, arg0, 0);
#endif
}
