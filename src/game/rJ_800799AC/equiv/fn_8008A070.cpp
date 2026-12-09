/* fn_8008A070: functionally equal (regs level per tools/check_regs.py; registers differ from the original). From rD_8008E3B4/wip/fn_rD12_near.cpp (parent fn_80089AA8.cpp). */
/* symcheck: (a) block 2: temporaries in other volatile registers, the stored counter is equal; leftover r3 at blr of a void function (clean with --ret=none). */
/* Game RNG, fatal handler, MemStream methods, system font metrics: 0x80089AA8..0x8008B19C. */
#include "game/rD_8008E3B4/types.h"

#define VSLOT(n) virtual void v##n();
#if TARGET_PC
class PadObj4 {
public:
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    void v08() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x08); } void v0C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x0C); } void v10() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x10); } void v14() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x14); } void v18() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x18); }
    int v1C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1C); }                           
    void v20() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x20); }
    int v24() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x24); }                           
};
#else
class PadObj4 {
public:
    VSLOT(08) VSLOT(0C) VSLOT(10) VSLOT(14) VSLOT(18)
    virtual int v1C();                 /* 0x1C */
    VSLOT(20)
    virtual int v24();                 /* 0x24 */
};
#endif

extern "C" {

typedef struct Rng {
    u16 a;
    u16 b;
    u16 c;
} Rng;
extern Rng lbl_804CB5D0;
extern u32 lbl_804CB5D8;
extern u32 lbl_804CB700;
extern volatile u32 lbl_804CB5F4;
extern s16 lbl_804CA3C8;
extern u32 lbl_804CB5E0;
extern PadObj4* lbl_804CB5B8;
typedef struct U16x8 { u16 v[8]; } U16x8;
extern U16x8 lbl_803625B0;

static inline u16 rnd(void)
{
    u16 t = (lbl_804CB5D0.b << 11) + (lbl_804CB5D0.a >> 5);
    lbl_804CB5D0.c = lbl_804CB5D0.c << 1;
    if (lbl_804CB5D0.b & 0x8000) {
        lbl_804CB5D0.c++;
    }
    t ^= lbl_804CB5D0.c;
    lbl_804CB5D0.c = lbl_804CB5D0.b;
    lbl_804CB5D0.b = lbl_804CB5D0.a;
    lbl_804CB5D0.a = t;
    return t;
}

void fn_80089AA8(u32 x);

int fn_80089C1C(void);

int fn_80089C88(int n);

int fn_80089CF4(int a, int b);

BOOL fn_80089D68(int v);

BOOL fn_80089DE8(int v);

u32 fn_80089ED0(void);

void fn_8033111C(int a);
void fn_80330F9C(void);
void fn_80330018(void);
void fn_80303CB4(void);
void fn_80236D3C(void);
void fn_8023662C(void);
void fn_80236334(void);
void fn_800226C0(void);
void fn_803208BC(int a, int b, int c, int d);
u8* fn_8024BC94(void);
void fn_8024F2F4(void);
void fn_8024F364(void);
void fn_8002277C(void);
void fn_8024D810(void);
void fn_802FAFA8(void);
void fn_80023170(void);
void fn_8007A734(void);
u32 fn_800226A0(void);
u32 fn_8031F69C(void);
void fn_80320548(u32 x);
void fn_8031E34C(void);
void fn_80322F58(u32 x);
void fn_8031E5B8(u32 x);
void fn_8031E644(void);
void fn_8031E3F4(void);

void fn_80089EF0(void);


#if TARGET_PC
typedef struct MemStream {   /* host layout of rD fn_80089AA8.cpp (memory-stream family) */
    u8* base;     /* 0x00 */
    u8* cur;      /* 0x08 */
    u32 size;     /* 0x10 */
    u32 sizeHi;   /* 0x14 */
    u8 owned;     /* 0x18 */
    void* vtbl;   /* 0x20 */
} MemStream;
#else
typedef struct MemStream {
    u8* base;     /* 0x00 */
    u8* cur;      /* 0x04 */
    u32 size;     /* 0x08 */
    u8 owned;     /* 0x0C */
    void* vtbl;   /* 0x10 */
} MemStream;
#endif

static inline u8 sGet(MemStream* s)
{
    return *s->cur++;
}

int fn_8008A1B4(MemStream* s);

int fn_8008A1DC(MemStream* s);


f32 fn_8008A31C(MemStream* s);

u32 strlen(const char* s);


extern u8 lbl_803810B0[];
void* fn_80077064(u32 size);

MemStream* fn_8008A4B0(MemStream* s, u32 size);

static inline BOOL sEq(MemStream* s, char* m)
{
    s8 c = sGet(s);
    return c == *m;
}

BOOL fn_8008A518(MemStream* s, char* m);

static inline void sPut(MemStream* s, u8 v)
{
    *s->cur++ = v;
}

void fn_8008A5E4(MemStream* s, u32 v);

void fn_8008A628(MemStream* s, int pad, u64 v);

void fn_8008A820(MemStream* s, u8* m);


void fn_8008A868(void);
typedef struct Glyph {
    u8 pad0[0x120];
    u16 code;   /* 0x120 */
    u16 width;  /* 0x122 */
    u8 pad124[0x1c];
} Glyph;
#if TARGET_PC
typedef struct SysFont {
    FE10_P32(Glyph) glyphs;
    int count;
} SysFont;
#else
typedef struct SysFont {
    Glyph* glyphs;
    int count;
} SysFont;
#endif
extern SysFont lbl_804CB5E8;
extern u8* lbl_80381190[0x10];
u32 fn_8031C044(void);

void fn_8008AEA8(void);

void* fn_8008AECC(int i);

static inline BOOL isDbcs(const u8* p)
{
    u8 c = p[0];
    if ((c >= 0x81 && c <= 0x9f) || (c >= 0xe0 && c <= 0xfc)) {
        c = p[1];
        if ((c >= 0x40 && c <= 0x7e) || (c >= 0x80 && c <= 0xfc)) {
            return 1;
        }
    }
    return 0;
}

#pragma push
#pragma use_lmw_stmw on
#pragma pop

int fn_8008B08C(const char* s);

}


/* ---- fn_8008A070 ---- */
extern "C" {
/* fn_8008A070 (from ../fn_80089AA8.cpp): 6 of 32 words: volatile registers around the -(b == a) mask. */
void fn_8008A070(void)
{
    int a = lbl_804CB5B8->v1C();
    int b = lbl_804CB5B8->v24();
    lbl_804CB5E0 = -(b == a) & (lbl_804CB5E0 + 1);
    if ((int)lbl_804CB5E0 >= 0x3c) {
        lbl_804CA3C8 = 0;
    }
}
}
