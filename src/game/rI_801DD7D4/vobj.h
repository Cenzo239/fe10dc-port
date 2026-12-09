#ifndef RI_VOBJ_H
#define RI_VOBJ_H
/* Generic stand-ins for classes whose virtual tables are only known by slot.
   VO4 has its vptr at +4 (first member is a word), VO0 at +0.
   vXX is the method at vtable byte offset 0xXX. Return types and parameters are
   what the matched callers need; they are not recovered source declarations. */
#if TARGET_PC
class VO4 {
public:
    u32 x0;
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    int v08() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x08); }
    int v0C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x0C); }
    int v10() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x10); }
    int v14() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x14); }
    int v18() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x18); }
    int v1C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1C); }
    int v20() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x20); }
    int v24() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x24); }
    int v28() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x28); }
    int v2C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x2C); }
    int v30() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x30); }
    int v34() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x34); }
    int v38() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x38); }
    int v3C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x3C); }
    int v40() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x40); }
    int v44() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x44); }
    int v48() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x48); }
    int v4C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x4C); }
    int v50() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x50); }
    int v54() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x54); }
    int v58() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x58); }
    int v5C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x5C); }
    int v60() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x60); }
    int v64() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x64); }
    int v68() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x68); }
    int v6C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x6C); }
    f32 v70() { return fe10_vcall_vt<f32>(this, this->fe10_vt, 0x70); }
    int v74() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x74); }
    int v78() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x78); }
    int v7C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x7C); }
    int v80() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x80); }
    int v84() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x84); }
    int v88() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x88); }
    int v8C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x8C); }
    int v90(int a0) { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x90, a0); }
    int v94() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x94); }
    int v98() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x98); }
    int v9C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x9C); }
    int vA0(void* a0) { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xA0, a0); }
    int vA4() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xA4); }
    int vA8() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xA8); }
    int vAC() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xAC); }
    int vB0() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xB0); }
    int vB4() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xB4); }
    int vB8() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xB8); }
    int vBC() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xBC); }
    int vC0() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xC0); }
    int vC4() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xC4); }
    int vC8() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xC8); }
    int vCC() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xCC); }
    int vD0() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xD0); }
    int vD4() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xD4); }
    int vD8() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xD8); }
    int vDC() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xDC); }
    int vE0() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xE0); }
    int vE4() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xE4); }
    int vE8() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xE8); }
    int vEC() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xEC); }
    int vF0() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xF0); }
    int vF4() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xF4); }
    int vF8() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xF8); }
    int vFC() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0xFC); }
    int v100() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x100); }
    int v104() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x104); }
    int v108() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x108); }
    int v10C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x10C); }
    int v110() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x110); }
    int v114() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x114); }
    int v118() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x118); }
    int v11C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x11C); }
    int v120() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x120); }
    int v124() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x124); }
    int v128() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x128); }
    int v12C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x12C); }
    int v130() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x130); }
    int v134() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x134); }
    int v138() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x138); }
    int v13C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x13C); }
    int v140() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x140); }
    int v144() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x144); }
    int v148() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x148); }
    int v14C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x14C); }
    int v150() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x150); }
    int v154() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x154); }
    int v158() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x158); }
    int v15C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x15C); }
    int v160() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x160); }
    int v164() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x164); }
    int v168() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x168); }
    int v16C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x16C); }
    int v170() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x170); }
    int v174() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x174); }
    int v178() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x178); }
    int v17C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x17C); }
    int v180() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x180); }
    int v184() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x184); }
    int v188() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x188); }
    int v18C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x18C); }
    int v190() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x190); }
    int v194() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x194); }
    int v198() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x198); }
    int v19C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x19C); }
    int v1A0() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1A0); }
    int v1A4() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1A4); }
    int v1A8() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1A8); }
    int v1AC() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1AC); }
    int v1B0() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1B0); }
    int v1B4() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1B4); }
    int v1B8() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1B8); }
    int v1BC() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1BC); }
    int v1C0() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1C0); }
    int v1C4() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1C4); }
    int v1C8() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1C8); }
    int v1CC() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1CC); }
    int v1D0() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1D0); }
    int v1D4() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1D4); }
    int v1D8() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1D8); }
    int v1DC() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1DC); }
    int v1E0() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1E0); }
    int v1E4() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1E4); }
    int v1E8() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1E8); }
    int v1EC() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1EC); }
    int v1F0() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1F0); }
    int v1F4() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1F4); }
    int v1F8() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1F8); }
    int v1FC() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1FC); }
};
#else
class VO4 {
public:
    u32 x0;
    virtual int v08();
    virtual int v0C();
    virtual int v10();
    virtual int v14();
    virtual int v18();
    virtual int v1C();
    virtual int v20();
    virtual int v24();
    virtual int v28();
    virtual int v2C();
    virtual int v30();
    virtual int v34();
    virtual int v38();
    virtual int v3C();
    virtual int v40();
    virtual int v44();
    virtual int v48();
    virtual int v4C();
    virtual int v50();
    virtual int v54();
    virtual int v58();
    virtual int v5C();
    virtual int v60();
    virtual int v64();
    virtual int v68();
    virtual int v6C();
    virtual f32 v70();
    virtual int v74();
    virtual int v78();
    virtual int v7C();
    virtual int v80();
    virtual int v84();
    virtual int v88();
    virtual int v8C();
    virtual int v90(int);
    virtual int v94();
    virtual int v98();
    virtual int v9C();
    virtual int vA0(void*);
    virtual int vA4();
    virtual int vA8();
    virtual int vAC();
    virtual int vB0();
    virtual int vB4();
    virtual int vB8();
    virtual int vBC();
    virtual int vC0();
    virtual int vC4();
    virtual int vC8();
    virtual int vCC();
    virtual int vD0();
    virtual int vD4();
    virtual int vD8();
    virtual int vDC();
    virtual int vE0();
    virtual int vE4();
    virtual int vE8();
    virtual int vEC();
    virtual int vF0();
    virtual int vF4();
    virtual int vF8();
    virtual int vFC();
    virtual int v100();
    virtual int v104();
    virtual int v108();
    virtual int v10C();
    virtual int v110();
    virtual int v114();
    virtual int v118();
    virtual int v11C();
    virtual int v120();
    virtual int v124();
    virtual int v128();
    virtual int v12C();
    virtual int v130();
    virtual int v134();
    virtual int v138();
    virtual int v13C();
    virtual int v140();
    virtual int v144();
    virtual int v148();
    virtual int v14C();
    virtual int v150();
    virtual int v154();
    virtual int v158();
    virtual int v15C();
    virtual int v160();
    virtual int v164();
    virtual int v168();
    virtual int v16C();
    virtual int v170();
    virtual int v174();
    virtual int v178();
    virtual int v17C();
    virtual int v180();
    virtual int v184();
    virtual int v188();
    virtual int v18C();
    virtual int v190();
    virtual int v194();
    virtual int v198();
    virtual int v19C();
    virtual int v1A0();
    virtual int v1A4();
    virtual int v1A8();
    virtual int v1AC();
    virtual int v1B0();
    virtual int v1B4();
    virtual int v1B8();
    virtual int v1BC();
    virtual int v1C0();
    virtual int v1C4();
    virtual int v1C8();
    virtual int v1CC();
    virtual int v1D0();
    virtual int v1D4();
    virtual int v1D8();
    virtual int v1DC();
    virtual int v1E0();
    virtual int v1E4();
    virtual int v1E8();
    virtual int v1EC();
    virtual int v1F0();
    virtual int v1F4();
    virtual int v1F8();
    virtual int v1FC();
};
#endif

#if TARGET_PC
class VO0 {
public:
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    int v08() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x08); }
    int v0C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x0C); }
    int v10() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x10); }
    f32 v14() { return fe10_vcall_vt<f32>(this, this->fe10_vt, 0x14); }
    int v18() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x18); }
    int v1C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1C); }
    int v20() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x20); }
    int v24() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x24); }
    int v28() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x28); }
    int v2C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x2C); }
    int v30() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x30); }
    int v34(int a0) { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x34, a0); }
    int v38() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x38); }
    int v3C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x3C); }
    int v40() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x40); }
    int v44() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x44); }
    int v48(int a0) { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x48, a0); }
    int v4C(int a0) { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x4C, a0); }
    int v50() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x50); }
    int v54() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x54); }
    int v58(int a0) { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x58, a0); }
    int v5C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x5C); }
    int v60(int a0) { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x60, a0); }
    int v64() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x64); }
    int v68(int a0) { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x68, a0); }
    int v6C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x6C); }
    int v70(int a0) { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x70, a0); }
    int v74(void* a0) { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x74, a0); }
    int v78() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x78); }
    int v7C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x7C); }
};
#else
class VO0 {
public:
    virtual int v08();
    virtual int v0C();
    virtual int v10();
    virtual f32 v14();
    virtual int v18();
    virtual int v1C();
    virtual int v20();
    virtual int v24();
    virtual int v28();
    virtual int v2C();
    virtual int v30();
    virtual int v34(int);
    virtual int v38();
    virtual int v3C();
    virtual int v40();
    virtual int v44();
    virtual int v48(int);
    virtual int v4C(int);
    virtual int v50();
    virtual int v54();
    virtual int v58(int);
    virtual int v5C();
    virtual int v60(int);
    virtual int v64();
    virtual int v68(int);
    virtual int v6C();
    virtual int v70(int);
    virtual int v74(void*);
    virtual int v78();
    virtual int v7C();
};
#endif

/* same as VO0, every slot takes no arguments */
#if TARGET_PC
class VO0N {
public:
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    int v08() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x08); }
    int v0C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x0C); }
    int v10() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x10); }
    int v14() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x14); }
    int v18() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x18); }
    int v1C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x1C); }
    int v20() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x20); }
    int v24() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x24); }
    int v28() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x28); }
    int v2C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x2C); }
    int v30() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x30); }
    int v34() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x34); }
    int v38() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x38); }
    int v3C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x3C); }
    int v40() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x40); }
    int v44() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x44); }
    int v48() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x48); }
    int v4C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x4C); }
    int v50() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x50); }
    int v54() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x54); }
    int v58() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x58); }
    int v5C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x5C); }
    int v60() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x60); }
    int v64() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x64); }
    int v68() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x68); }
    int v6C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x6C); }
    int v70() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x70); }
    int v74() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x74); }
    int v78() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x78); }
    int v7C() { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x7C); }
};
#else
class VO0N {
public:
    virtual int v08();
    virtual int v0C();
    virtual int v10();
    virtual int v14();
    virtual int v18();
    virtual int v1C();
    virtual int v20();
    virtual int v24();
    virtual int v28();
    virtual int v2C();
    virtual int v30();
    virtual int v34();
    virtual int v38();
    virtual int v3C();
    virtual int v40();
    virtual int v44();
    virtual int v48();
    virtual int v4C();
    virtual int v50();
    virtual int v54();
    virtual int v58();
    virtual int v5C();
    virtual int v60();
    virtual int v64();
    virtual int v68();
    virtual int v6C();
    virtual int v70();
    virtual int v74();
    virtual int v78();
    virtual int v7C();
};
#endif
#if TARGET_PC
/* P4: VO0N view of objects whose vptr is the 32-bit MWCC word (the pad / input object
   lbl_804CB5B8, built with FE10_SETVT in rJ fn_8007A528.cpp); VO0N itself stays a clang
   class (host lock objects use it too) */
#include "fe10/vcall.h"
class VO0NW {
public:
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h) */
    int v08() { return fe10_vcall_vt<int>(this, fe10_vt, 0x08); }
    int v0C() { return fe10_vcall_vt<int>(this, fe10_vt, 0x0C); }
    int v10() { return fe10_vcall_vt<int>(this, fe10_vt, 0x10); }
    int v14() { return fe10_vcall_vt<int>(this, fe10_vt, 0x14); }
    int v18() { return fe10_vcall_vt<int>(this, fe10_vt, 0x18); }
    int v1C() { return fe10_vcall_vt<int>(this, fe10_vt, 0x1C); }
    int v20() { return fe10_vcall_vt<int>(this, fe10_vt, 0x20); }
    int v24() { return fe10_vcall_vt<int>(this, fe10_vt, 0x24); }
    int v28() { return fe10_vcall_vt<int>(this, fe10_vt, 0x28); }
    int v2C() { return fe10_vcall_vt<int>(this, fe10_vt, 0x2C); }
    int v30() { return fe10_vcall_vt<int>(this, fe10_vt, 0x30); }
    int v34() { return fe10_vcall_vt<int>(this, fe10_vt, 0x34); }
    int v38() { return fe10_vcall_vt<int>(this, fe10_vt, 0x38); }
    int v3C() { return fe10_vcall_vt<int>(this, fe10_vt, 0x3C); }
    int v40() { return fe10_vcall_vt<int>(this, fe10_vt, 0x40); }
    int v44() { return fe10_vcall_vt<int>(this, fe10_vt, 0x44); }
    int v48() { return fe10_vcall_vt<int>(this, fe10_vt, 0x48); }
    int v4C() { return fe10_vcall_vt<int>(this, fe10_vt, 0x4C); }
    int v50() { return fe10_vcall_vt<int>(this, fe10_vt, 0x50); }
    int v54() { return fe10_vcall_vt<int>(this, fe10_vt, 0x54); }
    int v58() { return fe10_vcall_vt<int>(this, fe10_vt, 0x58); }
    int v5C() { return fe10_vcall_vt<int>(this, fe10_vt, 0x5C); }
    int v60() { return fe10_vcall_vt<int>(this, fe10_vt, 0x60); }
    int v64() { return fe10_vcall_vt<int>(this, fe10_vt, 0x64); }
    int v68() { return fe10_vcall_vt<int>(this, fe10_vt, 0x68); }
    int v6C() { return fe10_vcall_vt<int>(this, fe10_vt, 0x6C); }
    int v70() { return fe10_vcall_vt<int>(this, fe10_vt, 0x70); }
    int v74() { return fe10_vcall_vt<int>(this, fe10_vt, 0x74); }
    int v78() { return fe10_vcall_vt<int>(this, fe10_vt, 0x78); }
    int v7C() { return fe10_vcall_vt<int>(this, fe10_vt, 0x7C); }
};
#endif
#if TARGET_PC
/* the file manager's lock (sLock) is a host object with a clang vptr (os_min.cpp HostLock);
   vobj.h's VO0N is the Wii-layout view of game objects, so these files keep a clang one */
class VO0NHost {
public:
    virtual int v08();
    virtual int v0C();
    virtual int v10();
    virtual int v14();
    virtual int v18();
    virtual int v1C();
    virtual int v20();
    virtual int v24();
    virtual int v28();
    virtual int v2C();
    virtual int v30();
    virtual int v34();
    virtual int v38();
    virtual int v3C();
    virtual int v40();
    virtual int v44();
    virtual int v48();
    virtual int v4C();
    virtual int v50();
    virtual int v54();
    virtual int v58();
    virtual int v5C();
    virtual int v60();
    virtual int v64();
    virtual int v68();
    virtual int v6C();
    virtual int v70();
    virtual int v74();
    virtual int v78();
    virtual int v7C();
};
#endif
#endif
