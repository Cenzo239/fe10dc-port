/* Title-screen intro movies (FE10Intro.bin): procs that play character intro scenes. */
#include "game/rN_8025EEF0/types.h"

#pragma use_lmw_stmw on

extern "C" {

void* fn_80083B84(void* cls);
#if TARGET_PC
FE10_PROTO ptr32<void> fn_80011F0C(void);
#else
void* fn_80011F0C(void);
#endif
void* fn_80012308(void* a, void* b);
#if TARGET_PC
FE10_PROTO void fn_80022254(void* a, ptr32<const void>);
#else
void fn_80022254(void* a, void* b);
#endif
void* fn_80007F3C(void* a);
#if TARGET_PC
FE10_PROTO void fn_80014E24(void* a, const char* name, void* fn, p32arg);
#else
void fn_80014E24(void* a, const char* name, void* fn, int n);
#endif
u8 fn_80244D88(void);
void* fn_800E3810(const char* s, void* parent);
int fn_800E44CC(void);
void fn_80083B78(void* p);
void fn_80083DC4(void* p, int label);
void fn_800CD4A4(int a);
#if TARGET_PC
FE10_PROTO void* fn_800AAD1C(p32arg);
#else
void* fn_800AAD1C(int a);
#endif
void fn_800AAB14(void* a, int b);
void fn_800AAB8C(void* a, int b);
#if TARGET_PC
FE10_PROTO void fn_800AA4C0(void* a, p32arg, int c);
#else
void fn_800AA4C0(void* a, int b, int c);
#endif
void fn_80081A90(void* a);
void fn_800A99C4(void* scene);
void fn_8014C64C(void);
void fn_8001D424(void* p);
void fn_800761F0(void* p);
void fn_800763E0(const char* s);
void fn_800A8B70(void);
void fn_80252418(const char* s, f32 v);
void fn_80250E38(int a, f32 b, f32 c);
void fn_80250F0C(int a, f32 b, f32 c);
void fn_800B8810(void* p);
void fn_800B8154(void* p);

extern u8 lbl_80391E80[];
extern char lbl_8037307C[];

#if TARGET_PC
struct UnitAnimCmd {
    u8 pad[0x14];
    FE10_P32(u8) u;  /* 0x14 */
};
#else
struct UnitAnimCmd {
    u8 pad[0x14];
    u8* u;  /* 0x14 */
};
#endif

static inline void* unitOf(void) {
    u8* p = (u8*)fn_80083B84(lbl_80391E80);
    if (p != 0) {
#if TARGET_PC
        return fe10_p32(*(u32*)(p + 0x70));
#else
        return *(void**)(p + 0x70);
#endif
    }
    return 0;
}

void fn_8026A724(void*, void*, UnitAnimCmd* c) {
    void* obj;
    u16 old;
    void* m;
    u8* u;
    obj = unitOf();
    u = c->u;
    if (obj != 0 && u != 0) {
        m = fn_80011F0C();
        old = *(u16*)(u + 4);
        *(u16*)(u + 4) = 0;
        fn_80022254(fn_80012308(obj, u), m);
        *(u16*)(u + 4) = old;
    }
}

void fn_8026A7C4(void*, void*, UnitAnimCmd* c) {
    void* obj;
    u16 old;
    void* m;
    u8* u;
    obj = unitOf();
    u = c->u;
    if (obj != 0 && u != 0) {
        m = fn_80011F0C();
        old = *(u16*)(u + 4);
        *(u16*)(u + 4) = 1;
        fn_80022254(fn_80012308(obj, u), m);
        *(u16*)(u + 4) = old;
    }
}

void fn_8026A864(void*, void*, UnitAnimCmd* c);

void fn_8026A94C(void** p) {
#if TARGET_PC
    void* o = fn_80007F3C(fe10_p32(*(u32*)fe10_p32(((u32*)p)[12])));  /* host: 32-bit slots (proc +0x30, then +0) */
#else
    void* o = fn_80007F3C(*(void**)p[12]);
#endif
    fn_80014E24(o, lbl_8037307C + 4, (void*)fn_8026A724, 2);
    fn_80014E24(o, lbl_8037307C + 0xB, (void*)fn_8026A7C4, 2);
    fn_80014E24(o, lbl_8037307C + 0x12, (void*)fn_8026A864, 2);
}

#if TARGET_PC
struct IntroProc {
    u8 pad[0x54];
    u8 skip;     /* 0x54 */
    u8 m55;
    u8 m56;      /* 0x56 */
    u8 pad57[0x60 - 0x57];
    s16 t;       /* 0x60 */
    s16 dur;     /* 0x62 */
    u8 pad64[0x6C - 0x64];
    FE10_P32(void) m6C;   FE10_P32(void) m70;   FE10_P32(u8) m74;     FE10_P32(void) m78;   /* 0x78 */
};
#else
struct IntroProc {
    u8 pad[0x54];
    u8 skip;     /* 0x54 */
    u8 m55;
    u8 m56;      /* 0x56 */
    u8 pad57[0x60 - 0x57];
    s16 t;       /* 0x60 */
    s16 dur;     /* 0x62 */
    u8 pad64[0x6C - 0x64];
    void* m6C;   /* 0x6C */
    void* m70;   /* 0x70 */
    u8* m74;     /* 0x74 */
    void* m78;   /* 0x78 */
};
#endif

void fn_8026AB04(IntroProc* p) {
    fn_800761F0(p->m78);
    fn_8001D424(p->m6C);
    fn_800763E0(lbl_8037307C + 0x19);
    fn_800A8B70();
    fn_80252418(lbl_8037307C + 0x49, 2000.0f);
    fn_80250E38(0, 1.0f, 0.0f);
    fn_80250F0C(0, 1.0f, 0.0f);
}

#if TARGET_PC
struct ScriptObj { u8 pad[0x30]; FE10_P32(u8) d; };
#else
struct ScriptObj { u8 pad[0x30]; u8* d; };
#endif

void fn_8026AC20(void* parent) {
    ScriptObj* o = (ScriptObj*)fn_800E3810(lbl_8037307C + 0x54, parent);
    if (o != 0) {
        *(s16*)(o->d + 8) = 200;
#if TARGET_PC
        *(u32*)(o->d + 0x98) = fe10_c32((const void*)((void*)fn_8026A94C));
#else
        *(void**)(o->d + 0x98) = (void*)fn_8026A94C;
#endif
        *(u32*)(o->d + 0x18) &= ~0x8000;
    }
}

static inline void introSkip(IntroProc* p) {
    if ((lbl_804CB5B8->v48() & 0xFFF0) != 0) {
        p->skip = 1;
        fn_80083B78(p);
        if ((lbl_804CB5B8->v48() & 0x800) != 0) {
            fn_800CD4A4(4);
        } else {
            fn_800CD4A4(5);
        }
    }
}

void fn_8026AC84(IntroProc* p) {
    if (fn_800E44CC() == 0) {
        fn_80083B78(p);
    } else {
        introSkip(p);
    }
}

void fn_8026AD20(IntroProc* p) {
    if (p->skip != 0) {
        fn_80083DC4(p, 4);
    }
}

void fn_8026AE04(IntroProc* p) {
    if (fn_800E44CC() == 0) {
        fn_80083B78(p);
    } else {
        introSkip(p);
    }
}

void fn_8026AEA0(IntroProc* p) {
    if (p->skip != 0) {
        fn_80083DC4(p, 4);
    }
}

void fn_8026AEB8(IntroProc* p) {
    void* a = fn_800AAD1C(4);
    fn_800AAB14(a, 3);
    fn_800AAB8C(a, 1);
#if TARGET_PC
    fn_800AA4C0(a, fe10_ld32(p->m74 + 0xC), p->m56);
#else
    fn_800AA4C0(a, *(int*)(p->m74 + 0xC), p->m56);
#endif
    fn_80081A90(a);
}

void fn_8026B1A4(IntroProc* p) {
    fn_800A99C4(p);
    lbl_804CB878 &= ~0x2000;
    fn_8014C64C();
    fn_8001D424(p->m70);
    if (p->skip != 0) {
        fn_80083DC4(p, 4);
    }
}

void fn_8026B0E8(u8* q) {
    IntroProc* p = (IntroProc*)q;
#if TARGET_PC
    fn_800B8810(((void*)fe10_p32(*(u32*)(q + 0x40))));
#else
    fn_800B8810(*(void**)(q + 0x40));
#endif
#if TARGET_PC
    fn_800B8154(((void*)fe10_p32(*(u32*)(q + 0x40))));
#else
    fn_800B8154(*(void**)(q + 0x40));
#endif
    if (++p->t >= p->dur) {
        fn_80083B78(p);
    } else {
        introSkip(p);
    }
}


void* fn_80075D78(const char* s);
void* fn_8001D3B4(const char* s);
const char* fn_800D0DBC(const char* s);
void* fn_80177260(void* p);
void fn_800A8660(void);
u8* fn_80077064(const char* s);
int fn_80109A2C(void* p);
void* fn_80060728(void* p);
void fn_80109744(void* p);
void fn_801097FC(void* p);
#if TARGET_PC
FE10_PROTO int fn_800A64AC(p32arg);
#else
int fn_800A64AC(int a);
#endif
int fn_80290DDC(char* b, const char* f, ...);
void fn_800A947C(void* scene);
extern u8 lbl_803CAB38[];
extern u8 lbl_804CC038;

#if TARGET_PC
struct GameCfg { u32 rest : 27; u32 mode : 2; u32 f0 : 3; };  /* host: Wii bit-field order (tools/port/bitfix.py) */
#else
struct GameCfg { u32 f0 : 3; u32 mode : 2; u32 rest : 27; };
#endif

struct IntroEnt { u8 id; u8 pad[0x3F]; };
#define INTRO_NAME (lbl_8037307C + 0x3F)

void fn_8026AD38(u8* q) {
    char buf[0x48];
    IntroProc* p = (IntroProc*)q;
    int i = *(s16*)(q + 0x5E);
    u8* b = fn_80077064(lbl_8037307C + 0x3F) + 4;
    p->m74 = b + i * 0x40;
#if TARGET_PC
    p->m56 = fn_800A64AC(fe10_ld32(p->m74 + 0x14)); /* intro table: file data, big-endian */
#else
    p->m56 = fn_800A64AC(*(int*)(p->m74 + 0x14));
#endif
#if TARGET_PC
    fn_80290DDC(buf, lbl_8037307C + 0x65, (const char*)fe10_p32(fe10_ld32(p->m74 + 0x18)));
#else
    fn_80290DDC(buf, lbl_8037307C + 0x65, *(int*)(p->m74 + 0x18));
#endif
    p->m70 = fn_8001D3B4(buf);
    ScriptObj* o = (ScriptObj*)fn_800E3810(lbl_8037307C + 0x72, p);
    if (o != 0) {
        *(s16*)(o->d + 8) = 200;
#if TARGET_PC
        *(u32*)(o->d + 0x98) = fe10_c32((const void*)((void*)fn_8026A94C));
#else
        *(void**)(o->d + 0x98) = (void*)fn_8026A94C;
#endif
        *(u32*)(o->d + 0x18) &= ~0x8000;
    }
}



}
