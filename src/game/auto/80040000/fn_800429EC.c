#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO unsigned char * fn_80044FD0(char *);
#else
u8* fn_80044FD0(void*); /* prototyped: read as C++ in the build's merged TU, `T f()` would become variadic (cr6 set) */
#endif
extern u8 lbl_803CA870[0x130];

void fn_800429EC(void) {
    fn_80044FD0(lbl_803CA870);
}
