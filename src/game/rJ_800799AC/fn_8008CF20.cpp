/* video.cpp: screen adjust menu teardown. Names guessed. */
#include "game/rJ_800799AC/types.h"

struct Obj { virtual ~Obj(); };
#if TARGET_PC
struct AdjProc {
    u8 pad[0x30];
    FE10_P32(void) img;      /* 0x30 */
    u8 dirty;       FE10_P32(void) arrow[3]; FE10_P32(Obj) o44;
    FE10_P32(Obj) o48;
    FE10_P32(Obj) o4c;
    FE10_P32(Obj) o50;
    FE10_P32(Obj) o54;
    FE10_P32(Obj) o58;
    ~AdjProc() {
        /* Obj: vptr at +0, deleting destructor = first slot (0x08) */
        fe10_vdelete((Obj*)o4c, 0, 0x08);
        fe10_vdelete((Obj*)o50, 0, 0x08);
        fe10_vdelete((Obj*)o44, 0, 0x08);
        fe10_vdelete((Obj*)o48, 0, 0x08);
        fe10_vdelete((Obj*)o54, 0, 0x08);
        fe10_vdelete((Obj*)o58, 0, 0x08);
    }
};
#else
struct AdjProc {
    u8 pad[0x30];
    void* img;      /* 0x30 */
    u8 dirty;       /* 0x34 */
    void* arrow[3]; /* 0x38 */
    Obj* o44;
    Obj* o48;
    Obj* o4c;
    Obj* o50;
    Obj* o54;
    Obj* o58;
    ~AdjProc() {
        delete o4c;
        delete o50;
        delete o44;
        delete o48;
        delete o54;
        delete o58;
    }
};
#endif

extern "C" {
void fn_801795E8(void*, int);
#if TARGET_PC
void fn_80006A2C(void*);
#else
void fn_80006A2C(void**);
#endif

void fn_8008CF20(AdjProc* p) {
    int i;
    for (i = 0; i < 3; i++) {
        fn_801795E8(p->arrow[i], 1);
    }
    if (p->img) {
        fn_80006A2C(&p->img);
    }
    p->~AdjProc();
}
}
