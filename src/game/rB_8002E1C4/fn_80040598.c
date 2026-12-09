#include "game/rB_8002E1C4/types.h"

typedef struct MapUnit MapUnit;
#if TARGET_PC   /* Wii layout (CmdState lbl_803CA870) */
typedef struct RangeState { FE10_P32(MapUnit) unit; u32 x4; u8 pad[0x130 - 8]; } RangeState;
#else
typedef struct RangeState { MapUnit* unit; u32 x4; u8 pad[0x130 - 8]; } RangeState;
#endif
extern RangeState lbl_803CA870;
void fn_8012759C(MapUnit* u);

void fn_80040598(void)
{
    fn_8012759C(lbl_803CA870.unit);
}
