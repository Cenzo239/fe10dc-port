/* EQUIVALENT (register-only, round 19): fn_800A0998 at regs level (3 words: counter r28 for r29); round 12 fragment made self-contained, use_lmw_stmw on. */
/* Event lookups: 0x800A04C8.. */
#include "game/rD_8008E3B4/evflags.h"

extern "C" {

typedef struct EvFilter {
    s16 a;
    s16 b;
    s16 c;
    s16 d;
    s16 d2;
    u8 e;    /* 0xA */
} EvFilter;
extern EvFilter lbl_803E50B0;

extern u8 lbl_80381BD4[];
extern u8 lbl_80381B80[];
extern char lbl_80364B30[];
extern u8 lbl_803C8DA0[];
extern u32 lbl_804CB700;
#if TARGET_PC
typedef struct BattleCur {
    FE10_P32(u8) a;      FE10_P32(u8) b;      /* 0x04 */
    u8 pad8[0x18];
} BattleCur;
#else
typedef struct BattleCur {
    u8* a;      /* 0x00 */
    u8* b;      /* 0x04 */
    u8 pad8[0x18];
} BattleCur;
#endif
extern BattleCur lbl_803CA870;
#if TARGET_PC
FE10_PROTO void * fn_800C357C(void);
#else
int fn_800C357C(void);
#endif
void fn_80081A90(void* p);
int fn_800A0B1C(u8* p);
void* fn_801190C8(void* a, void* b, int c);
void* fn_80076F54(void* p);
void fn_8014BED4(void* ctx, void* p);
void* fn_8010B1D8(void* x);
#if TARGET_PC
struct RunBits { u32 b1 : 1; u32 b2 : 1; u32 b4 : 1; u32 pad : 29; };  /* host: Wii bit-field order (tools/port/bitfix.py) */
#else
struct RunBits { u32 pad : 29; u32 b4 : 1; u32 b2 : 1; u32 b1 : 1; };
#endif
u8* fn_800C3558(void);
u8* fn_800C3BC8(void* p);
void* fn_80081194(void* cls, void* parent);
char* fn_8009D948(void* p, int ofs);
int fn_800A0330(u8* p);
void fn_801D0D58(void* ctx, void* p);
int fn_801D0E18(void* ctx);
#if TARGET_PC
FE10_PROTO void fn_801D0C48(void* ctx, p32arg);
#else
void fn_801D0C48(void* ctx, int v);
#endif
int fn_801D0C88(void* ctx, void* v);
void* fn_8010B1B4(int v);

typedef int (*EvCond)(u8*);
#if TARGET_PC
typedef struct EvProc {
    u8 pad0[0x30];
    FE10_P32(u8) cur;     /* 0x30 */
    int kind;    /* 0x34 */
    fe10_field_t<EvCond> cond; /* 0x38 */
} EvProc;
#else
typedef struct EvProc {
    u8 pad0[0x30];
    u8* cur;     /* 0x30 */
    int kind;    /* 0x34 */
    EvCond cond; /* 0x38 */
} EvProc;
#endif

static inline BOOL evAny5(void)
{
    u8* p = fn_800C3BC8(NULL);
    while (p != NULL) {
        if ((int)p[0xc] == 5 && fn_800A0330(p)) {
            return 1;
        }
        p = fn_800C3BC8(p);
    }
    return 0;
}
int fn_800A04C8(void* parent, int c, int a, int b);

BOOL fn_800A05B0(int c, int a, int b);

int fn_800A0644(int a, int b);


static inline u8* evNth(int n)
{
    u8* p = fn_800C3BC8(NULL);
    int i = 0;
    while (p != NULL) {
        if ((int)p[0xc] == 0xe) {
            if (i++ == n) {
                break;
            }
        }
        p = fn_800C3BC8(p);
    }
    return p;
}
char* fn_800A074C(int n);

BOOL fn_800A07B8(int n);

BOOL fn_800A08F0(int n);


#pragma push
#pragma use_lmw_stmw on

int fn_800A0BE8(u8* a, u8* b, int c, void* parent);

int fn_800A0D20(u8* p);

#pragma pop

BOOL fn_800A0ED4(int c, int a, int b);


#pragma push
#pragma use_lmw_stmw on

int fn_800A0F68(u8* p);

#pragma pop

#pragma push
#pragma use_lmw_stmw on

int fn_800A1274(u8* p);


#pragma pop

int fn_800A15F4(u8* p);

static inline BOOL evAny13(void)
{
    u8* p = fn_800C3BC8(NULL);
    while (p != NULL) {
        if ((int)p[0xc] == 0x13 && fn_800A15F4(p)) {
            return 1;
        }
        p = fn_800C3BC8(p);
    }
    return 0;
}

static inline void evSet13(s8 a, s8 b)
{
    lbl_803E50B0.a = a;
    lbl_803E50B0.e = 0;
    lbl_803E50B0.b = b;
}

static inline void evSet13x(s8 a, s8 b)
{
    lbl_803E50B0.e = 0;
    lbl_803E50B0.a = a;
    lbl_803E50B0.b = b;
}
BOOL fn_800A1954(int a, int b);


#pragma push
#pragma use_lmw_stmw on
#pragma auto_inline off

int fn_800A19E4(u8* p);

#pragma pop

int fn_800A1BC8(u8* u, void* parent);


}

#pragma use_lmw_stmw on
/* ---- from build/tmp/r19hpbs/frag_da0998.cpp ---- */
extern "C" {
/* fn_800A0998 (from ../fn_800A04C8.cpp): 3 of 97 words: counter wants r29, ours r28. Inputs from ../fn_800A04C8.cpp. */
void fn_800A0998(int n, void* parent)
{
    /*P*/
    u8* p;
    void* proc;
    u32 h;
    const char* name;
    int i;
    FlagTable* q;
/*E*/
    p = evNth(n);
    lbl_803E50B0.e = 0;
    proc = fn_80081194(lbl_80381B80, parent);
    flagClrBit(&lbl_803CAB38, flagFind(&lbl_803CAB38, lbl_80364B30));
    lbl_804CB700 &= ~1;
    ((RunBits*)&lbl_804CB700)->b4 = 0;
#if TARGET_PC
    *(u32*)(fn_800C3558() + 0x20) = fe10_c32((const void*)(proc));
#else
    *(void**)(fn_800C3558() + 0x20) = proc;
#endif
    fn_801D0D58(fn_800C3558(), p);
    fn_801D0E18(fn_800C3558());
    if (fn_800C357C() == 0) {
        u8* c = fn_800C3558();
        u8 z = 0;
        *(int*)(c + 0x20) = z;
        lbl_803C8DA0[0xa1] = z;
        fn_80081A90(proc);
    }
}
}
