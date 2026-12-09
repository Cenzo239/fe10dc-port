/* Range-action tile marking: five byte-identical callbacks (8004087C, 80040BE0, 80040F44, 800412A8,
 * 80041598) written from one macro. Mark every listed tile, then the target tile and the tile mirrored
 * through the acting unit. The gx/gy accessors set the register ranks. */
#include "game/rB_8002E1C4/types.h"

/* Range-action windows (item use / stand-on-tile actions). The window
 * object is a C++ class with a member at +0 and its vtable at +4. */

struct Sprite {
    u8 pad[0x18];
    u32 flags;
};
#if TARGET_PC
struct Effect {
    u8 pad[0x30];
    FE10_P32(Sprite) x30;
};
#else
struct Effect {
    u8 pad[0x30];
    Sprite* x30;
};
#endif
struct MapUnit;
#if TARGET_PC
struct Ctx {
    u8 pad[0x3e];
    s8 x3e;
    s8 x3f;
    FE10_P32(void) x40;
};
#else
struct Ctx {
    u8 pad[0x3e];
    s8 x3e;
    s8 x3f;
    void* x40;
};
#endif
#if TARGET_PC
struct RangeState {
    FE10_P32(MapUnit) unit;
    u8 pad4[0x11 - 4];
    s8 x11;
    s8 x12;
    u8 pad[0x130 - 0x13];
};
#else
struct RangeState {
    MapUnit* unit;
    u8 pad4[0x11 - 4];
    s8 x11;
    s8 x12;
    u8 pad[0x130 - 0x13];
};
#endif
struct MapThing { s8 x; s8 y; u8 b2; u8 b3; u8 x4; };
struct Pos { s8 x; s8 y; };
struct MapState {
    u8 pad[0x710e];
    s16 x710e[64 * 64];
    u8 pad910e[0xd18e - 0x910e];
    s16 xd18e[64 * 64];
};

#if TARGET_PC
class Win {
public:
    u32 x0;
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    void getPos(int* x, int* y, int* col) { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x08, x, y, col); }
    FE10_P32(void) x8;
    FE10_P32(Effect) xc;
};
#else
class Win {
public:
    u32 x0;
    virtual void getPos(int* x, int* y, int* col);
    void* x8;
    Effect* xc;
};
#endif

#if TARGET_PC
class Win8 {
public:
    u32 x0;
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    void getPos(int* x, int* y, int* col) { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x08, x, y, col); }
    FE10_P32(Effect) x8;
};
#else
class Win8 {
public:
    u32 x0;
    virtual void getPos(int* x, int* y, int* col);
    Effect* x8;
};
#endif

extern "C" {
extern RangeState lbl_803CA870;
extern u8 lbl_803CB770[];
extern Item lbl_803CA800;
extern MapState lbl_803EC898;
extern int lbl_803E7320[];
MapThing* fn_80066130(void* p, s8 x, s8 y, int n);
ItemData* fn_8010B204(u8 id);
void fn_80110BB4(Item* it, ItemData* d);
void fn_8007E154(void);
void fn_8007E164(void);
void fn_8007E4E4(f32 x, f32 y, f32 a, f32 b);
void fn_8007E7DC(u8 c);
MapUnit* fn_800CFB0C(void* p);
void fn_800E48AC(Effect* e, f32 x, f32 y, f32 z);
Pos* fn_800CFD18(void* layer, int i);
#if TARGET_PC
FE10_PROTO struct TileEntry * fn_800CFCB4(void* layer, s8 x, s8 y);
#else
int fn_800CFCB4(void* layer, s8 x, s8 y);
#endif
void fn_80114B44(MapState* m, int a, int b);
void fn_8013F1C4(void);

static inline void setTile(s8 x, s8 y)
{
    int i = x + (y << 6);
    lbl_803EC898.x710e[i] = -1;
    lbl_803EC898.xd18e[i] = 1;
}


static inline s8 gx(Ctx* c) { return c->x3e; }
static inline s8 gy(Ctx* c) { return c->x3f; }
#pragma use_lmw_stmw on
#define RANGE_TILES(name) \
void name(Win* self, Ctx* c) \
{\
    int i;\
    for (i = 0; i < lbl_803E7320[0]; i++) {\
        Pos* p = fn_800CFD18(lbl_803E7320, i);\
        lbl_803EC898.x710e[p->x + (p->y << 6)] = 1;\
        lbl_803EC898.xd18e[p->x + (p->y << 6)] = 0;\
    }\
    {\
        s8 cx = gx(c);\
        s8 cy = gy(c);\
        s8 ux = lbl_803CA870.x11;\
        s8 uy = lbl_803CA870.x12;\
        if (fn_800CFCB4(lbl_803E7320, cx, cy) == 0) return;\
        setTile(cx, cy);\
        {\
        s8 nx = ux * 2 - cx;\
        s8 ny = uy * 2 - cy;\
        if (fn_800CFCB4(lbl_803E7320, nx, ny) == 0) return;\
        setTile(nx, ny);\
        }\
    }\
}

RANGE_TILES(fn_8004087C)
RANGE_TILES(fn_80040BE0)
RANGE_TILES(fn_80040F44)
RANGE_TILES(fn_800412A8)
RANGE_TILES(fn_80041598)
#pragma use_lmw_stmw reset
}
