#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void * fn_801038D0(void *, void *);
#else
M2C_UNK fn_801038D0();
#endif
s8 fn_801284C4(s8*);
#if TARGET_PC
FE10_PROTO int fn_80128F64(void *);
#else
s32 fn_80128F64();
#endif
extern u8 lbl_803C8E80[0x1648];

#if TARGET_PC
s32 fn_800477F8(s8 *arg0) /* host: the running Proc* (process-script callback) */
#else
s32 fn_800477F8(s32 arg0)
#endif
{
    s8 *temp_r31;

    if (M2C_FIELD(lbl_803C8E80, s32 *, 0x15EC) & 0x100) {
        return 0;
    }
#if TARGET_PC
    temp_r31 = ((s8 *)fe10_p32(M2C_FIELD(lbl_803C8E80, u32 *, 0x890)));
#else
    temp_r31 = M2C_FIELD(lbl_803C8E80, s8 **, 0x890);
#endif
    if (temp_r31 == NULL) {
        return 0;
    }
    if ((s8) M2C_FIELD(temp_r31, u8 *, 0x114) == 0) {
        return 0;
    }
    if ((fn_80128F64(temp_r31) != 0) && (fn_801284C4(temp_r31) == 0)) {
        fn_801038D0(temp_r31, arg0);
        return 1;
    }
    return 0;
}
