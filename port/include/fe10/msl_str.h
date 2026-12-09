/* fe10/msl_str.h: host view of the MSL std::basic_string<char> header (12 bytes, Wii layout).

   The Wii keeps the "long" flag in bit 7 of byte 0 for both forms:
     short: byte 0 = long:1 | len:7, bytes 1..11 = characters
     long:  word 0 = long:1 | cap:31 (big-endian), word 1 = len, word 2 = data pointer
   Game code reads it three ways (u32 bit-fields, u8 bit-fields, "word >> 31" / "byte & 0x7F").
   On the little-endian host all three only agree when word 0 is stored big-endian, so the
   host views use these bit proxies (and be32 for the "word >> 31" readers). len stays native. */
#ifndef FE10_MSL_STR_H
#define FE10_MSL_STR_H
#ifdef __cplusplus
#include <stdint.h>

template <int SH, uint32_t M> struct fe10_be32bits {
    uint8_t b[4];
    operator uint32_t() const { return (fe10_ld32(b) >> SH) & M; }
    fe10_be32bits& operator=(uint32_t v) {
        fe10_st32(b, (fe10_ld32(b) & ~(M << SH)) | ((v & M) << SH));
        return *this;
    }
};
template <int SH, uint32_t M> struct fe10_u8bits {
    uint8_t b;
    operator uint32_t() const { return (b >> SH) & M; }
    fe10_u8bits& operator=(uint32_t v) {
        b = (uint8_t)((b & ~(M << SH)) | ((v & M) << SH));
        return *this;
    }
};
typedef fe10_be32bits<31, 1> fe10_msl_lng;          /* long flag, word view */
typedef fe10_be32bits<0, 0x7FFFFFFFu> fe10_msl_cap;  /* long capacity */
typedef fe10_u8bits<7, 1> fe10_msl_slng;            /* long flag, byte view */
typedef fe10_u8bits<0, 0x7F> fe10_msl_slen;         /* short length */
#endif
#endif
