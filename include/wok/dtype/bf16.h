#ifndef WOK_DTYPE_BF16_H
#define WOK_DTYPE_BF16_H

#include "wok/wokBasic.h"

#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Bit-cast helpers.  Host builds use memcpy so the code is valid C99 and C++;
 * device builds use the CUDA intrinsics.  Everything else in this header is
 * integer-only.
 */
WOK_HD static inline uint32_t wok_f32_bits(float x) {
#if defined(__CUDA_ARCH__)
    return __float_as_uint(x);
#else
    uint32_t bits;
    memcpy(&bits, &x, sizeof bits);
    return bits;
#endif
}

WOK_HD static inline float wok_bits_f32(uint32_t bits) {
#if defined(__CUDA_ARCH__)
    return __uint_as_float(bits);
#else
    float x;
    memcpy(&x, &bits, sizeof x);
    return x;
#endif
}

/*
 * BF16: 1 sign, 8 exponent, 7 mantissa.  Round-to-nearest-even.  NaN stays
 * NaN with its sign preserved; infinities keep their top 16 bits.  The
 * rounding add intentionally turns values near FLT_MAX into +Inf.
 */
WOK_HD static inline uint16_t wok_f32_to_bf16(float x) {
    uint32_t bits = wok_f32_bits(x);
    uint32_t exponent = bits & 0x7F800000u;
    uint32_t mantissa = bits & 0x007FFFFFu;
    if (exponent == 0x7F800000u) {
        if (mantissa != 0u) {
            return (uint16_t)((bits >> 16) | 0x0040u);
        }
        return (uint16_t)(bits >> 16);
    }
    {
        uint32_t lsb = (bits >> 16) & 1u;
        bits += 0x7FFFu + lsb;
    }
    return (uint16_t)(bits >> 16);
}

/* Exact: the BF16 payload occupies the high half of an f32. */
WOK_HD static inline float wok_bf16_to_f32(uint16_t b) {
    return wok_bits_f32((uint32_t)b << 16);
}

#ifdef __cplusplus
}
#endif

#endif /* WOK_DTYPE_BF16_H */
