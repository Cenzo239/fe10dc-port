#include "game/auto/m2c_prelude.h"
#pragma use_lmw_stmw on
#if TARGET_PC
FE10_PROTO void fn_800893C4(void *);
FE10_PROTO void * fn_800D4228(char *);
#else
void fn_800893C4(s32);
s32 fn_800D4228(s32);
#endif
void fn_801E5880(void*);
void fn_802889AC(void*);
void fn_801D31DC(u8 *arg0) {
    s32 v;
#if TARGET_PC
    fn_800893C4(fe10_i2p(*(s32*)(arg0 + 0x4C)));
#else
    fn_800893C4(*(s32*)(arg0 + 0x4C));
#endif
    v = *(s32*)(arg0 + 0x40);
    if (v != 0) {
#if TARGET_PC
        v = fn_800D4228(fe10_i2p(v));
#else
        v = fn_800D4228(v);
#endif
#if TARGET_PC
        fn_800893C4(fe10_i2p(v));
#else
        fn_800893C4(v);
#endif
    }
    fn_801E5880(arg0);
    fn_802889AC(arg0);
}
