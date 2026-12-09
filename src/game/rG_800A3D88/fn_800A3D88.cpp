#include "game/rG_800A3D88/types.h"

// Text widget: centre a string inside its parent window and draw it.
extern "C" {
struct WB { int x; };
#if TARGET_PC
class Win : public WB {
public:
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    int v0() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x08); }
    int v1() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x0C); }
    int v2() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x10); }
    int v3() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x14); }
    int v4() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x18); }
    int v5() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1C); }
    int v6() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x20); }
    int v7() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x24); }
    int v8() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x28); }
    int v9() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x2C); }
    int v10() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x30); }
    int v11() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x34); }
    int v12() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x38); }
    int v13() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x3C); }
    int v14() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x40); }
    int v15() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x44); }
    int v16() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x48); }
    int v17() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x4C); }
    int v18() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x50); }
    int v19() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x54); }
    int v20() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x58); }
    int v21() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x5C); }
};
#else
class Win : public WB {
public:
    virtual int v0();
    virtual int v1();
    virtual int v2();
    virtual int v3();
    virtual int v4();
    virtual int v5();
    virtual int v6();
    virtual int v7();
    virtual int v8();
    virtual int v9();
    virtual int v10();
    virtual int v11();
    virtual int v12();
    virtual int v13();
    virtual int v14();
    virtual int v15();
    virtual int v16();
    virtual int v17();
    virtual int v18();
    virtual int v19();
    virtual int v20();
    virtual int v21();
};
#endif
#if TARGET_PC
struct Par { u8 p[0x3C]; FE10_P32(Win) m3c; };
#else
struct Par { u8 p[0x3C]; Win* m3c; };
#endif
struct Box { u8 p[0x32]; s16 m32; };
class Txt {
public:
    virtual void* v0();
    virtual const char* v1();
    virtual void v2();
    virtual void v3();
    virtual void v4();
    virtual void v5();
    virtual void v6();
    virtual void v7();
    virtual void v8();
    virtual void v9();
    virtual void v10();
    virtual void v11();
    virtual void v12();
    virtual void v13();
    virtual void v14();
    virtual void v15();
    virtual void v16();
    virtual void v17();
    virtual void v18(Par*);
};
int fn_800CB0FC(int, f32);
int fn_800CA3DC(const char*, int, f32);
void fn_800800D4(int);
void fn_80080330(f32, f32);
void fn_800804D4(int, int, int, int);
void fn_80080C24(const char*);
void fn_80080308();
void fn_8007E154();
void fn_8007E720(f32);
void fn_8007E164();
void fn_800A3D88(Txt* t, Par* p, Box* b) {
    s16 h = p->m3c->v21();
    s16 y = b->m32 + ((h - fn_800CB0FC(-1, 1.0f)) >> 1);
    s16 w = p->m3c->v18();
    int x = (w - fn_800CA3DC(t->v1(), -1, 1.0f)) / 2;
    f32 fx = x;
    t->v18(p);
    fn_800800D4(5);
    fn_80080330(fx, y);
    fn_800804D4(0, 0, 0, 0xFF);
    fn_80080C24(t->v1());
    fn_80080308();
    fn_8007E154();
    fn_8007E720(1.0f);
    fn_8007E164();
}
}
