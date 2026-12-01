#include "cuda_util.cuh"
#include "wok_cuda_ops.h"

#include <cstdint>

// Device-side dtype access.  Every floating conversion goes through the same
// WOK_HD helpers the CPU uses, which is what makes fill and cast bit-exact.

static __device__ wok_status wok_cuda_read_double(const void *ptr, wok_dtype dtype, double *out) {
    switch (dtype) {
    case WOK_DTYPE_F64:
        *out = *static_cast<const double *>(ptr);
        return WOK_OK;
    case WOK_DTYPE_F32:
        *out = static_cast<double>(*static_cast<const float *>(ptr));
        return WOK_OK;
    case WOK_DTYPE_BF16:
        *out = static_cast<double>(wok_bf16_to_f32(*static_cast<const uint16_t *>(ptr)));
        return WOK_OK;
    case WOK_DTYPE_F16:
        *out = static_cast<double>(wok_f16_to_f32(*static_cast<const uint16_t *>(ptr)));
        return WOK_OK;
    case WOK_DTYPE_FP8_E4M3:
        *out = static_cast<double>(wok_e4m3_to_f32(*static_cast<const uint8_t *>(ptr)));
        return WOK_OK;
    case WOK_DTYPE_FP8_E5M2:
        *out = static_cast<double>(wok_e5m2_to_f32(*static_cast<const uint8_t *>(ptr)));
        return WOK_OK;
    default:
        return WOK_ERR_UNSUPPORTED;
    }
}

static __device__ wok_status wok_cuda_write_double(void *ptr, wok_dtype dtype, double value) {
    switch (dtype) {
    case WOK_DTYPE_F64:
        *static_cast<double *>(ptr) = value;
        return WOK_OK;
    case WOK_DTYPE_F32:
        *static_cast<float *>(ptr) = static_cast<float>(value);
        return WOK_OK;
    case WOK_DTYPE_BF16:
        *static_cast<uint16_t *>(ptr) = wok_f32_to_bf16(static_cast<float>(value));
        return WOK_OK;
    case WOK_DTYPE_F16:
        *static_cast<uint16_t *>(ptr) = wok_f32_to_f16(static_cast<float>(value));
        return WOK_OK;
    case WOK_DTYPE_FP8_E4M3:
        *static_cast<uint8_t *>(ptr) = wok_f32_to_e4m3(static_cast<float>(value));
        return WOK_OK;
    case WOK_DTYPE_FP8_E5M2:
        *static_cast<uint8_t *>(ptr) = wok_f32_to_e5m2(static_cast<float>(value));
        return WOK_OK;
    default:
        return WOK_ERR_UNSUPPORTED;
    }
}

__global__ void wok_cuda_fill_kernel(uint8_t *data, size_t n, wok_dtype dtype, size_t element_size, double value) {
    size_t i = (size_t)blockIdx.x * blockDim.x + threadIdx.x;
    size_t stride = (size_t)gridDim.x * blockDim.x;

    for (; i < n; i += stride) {
        (void)wok_cuda_write_double(data + i * element_size, dtype, value);
    }
}

__global__ void wok_cuda_fill_uniform_kernel(float *data, size_t n, uint64_t state0, float lo, float span) {
    size_t i = (size_t)blockIdx.x * blockDim.x + threadIdx.x;
    size_t stride = (size_t)gridDim.x * blockDim.x;

    for (; i < n; i += stride) {
        uint64_t state = state0 + (uint64_t)(i + 1u) * WOK_SPLITMIX_GAMMA;
        uint64_t bits = wok_splitmix_mix(state);
        float unit = __fmul_rn((float)(bits >> 40), 0x1.0p-24f);
        float scaled = __fmul_rn(span, unit);
        data[i] = __fadd_rn(lo, scaled);
    }
}

__global__ void wok_cuda_cast_kernel(uint8_t *dst, const uint8_t *src, size_t n, wok_dtype dst_dtype, size_t dst_size,
                                     wok_dtype src_dtype, size_t src_size) {
    size_t i = (size_t)blockIdx.x * blockDim.x + threadIdx.x;
    size_t stride = (size_t)gridDim.x * blockDim.x;

    for (; i < n; i += stride) {
        double value = 0.0;
        (void)wok_cuda_read_double(src + i * src_size, src_dtype, &value);
        (void)wok_cuda_write_double(dst + i * dst_size, dst_dtype, value);
    }
}

__global__ void wok_cuda_add_kernel(float *dst, const float *a, const float *b, size_t n) {
    size_t i = (size_t)blockIdx.x * blockDim.x + threadIdx.x;
    size_t stride = (size_t)gridDim.x * blockDim.x;

    for (; i < n; i += stride) {
        dst[i] = a[i] + b[i];
    }
}

__global__ void wok_cuda_mul_kernel(float *dst, const float *a, const float *b, size_t n) {
    size_t i = (size_t)blockIdx.x * blockDim.x + threadIdx.x;
    size_t stride = (size_t)gridDim.x * blockDim.x;

    for (; i < n; i += stride) {
        dst[i] = a[i] * b[i];
    }
}

// One thread per output element, ascending k, explicit round-to-nearest
// multiply then add.  The intrinsics plus --fmad=false keep this bit-identical
// to the CPU reference, which also separates the product from the sum.
__global__ void wok_cuda_matmul_kernel(float *dst, const float *a, const float *b, size_t m, size_t k_size, size_t n) {
    size_t total = m * n;
    size_t index = (size_t)blockIdx.x * blockDim.x + threadIdx.x;
    size_t stride = (size_t)gridDim.x * blockDim.x;

    for (; index < total; index += stride) {
        size_t row = index / n;
        size_t col = index % n;
        float acc = 0.0f;
        size_t k;

        for (k = 0; k < k_size; ++k) {
            float product = __fmul_rn(a[row * k_size + k], b[k * n + col]);
            acc = __fadd_rn(acc, product);
        }
        dst[index] = acc;
    }
}

wok_status wok_tensor_fill_cuda(wok_tensor *t, double value) {
    size_t element_size;

    if (t == NULL || t->data == NULL || t->numel == 0) {
        return WOK_ERR_INVALID;
    }
    element_size = wok_cuda_dtype_size(t->dtype);
    if (element_size == 0) {
        return WOK_ERR_UNSUPPORTED;
    }

    wok_cuda_fill_kernel<<<wok_cuda_grid(t->numel), WOK_CUDA_BLOCK>>>((uint8_t *)t->data, t->numel, t->dtype,
                                                                      element_size, value);
    return wok_cuda_launch_status();
}

wok_status wok_tensor_fill_uniform_cuda(wok_tensor *t, wok_rng *rng, float lo, float hi) {
    uint64_t state0;
    float span;

    if (t == NULL || t->data == NULL || rng == NULL || t->numel == 0) {
        return WOK_ERR_INVALID;
    }
    if (t->dtype != WOK_DTYPE_F32) {
        return WOK_ERR_UNSUPPORTED;
    }

    state0 = rng->state;
    span = hi - lo;

    wok_cuda_fill_uniform_kernel<<<wok_cuda_grid(t->numel), WOK_CUDA_BLOCK>>>((float *)t->data, t->numel, state0, lo,
                                                                              span);
    {
        wok_status status = wok_cuda_launch_status();
        if (status != WOK_OK) {
            return status;
        }
    }

    // Closed-form advance, identical to the CPU loop's final state.
    rng->state = state0 + (uint64_t)t->numel * WOK_SPLITMIX_GAMMA;
    return WOK_OK;
}

wok_status wok_tensor_cast_cuda(wok_tensor *dst, const wok_tensor *src) {
    size_t dst_size;
    size_t src_size;

    if (dst == NULL || src == NULL || dst->data == NULL || src->data == NULL || dst->numel != src->numel) {
        return WOK_ERR_INVALID;
    }
    dst_size = wok_cuda_dtype_size(dst->dtype);
    src_size = wok_cuda_dtype_size(src->dtype);
    if (dst_size == 0 || src_size == 0) {
        return WOK_ERR_UNSUPPORTED;
    }

    wok_cuda_cast_kernel<<<wok_cuda_grid(dst->numel), WOK_CUDA_BLOCK>>>(
        (uint8_t *)dst->data, (const uint8_t *)src->data, dst->numel, dst->dtype, dst_size, src->dtype, src_size);
    return wok_cuda_launch_status();
}

wok_status wok_add_cuda(wok_tensor *out, const wok_tensor *a, const wok_tensor *b) {
    if (out == NULL || a == NULL || b == NULL || out->data == NULL || a->data == NULL || b->data == NULL) {
        return WOK_ERR_INVALID;
    }
    wok_cuda_add_kernel<<<wok_cuda_grid(out->numel), WOK_CUDA_BLOCK>>>((float *)out->data, (const float *)a->data,
                                                                       (const float *)b->data, out->numel);
    return wok_cuda_launch_status();
}

wok_status wok_mul_cuda(wok_tensor *out, const wok_tensor *a, const wok_tensor *b) {
    if (out == NULL || a == NULL || b == NULL || out->data == NULL || a->data == NULL || b->data == NULL) {
        return WOK_ERR_INVALID;
    }
    wok_cuda_mul_kernel<<<wok_cuda_grid(out->numel), WOK_CUDA_BLOCK>>>((float *)out->data, (const float *)a->data,
                                                                       (const float *)b->data, out->numel);
    return wok_cuda_launch_status();
}

wok_status wok_matmul_cuda(wok_tensor *c, const wok_tensor *a, const wok_tensor *b) {
    size_t m;
    size_t k_size;
    size_t n;

    if (c == NULL || a == NULL || b == NULL || c->data == NULL || a->data == NULL || b->data == NULL) {
        return WOK_ERR_INVALID;
    }
    if (a->ndim != 2 || b->ndim != 2 || c->ndim != 2) {
        return WOK_ERR_INVALID;
    }

    m = a->shape[0];
    k_size = a->shape[1];
    n = b->shape[1];

    wok_cuda_matmul_kernel<<<wok_cuda_grid(m * n), WOK_CUDA_BLOCK>>>((float *)c->data, (const float *)a->data,
                                                                     (const float *)b->data, m, k_size, n);
    return wok_cuda_launch_status();
}
