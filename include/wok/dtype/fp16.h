#ifndef WOK_DTYPE_FP16_H
#define WOK_DTYPE_FP16_H

#include "wok/dtype/bf16.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Round a 24-bit significand right by shift bits, round-to-nearest-even.
 * shift >= 32 yields 0.  Kept integer-only so results do not depend on the
 * floating-point rounding mode.
 */
WOK_HD static inline uint32_t wok_round_shift_right(uint32_t value,
                                                    unsigned shift) {
    uint32_t truncated;
    uint32_t remainder;
    uint32_t half;
    if (shift == 0u) {
        return value;
    }
    if (shift >= 32u) {
        return 0u;
    }
    truncated = value >> shift;
    remainder = value & ((1u << shift) - 1u);
    half = 1u << (shift - 1u);
    if (remainder > half || (remainder == half && (truncated & 1u) != 0u)) {
        ++truncated;
    }
    return truncated;
}

/*
 * IEEE binary16: 1 sign, 5 exponent (bias 15), 10 mantissa.
 * Round-to-nearest-even.  NaN becomes a quiet NaN; overflow becomes Inf.
 */
WOK_HD static inline uint16_t wok_f32_to_f16(float x) {
    uint32_t bits = wok_f32_bits(x);
    uint32_t sign = (bits >> 16) & 0x8000u;
    uint32_t exponent = (bits >> 23) & 0xFFu;
    uint32_t mantissa = bits & 0x007FFFFFu;

    if (exponent == 0xFFu) {
        if (mantissa != 0u) {
            return (uint16_t)(sign | 0x7E00u);
        }
        return (uint16_t)(sign | 0x7C00u);
    }
    if (exponent == 0u) {
        /* Every f32 zero/subnormal rounds to an f16 signed zero. */
        return (uint16_t)sign;
    }

    {
        int e = (int)exponent - 127;
        int e16 = e + 15;
        uint32_t significand = mantissa | 0x00800000u;

        if (e16 >= 31) {
            return (uint16_t)(sign | 0x7C00u);
        }

        if (e16 <= 0) {
            unsigned shift;
            uint32_t m;
            if (e16 < -10) {
                return (uint16_t)sign;
            }
            shift = (unsigned)(14 - e16);
            m = wok_round_shift_right(significand, shift);
            if (m >= 0x400u) {
                return (uint16_t)(sign | 0x0400u);
            }
            return (uint16_t)(sign | m);
        }

        {
            uint32_t m = wok_round_shift_right(significand, 13);
            if (m >= 0x800u) {
                m >>= 1;
                ++e16;
            }
            if (e16 >= 31) {
                return (uint16_t)(sign | 0x7C00u);
            }
            return (uint16_t)(sign | ((uint32_t)e16 << 10) | (m & 0x3FFu));
        }
    }
}

/* Decode binary16 to f32.  Subnormals are normalized here. */
WOK_HD static inline float wok_f16_to_f32(uint16_t h) {
    uint32_t sign = ((uint32_t)h & 0x8000u) << 16;
    uint32_t exponent = ((uint32_t)h >> 10) & 0x1Fu;
    uint32_t mantissa = (uint32_t)h & 0x3FFu;
    uint32_t bits;

    if (exponent == 0u) {
        if (mantissa == 0u) {
            bits = sign;
        } else {
            int e = 1 - 15;
            uint32_t m = mantissa;
            while ((m & 0x400u) == 0u) {
                m <<= 1;
                --e;
            }
            m &= 0x3FFu;
            bits = sign | ((uint32_t)(e + 127) << 23) | (m << 13);
        }
    } else if (exponent == 31u) {
        bits = sign | 0x7F800000u | (mantissa << 13);
    } else {
        bits = sign | ((uint32_t)((int)exponent - 15 + 127) << 23) |
               (mantissa << 13);
    }
    return wok_bits_f32(bits);
}

#ifdef __cplusplus
}
#endif

#endif /* WOK_DTYPE_FP16_H */
