#ifndef RG_CHR_H
#define RG_CHR_H
#include "game/rG_800A3D88/types.h"

struct Vec {
    f32 x, y, z;
};

struct Mdl {
    u32 flags;
    u8 pad4[0x58 - 4];
    f32 frame;
};

#if TARGET_PC && defined(__cplusplus)   /* C includers keep the original */
struct AnimSlot {
    FE10_P32(void) a;
    FE10_P32(const char) name;
};
#else
struct AnimSlot {
    void* a;
    const char* name;
};
#endif

#if TARGET_PC && defined(__cplusplus)   /* C includers keep the original */
struct ChrData {
    u8 pad[4];
    FE10_P32(const char) name;
    u8 pad8[0x150 - 8];
    FE10_P32(AnimSlot) anims;
};
#else
struct ChrData {
    u8 pad[4];
    const char* name;
    u8 pad8[0x150 - 8];
    AnimSlot* anims;
};
#endif

#if TARGET_PC && defined(__cplusplus)   /* FE10Battle.cms motion record: big-endian flags (like Cam/Anm) */
struct AnimState {
    u8 pad[8];
    FE10_BE16 flags;
};
#else
struct AnimState {
    u8 pad[8];
    u16 flags;
};
#endif

/* Battle character object: model at +0x30, data at +0x78. */
#if TARGET_PC && defined(__cplusplus)   /* C includers keep the original */
struct Chr {
    u8 pad[0x30];
    FE10_P32(Mdl) mdl;
    FE10_P32(void) m34;
    FE10_P32(void) m38;
    FE10_P32(void) m3c[2];
    Vec m44;
    u32 flags;
    u16 m54;
    u8 pad56;
    u8 m57;
    s16 m58, m5a;
    u8 pad5c[2];
    s8 m5e;
    u8 pad5f[0x78 - 0x5F];
    FE10_P32(ChrData) data;
    FE10_P32(AnimState) m7c;
    u8 pad80[0x98 - 0x80];
    FE10_P32(void) m98;
};
#else
struct Chr {
    u8 pad[0x30];
    Mdl* mdl;
    void* m34;
    void* m38;
    void* m3c[2];
    Vec m44;
    u32 flags;
    u16 m54;
    u8 pad56;
    u8 m57;
    s16 m58, m5a;
    u8 pad5c[2];
    s8 m5e;
    u8 pad5f[0x78 - 0x5F];
    ChrData* data;
    AnimState* m7c;
    u8 pad80[0x98 - 0x80];
    void* m98;
};
#endif

#endif
