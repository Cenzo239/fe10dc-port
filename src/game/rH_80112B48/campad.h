#ifndef RH_CAMPAD_H
#define RH_CAMPAD_H
/* Pad input object (lbl_804CB5B8) and the free camera of 0x801315B8.. (names guessed). */
#include "game/rH_80112B48/types.h"
#if TARGET_PC
class Pad {
public:
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    int v08() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x08); } int v0C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x0C); } int v10() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x10); } int v14() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x14); } int v18() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x18); } int v1C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1C); }
    int v20() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x20); } int v24() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x24); } int v28() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x28); } int v2C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x2C); } int v30() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x30); } int v34() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x34); }
    int v38() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x38); } int v3C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x3C); } int v40() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x40); } int v44() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x44); } int v48() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x48); } int v4C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x4C); }
    int v50() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x50); } int v54() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x54); } int v58() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x58); } int v5C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x5C); } int v60() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x60); } int v64() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x64); }
    int v68() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x68); } int v6C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x6C); } int v70() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x70); } int v74() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x74); } int v78() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x78); } int v7C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x7C); }
};
#else
class Pad {
public:
    virtual int v08(); virtual int v0C(); virtual int v10(); virtual int v14(); virtual int v18(); virtual int v1C();
    virtual int v20(); virtual int v24(); virtual int v28(); virtual int v2C(); virtual int v30(); virtual int v34();
    virtual int v38(); virtual int v3C(); virtual int v40(); virtual int v44(); virtual int v48(); virtual int v4C();
    virtual int v50(); virtual int v54(); virtual int v58(); virtual int v5C(); virtual int v60(); virtual int v64();
    virtual int v68(); virtual int v6C(); virtual int v70(); virtual int v74(); virtual int v78(); virtual int v7C();
};
#endif
struct CamD {
    u8 pad0[4];
    f32 f04;
    f32 f08;
    f32 f0C;
    f32 f10, f14, f18;
    int mode;
    u8 pad20[0x6c - 0x20];
};
#if TARGET_PC
class Cam : public CamD {
public:
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    void v08() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x08); } void v0C() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x0C); } void v10() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x10); } void v14() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x14); } f32 v18(int a0) { return fe10_vcall_vt<f32>(this, this->fe10_vt, 0x18, a0); }
};
#else
class Cam : public CamD {
public:
    virtual void v08(); virtual void v0C(); virtual void v10(); virtual void v14(); virtual f32 v18(int);
};
#endif
extern "C" {
extern Pad* lbl_804CB5B8;
}
#endif
