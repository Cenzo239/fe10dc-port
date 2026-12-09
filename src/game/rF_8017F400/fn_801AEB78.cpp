#include "game/rF_8017F400/types.h"
#pragma auto_inline off
extern "C" {
extern char lbl_8036D68C[];
typedef struct CData { u8 x0[4]; u8 x4; u8 x5; s16 x6; s16 x8; s16 xA; u8 pad0[8]; u8 x14[2]; u8 x16; u8 x17; s16 x18; s16 x1A; s16 x1C; u8 pad[0x28-0x1E]; char title[0x60]; u8 x88; } CData;
#if TARGET_PC
typedef struct CProc { u8 pad[0x30]; FE10_P32(CData) d; } CProc;
#else
typedef struct CProc { u8 pad[0x30]; CData* d; } CProc;
#endif
extern const char* fn_800D0864(const char*);
#if TARGET_PC
extern FE10_PROTO char * fn_800CEC24(void);
extern FE10_PROTO char * fn_800CEB4C(void);
extern FE10_PROTO char * fn_800CF3A4(void);
extern FE10_PROTO char * fn_800CF470(void);
#else
extern int fn_800CEC24(void);
extern int fn_800CEB4C(void);
extern int fn_800CF3A4(void);
extern int fn_800CF470(void);
#endif
extern int fn_80290DDC(char*, const char*, ...);
extern void fn_801ADE00(CData*);
extern void fn_80253EE4(const char*, f32);
#pragma use_lmw_stmw on
void fn_801AEB78(CProc* p) {
    CData* d = p->d;
    d->x88 = 0;
    d->x4 = 1;
    d->x5 = 1;
    d->x8 = 0x31;
    d->xA = d->x6 * 0x18 + 0x78;
    d->x16 = 0;
    fn_80290DDC(d->title, lbl_8036D68C + 0xEE, fn_800CF3A4(), fn_800D0864(lbl_8036D68C + 0xFD), fn_800CEB4C(), fn_800D0864(lbl_8036D68C + 0x108), fn_800CEC24(), fn_800D0864(lbl_8036D68C + 0x113));
}
#pragma use_lmw_stmw off
void fn_801AEDC4(CProc* p) {
    CData* d = p->d;
    d->x88 = 1;
    d->x5 = 0;
    d->x16 = 1;
    d->x17 = 1;
    d->x18 = 0;
    d->x1A = 0x1C2;
    d->x1C = 0x3D;
    fn_801ADE00(d);
    fn_80253EE4(lbl_8036D68C + 0x15A, 0.0f);
    fn_80290DDC(d->title, lbl_8036D68C + 0xEE, fn_800CF470(), fn_800D0864(lbl_8036D68C + 0xFD), fn_800CEB4C(), fn_800D0864(lbl_8036D68C + 0x108), fn_800CEC24(), fn_800D0864(lbl_8036D68C + 0x173));
}
}
