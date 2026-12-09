#include "game/rB_8002E1C4/types.h"

/* Map-range functors. A functor is a stack object {vtable, unit, arg};
 * slot +8 visits a unit and slot +0xC visits a tile. */

#if TARGET_PC
struct MapUnit {
    u8 pad[0xf4];
    FE10_P32(void) xf4;
    FE10_P32(MapUnit) xf8;
    u8 xfc;
    u8 padfd[0x102 - 0xfd];
    s8 x;
    s8 y;
    u8 pad104[0x10c - 0x104];
    u32 x10c;
};
#else
struct MapUnit {
    u8 pad[0xf4];
    void* xf4;
    MapUnit* xf8;
    u8 xfc;
    u8 padfd[0x102 - 0xfd];
    s8 x;
    s8 y;
    u8 pad104[0x10c - 0x104];
    u32 x10c;
};
#endif

class RangeFunctor {
public:
    virtual void visitUnit(MapUnit* u);
    virtual void visitTile(s8 x, s8 y);
    MapUnit* u;
};

struct FObjB {
    void* vt;
    MapUnit* u;
    s8 x10;
};
struct FObjU {
    void* vt;
    MapUnit* u;
};
struct FObjI {
    void* vt;
    MapUnit* u;
    int x10;
};

struct MapState {
    int w;
    int h;
    u8 pad8[5];
    u8 grid[64 * 64];
    u8 pad100d[0x508e - 0x100d];
    u16 x508e[64 * 64];
    u8 pad[0x15190 - 0x508e - 0x2000];
#if TARGET_PC
    FE10_P32(s16) dist;   /* 32-bit slot (Map::cur) */
#else
    s16* dist;
#endif
};

extern "C" {
extern u8 lbl_803E7320[];
extern MapState lbl_803EC898;
void fn_800CFB34(void* layer);
#if TARGET_PC
FE10_PROTO void fn_800CFC50(void* layer, s8 x, s8 y, u8 v, p32arg);
#else
void fn_800CFC50(void* layer, s8 x, s8 y, u8 v, int mode);
#endif
void fn_800392FC(void* f, s8 x, s8 y);
int fn_8012BCB0(MapUnit* u);
int fn_80118098(MapState* m, s8 x, s8 y);
void fn_801151BC(MapState* m, MapUnit* u);
extern u8* lbl_804CB810;
void fn_80114888(MapState* m, int n);
int fn_801107C0(void* it, MapUnit* u);
int fn_801107A0(void* it, MapUnit* u);
void fn_80115DEC(MapState* m, s8 x, s8 y, u8 a, u8 b);
#if TARGET_PC
FE10_PROTO void fn_80116098(MapState* m, s8 x, s8 y, p32arg, p32arg);
#else
void fn_80116098(MapState* m, s8 x, s8 y, u8 a, u8 b);
#endif
extern u8 lbl_80379708[];
extern u8 lbl_803796F8[];

static inline MapUnit* GetUnit(u8 id)
{
    if (id != 0) {
        return (MapUnit*)(lbl_804CB810 + (id - 1) * 0x3f0);
    }
    return 0;
}

static inline void scanUnits(RangeFunctor* f, int lim0)
{
    s8 lim;
    u8 id;
    s8 i;
    s8 j;

    lim = lim0;
    for (j = 0; j < lbl_803EC898.h; j++) {
        for (i = 0; i < lbl_803EC898.w; i++) {
            if (lbl_803EC898.dist[i + j * 64] < lim) continue;
            id = lbl_803EC898.grid[i + j * 64];
            if (id == 0) continue;
            f->visitUnit(GetUnit(id));
        }
    }
}

static inline void scanTiles(RangeFunctor* f, int lim0)
{
    s8 lim;
    s8 i;
    s8 j;

    lim = lim0;
    for (j = 0; j < lbl_803EC898.h; j++) {
        for (i = 0; i < lbl_803EC898.w; i++) {
            if (lbl_803EC898.dist[i + j * 64] < lim) continue;
            f->visitTile(i, j);
        }
    }
}

#pragma use_lmw_stmw on
void fn_80039AE4(MapUnit* u, void* it)
{
    FObjI f;
    f.vt = lbl_80379708;
    f.u = u;
    fn_800CFB34(lbl_803E7320);
    fn_80114888(&lbl_803EC898, 7);
    {
        s8 y = f.u->y;
        s8 x = f.u->x;
        int mx = fn_801107C0(it, f.u);
        int mn = fn_801107A0(it, f.u);
        fn_80115DEC(&lbl_803EC898, x, y, mn, mx);
    }
    f.x10 = (u8)fn_801107A0(it, f.u);
    scanUnits((RangeFunctor*)&f, f.x10);
}

struct MapThing { s8 x; s8 y; u8 b2; u8 b3; u8 b4; };
extern u8 lbl_803CB770[];
extern u8 lbl_803796E8[];
MapThing* fn_80066130(void* p, s8 x, s8 y, int n);
void* fn_8010B204(u8 id);
void fn_80117E30(MapState* m, s8 x, s8 y, u8 n);
void fn_80039D6C(MapUnit* u, MapThing* t)
{
    FObjU f;
    if (t == 0) {
        t = fn_80066130(lbl_803CB770, u->x, u->y, 7);
        if (t == 0) {
            fn_800CFB34(lbl_803E7320);
            return;
        }
    }
    f.vt = lbl_803796E8;
    f.u = u;
    fn_800CFB34(lbl_803E7320);
    fn_80114888(&lbl_803EC898, 7);
    {
        void* it = fn_8010B204(t->b4);
        s8 y = t->y;
        s8 x = t->x;
        int mx = fn_801107C0(it, f.u);
        int mn = fn_801107A0(it, f.u);
        fn_80115DEC(&lbl_803EC898, x, y, mn, mx);
        fn_80117E30(&lbl_803EC898, t->x, t->y, t->b3);
        scanUnits((RangeFunctor*)&f, fn_801107A0(it, f.u));
    }
}
#pragma use_lmw_stmw reset

}
