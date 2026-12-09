#ifndef RS_8023FD30_TYPES_H
#define RS_8023FD30_TYPES_H

typedef unsigned char u8;
typedef signed char s8;
typedef unsigned short u16;
typedef signed short s16;
typedef unsigned int u32;
typedef signed int s32;
typedef unsigned long long u64;
typedef signed long long s64;
typedef float f32;
typedef double f64;
typedef int BOOL;
#define TRUE 1
#define FALSE 0

#ifndef NULL
#define NULL 0
#endif

#if TARGET_PC
/* Host: the game's sound tables (sound_data_*.cms records) are file data, big-endian. */
struct alignas(2) fe10_sbe16 {
    unsigned char b[2];
    operator s16() const { return (s16)(b[0] << 8 | b[1]); }
};
#define SND_REC_U32(p, i) fe10_ld32(&(p)[i])
#define SND_CFG_LABEL(c) fe10_ld32((u8*)c + 4)
#else
#define SND_REC_U32(p, i) p[i]
#define SND_CFG_LABEL(c) *(u32*)((u8*)c + 4)
#endif

#endif
