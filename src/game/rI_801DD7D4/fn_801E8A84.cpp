typedef unsigned char u8;
typedef signed char s8;
typedef unsigned short u16;
typedef signed short s16;
typedef unsigned int u32;
typedef signed int s32;
typedef unsigned long long u64;
typedef float f32;
typedef int BOOL;
#define TRUE 1
#define FALSE 0
#define NULL 0
extern "C" {
extern u32 lbl_804CB700;
extern char lbl_803E7290[];
extern char lbl_803C8E80[];
struct C4 { u8 r, g, b, a; };
int fn_800CB0FC(int, f32);
void fn_8007E154(void);
void fn_8007E164(void);
#if TARGET_PC
FE10_PROTO void fn_8007E174(p32arg, int);
#else
void fn_8007E174(int, int);
#endif
void fn_8007E720(f32);
#if TARGET_PC
FE10_PROTO void fn_8007E74C(ptr32<const void>, ptr32<const void>);
#else
void fn_8007E74C(void*, void*);
#endif
void fn_8007E7B4(void);
void fn_800800D4(int);
void fn_80080308(void);
void fn_80080330(f32, f32);
void fn_80080ABC(int, f32);
void fn_80080C24(const char*);
void fn_80176EA8(int, int, int, const char*);
void fn_801D8ADC(int, int, int, int);
const char* fn_800D0864(const char*);
void fn_800CB3A8(int x, int y, int a, int b, int c, f32 s, f32 t, const char* f, ...);
void fn_800CB278(int, int, int, const char*, ...);
C4* fn_800CD204(int i);
void fn_80080508(C4);
void fn_80176F7C(int, int, int, int, int);
u32* fn_801E2204(void*, void*, void*);
void fn_801E2104(void* p, void* arg);
}
struct DB { u8 pad[0x44]; };
#if TARGET_PC
class DV : public DB {
public:
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    int v08() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x08); } int v0C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x0C); } int v10() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x10); } int v14() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x14); }
    int v18(int a0, int a1, int a2) { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x18, a0, a1, a2); }
    int v1C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1C); } int v20() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x20); } int v24() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x24); } int v28() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x28); } int v2C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x2C); } int v30() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x30); } int v34() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x34); }
    int v38() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x38); } int v3C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x3C); } int v40() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x40); } int v44() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x44); } int v48() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x48); }
    int v4C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x4C); } int v50() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x50); }
};
#else
class DV : public DB {
public:
    virtual int v08(); virtual int v0C(); virtual int v10(); virtual int v14();
    virtual int v18(int, int, int);
    virtual int v1C(); virtual int v20(); virtual int v24(); virtual int v28(); virtual int v2C(); virtual int v30(); virtual int v34();
    virtual int v38(); virtual int v3C(); virtual int v40(); virtual int v44(); virtual int v48();
    virtual int v4C(); virtual int v50();
};
#endif
#define FONT ((DV*)lbl_803E7290)
#if TARGET_PC
class WV { public: uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
 void v08() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x08); } void v0C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x0C); } void v10() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x10); } void v14() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x14); } void v18() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x18); } void v1C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x1C); } void v20() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x20); } void v24() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x24); } void v28() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x28); } void v2C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x2C); } int v30() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x30); } int v34() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x34); } };
#else
class WV { public: virtual void v08(); virtual void v0C(); virtual void v10(); virtual void v14(); virtual void v18(); virtual void v1C(); virtual void v20(); virtual void v24(); virtual void v28(); virtual void v2C(); virtual int v30(); virtual int v34(); };
#endif
static inline void ALPHA(f32 f) { fn_8007E154(); fn_8007E720(f); fn_8007E164(); }

extern "C" {
extern char lbl_8036EEE0[];
void* fn_8012E390(void*);
const char* fn_80118C44(void*);
int fn_801196F0(int);
int fn_8012E9B4(void*, void*);
u8 fn_8012E8BC(void*, int);
int fn_800CA3DC(const char*, f32, int);
}
#if TARGET_PC
struct C7 { u8 p[0xec]; FE10_P32(void) xec; u8 pf0[0x118 - 0xf0]; u8 x118; };
#else
struct C7 { u8 p[0xec]; void* xec; u8 pf0[0x118 - 0xf0]; u8 x118; };
#endif
static inline u8 clsOf(C7* t) { u8 v = t->x118; if ((s8)v == -1) return ((u8*)t->xec)[0xe1]; return v; }
#if TARGET_PC
class WK { public: uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
 void v08() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x08); } void v0C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x0C); } void v10() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x10); } void v14() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x14); } void v18() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x18); } void v1C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x1C); } void v20() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x20); } void v24() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x24); } void v28() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x28); } void v2C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x2C); } void v30() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x30); } void v34() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x34); } void v38() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x38); } void v3C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x3C); } void v40() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x40); } int v44() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x44); }
    u8 p4[0x1a]; s16 x1e; u8 p20[0x18]; u32 x38; u8 p3c[0x22]; s16 x5e; u8 p60[0x24]; FE10_P32(void) x84; };
#else
class WK { public: virtual void v08(); virtual void v0C(); virtual void v10(); virtual void v14(); virtual void v18(); virtual void v1C(); virtual void v20(); virtual void v24(); virtual void v28(); virtual void v2C(); virtual void v30(); virtual void v34(); virtual void v38(); virtual void v3C(); virtual void v40(); virtual int v44();
    u8 p4[0x1a]; s16 x1e; u8 p20[0x18]; u32 x38; u8 p3c[0x22]; s16 x5e; u8 p60[0x24]; void* x84; };
#endif
#pragma pool_strings off
static inline const char* grade(u8 i) {
    const char* t[] = {"\201|", "\202b", "\202a", "\202`"};
    return t[i];
}
static inline void grade2(u8 i, const char*& s) {
    const char* t[] = {"\201|", "\202b", "\202a", "\202`"};
    s = t[i];
}
#if TARGET_PC   /* list entry draw (fn_801E7E1C v54): the entry comes as a 32-bit Wii address in an int */
extern "C" void fn_801E8A84(WK* o, int x, int y, void* a, int t_, int e) {
    C7* t = (C7*)fe10_p32((u32)t_);
#else
extern "C" void fn_801E8A84(WK* o, int x, int y, void* a, C7* t, int e) {
#endif
    /*P*/
    int dy2;
    int yy;
    int v;
    const char* nm;
    s16 w;
    int kk;
    int c;
    int y2;
    int dy;
    int c0;
    const char* s;
    s16 pad;
    s16 h1;
    s16 h2;
    void* q;
/*E*/
    v = e != 0;
    if (v) {
        q = t->xec;
        if (fn_8012E390(o->x84) == q) v = 4;
    }
    nm = fn_80118C44(t->xec);
    pad = o->x1e;
    w = o->v44() - pad * 2;
    h1 = o->x5e;
    dy = (h1 - FONT->v50()) >> 1;
    h2 = o->x5e;
    dy2 = (h2 - fn_800CB0FC(-1, 1.0f)) >> 1;
    FONT->v18(x, y + dy, fn_801196F0(clsOf(t)));
    fn_8007E154();
    fn_8007E174(0, (u16)(o->x38 | 3));
    fn_8007E164();
    yy = y + dy2;
    fn_800CB278((s16)(x + FONT->v4C() + 2), (s16)yy, (u8)v, lbl_8036EEE0 + 5, nm);
    c = e != 0;
    kk = fn_8012E9B4(o->x84, t);
    if (c) {
        if (fn_8012E8BC(o->x84, (s8)kk) >= 3) c = 0x27;
    }
    grade2(fn_8012E8BC(o->x84, (s8)kk), s);
    fn_800CB278((s16)(x + w - fn_800CA3DC(s, 1.0f, -1) - 8), (s16)yy, (u8)c, lbl_8036EEE0 + 5, s);
    ALPHA(1.8f);
    fn_801D8ADC(x, (s16)(y + o->x5e - 8), w, 0x10);
    ALPHA(-1.8f);
}
