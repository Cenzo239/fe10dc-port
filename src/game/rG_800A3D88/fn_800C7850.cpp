/* Round 20, exact (check_func.py --strict-references --symbol-map fn_800C7850.symbols.json: MATCH): fn_800C7850, fn_800C78FC, fn_800C79A0.
   Self-contained: fn_800C725C.cpp with its exported bodies removed plus the three functions.
   Key fact: the face cache at lbl_803E7200 is four pooled file statics (res +0, key +0x20, del +0x40, ref +0x50), not one struct;
   the FaceCache struct used by the other files of this region describes the same memory. */
#include "game/rG_800A3D88/types.h"

// Face fade processes and the shared face resource cache (lbl_803E7200).

#pragma auto_inline off

extern "C" {

extern u8 lbl_803828B0[];
extern u8 lbl_803828D0[];
extern u8 lbl_803828F8[];
extern u8 lbl_80382918[];
extern void* lbl_803E50D0[8];
extern u32 lbl_804CB700;
extern const f32 lbl_804CD560;
extern const f32 lbl_804CD588;

f32 fn_8017F68C(int, f32, f32, f32, f32);
void fn_80083B78(void*);
void* fn_80081050(void*, void*);
void* fn_80081194(void*, void*);
void fn_80081A90(void*);
void fn_800C3E70(void*, char*);
void fn_80006A2C(void*);
void* fn_800C3FD0(void*);
void fn_800068EC(void*, char*, int);
void fn_800C3EE0(void*, u16);
void fn_800C3F64(void*);

struct FaceX {
    u8 pad[0x40];
    u8 id;
    u8 m41;
    u8 m42;
};

struct FadeP {
    u8 pad[0x60];
    int idx;
    int n;
    int t;
    int from;
};
void fn_800C725C(FadeP* p);

FadeP* fn_800C7324(int idx, int n, void* parent);

void fn_800C73D0(FadeP* p);

void fn_800C7400(FadeP* p);


static inline void FaceFree(FaceX* f) {
    if (f != NULL) {
        void** s = &lbl_803E50D0[f->id];
        if (*s != NULL) {
            fn_80081A90(*s);
        }
        *s = NULL;
    }
}
void fn_800C74F0(FadeP* p);

FadeP* fn_800C755C(int idx, int n, void* parent);


struct DimP {
    u8 pad[0x30];
    int idx;
    int t;
    int n;
    int from;
    int to;
    int mode;
};
void fn_800C7680(DimP* p);

DimP* fn_800C777C(int idx, int to, int n, void* parent);


/* Face resource cache: up to 8 loaded faces */
#if TARGET_PC
struct FaceCache {
    FE10_P32(void) res[8];
    FE10_P32(void) key[8];
    s16 del[8];
    s16 ref[8];
};
#else
struct FaceCache {
    void* res[8];
    void* key[8];
    s16 del[8];
    s16 ref[8];
};
#endif

extern FaceCache lbl_803E7200;


#pragma push
#pragma use_lmw_stmw on

#pragma pop

void fn_800C7B14();

void fn_800C7B18(void* name, int f);

void fn_800C7B50(void* name);


/* lbl_804CB6D4: pad/input state object */
struct PadS {
    u8 pad[0x30];
    u8 m30;
    u8 pad31;
    u16 m32;
};

extern PadS* lbl_804CB6D4;
u32 fn_800C7F90();

BOOL fn_800C7FA0();

BOOL fn_800C7FC4();

u16 fn_800C7FE8();

u8 fn_800C7FF4();


} // extern "C"


#pragma use_lmw_stmw off
/* ---- from rG_800A3D88/wip/fn_800C7850.cpp ---- */
/* The face cache at lbl_803E7200 is four file statics in the original (one pooled .bss base, per-array addi):
   res +0x00, key +0x20, del +0x40, ref +0x50. */
#if TARGET_PC
/* host: the face cache itself (lbl_803E7200, FaceCache in the other files: 32-bit slots) */
#define sRes ((ptr32<void>*)((u8*)&lbl_803E7200))
#define sKey ((ptr32<void>*)((u8*)&lbl_803E7200 + 0x20))
#define sDel ((s16*)((u8*)&lbl_803E7200 + 0x40))
#define sRef ((s16*)((u8*)&lbl_803E7200 + 0x50))
#else
static void* sRes[8];
static void* sKey[8];
static s16 sDel[8];
static s16 sRef[8];
#endif
extern "C" {
void* fn_800C7850() {
    for (int i = 0; i < 8; i++) {
        sRes[i] = NULL;
        sKey[i] = NULL;
        sDel[i] = 0;
        sRef[i] = 0;
    }
    return fn_80081050(lbl_80382918, (void*)2);
}

#pragma push
#pragma use_lmw_stmw on
void fn_800C78FC() {
    char buf[0x40];
    for (int i = 0; i < 8; i++) {
        if (sRes[i] != NULL && sRef[i] == 0) {
            if (--sDel[i] == 0) {
                fn_800C3E70(sKey[i], buf);
                fn_80006A2C(&sRes[i]);
                sKey[i] = NULL;
            }
        }
    }
}

void* fn_800C79A0(void* name) {
    char buf[0x40];
    void* k = fn_800C3FD0(name);
    void* r = NULL;
    for (int i = 0; i < 8; i++) {
        if (k == sKey[i]) {
            sRef[i]++;
            return sRes[i];
        }
    }
    for (int j = 0; j < 8; j++) {
        if (sRes[j] == NULL) {
            fn_800C3E70(k, buf);
            fn_800068EC(&sRes[j], buf, 0x2080);
            sRef[j] = 1;
            r = sRes[j];
            sKey[j] = k;
            break;
        }
    }
    return r;
}

#pragma pop
}
