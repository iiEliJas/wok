#ifndef WOK_DTYPE_H
#define WOK_DTYPE_H

#include "wok/wokBasic.h"
#include "wok/dtype/bf16.h"
#include "wok/dtype/fp16.h"
#include "wok/dtype/fp8.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Numeric values are frozen: they appear in golden files. */
typedef enum {
    WOK_DTYPE_INVALID = 0,
    WOK_DTYPE_F32 = 1,
    WOK_DTYPE_F64 = 2,
    WOK_DTYPE_BF16 = 3,
    WOK_DTYPE_F16 = 4,
    WOK_DTYPE_FP8_E4M3 = 5,
    WOK_DTYPE_FP8_E5M2 = 6,
    WOK_DTYPE_I8 = 7,
    WOK_DTYPE_I16 = 8,
    WOK_DTYPE_I32 = 9,
    WOK_DTYPE_I64 = 10,
    WOK_DTYPE_U8 = 11,
    WOK_DTYPE_BOOL = 12,
    WOK_DTYPE_COUNT
} wok_dtype;

/* 0 for INVALID, WOK_DTYPE_COUNT, or any out-of-range value. */
size_t wok_dtype_sizeof(wok_dtype dtype);

/* 0 for INVALID, WOK_DTYPE_COUNT, or any out-of-range value. */
size_t wok_dtype_alignof(wok_dtype dtype);

/* Static string; "invalid" for INVALID and out-of-range values. */
const char *wok_dtype_name(wok_dtype dtype);

bool wok_dtype_is_valid(wok_dtype dtype);
bool wok_dtype_is_float(wok_dtype dtype);
bool wok_dtype_is_fp8(wok_dtype dtype);

/* IEEE binary16 only; BF16 is deliberately not included. */
bool wok_dtype_is_fp16(wok_dtype dtype);
bool wok_dtype_is_bf16(wok_dtype dtype);

/* True for either IEEE binary16 or BF16. */
bool wok_dtype_is_16bit_float(wok_dtype dtype);

/* I8, I16, I32, I64 and U8.  BOOL is a storage type, not an integer. */
bool wok_dtype_is_integer(wok_dtype dtype);

/* Signed integers and all floating types; false for U8, BOOL, INVALID. */
bool wok_dtype_is_signed(wok_dtype dtype);

/* 448 for E4M3, 57344 for E5M2.  INVALID for every other dtype. */
wok_status wok_fp8_max(wok_dtype dtype, float *out);

/* Largest magnitude.  NaNs are ignored; infinities propagate. */
float wok_amax_f32(const float *x, size_t n);

/* scale = max(amax / max_finite, min_scale).  Only valid for FP8 formats. */
wok_status wok_fp8_scale(float amax, wok_dtype format, float min_scale,
                         float *scale);

/*
 * Table-driven FP8 pairing.  E5M2 and E4M3 weights both use E4M3 operands.
 * Returns false for non-FP8 formats or a NULL output pointer.
 */
bool wok_fp8_pair_fmt(wok_dtype weight_fmt, wok_dtype *activation_fmt);

#ifdef __cplusplus
}
#endif

#endif /* WOK_DTYPE_H */
