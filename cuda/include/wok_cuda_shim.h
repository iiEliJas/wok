#ifndef WOK_CUDA_SHIM_H
#define WOK_CUDA_SHIM_H

#include "wok/wokBasic.h"
#include "wok/wokDtype.h"

#ifdef __cplusplus
extern "C" {
#endif

// Pure-C shim over the CUDA runtime.  No CUDA header is exposed here, so a
// C translation unit can call these functions without any toolkit header.
// Every function maps cudaError_t to WOK_ERR_CUDA, except that an allocation
// failure becomes WOK_ERR_OOM.  Device 0 / the default stream are used
// throughout.  These functions deliberately keep no static state.

// Reports the number of devices.  A missing driver or device is not an error:
// *device_count is set to 0 and WOK_OK is returned.
wok_status wok_cuda_probe(int *device_count);

// Copies the device name into buf with NUL termination.  Returns WOK_ERR_RANGE
// when the name does not fit; the prefix is still written.
wok_status wok_cuda_device_name(int idx, char *buf, size_t cap);

// Answers whether the device can execute this dtype natively.  F32 and F64 are
// always true, F16 needs sm_5.3, BF16 needs sm_8.0, and FP8 needs sm_8.9.
// Other dtypes are reported as false.
wok_status wok_cuda_supports(int idx, wok_dtype dt, bool *out);

wok_status wok_cuda_malloc(void **p, size_t bytes);
wok_status wok_cuda_free(void *p);
wok_status wok_cuda_memset_async(void *p, int v, size_t bytes);
wok_status wok_cuda_memcpy_h2d_async(void *dst, const void *src, size_t bytes);
wok_status wok_cuda_memcpy_d2h_sync(void *dst, const void *src, size_t bytes);
wok_status wok_cuda_memcpy_d2d_async(void *dst, const void *src, size_t bytes);
wok_status wok_cuda_sync(void);

#ifdef __cplusplus
}
#endif

#endif // WOK_CUDA_SHIM_H
