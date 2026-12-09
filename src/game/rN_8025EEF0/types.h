#ifndef RN_8025EEF0_TYPES_H
#define RN_8025EEF0_TYPES_H

typedef signed char s8;
typedef unsigned char u8;
typedef short s16;
typedef unsigned short u16;
typedef int s32;
typedef unsigned int u32;
typedef long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef double f64;
typedef int BOOL;


/* Controller singleton, lbl_804CB5B8. Virtual slots named by vtable offset. */
#if TARGET_PC
class Pad {
public:
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    void v08() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x08); } void v0C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x0C); } void v10() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x10); } void v14() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x14); }
    u32 v18() { return fe10_vcall_vt<u32>(this, this->fe10_vt, 0x18); } void v1C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x1C); } u32 v20() { return fe10_vcall_vt<u32>(this, this->fe10_vt, 0x20); } void v24() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x24); }
    void v28() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x28); } void v2C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x2C); } void v30() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x30); } u32 v34() { return fe10_vcall_vt<u32>(this, this->fe10_vt, 0x34); }
    void v38() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x38); }
    u32 v3C() { return fe10_vcall_vt<u32>(this, this->fe10_vt, 0x3C); }   void v40() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x40); } void v44() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x44); }
    u32 v48() { return fe10_vcall_vt<u32>(this, this->fe10_vt, 0x48); }   /* pressed */
};
#else
class Pad {
public:
    virtual void v08(); virtual void v0C(); virtual void v10(); virtual void v14();
    virtual u32 v18(); virtual void v1C(); virtual u32 v20(); virtual void v24();
    virtual void v28(); virtual void v2C(); virtual void v30(); virtual u32 v34();
    virtual void v38();
    virtual u32 v3C();   /* held/repeat */
    virtual void v40(); virtual void v44();
    virtual u32 v48();   /* pressed */
};
#endif
extern "C" Pad* lbl_804CB5B8;
/* Files that define RN_FLAGS_PLAIN see the flag word as a normal global. */
#ifdef RN_FLAGS_PLAIN
extern "C" u32 lbl_804CB700;
#else
extern "C" volatile u32 lbl_804CB700;
#endif
extern "C" u32 lbl_804CB878;

#ifndef RN_FLAGS_PLAIN
/* Input-blocked test, as in rI_801DD7D4/types.h */
static inline BOOL inputBlocked(void) {
    u32 f1 = lbl_804CB700;
    u32 f2 = lbl_804CB700;
    BOOL b = 0;
    if ((f1 & 0x10) && !(f2 & 0x20)) {
        b = 1;
    }
    return b;
}
#endif

#endif
