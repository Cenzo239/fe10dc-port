/* fe10/host_decls.h: host types of symbols that have no C definition in src/game
 * (asm-only data objects and SDK / runtime / asm functions), P2 step 3a.
 *
 * Reference for tools/port/sigcheck.py (used instead of the majority of the game's
 * declarations) and for tools/port/sigfix.py, which rewrites the local declarations in
 * src/game under TARGET_PC to agree with it. Data: an object whose asm holds a relocation in
 * a single 4-byte word (sdata pointer) is `void*`; a 4/8-byte bss object that some code uses
 * as a pointer is `void*` (gen_data.py doubles bss, so the host pointer fits). SDK functions:
 * the Revolution SDK prototype (names from lib/map.json), MEM heap handles as 32-bit window
 * offsets like the M1 host SDK (port/rvl-extra/os_min.cpp).
 *
 * Not force-included into the game build: a C translation unit that declares one of these
 * objects with another (equally valid) pointer type, e.g. `extern char* lbl_X;`, would get a
 * "conflicting types" error. The local declarations follow this file instead.
 * Arrays, vtables and mixed data objects are left out on purpose: their host layout is
 * decided by tools/port/gen_data.py and the shared struct headers, and retyping a byte view
 * (`u8 lbl_X[48]`) as `void* lbl_X[12]` would silently change offset arithmetic.
 */
#ifndef FE10_HOST_DECLS_H
#define FE10_HOST_DECLS_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FE10_GXColor { unsigned char r, g, b, a; } FE10_GXColor;
/* GX colour setters forward to Aurora (hostgen/host_stubs.c), which takes GXColor BY VALUE
   (4 bytes in a register under AAPCS64); a caller passing `&color` hands over pointer bits. */

/* ---- data (asm-only): pointer variables */
extern void *lbl_804CA4D8;
extern void *lbl_804CA4E0;
extern void *lbl_804CA4E4;
extern void *lbl_804CA4E8;
extern void *lbl_804CA4EC;
extern void *lbl_804CA500;
extern void *lbl_804CA504;
extern void *lbl_804CA510;
extern void *lbl_804CA514;
extern void *lbl_804CA520;
extern void *lbl_804CA524;
extern void *lbl_804CA52C;
extern void *lbl_804CA530;
extern void *lbl_804CA534;
extern void *lbl_804CA538;
extern void *lbl_804CA540;
extern void *lbl_804CA544;
extern void *lbl_804CA548;
extern void *lbl_804CA54C;
extern void *lbl_804CA550;
extern void *lbl_804CA558;
extern void *lbl_804CA58C;
extern void *lbl_804CA5A0;
extern void *lbl_804CA5A8;
extern void *lbl_804CA5AC;
extern void *lbl_804CA5BC;
extern void *lbl_804CA5C0;
extern void *lbl_804CA5C4;
extern void *lbl_804CA5DC;
extern void *lbl_804CA5E0;
extern void *lbl_804CA5E4;
extern void *lbl_804CA5E8;
extern void *lbl_804CA5EC;
extern void *lbl_804CA5F0;
extern void *lbl_804CA5F4;
extern void *lbl_804CA5F8;
extern void *lbl_804CA5FC;
extern void *lbl_804CA600;
extern void *lbl_804CA604;
extern void *lbl_804CA608;
extern void *lbl_804CA60C;
extern void *lbl_804CA610;
extern void *lbl_804CA614;
extern void *lbl_804CA618;
extern void *lbl_804CA61C;
extern void *lbl_804CA620;
extern void *lbl_804CA624;
extern void *lbl_804CA628;
extern void *lbl_804CA63C;
extern void *lbl_804CA640;
extern void *lbl_804CA644;
extern void *lbl_804CA648;
extern void *lbl_804CA64C;
extern void *lbl_804CA650;
extern void *lbl_804CA670;
extern void *lbl_804CA674;
extern void *lbl_804CA680;
extern void *lbl_804CA684;
extern void *lbl_804CA688;
extern void *lbl_804CA68C;
extern void *lbl_804CA690;
extern void *lbl_804CA694;
extern void *lbl_804CA698;
extern void *lbl_804CA69C;
extern void *lbl_804CA6A0;
extern void *lbl_804CA6A8;
extern void *lbl_804CA6E0;
extern void *lbl_804CA6F0;
extern void *lbl_804CA6F4;
extern void *lbl_804CA6F8;
extern void *lbl_804CB0A8;
extern void *lbl_804CB0F4;
extern void *lbl_804CB3D8;
extern void *lbl_804CB3E0;
extern void *lbl_804CB3E8;
extern void *lbl_804CB6A8;
extern void *lbl_804CB6B8;
extern void *lbl_804CB704;
extern void *lbl_804CB708;
extern void *lbl_804CB730;
extern void *lbl_804CB734;
extern void *lbl_804CB738;
extern void *lbl_804CB778;
extern void *lbl_804CB814;
extern void *lbl_804CB888;
extern void *lbl_804CB8B4;
extern void *lbl_804CBDF8;
extern void *lbl_804CBDFC;
extern void *lbl_804CBE00;
extern void *lbl_804CBE04;
extern void *lbl_804CBE08;
extern void *lbl_804CBF30;
extern void *lbl_804CBF34;
extern void *lbl_804CBF38;
extern unsigned int lbl_804CBF40;   /* MEM heap handle: 32-bit window offset (M1) */
extern void *lbl_804CBF58;
extern void *lbl_804CBF60;
extern void *lbl_804CC070;
extern void *lbl_804CC0B8;
extern void *lbl_804CC0F0;

/* ---- functions */
/* MSL runtime / C library (names from lib/map.json) */
void* fn_8028BE18(void* block, void* ctor, void* dtor, unsigned int size, unsigned int n); /* __construct_new_array */
void fn_8028C0D0(void* block, void* dtor, unsigned int size, unsigned int n);        /* __destroy_arr */
char* fn_802910CC(char* d, const char* s, unsigned int n);                           /* strncpy */
char* fn_80291110(char* d, const char* s);                                           /* strcat */
int fn_80291188(const char* a, const char* b);                                       /* strcmp */
char* fn_80291480(const char* s, const char* t);                                     /* strstr (returns a pointer) */
/* game functions without C (asm only) */
void fn_802A610C(void* a, void* params);
void fn_802A6534(void* a, void* params);
int fn_802F4318(int a, int b, int* out);
/* AI / GX / MEM / MTX / OS / VI (Revolution SDK). GXColor arguments as pointers: the PPC EABI
   passes them by reference and most game declarations say so; the P3 host shim dereferences. */
void* fn_802BCD60(void* cb);                                                         /* AIRegisterDMACallback */
void fn_80304C74(FE10_GXColor clear_clr, unsigned int clear_z);                 /* GXSetCopyClear */
void fn_80304EE4(void* obj, int a);
void fn_80305020(void* tex_obj, int map_id);                                         /* GXLoadTexObj */
void fn_80305A40(void* obj, void* image, unsigned short w, unsigned short h, int fmt, int wrap_s, int wrap_t, unsigned char mipmap); /* GXInitTexObj */
void fn_80305C94(void* obj, int min_filt, int mag_filt, float min_lod, float max_lod, float lod_bias, unsigned char bias_clamp, unsigned char do_edge_lod, int max_aniso); /* GXInitTexObjLOD */
void fn_80306054(void* tlut_obj, unsigned int tlut_name);                            /* GXLoadTlut */
void fn_80306DDC(int id, FE10_GXColor color);                                    /* GXSetTevColor */
void fn_80306EA0(int id, FE10_GXColor color);                                    /* GXSetTevKColor */
void fn_80307B58(void* mtx44, int type);                                             /* GXSetProjection */
void fn_80307F10(void* mtx, unsigned int id, int type);                              /* GXLoadTexMtxImm */
void fn_80308090(float left, float top, float wd, float ht, float nearz, float farz); /* GXSetViewport */
void fn_803080DC(unsigned int left, unsigned int top, unsigned int wd, unsigned int ht); /* GXSetScissor */
void* fn_8030E294(void* start, unsigned int size, int opt);                          /* MEMCreateExpHeapEx */
void* fn_8030E344(unsigned int heap, unsigned int size, int align);                  /* MEMAllocFromExpHeapEx (M1: heap = window offset) */
void fn_8030E3F4(unsigned int heap, void* p);                                        /* MEMFreeToExpHeap (M1) */
void* fn_8030ECD8(void* allocator, unsigned int size);                               /* MEMAllocFromAllocator */
unsigned int fn_80312494(void* src, void* inv);                                      /* PSMTXInverse */
void fn_8031DD44(void* mutex);                                                       /* OSLockMutex */
void fn_8031DE20(void* mutex);                                                       /* OSUnlockMutex */
void* fn_8031F69C(void);                                                             /* OSGetCurrentThread */
int fn_80320548(void* thread);                                                       /* OSSuspendThread */
void fn_803310B0(void* fb);                                                          /* VISetNextFrameBuffer */

#ifdef __cplusplus
}
#endif

#endif /* FE10_HOST_DECLS_H */
