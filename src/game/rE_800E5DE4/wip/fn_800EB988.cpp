/* fn_800EB988: 3 of 123 words (n is r26, r28 in the original). fn_800EBE80: 8 of 146 words (return temp and copy of the fn_800D5B4C Vec are swapped on the stack).
 * fn_800EBB74 from this file is matched in ../fn_800EBB74.cpp. */
#include "game/rE_800E5DE4/types.h"
#pragma auto_inline off

#if TARGET_PC
class Pad {
public:
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    void v0() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x08); }
    void v1() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x0C); }
    void v2() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x10); }
    void v3() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x14); }
    void v4() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x18); }
    void v5() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x1C); }
    void v6() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x20); }
    void v7() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x24); }
    void v8() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x28); }
    void v9() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x2C); }
    void v10() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x30); }
    void v11() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x34); }
    void v12() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x38); }
    void v13() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x3C); }
    void v14() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x40); }
    void v15() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x44); }
    void v16() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x48); }
    void v17() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x4C); }
    void v18() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x50); }
    void v19() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x54); }
    void v20() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x58); }
    void v21() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x5C); }
    void v22() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x60); }
    void v23() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x64); }
    void v24() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x68); }
    void v25() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x6C); }
    void v26() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x70); }
    void v27() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x74); }
    void v28() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x78); }
    void v29() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x7C); }
    void v30() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x80); }
    void v31() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x84); }
    void v32() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x88); }
    void v33() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x8C); }
    void v34() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x90); }
    void v35() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x94); }
    void v36() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x98); }
    void v37() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x9C); }
    void v38() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0xA0); }
    void v39() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0xA4); }
    void Rumble(int a0) { return fe10_vcall_vt<void>(this, this->fe10_vt, 0xA8, a0); }
};
#else
class Pad {
public:
    virtual void v0();
    virtual void v1();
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
    virtual void v18();
    virtual void v19();
    virtual void v20();
    virtual void v21();
    virtual void v22();
    virtual void v23();
    virtual void v24();
    virtual void v25();
    virtual void v26();
    virtual void v27();
    virtual void v28();
    virtual void v29();
    virtual void v30();
    virtual void v31();
    virtual void v32();
    virtual void v33();
    virtual void v34();
    virtual void v35();
    virtual void v36();
    virtual void v37();
    virtual void v38();
    virtual void v39();
    virtual void Rumble(int);
};
#endif

typedef struct BSeq { u8 pad[2]; s16 kind; u8 pad4[7]; u8 bB; u8 nC; u8 padD; u16 ids[1]; } BSeq;
#if TARGET_PC
typedef struct BtlProc {
    u8 pad[0x30];
    FE10_P32(BSeq) seq;    FE10_P32(Handle) h1;   FE10_P32(Handle) h2;   FE10_P32(void) v3C;    /* 0x3C */
    u8 b40;       /* 0x40 */
    u8 pad41[4];
    s8 b45;       /* 0x45 */
    s8 b46;       /* 0x46 */
    u8 pad47;
    s8 b48;       /* 0x48 */
    s8 b49;       /* 0x49 */
} BtlProc;
#else
typedef struct BtlProc {
    u8 pad[0x30];
    BSeq* seq;    /* 0x30 */
    Handle* h1;   /* 0x34 */
    Handle* h2;   /* 0x38 */
    void* v3C;    /* 0x3C */
    u8 b40;       /* 0x40 */
    u8 pad41[4];
    s8 b45;       /* 0x45 */
    s8 b46;       /* 0x46 */
    u8 pad47;
    s8 b48;       /* 0x48 */
    s8 b49;       /* 0x49 */
} BtlProc;
#endif
typedef struct HObj { u8 pad[0x48B]; u8 b48B; } HObj;

extern "C" {
extern Pad* lbl_804CB5B8;
extern void fn_800EFEB8(Handle*, int, BtlProc*);
extern Vec fn_800D5C44(Handle*);
extern Vec fn_800D5B4C(Handle*);
extern void fn_800EE61C(const Vec&, int, BtlProc*);
#if TARGET_PC
extern FE10_PROTO void fn_800EE1BC(fe10_vec3, BtlProc*);  /* FE10_PROTO: argument convention of the definition (tools/port/byvalfix.py) */
#define fn_800EE1BC(a0, a1) fn_800EE1BC(*(const fe10_vec3*)&(a0), a1)  /* FE10_PROTO */
#else
extern void fn_800EE1BC(const Vec&, BtlProc*);
#endif
extern void fn_800EDE14(const Vec&, BtlProc*);
extern void fn_800EB590(BtlProc*);
extern BOOL fn_801CFE78(BSeq*, u16);
extern int fn_801D0214(BSeq*, u16);
extern Handle* fn_801D0784(BSeq*, int);
extern BOOL fn_801CFDEC(BSeq*, u16);
extern BOOL fn_801D012C(BSeq*, u16);
extern void* fn_801D009C(BSeq*, u16);
#if TARGET_PC
extern FE10_PROTO ptr32<void> fn_8013B9B0(void);
#else
extern void* fn_8013B9B0(void);
#endif
extern void fn_801CE2F4(void*, int, void*);
#if TARGET_PC
extern FE10_PROTO void fn_80102928(void*, int, int, int, p32arg);
extern FE10_PROTO void fn_80102D70(void*, const char*, p32arg, p32arg);
#else
extern void fn_80102928(void*, int, int, int, int);
extern void fn_80102D70(void*, const char*, int, int);
#endif
extern void* fn_80103234(void*, int, int, void*);
extern char* fn_800D621C(BSeq*);
extern void* fn_800E3810(char*, void*);
extern void fn_800E5BB0(void*, UnitObj*);
extern f32 fn_800D5F6C(Handle*);
extern void fn_800E49AC(void*, f32);
extern void fn_802549C4(const char*, const Vec&, f32);

#pragma pool_strings on
void pool_72a0() {
    const char* volatile s;
    s = "SFX_BMP_DAMAGE_DOOR_FINISH1"; /* 0x0 */
    s = "SFX_BMP_DAMAGE_DOOR1"; /* 0x1c */
    s = "SFX_BMP_DAMAGE_FINISH1"; /* 0x31 */
    s = "SFX_BMP_DAMAGE_THRUST1"; /* 0x48 */
    s = "SFX_BMP_DAMAGE_UP1"; /* 0x5f */
    s = "SFX_BMP_DAMAGE_DOWN1"; /* 0x72 */
    s = "SFX_BMP_DAMAGE_SPECIAL2"; /* 0x87 */
    s = "SFX_BMP_DAMAGE_SPECIAL1"; /* 0x9f */
    s = "SFX_BMP_NO_DAMAGE1"; /* 0xb7 */
    s = "\x8d""\\\x82""\xa6"""; /* 0xca */
    s = "SFX_BMP_MISS1"; /* 0xcf */
    s = "\x89""\x9c""\x8b""`\x82""P"; /* 0xdd */
    s = "\x89""\x9c""\x8b""`\x82""Q"; /* 0xe4 */
    s = "\x89""\x9c""\x8b""`\x82""R"; /* 0xeb */
    s = "\x89""\x9c""\x8b""`\x82""S"; /* 0xf2 */
    s = "\x89""\x9c""\x8b""`\x82""T"; /* 0xf9 */
    s = "\x8f""\xe3""\x8d""U\x8c""\x82""\x82""P"; /* 0x100 */
    s = "\x89""\xba""\x8d""U\x8c""\x82""\x82""P"; /* 0x109 */
    s = "\x8d""U\x8c""\x82""\x82""P"; /* 0x112 */
    s = "\x8f""\xe3""\x96""\x82""\x96""@\x82""P"; /* 0x119 */
    s = "\x89""\xba""\x96""\x82""\x96""@\x82""P"; /* 0x122 */
    s = "\x96""\x82""\x96""@\x82""P"; /* 0x12b */
    s = "\x83""K\x81""[\x83""h"; /* 0x132 */
    s = "\x92""e\x82""\xa9""\x82""\xea""\x82""P"; /* 0x139 */
    s = "\x92""e\x82""\xa9""\x82""\xea""\x82""Q"; /* 0x142 */
    s = "\x83""_\x83""\x81""\x81""[\x83""W"; /* 0x14b */
    s = "\x89""\xf1""\x94""\xf0"""; /* 0x154 */
    s = "magic"; /* 0x159 */
    s = ""; /* 0x15f */
}

#define OUCH "\x8d""\\\x82""\xa6"""
static inline void* Act(Handle* h) {
    return h->obj ? h->obj->actor : 0;
}
static inline void PopN(Vec v, int n, BtlProc* p) {
    fn_800EE61C(v, n, p);
}
static inline void Pop1(Vec v, BtlProc* p) {
    fn_800EE1BC(v, p);
}
static inline void Pop2(Vec v, BtlProc* p) {
    fn_800EDE14(v, p);
}
static inline void Snd(const char* s, const Vec& v) {
    Vec w;
    w = v;
    fn_802549C4(s, w, 0.0f);
}
static inline void Snd2(const char* s, Vec v) {
    Vec w;
    w = v;
    fn_802549C4(s, w, 0.0f);
}
static inline void Item(BtlProc* p, u16 id) {
    if (fn_801CFE78(p->seq, id)) {
        Handle* h = fn_801D0784(p->seq, fn_801D0214(p->seq, id));
        if ((!fn_801CFDEC(p->seq, id) || (int)p->seq->bB == 1) && h && fn_801D012C(p->seq, id)) {
            void* a = fn_801D009C(p->seq, id);
            HObj* o = (HObj*)h->obj;
            void* b = fn_8013B9B0();
            if (o->b48B) {
                fn_801CE2F4(a, 9, b);
            } else {
                fn_801CE2F4(a, 10, b);
            }
        }
    }
}
static inline void Snd3(Handle* h) {
    Vec w;
    w = fn_800D5B4C(h);
    fn_802549C4("SFX_BMP_MISS1", w, 0.0f);
}
static inline void Notify(BtlProc* p) {
    int i;
    for (i = 0; i < p->seq->nC; i++) {
        Item(p, p->seq->ids[i]);
    }
    p->b45++;
    p->b46++;
}
#pragma use_lmw_stmw on
void fn_800EB988(BtlProc* p) {
    void* b = Act(p->h2);
    s16 n = p->h2->unkE;
    fn_800EFEB8(p->h2, n, p);
    if (p->b40 != 2) {
        PopN(fn_800D5C44(p->h2), n, p);
    }
    fn_800EB590(p);
    Notify(p);
    if (b) {
        if (p->b48 >= 0) {
            fn_80102928(b, p->b48, 2, 0, 0);
            fn_80102D70(b, OUCH, 8, 0);
        }
        fn_80103234(b, 1, 2, p);
    }
}
#pragma use_lmw_stmw off
static inline void Fx(BtlProc* p) {
    char* s = fn_800D621C(p->seq);
    if (s) {
        void* c = fn_800E3810(s, p);
        if (c) {
            fn_800E5BB0(c, p->h2->obj);
            fn_800E49AC(c, fn_800D5F6C(p->h2));
        }
    }
}
void fn_800EBB74(BtlProc* p) {
    void* a = Act(p->h1);
    void* b = Act(p->h2);
    if (p->b40 != 2) {
        if (p->seq->kind == 0x70) {
            Pop1(fn_800D5C44(p->h2), p);
        } else {
            Pop2(fn_800D5C44(p->h2), p);
        }
    }
    Fx(p);
    Snd("SFX_BMP_NO_DAMAGE1", fn_800D5B4C(p->h2));
    lbl_804CB5B8->Rumble(4);
    Notify(p);
    if (b) {
        if (p->b48 >= 0) {
            fn_80102928(b, p->b48, 2, 0, 0);
            fn_80102D70(b, OUCH, 8, 0);
        }
        fn_80103234(b, 1, 2, p);
    }
    if (a && p->b49 >= 0) {
        fn_80102928(a, p->b49, 2, 0, 0);
        fn_80102D70(a, OUCH, 8, 0);
        p->b46 = 0;
    }
}
void fn_800EBE80(BtlProc* p) {
    void* a = Act(p->h1);
    void* b = Act(p->h2);
    if (p->b40 != 2) {
        Pop1(fn_800D5C44(p->h2), p);
    }
    Notify(p);
    Snd3(p->h2);
    if (b) {
        if (p->b48 >= 0) {
            fn_80102928(b, p->b48, 2, 0, 0);
            fn_80102D70(b, OUCH, 8, 0);
        }
        if (p->b49 >= 0) {
            fn_80102928(a, p->b49, 2, 0, 0);
            fn_80102D70(a, OUCH, 8, 0);
        }
    }
}
}
