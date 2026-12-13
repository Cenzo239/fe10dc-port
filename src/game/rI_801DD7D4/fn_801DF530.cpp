#if TARGET_PC   /* second argument (r4) that the Wii code hands on without naming it */
#define R4_ARG , void* r4arg
#else
#define R4_ARG
#endif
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
void fn_8007E7E8(int);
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
extern char lbl_8036ED60[];
extern u8 lbl_8041EB20[0x100];
int fn_800CA3DC(const char*, f32, int);
void fn_80080B70(int, f32);
void fn_80080B00(int, void*, f32);
void fn_801A1DCC(void*, void*, f32, f32);
int fn_801A2224(void*);
void fn_80253EE4(const char*, f32);
}
#if TARGET_PC
class AV { public: u32 x0; /* menu def: item table slot (Wii layout, rK MenuDef) */ uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
 int v8() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x08); } int vC() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x0C); } int v10() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x10); } int v14() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x14); } int v18() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x18); } int v1C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1C); } int v20() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x20); } int v24() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x24); } int v28() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x28); } int v2C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x2C); } int v30() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x30); } int v34() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x34); } int v38() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x38); } int v3C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x3C); } int v40() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x40); } int v44() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x44); } int v48() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x48); } int v4C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x4C); } int v50() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x50); } int v54() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x54); } int v58() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x58); } int v5C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x5C); } int v60() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x60); } int v64() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x64); } int v68() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x68); } int v6C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x6C); } int v70() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x70); } int v74() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x74); } int v78() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x78); } int v7C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x7C); } int v80() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x80); } int v84() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x84); } int v88() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x88); } int v8C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x8C); } int v90() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x90); } int v94() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x94); } int v98() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x98); } int v9C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x9C); } int vA0() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xA0); } int vA4() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xA4); } int vA8() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xA8); } int vAC() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xAC); } int vB0() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xB0); } int vB4() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xB4); } int vB8() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xB8); } int vBC() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xBC); } u32 vC0(int a0) { return fe10_vcall_vt<u32>(this, this->fe10_vt, 0xC0, a0); } int vC4() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xC4); } int vC8() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xC8); } int vCC() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xCC); } int vD0() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xD0); } 
  u8 p8[0x18]; FE10_P32(const char) x20; };
#else
class AV { public: void* x0; virtual int v8(); virtual int vC(); virtual int v10(); virtual int v14(); virtual int v18(); virtual int v1C(); virtual int v20(); virtual int v24(); virtual int v28(); virtual int v2C(); virtual int v30(); virtual int v34(); virtual int v38(); virtual int v3C(); virtual int v40(); virtual int v44(); virtual int v48(); virtual int v4C(); virtual int v50(); virtual int v54(); virtual int v58(); virtual int v5C(); virtual int v60(); virtual int v64(); virtual int v68(); virtual int v6C(); virtual int v70(); virtual int v74(); virtual int v78(); virtual int v7C(); virtual int v80(); virtual int v84(); virtual int v88(); virtual int v8C(); virtual int v90(); virtual int v94(); virtual int v98(); virtual int v9C(); virtual int vA0(); virtual int vA4(); virtual int vA8(); virtual int vAC(); virtual int vB0(); virtual int vB4(); virtual int vB8(); virtual int vBC(); virtual u32 vC0(int); virtual int vC4(); virtual int vC8(); virtual int vCC(); virtual int vD0(); 
  u8 p8[0x18]; const char* x20; };
#endif
static inline const char* txt(AV* o) {
    if (o->x20) return fn_800D0864(o->x20);
    return lbl_8036ED60 + 0x10;
}
extern "C" void fn_801DF530(AV* o R4_ARG) {
    /*P*/
    int hh;
    int a;
    s16 a2;
    int h1;
    const char* s;
    f32 x;
    f32 y;
/*E*/
#if TARGET_PC   /* the Wii code leaves the caller's r4 in place: the method draws with it */
    fe10_vcall_vt<int>(o, o->fe10_vt, 0xD0, r4arg);
#else
    o->vD0();
#endif
    if (txt(o)) {
        fn_8007E154();
        fn_8007E720(-1.0f);
        fn_8007E174(0, 0x13);
        fn_8007E164();
        s = txt(o);
        a = (s16)o->v50() / 2;
        x = a - fn_800CA3DC(s, 1.0f, -1) / 2;
        h1 = (s16)o->vCC();
        a2 = (h1 - fn_800CB0FC(-1, 1.0f)) / 2;
        {
        hh = (s16)o->vC4();
        int dd = hh - (s16)o->vCC();
        y = dd + a2;
        }
        fn_800800D4(5);
        fn_80080330(x, y);
        fn_80080508(*fn_800CD204((u8)o->vB4()));
        if ((u8)o->vC0(1)) {
            fn_80080ABC(1, 2.0f);
        } else if ((u8)o->vC0(2)) {
            fn_80080B70(1, 1.0f);
        } else if ((u8)o->vC0(4)) {
            fn_80080B00(1, fn_800CD204(0x2a), 1.0f);
        }
        fn_80080C24(txt(o));
        fn_80080308();
    }
    fn_8007E154();
    fn_8007E7E8(0x80);
    fn_8007E164();
}

extern "C" {
extern char lbl_804CA944[4];
extern char lbl_804CA940[4];
unsigned long strlen(const char*);
char* strcpy(char*, const char*);
char* fn_8029135C(char*, const char*);
#if TARGET_PC
/* Host: __alloca is __builtin_alloca (mwcc_compat.h) */
#else
void* __alloca(unsigned int);
#endif
}
static inline f32 yOf(AV* o, int a) { s16 h7 = o->vC4(); int dd = h7 - (s16)o->vCC(); return dd + a; }
static inline f32 xOf(AV* o, const char* s) { s16 h7 = o->v50(); return (h7 - fn_800CA3DC(s, 1.0f, -1)) >> 1; }
extern "C" void fn_801E0B68(AV* o R4_ARG) {
    /*P*/
    char* s;
    f32 y;
    int a;
    s16 h;
    s16 hh;
    int hi;
    f32 x;
    char* buf;
/*E*/
#if TARGET_PC   /* the Wii code leaves the caller's r4 in place: the method draws with it */
    fe10_vcall_vt<int>(o, o->fe10_vt, 0xD0, r4arg);
#else
    o->vD0();
#endif
    if (txt(o)) {
        buf = (char*)__alloca(strlen(txt(o)) + 1);
        strcpy(buf, txt(o));
        fn_8007E154();
        fn_8007E720(-1.0f);
        fn_8007E174(0, 0x13);
        fn_8007E164();
        h = o->vCC();
        a = (h - fn_800CB0FC(-1, 1.0f)) >> 1;
        hh = o->vC4();
        {
        int dd = hh - (s16)o->vCC();
        y = dd + a;
        }
        s = fn_8029135C(buf, lbl_804CA944);
        while (s) {
            hi = (s16)o->v50();
            x = (hi - fn_800CA3DC(s, 1.0f, -1)) >> 1;
            fn_800800D4(5);
            fn_80080330(x, y);
            fn_80080508(*fn_800CD204((u8)o->vB4()));
            if ((u8)o->vC0(1)) {
                fn_80080ABC(1, 2.0f);
            } else if ((u8)o->vC0(2)) {
                fn_80080B70(1, 1.0f);
            } else if ((u8)o->vC0(4)) {
                fn_80080B00(1, fn_800CD204(0x2a), 1.0f);
            }
            fn_80080C24(s);
            fn_80080308();
            y += (f32)(s16)o->vCC();
            s = fn_8029135C(0, lbl_804CA940);
        }
    }
    fn_8007E154();
    fn_8007E7E8(0x80);
    fn_8007E164();
}
