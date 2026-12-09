/* mwcc_compat.h: force-included (-include) into every game translation unit of the
 * host build. Keeps the game sources compiling with clang without touching them:
 * MWCC-only keywords, pragmas and types are mapped or neutralised here, the rest is
 * done by compiler flags in port/CMakeLists.txt (see docs/port/M1_NOTES.md).
 */
#ifndef MWCC_COMPAT_H
#define MWCC_COMPAT_H

#define TARGET_PC 1   /* Dusklight convention: host-only code paths */
#define AVOID_UB 1    /* Dusklight convention: UB the Wii build tolerates */

/* Function names and the 32-bit pointer helpers. No libc headers here: the game
   declares its own strlen/strcmp/memcpy prototypes. */
#include "fe10/endian.h"
#include "fe10/convert.h"
#include "fe10/gekko.h"
#include "fe10/abi.h"
#include "fe10/vcall.h"   /* MWCC-layout vptr classes (tools/port/vconv.py) */
#include "fe10/res_slot.h" /* T** out-slots of the resource loaders (P4) */
#include "fe10/wgpipe.h"   /* WGPIPE stores to the GX layer (P4) */
#include "fe10/msl_str.h"  /* MSL std::string header, Wii byte layout (P4) */
#include "fe10/saveio.h"   /* big-endian raw blocks of the save stream (P4) */

/* Marks host prototypes written by tools/port/sigfix.py (inside #if TARGET_PC): generated
   code is recognised on re-runs, and the text stays distinct from the original declarations,
   which tools/build/gen_tu.py de-duplicates across the files of a C unit. */
#define FE10_PROTO

/* MWCC keywords */
#define __declspec(x)
#define __attribute_section(x)
#define __sync() ((void)0)
#define __isync() ((void)0)
/* MWCC intrinsics */
#define __fabs(x) __builtin_fabs(x)
#define __fabsf(x) __builtin_fabsf(x)
#define __abs(x) __builtin_abs(x)
#define __alloca(n) __builtin_alloca(n)

/* MWCC's `asm` function blocks cannot be compiled; files that have one keep a C
   fallback under TARGET_PC (see M1_NOTES "MWCC dialect"). */

#endif
