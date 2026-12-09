/* Button prompt strings: each function picks a "#Pxxx" glyph sequence for the
 * attached controller type. fn_8007A85C(1) distinguishes the two Wii layouts. */
#include "game/rK_800CF8BC/types.h"

#pragma pool_strings on

extern int lbl_804CA478;
/* the TU's string pool (strings in first-use order, from lbl_80366184) */
extern "C" char lbl_80366238[];
#define S(o) (lbl_80366238 + (o))
extern "C" int fn_8007A85C(int);

#define PROMPT(name, a, b, c, d)                                               \
    extern "C" const char* name() {                                            \
        int t = lbl_804CB5B8->v18();                                           \
        switch (t) {                                                           \
        case 4:                                                                \
        case 5:                                                                \
            break;                                                             \
        default:                                                               \
            lbl_804CA478 = lbl_804CB5B8->v18();                                \
        }                                                                      \
        switch (lbl_804CA478) {                                                \
        case 0:                                                                \
        case 1:                                                                \
            return fn_8007A85C(1) ? a : b;                                     \
        case 3:                                                                \
            return c;                                                          \
        case 2:                                                                \
        case 4:                                                                \
        case 5:                                                                \
            return d;                                                          \
        default:                                                               \
            return S(0x18);                                                          \
        }                                                                      \
    }

#define PROMPT1(name, a, c, d)                                                 \
    extern "C" const char* name() {                                            \
        int t = lbl_804CB5B8->v18();                                           \
        switch (t) {                                                           \
        case 4:                                                                \
        case 5:                                                                \
            break;                                                             \
        default:                                                               \
            lbl_804CA478 = lbl_804CB5B8->v18();                                \
        }                                                                      \
        switch (lbl_804CA478) {                                                \
        case 0:                                                                \
        case 1:                                                                \
            fn_8007A85C(1);                                                    \
            return a;                                                          \
        case 3:                                                                \
            return c;                                                          \
        case 2:                                                                \
        case 4:                                                                \
        case 5:                                                                \
            return d;                                                          \
        default:                                                               \
            return S(0x18);                                                          \
        }                                                                      \
    }

PROMPT(fn_800CEB4C, S(0), S(0x6), S(0xC), S(0x12))
PROMPT(fn_800CEC24, S(0x1A), S(0x20), S(0x26), S(0x2C))
PROMPT(fn_800CECFC, S(0x32), S(0x3E), S(0x44), S(0x4A))
PROMPT(fn_800CEDD4, S(0x50), S(0x5C), S(0x62), S(0x68))
PROMPT(fn_800CEEAC, S(0x6E), S(0x7A), S(0x86), S(0x91))
PROMPT(fn_800CEF84, S(0x5C), S(0x9C), S(0xA8), S(0xB3))
PROMPT(fn_800CF05C, S(0x6), S(0xBE), S(0xCA), S(0xD5))
PROMPT(fn_800CF134, S(0x3E), S(0x1A), S(0xDB), S(0xE1))
PROMPT1(fn_800CF20C, S(0xE7), S(0xED), S(0xF3))
PROMPT1(fn_800CF2D8, S(0xE7), S(0xF9), S(0xFF))
PROMPT1(fn_800CF3A4, S(0x105), S(0x10B), S(0x111))
PROMPT1(fn_800CF470, S(0x117), S(0x11D), S(0x123))
PROMPT1(fn_800CF53C, S(0x129), S(0x12F), S(0x135))
PROMPT(fn_800CF608, S(0x13B), S(0x147), S(0x153), S(0x159))
PROMPT(fn_800CF6E0, S(0x15F), S(0x16B), S(0x177), S(0x17D))
PROMPT(fn_800CF7B8, S(0x183), S(0x18F), S(0x153), S(0x19B))
