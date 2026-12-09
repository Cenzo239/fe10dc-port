#ifndef RA_800068A0_GMTAB_H
#define RA_800068A0_GMTAB_H
/* GMaterial.c: the GX resource ID tables the allocators hand out (lbl_80378780 .. lbl_80378858),
   file statics of the original TU in DOL order. Shared by fn_80011E28.cpp and fn_800125A8.cpp
   so the generated link unit defines them once (each file alone keeps its own copy). */
static u32 sTev[16] = {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};             /* lbl_80378780 GXTevStageID */
static u32 sTexMap[8] = {0,1,2,3,4,5,6,7};                                   /* lbl_803787C0 GXTexMapID */
static u32 sTexCoord[8] = {0,1,2,3,4,5,6,7};                                 /* lbl_803787E0 GXTexCoordID */
static u32 sTexMtx[10] = {0x1E,0x21,0x24,0x27,0x2A,0x2D,0x30,0x33,0x36,0x39}; /* lbl_80378800 texture matrix */
static u32 sInd[4] = {0,1,2,3};                                              /* lbl_80378828 */
static u32 sD[4] = {1,2,3,0};                                                /* lbl_80378838 */
static u32 sE[4] = {3,2,1,0};                                                /* lbl_80378848 */
#endif
