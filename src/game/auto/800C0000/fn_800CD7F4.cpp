#include "game/auto/m2c_prelude.h"
#pragma use_lmw_stmw on
#if TARGET_PC
class VObj {
public:
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    void v0() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x08); }
    void v1() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x0C); }
    void v2() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x10); }
    void v3() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x14); }
    s32 v4() { return fe10_vcall_vt<s32>(this, this->fe10_vt, 0x18); }
    void v5() { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x1C); }
};
#else
class VObj {
public:
    virtual void v0();
    virtual void v1();
    virtual void v2();
    virtual void v3();
    virtual s32 v4();
    virtual void v5();
};
#endif
extern "C" {
#if TARGET_PC
FE10_PROTO p32ret fn_8024BC94(void);
#else
s32 fn_8024BC94();
#endif
#if TARGET_PC
FE10_PROTO s32 fn_802454C8(p32arg, s32);
FE10_PROTO void fn_8024542C(p32arg, s32);
#else
s32 fn_802454C8(s32, s32);
void fn_8024542C(s32, s32);
#endif
s32 fn_800CD7F4(VObj *arg0) {
    s8 *temp_r31;
    s32 x;

#if TARGET_PC
    if ((arg0 == NULL) || (arg0->v4() == 0) || (temp_r31 = ((s8 *)fe10_p32(M2C_FIELD(arg0, u32 *, 0xC))), (((s16) M2C_FIELD(temp_r31, s16 *, 0x22) < 0) != 0)))
#else
    if ((arg0 == NULL) || (arg0->v4() == 0) || (temp_r31 = M2C_FIELD(arg0, s8 **, 0xC), (((s16) M2C_FIELD(temp_r31, s16 *, 0x22) < 0) != 0)))
#endif
    {
        return 1;
    }
    x = fn_8024BC94();
    if (fn_802454C8(x, M2C_FIELD(temp_r31, s16 *, 0x22)) == 0) {
        x = fn_8024BC94();
        fn_8024542C(x, M2C_FIELD(temp_r31, s16 *, 0x22));
    }
    return 1;
}
}
