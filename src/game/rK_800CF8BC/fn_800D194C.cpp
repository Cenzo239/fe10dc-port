/* fn_800D194C: exact (round 18). Helpers from fn_800D1818.cpp (exported bodies removed). BarTopW is a wrapper that only sets the stack slot order of the two bar colours. */
#include "game/rK_800CF8BC/types.h"

#pragma use_lmw_stmw on

extern u32 lbl_804CB700;
extern char lbl_804CA488[4];
extern char lbl_804CA48C[8];
extern char lbl_804CA0C0[8];
extern const char* lbl_8037AB10[];
extern char lbl_80366474[];
extern u8 lbl_80383CC0[];
extern u8 lbl_80383C70[];
extern u8 lbl_80383D28[];
extern char lbl_80383D18[];

struct Color {
    u8 r, g, b, a;
};
static inline Color MkColor(u8 r, u8 g, u8 b, u8 a) {
    Color c;
    c.r = r;
    c.g = g;
    c.b = b;
    c.a = a;
    return c;
}

#if TARGET_PC
struct MovProc {
    u8 proc[0x30];
    FE10_P32(void) o30;
    int w;   /* 0x34 */
    int h;   /* 0x38 */
    u8 pad3C[4];
    u8 o40[0x10];
    int o50;
    int o54;
    u8 b58;
    u8 b59;
    u8 pad5A[2];
    FE10_P32(char) name; /* 0x5C */
};
#else
struct MovProc {
    u8 proc[0x30];
    void* o30;
    int w;   /* 0x34 */
    int h;   /* 0x38 */
    u8 pad3C[4];
    u8 o40[0x10];
    int o50;
    int o54;
    u8 b58;
    u8 b59;
    u8 pad5A[2];
    char* name; /* 0x5C */
};
#endif

#if TARGET_PC
struct CapMain {
    u8 proc[0x30];
    FE10_P32(char) o30;
    FE10_P32(void) o34;
    FE10_P32(void) o38;
    FE10_P32(void) o3C;
    u32 t;
};
#else
struct CapMain {
    u8 proc[0x30];
    char* o30;
    void* o34;
    void* o38;
    void* o3C;
    u32 t;
};
#endif

#if TARGET_PC
struct CapName {
    FE10_BP32(const char) name;          /* file data (caption list): big-endian, relocated */
    FE10_BP32(FE10_BP32(const char)) e;
};
#else
struct CapName {
    const char* name;
    const char** e;
};
#endif

#if TARGET_PC
struct ChapProc {
    u8 proc[0x30];
    int o30;
    FE10_P32(void) o34;
    int t;     /* 0x38 */
    u8 pad3C[4];
    s16 x;     /* 0x40 */
    s16 y;     /* 0x42 */
    char s44[0x3F];
    u8 b83;
    u8 b84;
    u8 b85;
};
#else
struct ChapProc {
    u8 proc[0x30];
    int o30;
    void* o34;
    int t;     /* 0x38 */
    u8 pad3C[4];
    s16 x;     /* 0x40 */
    s16 y;     /* 0x42 */
    char s44[0x3F];
    u8 b83;
    u8 b84;
    u8 b85;
};
#endif

static const Color k1 = {0, 0, 0, 0xFF};
static const Color k2 = {0, 0, 0, 0xFF};
extern "C" {
int fn_801D09F0();
void* fn_802356AC();
void fn_80236218(int);
int fn_8024DE78();
int fn_80236384(void*, int, int);
void fn_8023731C(void*);
void fn_80237364(void*);
int fn_80236680();
void* fn_80078D9C(int, char*, int);
void fn_80236738(void* buf);
int fn_80236A5C(int, int, int);
void fn_80237958(int, int);
void fn_80236CDC();
void fn_80083DC4(void*, int);
void fn_80083B78(void*);
void fn_8007E154();
void fn_8007E164();
void fn_8007E4E4(f32, f32, f32, f32);
void fn_8007E7DC(int);
void fn_8007E7E8(int);
void fn_8007E84C(int);
void fn_8007E174(void*, int);
void fn_8007E7B4();
#if TARGET_PC
FE10_PROTO void fn_8007E374(void*, p32arg, int);
#else
void fn_8007E374(void*, int, int);
#endif
void fn_800800D4(int);
void fn_80080388(f32, f32, f32, f32);
void fn_80080348(f32, f32, f32, f32);
void fn_80080368(f32, f32, f32, f32);
void fn_80080508(Color);
void fn_800804D4(int, int, int, int);
void fn_80080308();
#if TARGET_PC
void fn_80080928(const void*, const void*);   /* host definition takes pointers (rJ fn_8007DEE4.cpp) */
#else
void fn_80080928(void*, void*);
#endif
int fn_802373AC();
void fn_802373BC();
void fn_8023721C(void*, int, int, int, Color, int, int);
void fn_80236D3C();
void fn_8023662C();
void fn_80236334();
void fn_80079474(void*);
void fn_80078E24(void*);
int fn_8023F9F4(const char*);
void* fn_80081050(u8*, void*);
void* fn_800791B0(int);
void fn_802910CC(char*, const char*, int);
void* fn_80075FB4(u8*, int);
void* fn_80076F54(const char*);
char* fn_80291314(const char*, int);
int fn_80291C44(const char*, const char*);
u8* fn_8024BC94();
int fn_80290D04(char*, int, const char*, ...);
void fn_8023F1A0(char*, int);
void* fn_80085708(const char*);
#if TARGET_PC
FE10_PROTO struct ItemRec * fn_8010B100(p32arg);
#else
int fn_8010B100(int);
#endif
void fn_80081A90(void*);
void fn_800068A0(void*, char*);
f32 fn_8017F68C(int, f32, f32, f32, f32);
void fn_800D1B4C(MovProc* p, Color c, int a, int b, f32 f);
void fn_800D1818(MovProc* p);


static inline BOOL IsEnd(MovProc* p) {
    BOOL r = 0;
    if (p->b58 == 0) {
        r = fn_802373AC() == 3;
    }
    return r;
}

static inline void BarTop() {
    fn_800800D4(1);
    {
        int h = 0x34;
        fn_80080388(0.0f, 0.0f, 608.0f, h);
    }
    fn_80080508(k1);
    fn_80080308();
}

static inline void BarBottom() {
    fn_800800D4(1);
    {
        int y = 0x18C;
        fn_80080388(0.0f, y, 608.0f, 448.0f);
    }
    fn_80080508(k2);
    fn_80080308();
}

static inline void BarTopW() { BarTop(); }
static inline void Bars() {
    BarTopW();
    BarBottom();
}

void fn_800D194C(MovProc* p);
void fn_800D1B4C(MovProc* p, Color c, int a, int b, f32 f);

void fn_800D1CA4(MovProc* p);


static inline s8 Lang() {
    return fn_8024BC94()[0x1BC8];
}

static inline const char* LangStr() {
    s8 l = Lang();
    return l >= 0 ? lbl_8037AB10[l] : lbl_804CA0C0;
}

static inline void CapCreate(MovProc* p, const char* s) {
    u32 i;
    u32 cnt;
    CapName* n;
    CapMain* c;
    c = (CapMain*)fn_80081050(lbl_80383C70, p);
    c->o30 = 0;
    c->o34 = fn_80075FB4(lbl_80383D28, 0x80);
    c->o38 = 0;
    c->o3C = 0;
    c->t = 0;
    {
        u32* t = (u32*)fn_80076F54(lbl_80383D18);
#if TARGET_PC
        cnt = fe10_ld32(t); /* caption list: big-endian */
#else
        cnt = t[0];
#endif
        n = (CapName*)(t + 1);
    }
    for (i = 0; i < cnt; i++, n++) {
        if (fn_80291C44(n->name, fn_80291314(s, '/') + 1) == 0) {
            c->o30 = (char*)fn_800791B0(0x100);
            {
                const char* l = LangStr();
#if TARGET_PC
                fn_80290D04(c->o30, 0xFF, lbl_804CA48C, (const char*)n->e[0], l, (const char*)n->e[1]);
#else
                fn_80290D04(c->o30, 0xFF, lbl_804CA48C, n->e[0], l, n->e[1]);
#endif
            }
            c->o30[0xFF] = 0;
            if (fn_8023F9F4(c->o30) != 0x40000) {
                fn_8023F1A0(c->o30, 0x2080);
                c->o3C = n->e + 2;
                break;
            }
        }
    }
    if (c->o3C == 0) {
        fn_80083DC4(c, 2);
    }
}

void fn_800D1D14(const char* name, u8 a, u8 b);

void fn_800D1EDC(const char* name, int vol, u8 a, u8 b);
void fn_800D20A4();

void fn_800D20B0();

int fn_800D20EC();

int fn_800D2150();

void fn_800D2188(ChapProc* p);

void fn_800D2294(ChapProc* p);

}

/* ---- from rK_800CF8BC/wip/fn_800D1818.cpp ---- */
extern "C" {
/* fn_800D194C: ['DIFF fn_800D194C: 10 of 128 words differ'] */
void fn_800D194C(MovProc* p) {
    fn_8007E154();
    fn_8007E4E4((0x260 - p->w) / 2, (0x1C0 - p->h) / 2, 10.0f, 1.0f);
    fn_8007E7DC(0xFF);
    fn_8007E7E8(0x80);
    fn_8007E174(0, 0x12);
    fn_8007E164();
    if (fn_801D09F0() == 0 && p->b59) {
        Bars();
    }
    fn_8007E154();
    fn_8007E174(0, 0x410);
    fn_8007E164();
    fn_800800D4(0xC);
    fn_80080928(fn_800D1B4C, p);
    fn_80080308();
    fn_8007E154();
    fn_8007E7B4();
    fn_8007E164();
    if (IsEnd(p)) {
        fn_80083B78(p);
    }
    if (fn_802373AC() == 5) {
        fn_80083B78(p);
    }
}
}
