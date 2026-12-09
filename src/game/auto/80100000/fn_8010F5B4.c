#include "game/auto/m2c_prelude.h"
#if TARGET_PC
FE10_PROTO char *strchr(const char *, int);
#else
s32 strchr();
#endif

s32
#if TARGET_PC
*   /* host: returns the string pointer */
#endif
fn_8010F5B4(s32 *arg0) {
#if TARGET_PC
    return (s32 *)(strchr((char *)fe10_p32(*(u32 *)arg0), 0x5F) + 1);   /* record converted on load: 32-bit slot */
#else
    return strchr(*arg0, 0x5F) + 1;
#endif
}
