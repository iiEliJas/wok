#ifndef WOK_DTYPE_FP8_H
#define WOK_DTYPE_FP8_H

#include "wok/dtype/fp16.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Shared encoder for OCP FP8 formats.
 *
 * mantissa_bits and bias describe the format; max_exponent is the largest
 * finite exponent field.  Finite overflow and infinities saturate to
 * max_finite.  NaN becomes nan_code (the canonical positive NaN).  For E4M3
 * the value 0x7F is a NaN code, so a finite result that would land there is
 * clamped to max_finite instead.
 */
WOK_HD static inline uint8_t wok_f32_to_fp8_generic(
    float x, int mantissa_bits, int bias, int max_exponent, uint8_t nan_code,
    uint8_t max_finite) {
    uint32_t bits = wok_f32_bits(x);
    uint32_t sign = (bits >> 24) & 0x80u;
    uint32_t exponent = (bits >> 23) & 0xFFu;
    uint32_t mantissa = bits & 0x007FFFFFu;

    if (exponent == 0xFFu) {
        if (mantissa != 0u) {
            return nan_code;
        }
        return (uint8_t)(sign | max_finite);
    }
    if (exponent == 0u) {
        return (uint8_t)sign;
    }

    {
        int e = (int)exponent - 127;
        int e_target = e + bias;
        uint32_t significand = mantissa | 0x00800000u;

        if (e_target > max_exponent) {
            return (uint8_t)(sign | max_finite);
        }

        if (e_target <= 0) {
            unsigned shift =
                (unsigned)(24 - mantissa_bits - e_target);
            uint32_t m = wok_round_shift_right(significand, shift);
            if (m >= (1u << mantissa_bits)) {
                return (uint8_t)(sign | (1u << mantissa_bits));
            }
            return (uint8_t)(sign | m);
        }

        {
            unsigned shift = (unsigned)(23 - mantissa_bits);
            uint32_t m = wok_round_shift_right(significand, shift);
            uint32_t code;
            if (m >= (1u << (mantissa_bits + 1))) {
                m >>= 1;
                ++e_target;
            }
            if (e_target > max_exponent) {
                return (uint8_t)(sign | max_finite);
            }
            code = ((uint32_t)e_target << mantissa_bits) |
                   (m & ((1u << mantissa_bits) - 1u));
            if (code == 0x7Fu) {
                code = max_finite;
            }
            return (uint8_t)(sign | code);
        }
    }
}

/* E4M3 (OCP "FN"): 1-4-3, bias 7, max finite 448, no infinity. */
WOK_HD static inline uint8_t wok_f32_to_e4m3(float x) {
    return wok_f32_to_fp8_generic(x, 3, 7, 15, 0x7Fu, 0x7Eu);
}

WOK_HD static inline float wok_e4m3_to_f32(uint8_t b) {
    uint32_t sign = ((uint32_t)b & 0x80u) << 24;
    uint32_t exponent = ((uint32_t)b >> 3) & 0x0Fu;
    uint32_t mantissa = (uint32_t)b & 0x07u;

    if (exponent == 15u && mantissa == 7u) {
        return wok_bits_f32(0x7FC00000u);
    }
    if (exponent == 0u) {
        if (mantissa == 0u) {
            return wok_bits_f32(sign);
        }
        {
            int e = 1 - 7;
            uint32_t m = mantissa;
            while ((m & 0x08u) == 0u) {
                m <<= 1;
                --e;
            }
            m &= 0x07u;
            return wok_bits_f32(sign | ((uint32_t)(e + 127) << 23) |
                                (m << 20));
        }
    }
    return wok_bits_f32(sign | ((uint32_t)((int)exponent - 7 + 127) << 23) |
                        (mantissa << 20));
}

/* E5M2: 1-5-2, bias 15, max finite 57344, infinities at 0x7C/0xFC. */
WOK_HD static inline uint8_t wok_f32_to_e5m2(float x) {
    return wok_f32_to_fp8_generic(x, 2, 15, 30, 0x7Fu, 0x7Bu);
}

WOK_HD static inline float wok_e5m2_to_f32(uint8_t b) {
    uint32_t sign = ((uint32_t)b & 0x80u) << 24;
    uint32_t exponent = ((uint32_t)b >> 2) & 0x1Fu;
    uint32_t mantissa = (uint32_t)b & 0x03u;

    if (exponent == 31u) {
        return wok_bits_f32(sign | 0x7F800000u | (mantissa << 21));
    }
    if (exponent == 0u) {
        if (mantissa == 0u) {
            return wok_bits_f32(sign);
        }
        {
            int e = 1 - 15;
            uint32_t m = mantissa;
            while ((m & 0x04u) == 0u) {
                m <<= 1;
                --e;
            }
            m &= 0x03u;
            return wok_bits_f32(sign | ((uint32_t)(e + 127) << 23) |
                                (m << 21));
        }
    }
    return wok_bits_f32(sign | ((uint32_t)((int)exponent - 15 + 127) << 23) |
                        (mantissa << 21));
}

#ifdef __cplusplus
}
#endif

#endif /* WOK_DTYPE_FP8_H */
