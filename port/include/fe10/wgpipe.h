/* P4: the GX write-gather pipe (0xCC008000) for game code that writes it through a volatile
   object (`WGPIPE.f32 = x; WGPIPE.u8 = c;`). Each store goes to the GX layer
   (fe10_wgpipe_write, port/rvl-extra/gx_aurora.cpp) like the store-fault path of os_min.cpp,
   without the fault. Lanes: .u8 .u16 .u32 .s8 .s16 .s32 .f32 (and .b .h .w .f .s, and .u8v
   .f32v as some game unions name them). Usable inside `extern "C"` blocks (C files compiled as
   C++ through the host wrapper): the header switches back to C++ linkage. */
#ifndef FE10_WGPIPE_H
#define FE10_WGPIPE_H
#if defined(__cplusplus) && TARGET_PC
extern "C++" {
extern "C" void fe10_wgpipe_write(unsigned size, unsigned long long v);
struct fe10_wgpipe_t {
    template <unsigned N, class V> struct Lane {
        void operator=(V v) const volatile {
            if constexpr (sizeof(V) == 4 && V(0.5) != V(0)) {
                union { float f; unsigned u; } x;
                x.f = (float)v;
                fe10_wgpipe_write(4, x.u);
            } else {
                fe10_wgpipe_write(N, (unsigned long long)(V)v);
            }
        }
    };
    Lane<1, unsigned char> u8, b, u8v;
    Lane<1, signed char> s8;
    Lane<2, unsigned short> u16, h;
    Lane<2, short> s16, s;
    Lane<4, unsigned int> u32, w;
    Lane<4, int> s32;
    Lane<4, float> f32, f, f32v;
};
static volatile fe10_wgpipe_t fe10_wgpipe;
}
#endif
#endif
