#include "game/rI_801DD7D4/types.h"
#include "game/rI_801DD7D4/vobj.h"
#include "game/rI_801DD7D4/rlist.h"
#if TARGET_PC   /* the chapter record (FE10Data) is big-endian: its name pointer too */
#define FE10_CHAPNAME(p) ((char*)fe10_p32(fe10_ld32(p)))
#else
#define FE10_CHAPNAME(p) *p
#endif
#pragma auto_inline off

extern "C" {

extern char lbl_803CAB38[];
extern char lbl_8036EE94[];
extern char lbl_8038CC64[];
extern char* lbl_804CB810;
int* fn_8006074C(void*);
int fn_80060754(void*);
int fn_80290D04(char*, int, const char*, ...);
u8* fn_80077064(const char*);
#if TARGET_PC
FE10_PROTO p32ret fn_800D0864(p32arg);
#else
int fn_800D0864(int);
#endif
void fn_8010E41C(u8*, int);
s8 fn_8012C9BC(void*, int);
void* fn_801059B0(void);
#if TARGET_PC
FE10_PROTO int fn_80105328(void*, p32arg);
#else
int fn_80105328(void*, int);
#endif
void* fn_8024BC94(void);
#if TARGET_PC
FE10_PROTO void fn_8024519C(void*, p32arg);
#else
void fn_8024519C(void*, int);
#endif
void* fn_80076F54(const char*);
void fn_8007E154(void);
void fn_8007E164(void);
void fn_8007E720(f32);
void fn_80011CBC(void*, void*);
extern char fn_80006EE0[];
void fn_801D7014(int, int, int, int, int);
void fn_801D8C24(int, int, int);
void fn_80072ACC(int, int, int, int, int, int, int);
void fn_801E2204(void*, s16*, s16*);

u8 fn_801E7024(void) {
    char buf[0x20];
    u8* p;
    u8 r;
    fn_80290D04(buf, 0x20, lbl_8036EE94, FE10_CHAPNAME(fn_8006074C(lbl_803CAB38)));
    p = fn_80077064(buf);
    r = 0;
    if (p[0] != 0) {
        r = p[0];
    } else if (p[1] != 0) {
        r = p[1];
    } else if (p[2] != 0) {
        r = p[2];
    } else if (p[3] != 0) {
        r = p[3];
    }
    return r;
}

u8 fn_801E70C4(void) {
    char buf[0x20];
    fn_80290D04(buf, 0x20, lbl_8036EE94, FE10_CHAPNAME(fn_8006074C(lbl_803CAB38)));
    return fn_80077064(buf)[0];
}

u8 fn_801E7114(void) {
    char buf[0x20];
    fn_80290D04(buf, 0x20, lbl_8036EE94, FE10_CHAPNAME(fn_8006074C(lbl_803CAB38)));
    return fn_80077064(buf)[1];
}

u8 fn_801E7164(void) {
    char buf[0x20];
    fn_80290D04(buf, 0x20, lbl_8036EE94, FE10_CHAPNAME(fn_8006074C(lbl_803CAB38)));
    return fn_80077064(buf)[2];
}

u8 fn_801E71B4(void) {
    char buf[0x20];
    fn_80290D04(buf, 0x20, lbl_8036EE94, FE10_CHAPNAME(fn_8006074C(lbl_803CAB38)));
    return fn_80077064(buf)[3];
}

int fn_801E7204(u8 i) {
#if TARGET_PC   /* gen_data widens this pointer table to host pointers (8 bytes per slot) */
    return fn_800D0864(((const char**)lbl_8038CC64)[i]);
#else
    return fn_800D0864(((int*)lbl_8038CC64)[i]);
#endif
}

#if TARGET_PC
typedef struct Item {
    u32 id;
    u8 x4;
    u8 b3 : 5;
    u8 used : 1;
    u8 b0 : 2;
    u8 pad6[0x28 - 6];
} Item;  /* host: Wii bit-field order (tools/port/bitfix.py) */
#else
typedef struct Item {
    u32 id;
    u8 x4;
    u8 b0 : 2;
    u8 used : 1;
    u8 b3 : 5;
    u8 pad6[0x28 - 6];
} Item;
#endif
#if TARGET_PC
typedef struct UnitT {
    u8 pad0[0xec];
    int xec;
    u8 padf0[4];
    FE10_P32(u8) xf4;
    u8 padf8[0x1bc - 0xf8];
    Item items[7];
} UnitT;
#else
typedef struct UnitT {
    u8 pad0[0xec];
    int xec;
    u8 padf0[4];
    u8* xf4;
    u8 padf8[0x1bc - 0xf8];
    Item items[7];
} UnitT;
#endif

static inline UnitT* getUnit(u8 id) {
    return id != 0 ? (UnitT*)(lbl_804CB810 + (id - 1) * 0x3F0) : NULL;
}

#pragma use_lmw_stmw on
static inline int countItem(UnitT* u, u32 id) {
    int c = 0;
    Item* it = u->items;
    int j;
    for (j = 0; j < 7; j++, it++) {
        u32 v;
        if (it == NULL) break;
        v = it->id;
        if (v == 0) break;
        if (!it->used && id == v) c++;
    }
    return c;
}

#pragma use_lmw_stmw off

int fn_801E733C(u32);
int fn_801E7490(Item* it) {
    u32 v;
    if (it == NULL || (v = it->id) == 0) {
        return 0;
    }
    if (it->used) {
        return 1;
    }
    return fn_801E733C(v);
}

#if TARGET_PC
typedef struct HNode { FE10_P32(struct HNode) prev; FE10_P32(struct HNode) next; FE10_P32(void) val; FE10_P32(void) handle; } HNode;
#else
typedef struct HNode { struct HNode* prev; struct HNode* next; void* val; void* handle; } HNode;
#endif
#if TARGET_PC
typedef struct HList { int size; FE10_P32(HNode) prev; FE10_P32(HNode) next; } HList;
#else
typedef struct HList { int size; HNode* prev; HNode* next; } HList;
#endif
#if TARGET_PC   /* WF-family window: Wii layout (32-bit vptr word and pointer slots) */
typedef struct Menu {
    FE10_P32(void*) vt;
    u8 pad4[6];
    s16 xa, xc, xe, x10;
    s16 x12, x14, x16, x18;
    u8 pad1a[4];
    s16 x1e, x20;
    u8 pad22[0x52 - 0x22];
    s16 x52;
    u8 pad54[2];
    s16 x56, x58, x5a, x5c, x5e;
    u8 pad60[0x70 - 0x60];
    HList list;
    FE10_P32(u8(int, void*)) x7c;
    FE10_P32(void) x80;
    FE10_P32(void) x84;
} Menu;
#else
typedef struct Menu {
    void** vt;
    u8 pad4[6];
    s16 xa, xc, xe, x10;
    s16 x12, x14, x16, x18;
    u8 pad1a[4];
    s16 x1e, x20;
    u8 pad22[0x52 - 0x22];
    s16 x52;
    u8 pad54[2];
    s16 x56, x58, x5a, x5c, x5e;
    u8 pad60[0x70 - 0x60];
    HList list;
    u8 (*x7c)(int, void*);
    void* x80;
    void* x84;
} Menu;
#endif

static inline void hClear(Menu* o) {
    HNode* p = o->list.next;
    HNode* e = (HNode*)&o->list.prev;
    if (p != e) {
        HNode* last = e->prev;
        p->prev->next = last->next;
        last->next->prev = p->prev;
        while (p != e) {
            void** h = (void**)&p->val;
            HNode* t;
            if (h != NULL) {
                if (h[1] != NULL) {
                    fn_80011CBC(fn_80006EE0, h[1]);
                }
            }
            t = p;
            p = p->next;
            fn_80079210(t);
            o->list.size--;
        }
    }
}

void fn_801E7730(Menu* o) {
    hClear(o);
    o->x52 = 0;
}

#if TARGET_PC
class MenuV {
public:
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    void v08() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x08); }
    void v0C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x0C); }
    void v10() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x10); }
    void v14() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x14); }
    void v18() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x18); }
    void v1C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x1C); }
    void v20() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x20); }
    void v24() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x24); }
    void v28() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x28); }
    void v2C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x2C); }
    void v30() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x30); }
    void v34() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x34); }
    void v38() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x38); }
    void v3C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x3C); }
    void v40() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x40); }
    int v44() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x44); }
    void v48() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x48); }
    int v4C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x4C); }
};
#else
class MenuV {
public:
    virtual void v08();
    virtual void v0C();
    virtual void v10();
    virtual void v14();
    virtual void v18();
    virtual void v1C();
    virtual void v20();
    virtual void v24();
    virtual void v28();
    virtual void v2C();
    virtual void v30();
    virtual void v34();
    virtual void v38();
    virtual void v3C();
    virtual void v40();
    virtual int v44();
    virtual void v48();
    virtual int v4C();
};
#endif

void fn_801E77E8(Menu*, int);
void fn_801E7938(Menu* o, void* c) {
    HNode* n;
    HNode* first = o->list.next;
    n = first;
    while (n != (HNode*)&o->list.prev && n->val != c) {
        n = n->next;
    }
    if (n != (HNode*)&o->list.prev) {
        int k = 0;
        for (; first != n; first = first->next) {
            k++;
        }
        fn_801E77E8(o, (s16)k);
    }
}

BOOL fn_801E7BC0(Menu* o, int a) {
    BOOL r = 1;
    if (o->x7c != NULL) {
#if TARGET_PC   /* list entry is a 32-bit Wii address: pointer callees get the window pointer, int callees its low half */
        r = ((u8 (*)(void*, void*))(u8 (*)(int, void*))o->x7c)(fe10_i2p((u32)a), o->x80) != 0;
#else
        r = o->x7c(a, o->x80) != 0;
#endif
    }
    return r;
}

void fn_801E7DA4(void* o, int x, int y, int w, int h, int k) {
    fn_80072ACC(x + (w >> 1), y + (h >> 1), w, 0x17, 0x19, 0x4c, k);
}

void fn_801E7DD0(VO0* o) {
    o->v14();
    fn_8007E154();
    fn_8007E720(3.0f);
    fn_8007E164();
    fn_801D8C24(0, 0, 0x10);
}

void fn_801E89D4(VO0* o) { o->v24(); }

void* fn_8012E3A4(void*);
s8 fn_8012E9B4(void*, void*);
int fn_8012EA2C(void*, int);

int fn_801E89E4(Menu* o, void* a) {
    if (o->x7c != NULL) {
#if TARGET_PC
        return ((u8 (*)(void*, void*))(u8 (*)(int, void*))o->x7c)(fe10_i2p((u32)(uintptr_t)a), o->x80) != 0;
#else
        return o->x7c((int)a, o->x80) != 0;
#endif
    }
    if (fn_8012E3A4(o->x84) == a) {
        return 1;
    }
    {
        s8 k = fn_8012E9B4(o->x84, a);
        if (k >= 0) {
            return fn_8012EA2C(o->x84, k);
        }
    }
    return 0;
}

void fn_801E8CF8(Menu* o) {
    ((VO0*)o)->v14();
    fn_801D7014(0, 0, (s16)(o->xe - o->xa), (s16)(o->x10 - o->xc), 0x10);
}

int fn_801E8E50(void) { return 4; }

s16 fn_801E8E58(Menu* o) {
    return (s16)(o->x16 - o->x12) / o->x5c;
}

void fn_801E8E78(void) {}
void fn_801E8E7C(void) {}
int fn_801E8E80(void) { return 10; }

}
