/* AI: build and sort the turn order list (names guessed). */
#include "game/rQ_80163178/common.h"
#if TARGET_PC
struct SideL { FE10_P32(Unit) head; FE10_P32(Unit) tail; int n; };
#else
struct SideL { Unit* head; Unit* tail; int n; };
#endif
extern "C" {
extern SideL* lbl_804CB814;
extern u8 lbl_803CAB38[];
void fn_80167704(SideL*);
int fn_80168098(void);
int fn_801681C4(Unit*, Unit*);
void fn_801681E0(Unit**, Unit**, int (*)(Unit*, Unit*));
}
static inline void Sort(Unit** const& b, int n) {
    fn_801681E0(b, b + n, fn_801681C4);
}
#if TARGET_PC
/* host: AiCfg.order holds 32-bit slots */
static inline void Sort(ptr32<Unit>* b, int n) {
    /* fn_801681E0 sorts 32-bit elements (u32* in its body); fn_801681C4 maps them back */
    fn_801681E0((Unit**)b, (Unit**)(b + n), fn_801681C4);
}
#endif
extern "C" void fn_80167E08(void) {
    AiCfg* c = &lbl_804183F0;
    u32 n;
    fn_80167704(&lbl_804CB814[lbl_803CAB38[0x11]]);
    n = fn_80168098();
    Sort(c->order, n);
    c->order[n] = 0;
    c->cursor = c->order;
}
