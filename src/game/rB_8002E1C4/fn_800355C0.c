#include "game/rB_8002E1C4/types.h"

#if TARGET_PC   /* process: Wii layout, 32-bit pointer slot */
/* FE10_PROTO: host-only declaration */ typedef struct Obj355C0 { u8 pad[0x34]; u32 x34; } Obj355C0;
#define FE10_X34(...) fe10_p32(__VA_ARGS__)
#else
typedef struct Obj355C0 {
    u8 pad[0x34];
    void* x34;
} Obj355C0;
#define FE10_X34(...) __VA_ARGS__
#endif

void fn_80078E24(void* p); /* free/release */

void fn_800355C0(Obj355C0* o)
{
    if (o->x34 != 0) {
        fn_80078E24(FE10_X34(o->x34));
        o->x34 = 0;
    }
}
