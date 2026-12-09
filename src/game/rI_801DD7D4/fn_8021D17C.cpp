/* fn_8021D17C: round m1, exact (from equiv/fn_8021D17C.cpp, sched 12 words). The fix: width and height
   through the wW/wH accessors in the setI2 call, and the centre through a setter inline
   setC(w, wW(w) >> 1, wH(w) >> 1) (arguments are evaluated last to first). */
#include "game/rI_801DD7D4/types.h"
#include "game/rI_801DD7D4/vobj.h"
#pragma auto_inline off

extern "C" {

void fn_80079210(void*);
void fn_801E2E00(void*, int);
void fn_80011CBC(void*, void*);
void fn_8021721C(void*);
void fn_80006EE0(void*);
#if TARGET_PC
FE10_PROTO void fn_8023F1A8(ptr32<const void>);
#else
void fn_8023F1A8(void*);
#endif
void fn_80111C24(void*, int);
void* fn_801E2204(void*, void*, void*);
void fn_8007E154(void);
#if TARGET_PC
FE10_PROTO void fn_8007E174(p32arg, u32);
#else
void fn_8007E174(int, u32);
#endif
void fn_8007E164(void);
extern void* lbl_8038FAA0[];

#if TARGET_PC   /* WF-family window: Wii layout (32-bit vptr word and pointer slots) */
struct W {
    FE10_P32(void) vt;
    int rc;
    s16 id;
    s16 x0, y0, x1, y1;
    s16 ix0, iy0, ix1, iy1;
    s16 a1a, a1c;
    s16 tx, ty;
};
#else
struct W {
    void* vt;
    int rc;
    s16 id;
    s16 x0, y0, x1, y1;
    s16 ix0, iy0, ix1, iy1;
    s16 a1a, a1c;
    s16 tx, ty;
};
#endif
static inline s16 wW(W* w) { return w->x1 - w->x0; }
static inline s16 wH(W* w) { return w->y1 - w->y0; }
static inline void setI2(W* w, int a, int b, int c, int d) { w->ix0 = a; w->iy0 = b; w->ix1 = c; w->iy1 = d; }
static inline void setI(W* w, s16 a, s16 b, s16 c, s16 d) { w->ix0 = a; w->iy0 = b; w->ix1 = c; w->iy1 = d; }

#define FREE_FN(name) \
void* name(void* p, int del) { \
    if (p != NULL && del > 0) { \
        fn_80079210(p); \
    } \
    return p; \
}

void fn_8021D0BC(W* w);

int fn_8021D108(u8* o);

u8 fn_8021D110(u8* o);

int fn_8021D118(u8* o);

void fn_8021D120(W* w);

int fn_8021D174(u8* o);

static inline void setC(W* w, s16 a, s16 b) { w->a1a = a; w->a1c = b; }
void fn_8021D17C(W* w) {
    setI2(w, 0, 0, wW(w), wH(w));
    w->tx = 0;
    w->ty = 0;
    setC(w, wW(w) >> 1, wH(w) >> 1);
}
void fn_8021D1CC(W* w);


extern char lbl_8038FB00[];
char* fn_8021D25C(void);

void* fn_8021D268(void* p, int del);

void fn_8021D2C0(W* w);

int fn_8021D33C(void);

void* fn_8021D344(u8* o);

struct XY { s16 x, y; };
void fn_8021D34C(u8* o, const XY* p);

void fn_8021D360(u8* o, s16 v);

#if TARGET_PC   /* WF-family window: Wii layout (32-bit vptr word and pointer slots) */
struct S6C { FE10_P32(void) vt; u8 p[0x5c]; FE10_P32(void) a60; FE10_P32(void) a64; FE10_P32(void) a68; };
#else
struct S6C { void* vt; u8 p[0x5c]; void* a60; void* a64; void* a68; };
#endif
static inline void s6cBody(S6C* o) {
    o->vt = lbl_8038FAA0;
    if (o->a60 != NULL) fn_80011CBC(fn_8021721C, o->a60);
    if (o->a64 != NULL) fn_80011CBC(fn_80006EE0, o->a64);
    if (o->a68 != NULL) fn_80011CBC(fn_8023F1A8, o->a68);
    fn_801E2E00(o, 0);
}
S6C* fn_8021D368(S6C* o, int del);

int fn_8021D41C(void);

void fn_8021D424(u8* o, s16 v);

S6C* fn_8021D628(S6C* o, int del);

S6C* fn_8021D72C(S6C* o, int del);

struct WX { W w; u8 p[0x5a - sizeof(W)]; };
void fn_8021D8A0(u8* o);

u32 fn_8021DA50(void* o);

void fn_801DBDF0(int, int, u32);
void fn_801DC2B0(int, int, int, int, int);
void fn_801DC7B0(int, int, int, int, int);
void fn_801DC220(int, int, int);
class VW : public VO0N { };
void fn_8021DA8C(VO0N* o);

void fn_8021E6CC(VO0N* o);

void fn_8021EA18(VO0N* o);

void fn_8021ECC8(VO0N* o);

#if TARGET_PC
class V343 { public:
 uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
 int v08() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x08); } int v0C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x0C); } int v10() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x10); } int v14() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x14); } int v18() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x18); } int v1C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1C); }
 int v20() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x20); } int v24() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x24); } int v28() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x28); } int v2C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x2C); } int v30() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x30); } int v34(int a0) { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x34, a0); }
};
#else
class V343 { public:
 virtual int v08(); virtual int v0C(); virtual int v10(); virtual int v14(); virtual int v18(); virtual int v1C();
 virtual int v20(); virtual int v24(); virtual int v28(); virtual int v2C(); virtual int v30(); virtual int v34(int);
};
#endif
void fn_8021F084(V343* o, int a);

void fn_8021F30C(W* w);

void fn_8021F388(W* w);



f32 fn_80120524(void*, int n);
f32 fn_8021DA10(void* a, void* b);

void fn_8021F418(W* w);

void fn_80220DA0(void);


void* fn_801E5640(void*, int, int);
void* fn_801E041C(const char*, const char*);
void* fn_800D5448(void*, void*, int);
void fn_800D0AE4(int, int);
void fn_801E4F50(void*, void*, int);
void fn_801E5558(void*, void*, int);
void fn_80083DC4(void*, int);
void fn_80083B78(void*);
extern u8 lbl_803CA870[0x130];
extern char lbl_80371CCC[];
#if TARGET_PC   /* Wii layout: 32-bit pointer slots */
struct Sc2 { u8 p[0x40]; u8 a40; u8 p41[3]; int a44; FE10_P32(void) a48; FE10_P32(void) a4c; FE10_P32(void) a50; FE10_P32(void) a54; struct Sc2_a58_t { u8 p[0x40]; FE10_P32(void) a40; f32 a44; int a48; }; FE10_P32(Sc2_a58_t) a58; };
#else
struct Sc2 { u8 p[0x40]; u8 a40; u8 p41[3]; int a44; void* a48; void* a4c; void* a50; void* a54; struct { u8 p[0x40]; void* a40; f32 a44; int a48; }* a58; };
#endif
#if TARGET_PC
struct Wi { u8 p[0x40]; FE10_P32(const char) a40; u8 p44[0x20]; FE10_P32(const char) a64; };
#else
struct Wi { u8 p[0x40]; const char* a40; u8 p44[0x20]; const char* a64; };
#endif
static inline void setHelp(void* s, const char* const& str) { Wi* h = (Wi*)fn_801E5640(s, -0x1000, 0); if (h != NULL) h->a64 = str; }
void fn_80220DA4(Sc2* s);

void fn_80220E5C(Sc2* s);

extern char lbl_803CAB38[];
u8* fn_80060728(void*);
#if TARGET_PC
FE10_PROTO void fn_801E7938(void*, p32arg);
#else
void fn_801E7938(void*, int);
#endif
#define HLP5(name, off) \
void name(Sc2* s) { \
    void* w = fn_801E5640(s, 0x81, 0); \
    switch (s->a40) { \
    case 5: \
        if (w != NULL) fn_801E7938(w, *(int*)(fn_80060728(lbl_803CAB38) + off)); \
    } \
    fn_80083DC4(s, s->a40); \
}



#if TARGET_PC
FE10_PROTO void* fn_80081050(void*, p32arg);
FE10_PROTO void* fn_80081194(void*, p32arg);
#else
void* fn_80081050(void*, int);
void* fn_80081194(void*, int);
#endif
void fn_801E4094(void*);
extern void* lbl_8038FC40[];
struct P5C { u8 p[0x40]; u8 a40; int b, c, d, e, f, g; };
static inline P5C* mk5C(int x) {
    P5C* o;
    if (x != 0) {
        o = (P5C*)fn_80081194(lbl_8038FC40, x);
    } else {
        o = (P5C*)fn_80081050(lbl_8038FC40, x);
    }
    if (o != NULL) {
        fn_801E4094(o);
        o->a40 = 0; o->b = 0; o->c = 0; o->d = 0; o->e = 0; o->f = 0; o->g = 0;
    }
    return o;
}
P5C* fn_80221EBC(int x);

P5C* fn_80221F44(int x);

f32 fn_8017F68C(f32, f32, f32, f32, int);
#if TARGET_PC
struct S38 { u8 p[0x30]; FE10_P32(u8) a30; int a34; };
#else
struct S38 { u8 p[0x30]; u8* a30; int a34; };
#endif
void fn_80221FD8(S38* o);

int fn_80120378(void*);
f32 fn_80062850(void*);
int fn_8021FEC8(void* o);

void fn_8002BCC4(void*);
int fn_80058718(void);
void fn_80186E4C(void*, void*);
void fn_80186EEC(void*, void*);
extern char lbl_803C8E80[];
void fn_80220FD4(void* a);

int fn_8011B8A4(void*);
void fn_8007E164x(void);
#if TARGET_PC
FE10_PROTO void fn_801080CC(void*, int, int, int, p32arg);
#else
void fn_801080CC(void*, int, int, int, int);
#endif
#if TARGET_PC
struct ItemRef { FE10_P32(void) p; u8 a; bool b; };
#else
struct ItemRef { void* p; u8 a; bool b; };
#endif
#if TARGET_PC
class V3018 { public:
 uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
 int v08() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x08); } int v0C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x0C); } int v10() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x10); } int v14() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x14); } int v18(void* a0) { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x18, a0); } int v1C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1C); }
 int v20() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x20); } int v24() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x24); } int v28() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x28); } int v2C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x2C); } int v30() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x30); } int v34(void* a0) { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x34, a0); }
};
#else
class V3018 { public:
 virtual int v08(); virtual int v0C(); virtual int v10(); virtual int v14(); virtual int v18(void*); virtual int v1C();
 virtual int v20(); virtual int v24(); virtual int v28(); virtual int v2C(); virtual int v30(); virtual int v34(void*);
};
#endif
#if TARGET_PC   /* WF-family window: Wii layout (32-bit vptr word and pointer slots) */
struct WZ { FE10_P32(void) vt; int rc; s16 id; s16 x0, y0, x1, y1; s16 ix0, iy0, ix1, iy1; s16 a1a, a1c; s16 tx, ty; u8 p22[0x16]; u32 flags; u8 p3c[4]; FE10_P32(void) a40; u8 p44[4]; FE10_P32(void) a48; };
#else
struct WZ { void* vt; int rc; s16 id; s16 x0, y0, x1, y1; s16 ix0, iy0, ix1, iy1; s16 a1a, a1c; s16 tx, ty; u8 p22[0x16]; u32 flags; u8 p3c[4]; void* a40; u8 p44[4]; void* a48; };
#endif
static inline int isZ(u8 v) { return v == 0; }
#define DRAWREF(name, fld) \
void name(V3018* o, void* a) { \
    WZ* w = (WZ*)o; \
    ItemRef r; \
    o->v30(); \
    o->v18(a); \
    fn_8007E154(); \
    fn_8007E174(0, (u16)(w->flags | 3)); \
    fn_8007E164(); \
    { int x = w->tx; int y = w->ty; \
    r.p = w->fld; \
    r.a = 2; \
    r.b = 0; \
    if (r.p != NULL) r.b = *((u8*)r.p + 0x20) == 0; \
    fn_801080CC(&r, 1, x, y, 0); } \
    o->v34(a); \
}



static inline f32 uc2(void* a, int b) {
    f32 v = fn_80120524(a, b);
    if (v < 1.0f) v = 1.0f;
    return v;
}
static inline f32 unlockCost(void* a, int b) {
    f32 v;
    if (b == 0) {
        v = 0.0f;
    } else {
        v = uc2(a, b);
    }
    return v;
}
#if TARGET_PC
struct S4C2 { u8 p[0x40]; FE10_P32(void) a40; u8 p44[4]; int a48; };
#else
struct S4C2 { u8 p[0x40]; void* a40; u8 p44[4]; int a48; };
#endif
bool fn_8021D964(const S4C2* o);

extern "C" double __fabs(double);
#if TARGET_PC
struct S48 { u8 p[0x40]; f32 a40; FE10_P32(u8) a44; };
#else
struct S48 { u8 p[0x40]; f32 a40; u8* a44; };
#endif
bool fn_8021E9A4(const S48* o);

extern char lbl_80371B80[];
int fn_8024F92C(const char*);
void fn_80255060(const char*, f32);
void fn_80253EE4(const char*, f32);
#if TARGET_PC
FE10_PROTO ptr32<void> fn_80127A90(void*);
#else
void* fn_80127A90(void*);
#endif
#if TARGET_PC
FE10_PROTO void fn_801C6D94(ptr32<const void>, f32, f32, f32);
#else
void fn_801C6D94(void*, f32, f32, f32);
#endif
static inline void sfxLoop(const char* s) {
    if ((s8)fn_8024F92C(s) < 0) fn_80253EE4(s, 0.0f);
}
void fn_8021EA80(V3018* o0, void* a);


#if TARGET_PC
FE10_PROTO int fn_8011B680(void*, p32arg);
FE10_PROTO void fn_8011B32C(void*, p32arg);
#else
int fn_8011B680(void*, int);
void fn_8011B32C(void*, int);
#endif
void fn_8011A36C(void*);
#if TARGET_PC
FE10_PROTO void fn_8011AD1C(void*, p32arg, int, int);
#else
void fn_8011AD1C(void*, int, int, int);
#endif
u8 fn_8011AB30(void*);
void fn_801E2E00(void*, int);
#if TARGET_PC
struct Pan { u8 p[0x5c]; FE10_P32(u8) a5c; int a60; int a64; s16 a68; u8 p6a[2]; f32 a6c; };
#else
struct Pan { u8 p[0x5c]; u8* a5c; int a60; int a64; s16 a68; u8 p6a[2]; f32 a6c; };
#endif
#if TARGET_PC
struct Tw { u8 p[0x30]; FE10_P32(Pan) a30; int a34; int a38; };
#else
struct Tw { u8 p[0x30]; Pan* a30; int a34; int a38; };
#endif
static inline void twOff(Tw* o) {
    u8* u = o->a30->a5c;
    if (fn_8011B680(u + 300, o->a38) != 0) {
        fn_8011B32C(u + 300, o->a38);
        fn_8011A36C(u + 300);
    }
}
static inline void twOn(Tw* o) {
    u8* u = o->a30->a5c;
    if (fn_8011B680(u + 300, o->a38) == 0) {
        fn_8011AD1C(u + 300, o->a38, 2, 0);
    }
}
void fn_80222064(Tw* o);

static inline int twLt(Tw* o) {
    s16 c = o->a30->a68;
    return c < fn_8011AB30(o->a30->a5c + 300);
}
int fn_802220C4(Tw* o);

void fn_80222114(Tw* o);

void fn_802221EC(Tw* o);

void fn_80222210(Tw* o);

void fn_8022227C(Tw* o);

void fn_80222308(Tw* o);

void fn_80222368(Tw* o);

void fn_80222440(Tw* o);

void fn_802224D0(Tw* o);

void* fn_8022253C(void* p, int del);

void fn_80222594(W* w);

#if TARGET_PC
struct WL { u8 p[0x1e]; s16 tx, ty; u8 p22[0x50 - 0x22]; s16 cur; u8 p52[6]; s16 rowH; u8 p5a[2]; FE10_P32(u8) a5c; };
#else
struct WL { u8 p[0x1e]; s16 tx, ty; u8 p22[0x50 - 0x22]; s16 cur; u8 p52[6]; s16 rowH; u8 p5a[2]; u8* a5c; };
#endif
u32 fn_802228B8(const WL* o);

void fn_80222A10(WL* o, u8* u);

extern void* lbl_8038FDC8[];
void fn_80222A58(WL* o, int k, int par);

#if TARGET_PC
struct F7C { u8 p[0x78]; FE10_P32(u8(void*, void*)) f; FE10_P32(void) arg; };
#else
struct F7C { u8 p[0x78]; u8 (*f)(void*, void*); void* arg; };
#endif
u32 fn_80222C18(F7C* o, void* a);

#if TARGET_PC
struct F84 { u8 p[0x80]; FE10_P32(u8(void*, void*)) f; FE10_P32(void) arg; };
#else
struct F84 { u8 p[0x80]; u8 (*f)(void*, void*); void* arg; };
#endif
u32 fn_80223B30(F84* o, void* a);

void fn_80072ACC(int, int, int, int, int, int, int);
void fn_80222E08(void* o, int x, int y, int w, int h, int c);

void fn_80223C60(void* o, int x, int y, int w, int h, int c);

void fn_802236C8(VO0N* o);

void fn_802248A4(VO0N* o);

void fn_801D7014(int, int, int, int, u32);
void fn_80223C8C(VO0N* o);

int fn_80224C9C(void);

s16 fn_80224CA4(const u8* o);

void fn_80224CC4(void);

void fn_80224CC8(void);

#if TARGET_PC
struct LN { FE10_P32(LN) prev; FE10_P32(LN) next; FE10_P32(void) val; };
#else
struct LN { LN* prev; LN* next; void* val; };
#endif
#if TARGET_PC
struct LS { int size; FE10_P32(LN) prev; FE10_P32(LN) next; };
#else
struct LS { int size; LN* prev; LN* next; };
#endif
static inline void lsClear(LS* l) {
    LN* p = l->next;
    LN* e = (LN*)&l->prev;
    if (p != e) {
        LN* last = e->prev;
        p->prev->next = last->next;
        last->next->prev = p->prev;
        while (p != e) {
            LN* t = p;
            p = p->next;
            fn_80079210(t);
            l->size--;
        }
    }
}
void fn_80223870(u8* o);

struct LSO { u8 pad[0x74]; LS l; };
void* fn_802250A0(u8* o, int del);

}