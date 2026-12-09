#ifndef RO_MENU_H
#define RO_MENU_H
#include "game/rO_80065D64/trap.h"

/* Menu classes. Offsets of virtual slots are the names. MenuBase has its vptr at +4. */
struct MB0 { s16 h0; s16 h2; };
class ItemObj;
struct WinItem;
struct Widget;
#if TARGET_PC
class MenuBase : public MB0 {
public:
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    char* v08() { return fe10_vcall_vt<char*>(this, this->fe10_vt, 0x08); }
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
    f32 v70() { return fe10_vcall_vt<f32>(this, this->fe10_vt, 0x70); }
    int v74() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x74); }
    int v78() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x78); }
    int v7C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x7C); }
    int v80() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x80); }
    int v84() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x84); }
    void* v88() { return fe10_vcall_vt<void*>(this, this->fe10_vt, 0x88); }
    int v8C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x8C); }
    int v90(void* a0 = 0) { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x90, a0); }   /* MWCC passes the caller's r4 (the menu proc) through */
    char* v94() { return fe10_vcall_vt<char*>(this, this->fe10_vt, 0x94); }
    int v98() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x98); }
    s16 cols; /* 8 */
    s16 rows; /* A */
    s16 sC;   /* C */
    s16 sE;   /* E */
    s16 lines[8]; /* 10 */
};
#else
class MenuBase : public MB0 {
public:
    virtual char* v08();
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
    virtual f32 v70();
    virtual int v74();
    virtual int v78();
    virtual int v7C();
    virtual int v80();
    virtual int v84();
    virtual void* v88();
    virtual int v8C();
    virtual int v90();
    virtual char* v94();
    virtual int v98();
    s16 cols; /* 8 */
    s16 rows; /* A */
    s16 sC;   /* C */
    s16 sE;   /* E */
    s16 lines[8]; /* 10 */
};
#endif

#if TARGET_PC
class ItemObj {
public:
    uint32_t fe10_vt; /* MWCC vptr at +0 (fe10/vcall.h): the items are Wii-layout statics */
    void v08() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x08); }
    char* v0C() { return fe10_vcall_vt<char*>(this, this->fe10_vt, 0x0C); }
    void* v10() { return fe10_vcall_vt<void*>(this, this->fe10_vt, 0x10); }
    void v14() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x14); }
    char* v18(Widget* a0) { return fe10_vcall_vt<char*>(this, this->fe10_vt, 0x18, a0); }
    void v1C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x1C); }
    void v20() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x20); }
    void v24() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x24); }
    void v28() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x28); }
    void v2C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x2C); }
    void v30() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x30); }
    void v34() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x34); }
    void v38() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x38); }
    void v3C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x3C); }
    void v40() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x40); }
    void v44(Widget* a0, Widget* a1) { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x44, a0, a1); }
    void v48(Widget* a0, Widget* a1) { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x48, a0, a1); }
    void* v4C(Widget* a0) { return fe10_vcall_vt<void*>(this, this->fe10_vt, 0x4C, a0); }
};
#else
class ItemObj {
public:
    virtual void v08();
    virtual char* v0C();
    virtual void* v10();
    virtual void v14();
    virtual char* v18(Widget*);
    virtual void v1C();
    virtual void v20();
    virtual void v24();
    virtual void v28();
    virtual void v2C();
    virtual void v30();
    virtual void v34();
    virtual void v38();
    virtual void v3C();
    virtual void v40();
    virtual void v44(Widget*, Widget*);
    virtual void v48(Widget*, Widget*);
    virtual void* v4C(Widget*);
};
#endif

#if TARGET_PC   /* process: Wii layout */
struct Widget {
    u8 pad0[0x18];
    FE10_P32(Widget) parent;   /* 18 */
    u8 pad1C[0x2D - 0x1C];
    u8 b2D;           /* 2D */
    u8 b2E;           /* 2E */
    u8 pad2F;
    s16 x;            /* 30 */
    s16 y;            /* 32 */
    union { struct { s16 w; s16 h; }; FE10_P32(ItemObj) obj; }; /* 34 */
    union { s16 s38; struct { u8 b38; u8 b39; }; }; /* 38 */
    union { s16 s3A; struct { u8 b3A; u8 b3B; }; }; /* 3A */
    FE10_P32(MenuBase) menu;   /* 3C */
    u8 ids[0x64];     /* 40 */
    s8 n;             /* A4 */
    u8 padA5;
    u8 cur;           /* A6 */
    u8 prev;          /* A7 */
};
static_assert(__builtin_offsetof(Widget, prev) == 0xA7, "Widget");
#else
struct Widget {
    u8 pad0[0x18];
    Widget* parent;   /* 18 */
    u8 pad1C[0x2D - 0x1C];
    u8 b2D;           /* 2D */
    u8 b2E;           /* 2E */
    u8 pad2F;
    s16 x;            /* 30 */
    s16 y;            /* 32 */
    union { struct { s16 w; s16 h; }; ItemObj* obj; }; /* 34 */
    union { s16 s38; struct { u8 b38; u8 b39; }; }; /* 38 */
    union { s16 s3A; struct { u8 b3A; u8 b3B; }; }; /* 3A */
    MenuBase* menu;   /* 3C */
    u8 ids[0x64];     /* 40 */
    s8 n;             /* A4 */
    u8 padA5;
    u8 cur;           /* A6 */
    u8 prev;          /* A7 */
};
#endif
#endif
