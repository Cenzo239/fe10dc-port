#ifndef RL_MAP3D_H
#define RL_MAP3D_H
#include "game/rL_80133EB4/types.h"

/* The map's 3D model. Names are guesses from behaviour. */
struct MapGroup {
    u8 pad0[0xB8];
    u32 flags;      /* 0xB8 */
    u8 padBC[4];
};

/* One map block, 0xD0 bytes. Quadtree nodes chain them through next. */
#if TARGET_PC && defined(__cplusplus)   /* C includers keep the original */
struct Mesh {
    u8 flags;         /* 0x00: 4 hidden, 0x20 culled, 0x40 ... */
    s8 tx, ty;        /* 0x01 tile position */
    u8 pad3;
    s8 x0, y0, x1, y1; /* 0x04 tile bounds */
    u8 pad8[8];
    FE10_P32(MapGroup) group;  /* 0x10 */
    u8 pos14[0xB0 - 0x14];
    f32 minx, miny, minz; /* 0xB0 */
    f32 maxx, maxy, maxz; FE10_P32(Mesh) next;       /* 0xC8 */
    u8 padCC[4];
};
#else
struct Mesh {
    u8 flags;         /* 0x00: 4 hidden, 0x20 culled, 0x40 ... */
    s8 tx, ty;        /* 0x01 tile position */
    u8 pad3;
    s8 x0, y0, x1, y1; /* 0x04 tile bounds */
    u8 pad8[8];
    MapGroup* group;  /* 0x10 */
    u8 pos14[0xB0 - 0x14];
    f32 minx, miny, minz; /* 0xB0 */
    f32 maxx, maxy, maxz; /* 0xBC */
    Mesh* next;       /* 0xC8 */
    u8 padCC[4];
};
#endif

struct QTNode;

struct MapEntry18 {
    u8 pad0[0x18];
};

#if TARGET_PC && defined(__cplusplus)   /* C includers keep the original */
struct MapModel {
    u8 pad0[4];
    FE10_P32(void) x04;       FE10_P32(MapGroup) group; FE10_P32(Mesh) mesh;      FE10_P32(void) x10;       /* 0x10 */
    u8 pad14[0x3C - 0x14];
    FE10_P32(Mesh) x3c[4];    /* 0x3C */
    u8 x4c, x4d, x4e;
    u8 pad4F;
    s16 nGroup;      /* 0x50 */
    s16 nMesh;       /* 0x52 */
    u8 pad54[0x80 - 0x54];
    FE10_P32(QTNode) quad;    /* 0x80 */
    u8 pad84[0x8A - 0x84];
    char name[0xAA - 0x8A]; /* 0x8A */
    u8 version;      /* 0xAA */
    u8 xab, xac, xad, xae, xaf, xb0, xb1; /* 0xAB */
    u8 padB2[2];
    u32 flags;       /* 0xB4 */
    u8 xb8, xb9, xba, xbb;
    u8 padBC[8];
    f32 xc4;         /* 0xC4 */
    f32 xc8;         /* 0xC8 */
    u8 padCC[4];
    f32 scale;       /* 0xD0 */
    u8 padD4[0xE4 - 0xD4];
    u8 xe4[0x114 - 0xE4]; /* 0xE4 matrix */
    MapEntry18 lights[16];  /* 0x114 */
};
#else
struct MapModel {
    u8 pad0[4];
    void* x04;       /* 0x04 */
    MapGroup* group; /* 0x08 */
    Mesh* mesh;      /* 0x0C */
    void* x10;       /* 0x10 */
    u8 pad14[0x3C - 0x14];
    Mesh* x3c[4];    /* 0x3C */
    u8 x4c, x4d, x4e;
    u8 pad4F;
    s16 nGroup;      /* 0x50 */
    s16 nMesh;       /* 0x52 */
    u8 pad54[0x80 - 0x54];
    QTNode* quad;    /* 0x80 */
    u8 pad84[0x8A - 0x84];
    char name[0xAA - 0x8A]; /* 0x8A */
    u8 version;      /* 0xAA */
    u8 xab, xac, xad, xae, xaf, xb0, xb1; /* 0xAB */
    u8 padB2[2];
    u32 flags;       /* 0xB4 */
    u8 xb8, xb9, xba, xbb;
    u8 padBC[8];
    f32 xc4;         /* 0xC4 */
    f32 xc8;         /* 0xC8 */
    u8 padCC[4];
    f32 scale;       /* 0xD0 */
    u8 padD4[0xE4 - 0xD4];
    u8 xe4[0x114 - 0xE4]; /* 0xE4 matrix */
    MapEntry18 lights[16];  /* 0x114 */
};
#endif

#if TARGET_PC
class Pad {
public:
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    int v08() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x08); }
    int v0C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x0C); }
    int v10() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x10); }
    int v14() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x14); }
    int v18() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x18); }
    int v1C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1C); }
    int v20() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x20); }
    int v24() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x24); }
    int v28() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x28); }
    int v2C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x2C); }
    int v30() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x30); }
    int v34() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x34); }
    int v38() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x38); }
    int v3C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x3C); }
    int v40() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x40); }
    int v44() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x44); }
    int v48() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x48); }
    int v4C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x4C); }
    int v50() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x50); }
    int v54() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x54); }
    int v58() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x58); }
    int v5C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x5C); }
    int v60() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x60); }
    int v64() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x64); }
    int v68() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x68); }
    int v6C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x6C); }
    int v70() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x70); }
    int v74() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x74); }
    int v78() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x78); }
    int v7C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x7C); }
    int v80() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x80); }
    int v84() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x84); }
    int v88() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x88); }
    int v8C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x8C); }
    int v90() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x90); }
    int v94() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x94); }
    int v98() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x98); }
    int v9C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x9C); }
    int vA0() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xA0); }
    int vA4() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xA4); }
    int vA8(int a0) { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xA8, a0); }
    int vAC() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xAC); }
};
#else
class Pad {
public:
    virtual int v08();
    virtual int v0C();
    virtual int v10();
    virtual int v14();
    virtual int v18();
    virtual int v1C();
    virtual int v20();
    virtual int v24();
    virtual int v28();
    virtual int v2C();
    virtual int v30();
    virtual int v34();
    virtual int v38();
    virtual int v3C();
    virtual int v40();
    virtual int v44();
    virtual int v48();
    virtual int v4C();
    virtual int v50();
    virtual int v54();
    virtual int v58();
    virtual int v5C();
    virtual int v60();
    virtual int v64();
    virtual int v68();
    virtual int v6C();
    virtual int v70();
    virtual int v74();
    virtual int v78();
    virtual int v7C();
    virtual int v80();
    virtual int v84();
    virtual int v88();
    virtual int v8C();
    virtual int v90();
    virtual int v94();
    virtual int v98();
    virtual int v9C();
    virtual int vA0();
    virtual int vA4();
    virtual int vA8(int);
    virtual int vAC();
};
#endif
extern "C" Pad* lbl_804CB5B8;

static inline Mesh* MeshAt(MapModel* mm, int i) { return &mm->mesh[i]; }

#endif
