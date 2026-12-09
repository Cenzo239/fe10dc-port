#include "game/auto/m2c_prelude.h"
#pragma use_lmw_stmw on
#if TARGET_PC
FE10_PROTO void fn_80069CE4(void *, void *, int);
#else
void fn_80069CE4(int, int, int);
#endif

void fn_8004B574(int a, int b) {
#if TARGET_PC
    fn_80069CE4(fe10_i2p(a), fe10_i2p(b), 0);
#else
    fn_80069CE4(a, b, 0);
#endif
}
