#include "game/rA_800068A0/types.h"

#if TARGET_PC
/* Host (P4): TPL resource archives are converted to native order when they are relocated
   (fn_80006938, once per file): header words, the pair table (32-bit window addresses) and
   the texture / palette headers. Entry A (0x24 bytes): h0 u16, h2 u16, p4, p8 (image), pC,
   p10, p14, p18, f1C, b20..b22, relocated @0x23. Entry B: h0 u16, relocated @2, p4, p8
   (palette). Image and palette data stay big-endian (GX reads them as on the Wii).
   fn_80006A0C hands out a host view of a pair: 73 game files read it as `T**` (8-byte
   pointers), so it returns two native pointers in a host slot, refreshed on every call
   (fe10_tex_pair, port/rvl-extra). */
#define RH32(p, o) (*(const u32*)((const u8*)(p) + (o)))
#define RH16(p, o) (*(const u16*)((const u8*)(p) + (o)))
static f32 rh_f32(const void* p, int o) {
    union { u32 u; f32 f; } x;
    x.u = RH32(p, o);
    return x.f;
}
static void rh_sw32(u8* p) { *(u32*)p = fe10_ld32(p); }
static void rh_sw16(u8* p) { *(u16*)p = fe10_ld16(p); }

extern void* fn_8023F1A4(void* a, u32 b);
extern FE10_PROTO void fn_8023F1A8(unsigned int);
extern void fn_80305A40(void* obj, void* p8, u16 h2, u16 h0, u32 p4, u32 pC, u32 p10, BOOL f);
extern void fn_80305C4C(void* obj, void* p8, u16 h2, u16 h0, u32 p4, u32 pC, u32 p10, BOOL f, u32 arg);
extern void fn_80305C94(void* obj, u32 p14, u32 p18, BOOL a, u8 b, BOOL c, f32 x, f32 y, f32 z);
extern void fn_80306018(void* obj, void* p8, u32 p4, u16 h0);
extern void* fe10_tex_pair(const void* pair);
void fn_80006938(void* h);

void fn_800068A0(void* out, void* src) {
    u8* h = (u8*)fn_8023F1A4(src, 0);
    *(u32*)out = fe10_c32(h);
    if (RH32(h, 0) != 0x20AF31 && fe10_ld32(h) == 0x0020AF30) {   /* only the unconverted file (a cleared magic word must not convert twice) */
        fn_80006938(h);
    }
}

void fn_800068EC(void* out, void* src, u32 arg) {
    u8* h = (u8*)fn_8023F1A4(src, arg);
    *(u32*)out = fe10_c32(h);
    if (RH32(h, 0) != 0x20AF31 && fe10_ld32(h) == 0x0020AF30) {   /* only the unconverted file (a cleared magic word must not convert twice) */
        fn_80006938(h);
    }
}

/* res_slot.h: the T** overloads of fn_800068A0 / fn_800068EC (host pointer variables) */
void fe10_res_open(u32* out, const void* src, u32 arg) {
    fn_800068EC(out, (void*)src, arg);
}
void fn_80006A2C(void* p);
void fe10_res_close(u32* slot) {
    fn_80006A2C((void*)slot);
}

static void rh_entry(u8* slot, u32 base, int rel) {
    u32 e = fe10_ld32(slot);
    u8* ep;
    if (e == 0) {
        return;
    }
    e += base;
    *(u32*)slot = e;
    ep = (u8*)fe10_p32(e);
    if (ep[rel] == 0) {
        fe10_st32(ep + 8, fe10_ld32(ep + 8) + base);
        if (rel == 0x23) {
            int i;
            rh_sw16(ep);
            rh_sw16(ep + 2);
            for (i = 4; i < 0x20; i += 4) rh_sw32(ep + i);
        } else {
            rh_sw16(ep);
            rh_sw32(ep + 4);
            rh_sw32(ep + 8);
        }
        ep[rel] = 1;
    }
}

void fn_80006938(void* hv) {
    u8* h = (u8*)hv;
    u32 base = fe10_c32(h);
    u8* t;
    u32 i, n;
    rh_sw32(h);
    rh_sw32(h + 4);
    rh_sw32(h + 8);
    *(u32*)h += 1;
    *(u32*)(h + 8) += base;
    t = (u8*)fe10_p32(RH32(h, 8));
    n = RH32(h, 4);
    for (i = 0; i < n; i++) {
        rh_entry(t + i * 8, base, 0x23);
        rh_entry(t + i * 8 + 4, base, 2);
    }
}

static u8* rh_pair(void* hv, u32 idx) {
    u8* h = (u8*)hv;
    if (RH32(h, 4) <= idx) {
        idx = 0;
    }
    return (u8*)fe10_p32(RH32(h, 8)) + idx * 8;
}

void* fn_80006A0C(void* hv, u32 idx) {
    return fe10_tex_pair(rh_pair(hv, idx));
}

void fn_80006A2C(void* p) {
    fn_8023F1A8(*(u32*)p);
    *(u32*)p = 0;
}

static void rh_tex(u8* e, void* obj, int ci, void* obj2, u8* b, u32 arg) {
    f32 x = e[0x21];
    f32 y = e[0x22];
    BOOL f = 0;
    BOOL c = 0;
    BOOL a = 0;
    u8 bb = e[0x20];
    f32 z = rh_f32(e, 0x1C);
    if (e[0x21] != e[0x22]) {
        f = 1;
        a = 1;
        bb = 1;
        c = 0;
    }
    if (ci) {
        fn_80306018(obj2, fe10_p32(RH32(b, 8)), RH32(b, 4), RH16(b, 0));
        fn_80305C4C(obj, fe10_p32(RH32(e, 8)), RH16(e, 2), RH16(e, 0), RH32(e, 4), RH32(e, 0xC), RH32(e, 0x10), f, arg);
    } else {
        fn_80305A40(obj, fe10_p32(RH32(e, 8)), RH16(e, 2), RH16(e, 0), RH32(e, 4), RH32(e, 0xC), RH32(e, 0x10), f);
    }
    fn_80305C94(obj, RH32(e, 0x14), RH32(e, 0x18), a, bb, c, x, y, z);
}

void fn_80006A64(void* h, void* obj, u32 idx) {
    u8* pair = rh_pair(h, idx);
    rh_tex((u8*)fe10_p32(RH32(pair, 0)), obj, 0, 0, 0, 0);
}

void fn_80006B84(void* h, void* obj, void* obj2, u32 arg, u32 idx) {
    u8* pair = rh_pair(h, idx);
    if (RH32(pair, 4) == 0) {   /* no palette here (an index past the table falls back to entry 0,
                                   while fn_80012F00 tested the unclamped entry): plain texture */
        rh_tex((u8*)fe10_p32(RH32(pair, 0)), obj, 0, 0, 0, 0);
        return;
    }
    rh_tex((u8*)fe10_p32(RH32(pair, 0)), obj, 1, obj2, (u8*)fe10_p32(RH32(pair, 4)), arg);
}
BOOL fn_80006CC8(void* h, u32 idx) {
    return RH32(rh_pair(h, idx), 4) != 0;
}
#else
/* Resource archive header ("magic" 0x0020AF31 means relocated). */
typedef struct ResEntryA {
    u16 h0;
    u16 h2;
    u32 p4;
    void* p8;
    u32 pC;
    u32 p10;
    u32 p14;
    u32 p18;
    f32 f1C;
    u8 b20;
    u8 b21;
    u8 b22;
    u8 relocated;
} ResEntryA;

typedef struct ResEntryB {
    u16 h0;
    u8 relocated;
    u8 pad3;
    u32 p4;
    void* p8;
} ResEntryB;

typedef struct ResPair {
    ResEntryA* a;
    ResEntryB* b;
} ResPair;

typedef struct ResHeader {
    u32 magic;
    u32 count;
    ResPair* table;
} ResHeader;

extern void* fn_8023F1A4(void* a, u32 b);
#if TARGET_PC
extern FE10_PROTO void fn_8023F1A8(unsigned int);
#else
extern void fn_8023F1A8(void* p);
#endif
extern void fn_80305A40(void* obj, void* p8, u16 h2, u16 h0, u32 p4, u32 pC, u32 p10, BOOL f);
extern void fn_80305C4C(void* obj, void* p8, u16 h2, u16 h0, u32 p4, u32 pC, u32 p10, BOOL f, u32 arg);
extern void fn_80305C94(void* obj, u32 p14, u32 p18, BOOL a, u8 b, BOOL c, f32 x, f32 y, f32 z);
extern void fn_80306018(void* obj, void* p8, u32 p4, u16 h0);
void fn_80006938(ResHeader* h);

void fn_800068A0(ResHeader** out, void* src) {
    ResHeader* h = (ResHeader*)fn_8023F1A4(src, 0);
    *out = h;
    if (h->magic != 0x20AF31) {
        fn_80006938(h);
    }
}

void fn_800068EC(ResHeader** out, void* src, u32 arg) {
    ResHeader* h = (ResHeader*)fn_8023F1A4(src, arg);
    *out = h;
    if (h->magic != 0x20AF31) {
        fn_80006938(h);
    }
}

void fn_80006938(ResHeader* h) {
    u16 i;
    h->magic++;
    h->table = (ResPair*)((u32)h->table + (u32)h);
    for (i = 0; i < h->count; i++) {
        if (h->table[i].a != NULL) {
            h->table[i].a = (ResEntryA*)((u32)h + (u32)h->table[i].a);
            if (h->table[i].a->relocated == 0) {
                h->table[i].a->p8 = (void*)((u32)h + (u32)h->table[i].a->p8);
                h->table[i].a->relocated = 1;
            }
        }
        if (h->table[i].b != NULL) {
            h->table[i].b = (ResEntryB*)((u32)h + (u32)h->table[i].b);
            if (h->table[i].b->relocated == 0) {
                h->table[i].b->p8 = (void*)((u32)h + (u32)h->table[i].b->p8);
                h->table[i].b->relocated = 1;
            }
        }
    }
}

ResPair* fn_80006A0C(ResHeader* h, u32 idx) {
    if (h->count <= idx) {
        idx = 0;
    }
    return &h->table[idx];
}

void fn_80006A2C(ResHeader** p) {
    fn_8023F1A8(*p);
    *p = NULL;
}

void fn_80006A64(ResHeader* h, void* obj, u32 idx) {
    ResEntryA* e = fn_80006A0C(h, idx)->a;
    f32 x = e->b21;
    f32 y = e->b22;
    BOOL f = 0;
    BOOL c = 0;
    BOOL a = 0;
    u8 b = e->b20;
    f32 z = e->f1C;
    if (e->b21 != e->b22) {
        f = 1;
        a = 1;
        b = 1;
        c = 0;
    }
    fn_80305A40(obj, e->p8, e->h2, e->h0, e->p4, e->pC, e->p10, f);
    fn_80305C94(obj, e->p14, e->p18, a, b, c, x, y, z);
}

void fn_80006B84(ResHeader* h, void* obj, void* obj2, u32 arg, u32 idx) {
    ResPair* pair = fn_80006A0C(h, idx);
    ResEntryA* e = pair->a;
    f32 x = e->b21;
    f32 y = e->b22;
    BOOL f = 0;
    BOOL c = 0;
    BOOL a = 0;
    u8 b = e->b20;
    f32 z = e->f1C;
    if (e->b21 != e->b22) {
        f = 1;
        a = 1;
        b = 1;
        c = 0;
    }
    fn_80306018(obj2, pair->b->p8, pair->b->p4, pair->b->h0);
    fn_80305C4C(obj, e->p8, e->h2, e->h0, e->p4, e->pC, e->p10, f, arg);
    fn_80305C94(obj, e->p14, e->p18, a, b, c, x, y, z);
}

BOOL fn_80006CC8(ResHeader* h, u32 idx) {
    return fn_80006A0C(h, idx)->b != NULL;
}
#endif
