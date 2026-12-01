#ifndef WOK_CUDA_OPS_H
#define WOK_CUDA_OPS_H

#include "wok/wokTensor.h"

#ifdef __cplusplus
extern "C" {
#endif

// CUDA arms of the tensor operations.  The public dispatchers select these
// only when WOK_WITH_CUDA is defined and the tensor backend is CUDA.  Each
// launch is asynchronous; callers synchronize with wok_cuda_sync or a
// device-to-host copy.  Inputs must already be validated by the dispatcher.

wok_status wok_tensor_fill_cuda(wok_tensor *t, double value);
wok_status wok_tensor_fill_uniform_cuda(wok_tensor *t, wok_rng *rng, float lo, float hi);
wok_status wok_tensor_cast_cuda(wok_tensor *dst, const wok_tensor *src);
wok_status wok_add_cuda(wok_tensor *out, const wok_tensor *a, const wok_tensor *b);
wok_status wok_mul_cuda(wok_tensor *out, const wok_tensor *a, const wok_tensor *b);
wok_status wok_matmul_cuda(wok_tensor *c, const wok_tensor *a, const wok_tensor *b);

#ifdef __cplusplus
}
#endif

#endif // WOK_CUDA_OPS_H
