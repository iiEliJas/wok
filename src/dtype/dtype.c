#include "wok/wokDtype.h"

typedef struct {
    size_t size;
    size_t align;
    const char *name;
} wok_dtype_entry;

static const wok_dtype_entry WOK_DTYPE_TABLE[] = {
    {0, 0, "invalid"},     {4, 4, "f32"},        {8, 8, "f64"},
    {2, 2, "bf16"},        {2, 2, "f16"},        {1, 1, "fp8_e4m3"},
    {1, 1, "fp8_e5m2"},    {1, 1, "i8"},         {2, 2, "i16"},
    {4, 4, "i32"},         {8, 8, "i64"},        {1, 1, "u8"},
    {1, 1, "bool"},
};

/* C99 compile-time assertion: the table must stay in sync with the enum. */
typedef char wok_dtype_table_length_check
    [(sizeof(WOK_DTYPE_TABLE) / sizeof(WOK_DTYPE_TABLE[0]) ==
      WOK_DTYPE_COUNT)
         ? 1
         : -1];

static bool wok_dtype_index(wok_dtype dtype, unsigned *index) {
    unsigned value = (unsigned)dtype;
    if (value >= (unsigned)WOK_DTYPE_COUNT) {
        return false;
    }
    *index = value;
    return true;
}

size_t wok_dtype_sizeof(wok_dtype dtype) {
    unsigned index;
    if (!wok_dtype_index(dtype, &index)) {
        return 0;
    }
    return WOK_DTYPE_TABLE[index].size;
}

size_t wok_dtype_alignof(wok_dtype dtype) {
    unsigned index;
    if (!wok_dtype_index(dtype, &index)) {
        return 0;
    }
    return WOK_DTYPE_TABLE[index].align;
}

const char *wok_dtype_name(wok_dtype dtype) {
    unsigned index;
    if (!wok_dtype_index(dtype, &index)) {
        return "invalid";
    }
    return WOK_DTYPE_TABLE[index].name;
}

bool wok_dtype_is_valid(wok_dtype dtype) {
    return dtype > WOK_DTYPE_INVALID && dtype < WOK_DTYPE_COUNT;
}

bool wok_dtype_is_float(wok_dtype dtype) {
    switch (dtype) {
    case WOK_DTYPE_F32:
    case WOK_DTYPE_F64:
    case WOK_DTYPE_BF16:
    case WOK_DTYPE_F16:
    case WOK_DTYPE_FP8_E4M3:
    case WOK_DTYPE_FP8_E5M2:
        return true;
    default:
        return false;
    }
}

bool wok_dtype_is_fp8(wok_dtype dtype) {
    return dtype == WOK_DTYPE_FP8_E4M3 || dtype == WOK_DTYPE_FP8_E5M2;
}

bool wok_dtype_is_fp16(wok_dtype dtype) {
    return dtype == WOK_DTYPE_F16;
}

bool wok_dtype_is_bf16(wok_dtype dtype) {
    return dtype == WOK_DTYPE_BF16;
}

bool wok_dtype_is_16bit_float(wok_dtype dtype) {
    return dtype == WOK_DTYPE_F16 || dtype == WOK_DTYPE_BF16;
}

bool wok_dtype_is_integer(wok_dtype dtype) {
    switch (dtype) {
    case WOK_DTYPE_I8:
    case WOK_DTYPE_I16:
    case WOK_DTYPE_I32:
    case WOK_DTYPE_I64:
    case WOK_DTYPE_U8:
        return true;
    default:
        return false;
    }
}

bool wok_dtype_is_signed(wok_dtype dtype) {
    switch (dtype) {
    case WOK_DTYPE_F32:
    case WOK_DTYPE_F64:
    case WOK_DTYPE_BF16:
    case WOK_DTYPE_F16:
    case WOK_DTYPE_FP8_E4M3:
    case WOK_DTYPE_FP8_E5M2:
    case WOK_DTYPE_I8:
    case WOK_DTYPE_I16:
    case WOK_DTYPE_I32:
    case WOK_DTYPE_I64:
        return true;
    default:
        return false;
    }
}

wok_status wok_fp8_max(wok_dtype dtype, float *out) {
    if (out == NULL) {
        return WOK_ERR_INVALID;
    }
    switch (dtype) {
    case WOK_DTYPE_FP8_E4M3:
        *out = 448.0f;
        return WOK_OK;
    case WOK_DTYPE_FP8_E5M2:
        *out = 57344.0f;
        return WOK_OK;
    default:
        return WOK_ERR_INVALID;
    }
}

float wok_amax_f32(const float *x, size_t n) {
    uint32_t best = 0;
    size_t i;
    if (x == NULL) {
        return 0.0f;
    }
    for (i = 0; i < n; ++i) {
        uint32_t bits = wok_f32_bits(x[i]) & 0x7FFFFFFFu;
        if (bits > 0x7F800000u) {
            continue; /* NaN */
        }
        if (bits > best) {
            best = bits;
        }
    }
    return wok_bits_f32(best);
}

wok_status wok_fp8_scale(float amax, wok_dtype format, float min_scale,
                         float *scale) {
    float max_finite;
    float result;
    if (scale == NULL) {
        return WOK_ERR_INVALID;
    }
    if (wok_fp8_max(format, &max_finite) != WOK_OK) {
        return WOK_ERR_INVALID;
    }
    if (!(amax >= 0.0f)) {
        return WOK_ERR_INVALID;
    }
    result = amax / max_finite;
    if (result < min_scale) {
        result = min_scale;
    }
    *scale = result;
    return WOK_OK;
}

bool wok_fp8_pair_fmt(wok_dtype weight_fmt, wok_dtype *activation_fmt) {
    if (activation_fmt == NULL) {
        return false;
    }
    switch (weight_fmt) {
    case WOK_DTYPE_FP8_E4M3:
    case WOK_DTYPE_FP8_E5M2:
        *activation_fmt = WOK_DTYPE_FP8_E4M3;
        return true;
    default:
        return false;
    }
}
