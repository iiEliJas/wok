#include "wok/wokTensor.h"

#include "../core/runtime_internal.h"
#include "dispatch.h"
#include "tensor_internal.h"

#include <string.h>

// A WOK_OP_<OP> setting may only move work to the backend where the bytes
// already live.  Without an explicit setting, residency alone dispatches.
static wok_status wok_tensor_op_override(const wok_tensor *t, const char *op_name) {
    wok_backend want;
    wok_status status = WOK_OK;

    if (wok_runtime_op_override(wok_runtime_get(), op_name, &want, &status)) {
        if (status != WOK_OK) {
            return status;
        }
        if (want != t->backend) {
            return WOK_ERR_UNSUPPORTED;
        }
    }
    return WOK_OK;
}

static wok_status wok_tensor_read_double(const void *ptr, wok_dtype dtype, double *out) {
    switch (dtype) {
    case WOK_DTYPE_F64: {
        double value;
        memcpy(&value, ptr, sizeof value);
        *out = value;
        return WOK_OK;
    }
    case WOK_DTYPE_F32: {
        float value;
        memcpy(&value, ptr, sizeof value);
        *out = (double)value;
        return WOK_OK;
    }
    case WOK_DTYPE_BF16: {
        uint16_t value;
        memcpy(&value, ptr, sizeof value);
        *out = (double)wok_bf16_to_f32(value);
        return WOK_OK;
    }
    case WOK_DTYPE_F16: {
        uint16_t value;
        memcpy(&value, ptr, sizeof value);
        *out = (double)wok_f16_to_f32(value);
        return WOK_OK;
    }
    case WOK_DTYPE_FP8_E4M3: {
        uint8_t value;
        memcpy(&value, ptr, sizeof value);
        *out = (double)wok_e4m3_to_f32(value);
        return WOK_OK;
    }
    case WOK_DTYPE_FP8_E5M2: {
        uint8_t value;
        memcpy(&value, ptr, sizeof value);
        *out = (double)wok_e5m2_to_f32(value);
        return WOK_OK;
    }
    default:
        return WOK_ERR_UNSUPPORTED;
    }
}

static wok_status wok_tensor_write_double(void *ptr, wok_dtype dtype, double value) {
    switch (dtype) {
    case WOK_DTYPE_F64: {
        double narrowed = value;
        memcpy(ptr, &narrowed, sizeof narrowed);
        return WOK_OK;
    }
    case WOK_DTYPE_F32: {
        float narrowed = (float)value;
        memcpy(ptr, &narrowed, sizeof narrowed);
        return WOK_OK;
    }
    case WOK_DTYPE_BF16: {
        uint16_t narrowed = wok_f32_to_bf16((float)value);
        memcpy(ptr, &narrowed, sizeof narrowed);
        return WOK_OK;
    }
    case WOK_DTYPE_F16: {
        uint16_t narrowed = wok_f32_to_f16((float)value);
        memcpy(ptr, &narrowed, sizeof narrowed);
        return WOK_OK;
    }
    case WOK_DTYPE_FP8_E4M3: {
        uint8_t narrowed = wok_f32_to_e4m3((float)value);
        memcpy(ptr, &narrowed, sizeof narrowed);
        return WOK_OK;
    }
    case WOK_DTYPE_FP8_E5M2: {
        uint8_t narrowed = wok_f32_to_e5m2((float)value);
        memcpy(ptr, &narrowed, sizeof narrowed);
        return WOK_OK;
    }
    default:
        return WOK_ERR_UNSUPPORTED;
    }
}

wok_status wok_tensor_fill_cpu(wok_tensor *t, double value) {
    size_t element_size = wok_dtype_sizeof(t->dtype);
    uint8_t *element = (uint8_t *)t->data;
    size_t i;

    for (i = 0; i < t->numel; ++i) {
        wok_status status = wok_tensor_write_double(element, t->dtype, value);
        if (status != WOK_OK) {
            return status;
        }
        element += element_size;
    }
    return WOK_OK;
}

wok_status wok_tensor_fill_uniform_cpu(wok_tensor *t, wok_rng *rng, float lo, float hi) {
    float *data = (float *)t->data;
    float span = hi - lo;
    uint64_t state = rng->state;
    size_t i;

    for (i = 0; i < t->numel; ++i) {
        uint64_t bits;
        float unit;
        volatile float scaled;
        state += WOK_SPLITMIX_GAMMA;
        bits = wok_splitmix_mix(state);
        unit = (float)(bits >> 40) * 0x1.0p-24f;
        scaled = span * unit;
        data[i] = lo + scaled;
    }
    rng->state = state;
    return WOK_OK;
}

wok_status wok_tensor_cast_cpu(wok_tensor *dst, const wok_tensor *src) {
    size_t dst_size = wok_dtype_sizeof(dst->dtype);
    size_t src_size = wok_dtype_sizeof(src->dtype);
    uint8_t *dst_element = (uint8_t *)dst->data;
    const uint8_t *src_element = (const uint8_t *)src->data;
    size_t i;

    for (i = 0; i < dst->numel; ++i) {
        double value;
        wok_status status = wok_tensor_read_double(src_element, src->dtype, &value);
        if (status != WOK_OK) {
            return status;
        }
        status = wok_tensor_write_double(dst_element, dst->dtype, value);
        if (status != WOK_OK) {
            return status;
        }
        dst_element += dst_size;
        src_element += src_size;
    }
    return WOK_OK;
}

wok_status wok_add_cpu(wok_tensor *out, const wok_tensor *a, const wok_tensor *b) {
    float *dst = (float *)out->data;
    const float *lhs = (const float *)a->data;
    const float *rhs = (const float *)b->data;
    size_t i;

    for (i = 0; i < out->numel; ++i) {
        dst[i] = lhs[i] + rhs[i];
    }
    return WOK_OK;
}

wok_status wok_mul_cpu(wok_tensor *out, const wok_tensor *a, const wok_tensor *b) {
    float *dst = (float *)out->data;
    const float *lhs = (const float *)a->data;
    const float *rhs = (const float *)b->data;
    size_t i;

    for (i = 0; i < out->numel; ++i) {
        dst[i] = lhs[i] * rhs[i];
    }
    return WOK_OK;
}

wok_status wok_matmul_cpu(wok_tensor *c, const wok_tensor *a, const wok_tensor *b) {
    const size_t m = a->shape[0];
    const size_t k_size = a->shape[1];
    const size_t n = b->shape[1];
    const float *lhs = (const float *)a->data;
    const float *rhs = (const float *)b->data;
    float *dst = (float *)c->data;
    size_t i;
    size_t j;
    size_t k;

    for (i = 0; i < m; ++i) {
        for (j = 0; j < n; ++j) {
            float acc = 0.0f;
            for (k = 0; k < k_size; ++k) {
                // The volatile product keeps the multiply and add separate:
                // the reference loop must not contract into an FMA.
                volatile float product = lhs[i * k_size + k] * rhs[k * n + j];
                acc = acc + product;
            }
            dst[i * n + j] = acc;
        }
    }
    return WOK_OK;
}

wok_status wok_tensor_fill(wok_tensor *t, double value) {
    wok_status status;

    if (t == NULL) {
        return WOK_ERR_INVALID;
    }
    status = wok_tensor_validate(t);
    if (status != WOK_OK) {
        return status;
    }
    if (!wok_dtype_is_float(t->dtype)) {
        return WOK_ERR_UNSUPPORTED;
    }
    status = wok_tensor_op_override(t, "fill");
    if (status != WOK_OK) {
        return status;
    }
    WOK_DISPATCH(t->backend, wok_tensor_fill_cpu(t, value), WOK_TENSOR_CUDA_ARM(wok_tensor_fill_cuda(t, value)));
    return WOK_ERR_INVALID;
}

wok_status wok_tensor_fill_uniform(wok_tensor *t, wok_rng *rng, float lo, float hi) {
    wok_status status;

    if (t == NULL || rng == NULL) {
        return WOK_ERR_INVALID;
    }
    status = wok_tensor_validate(t);
    if (status != WOK_OK) {
        return status;
    }
    if (t->dtype != WOK_DTYPE_F32) {
        return WOK_ERR_UNSUPPORTED;
    }
    if (!(lo <= hi)) {
        return WOK_ERR_INVALID;
    }
    status = wok_tensor_op_override(t, "fill_uniform");
    if (status != WOK_OK) {
        return status;
    }
    WOK_DISPATCH(t->backend, wok_tensor_fill_uniform_cpu(t, rng, lo, hi),
                 WOK_TENSOR_CUDA_ARM(wok_tensor_fill_uniform_cuda(t, rng, lo, hi)));
    return WOK_ERR_INVALID;
}

wok_status wok_tensor_cast(wok_tensor *dst, const wok_tensor *src) {
    wok_status status;

    if (dst == NULL || src == NULL) {
        return WOK_ERR_INVALID;
    }
    status = wok_tensor_validate(dst);
    if (status != WOK_OK) {
        return status;
    }
    status = wok_tensor_validate(src);
    if (status != WOK_OK) {
        return status;
    }
    if (!wok_tensor_same_shape(dst, src)) {
        return WOK_ERR_MISMATCH;
    }
    if (!wok_dtype_is_float(dst->dtype) || !wok_dtype_is_float(src->dtype)) {
        return WOK_ERR_UNSUPPORTED;
    }
    if (!wok_tensor_backend_match(dst, src)) {
        return WOK_ERR_INVALID;
    }
    if (wok_tensor_overlap(dst, src)) {
        return WOK_ERR_INVALID;
    }
    status = wok_tensor_op_override(dst, "cast");
    if (status != WOK_OK) {
        return status;
    }
    WOK_DISPATCH(dst->backend, wok_tensor_cast_cpu(dst, src), WOK_TENSOR_CUDA_ARM(wok_tensor_cast_cuda(dst, src)));
    return WOK_ERR_INVALID;
}

static bool wok_tensor_same_float_shape(const wok_tensor *out, const wok_tensor *a, const wok_tensor *b) {
    return out->dtype == WOK_DTYPE_F32 && a->dtype == WOK_DTYPE_F32 && b->dtype == WOK_DTYPE_F32 &&
           wok_tensor_same_shape(out, a) && wok_tensor_same_shape(out, b);
}

wok_status wok_add(wok_tensor *out, const wok_tensor *a, const wok_tensor *b) {
    wok_status status;

    if (out == NULL || a == NULL || b == NULL) {
        return WOK_ERR_INVALID;
    }
    status = wok_tensor_validate(out);
    if (status != WOK_OK) {
        return status;
    }
    status = wok_tensor_validate(a);
    if (status != WOK_OK) {
        return status;
    }
    status = wok_tensor_validate(b);
    if (status != WOK_OK) {
        return status;
    }
    if (out->dtype != WOK_DTYPE_F32 || a->dtype != WOK_DTYPE_F32 || b->dtype != WOK_DTYPE_F32) {
        return WOK_ERR_UNSUPPORTED;
    }
    if (!wok_tensor_same_float_shape(out, a, b)) {
        return WOK_ERR_MISMATCH;
    }
    if (!wok_tensor_backend_match(out, a) || !wok_tensor_backend_match(out, b)) {
        return WOK_ERR_INVALID;
    }
    if (wok_tensor_overlap(out, a) || wok_tensor_overlap(out, b)) {
        return WOK_ERR_INVALID;
    }
    status = wok_tensor_op_override(out, "add");
    if (status != WOK_OK) {
        return status;
    }
    WOK_DISPATCH(out->backend, wok_add_cpu(out, a, b), WOK_TENSOR_CUDA_ARM(wok_add_cuda(out, a, b)));
    return WOK_ERR_INVALID;
}

wok_status wok_mul(wok_tensor *out, const wok_tensor *a, const wok_tensor *b) {
    wok_status status;

    if (out == NULL || a == NULL || b == NULL) {
        return WOK_ERR_INVALID;
    }
    status = wok_tensor_validate(out);
    if (status != WOK_OK) {
        return status;
    }
    status = wok_tensor_validate(a);
    if (status != WOK_OK) {
        return status;
    }
    status = wok_tensor_validate(b);
    if (status != WOK_OK) {
        return status;
    }
    if (out->dtype != WOK_DTYPE_F32 || a->dtype != WOK_DTYPE_F32 || b->dtype != WOK_DTYPE_F32) {
        return WOK_ERR_UNSUPPORTED;
    }
    if (!wok_tensor_same_float_shape(out, a, b)) {
        return WOK_ERR_MISMATCH;
    }
    if (!wok_tensor_backend_match(out, a) || !wok_tensor_backend_match(out, b)) {
        return WOK_ERR_INVALID;
    }
    if (wok_tensor_overlap(out, a) || wok_tensor_overlap(out, b)) {
        return WOK_ERR_INVALID;
    }
    status = wok_tensor_op_override(out, "mul");
    if (status != WOK_OK) {
        return status;
    }
    WOK_DISPATCH(out->backend, wok_mul_cpu(out, a, b), WOK_TENSOR_CUDA_ARM(wok_mul_cuda(out, a, b)));
    return WOK_ERR_INVALID;
}

wok_status wok_matmul(wok_tensor *c, const wok_tensor *a, const wok_tensor *b) {
    wok_status status;

    if (c == NULL || a == NULL || b == NULL) {
        return WOK_ERR_INVALID;
    }
    status = wok_tensor_validate(c);
    if (status != WOK_OK) {
        return status;
    }
    status = wok_tensor_validate(a);
    if (status != WOK_OK) {
        return status;
    }
    status = wok_tensor_validate(b);
    if (status != WOK_OK) {
        return status;
    }
    if (c->dtype != WOK_DTYPE_F32 || a->dtype != WOK_DTYPE_F32 || b->dtype != WOK_DTYPE_F32) {
        return WOK_ERR_UNSUPPORTED;
    }
    if (a->ndim != 2 || b->ndim != 2 || c->ndim != 2) {
        return WOK_ERR_INVALID;
    }
    if (a->shape[1] != b->shape[0] || c->shape[0] != a->shape[0] || c->shape[1] != b->shape[1]) {
        return WOK_ERR_INVALID;
    }
    if (!wok_tensor_backend_match(c, a) || !wok_tensor_backend_match(c, b)) {
        return WOK_ERR_INVALID;
    }
    if (wok_tensor_overlap(c, a) || wok_tensor_overlap(c, b)) {
        return WOK_ERR_INVALID;
    }
    status = wok_tensor_op_override(c, "matmul");
    if (status != WOK_OK) {
        return status;
    }
    WOK_DISPATCH(c->backend, wok_matmul_cpu(c, a, b), WOK_TENSOR_CUDA_ARM(wok_matmul_cuda(c, a, b)));
    return WOK_ERR_INVALID;
}
