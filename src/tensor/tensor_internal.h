#ifndef WOK_TENSOR_INTERNAL_H
#define WOK_TENSOR_INTERNAL_H

#include "wok/wokTensor.h"

// Full descriptor validation: non-NULL data, valid dtype/backend, ndim in
// range, positive dimensions, zero trailing shape/strides, row-major strides,
// and numel equal to the product.  Returns WOK_OK, WOK_ERR_INVALID, or
// WOK_ERR_OVERFLOW.
wok_status wok_tensor_validate(const wok_tensor *t);

// True when both descriptors name the same backend.
bool wok_tensor_backend_match(const wok_tensor *a, const wok_tensor *b);

// True when the contiguous byte ranges of a and b overlap.
bool wok_tensor_overlap(const wok_tensor *a, const wok_tensor *b);

// CPU reference implementations.  The public names are dispatchers; these are
// called only through src/tensor/dispatch.h.  The CUDA arms live in
// wok_cuda_ops.h and are selected under WOK_WITH_CUDA.
wok_status wok_tensor_fill_cpu(wok_tensor *t, double value);
wok_status wok_tensor_fill_uniform_cpu(wok_tensor *t, wok_rng *rng, float lo, float hi);
wok_status wok_tensor_cast_cpu(wok_tensor *dst, const wok_tensor *src);
wok_status wok_add_cpu(wok_tensor *out, const wok_tensor *a, const wok_tensor *b);
wok_status wok_mul_cpu(wok_tensor *out, const wok_tensor *a, const wok_tensor *b);
wok_status wok_matmul_cpu(wok_tensor *c, const wok_tensor *a, const wok_tensor *b);

#ifdef WOK_WITH_CUDA
#include "wok_cuda_ops.h"
#define WOK_TENSOR_CUDA_ARM(expr) (expr)
#else
// The argument is discarded, so the CUDA symbol need not exist.
#define WOK_TENSOR_CUDA_ARM(expr) WOK_ERR_UNSUPPORTED
#endif

#endif // WOK_TENSOR_INTERNAL_H
