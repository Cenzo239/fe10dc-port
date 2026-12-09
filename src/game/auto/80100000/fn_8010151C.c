#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO void fn_800F3F08(void *, int);
FE10_PROTO void * fn_80102928(void *, int, int, unsigned short, void *);
#else
M2C_UNK fn_800F3F08();
M2C_UNK fn_80102928();
#endif

void fn_8010151C(s8 *arg0) {
#if TARGET_PC
    fn_80102928(fe10_p32((u32)M2C_FIELD(arg0, s32 *, 0x34)), -1, 0x10, 0, 0);
#else
    fn_80102928(M2C_FIELD(arg0, s32 *, 0x34), -1, 0x10, 0, 0);
#endif
#if TARGET_PC
    fn_800F3F08(fe10_p32((u32)M2C_FIELD(arg0, s32 *, 0x34)), 0xFF);
#else
    fn_800F3F08(M2C_FIELD(arg0, s32 *, 0x34), 0xFF);
#endif
}
