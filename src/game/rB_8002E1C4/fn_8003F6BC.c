#include "game/rB_8002E1C4/statefn.h"

void** fn_8012759C(MapUnit* u);
void fn_80039C40(MapUnit* u, void* t);
void fn_80039AE4(MapUnit* u, void* t);
extern u8 lbl_803CA7C0[];
#if TARGET_PC
void fe10_forecast_targets(void);
#endif

void fn_8003F6BC(void* a)
{
#if TARGET_PC   /* the item slot's data pointer is a 32-bit word */
    if (((u8*)&lbl_803CA870)[0xc] == 0x28)
        fn_80039C40(lbl_803CA870.unit, fe10_p32(*(u32*)fn_8012759C(lbl_803CA870.unit)));
    else
        fn_80039AE4(lbl_803CA870.unit, fe10_p32(*(u32*)fn_8012759C(lbl_803CA870.unit)));
#else
    if (((u8*)&lbl_803CA870)[0xc] == 0x28)
        fn_80039C40(lbl_803CA870.unit, *fn_8012759C(lbl_803CA870.unit));
    else
        fn_80039AE4(lbl_803CA870.unit, *fn_8012759C(lbl_803CA870.unit));
#endif
#if TARGET_PC   /* those of the other weapons too (port/rvl-extra/forecast.cpp) */
    fe10_forecast_targets();
#endif
    fn_800D042C(lbl_803CA7C0, a);
}
