#include "game/rC2_8005259C/decls.h"
#pragma use_lmw_stmw on
#if TARGET_PC
typedef struct Tile { s8 x; s8 y; u8 pad2[0x12]; FE10_P32(struct Tile) n14; FE10_P32(struct Tile) n18; FE10_P32(struct Tile) n1c; FE10_P32(struct Tile) n20; FE10_P32(struct Tile) n24; } Tile;
#else
typedef struct Tile { s8 x; s8 y; u8 pad2[0x12]; struct Tile* n14; struct Tile* n18; struct Tile* n1c; struct Tile* n20; struct Tile* n24; } Tile;
#endif
extern "C" Tile* fn_800CFD18(Word* w, int i);
static inline int iabs(int v) { return v < 0 ? -v : v; }
/* Nearest tile below the cursor; fn_80057A3C is the same search upwards. */
extern "C" int fn_800577BC(Tile* t) {
        s8 tx;
    s16 best;
    int a;
    s8 px;
    Tile* b;
    s8 py;
    int a2;
    Tile* p;
    int i;
    s16 d;

    best = 0x7fff;
    b = 0;
    for (i = 0; i < lbl_803E7320.i0; i++) {
        p = fn_800CFD18(&lbl_803E7320, i);
        if (t == p) continue;
        if (t->y >= p->y) continue;
        px = p->x;
        tx = t->x;
        a = t->y - p->y;
        a = iabs(a);
        a2 = tx - px;
        {int q=iabs(a2); d = q+a;}
        if (best < d) continue;
        if (b == 0 || best != d || (b->y == p->y ? p->x < b->x : p->y < b->y)) {
            best = d;
            b = p;
        }
    }
    t->n20 = b ? b : t;
    return b != 0;
}
