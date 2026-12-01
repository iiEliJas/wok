#ifndef WOK_CUDA_UTIL_CUH
#define WOK_CUDA_UTIL_CUH

#include <cuda_runtime.h>

#include "wok/wokBasic.h"
#include "wok/wokDtype.h"

// Shared CUDA helpers.  This header is the single definition of the launch
// block size, the grid calculation and the cudaError_t mapping; every .cu file
// includes it instead of copy-pasting its own version.

#define WOK_CUDA_BLOCK 256u

// Maps a CUDA runtime error to a wok status.  Allocation failure is the one
// case with a more specific status.
static inline wok_status wok_cuda_status_from_error(cudaError_t error) {
    return (error == cudaErrorMemoryAllocation) ? WOK_ERR_OOM : WOK_ERR_CUDA;
}

// Evaluates a CUDA call and returns the mapped status from the enclosing
// status-returning function on failure.
#define WOK_CUDA_CHECK(expr)                                                                                           \
    do {                                                                                                               \
        cudaError_t wok_cuda_err_ = (expr);                                                                            \
        if (wok_cuda_err_ != cudaSuccess) {                                                                            \
            return wok_cuda_status_from_error(wok_cuda_err_);                                                          \
        }                                                                                                              \
    } while (0)

// Capped launch geometry.  Kernels use a grid-stride loop, so the cap only
// changes how many passes a thread makes, never correctness.
static inline unsigned int wok_cuda_grid(size_t n) {
    size_t blocks;
    if (n == 0) {
        return 1u;
    }
    blocks = (n + WOK_CUDA_BLOCK - 1u) / WOK_CUDA_BLOCK;
    if (blocks > 65535u) {
        blocks = 65535u;
    }
    return (unsigned int)blocks;
}

// Catches configuration and immediate launch errors.  Asynchronous execution
// failures still surface from the next synchronization.
static inline wok_status wok_cuda_launch_status(void) {
    cudaError_t error = cudaGetLastError();
    return (error == cudaSuccess) ? WOK_OK : wok_cuda_status_from_error(error);
}

// Element size without calling wok_dtype_sizeof: a .cu file must not reference
// libwok symbols.  The dtype values are frozen.
static inline size_t wok_cuda_dtype_size(wok_dtype dtype) {
    switch (dtype) {
    case WOK_DTYPE_F32:
    case WOK_DTYPE_I32:
        return 4u;
    case WOK_DTYPE_F64:
    case WOK_DTYPE_I64:
        return 8u;
    case WOK_DTYPE_BF16:
    case WOK_DTYPE_F16:
    case WOK_DTYPE_I16:
        return 2u;
    case WOK_DTYPE_FP8_E4M3:
    case WOK_DTYPE_FP8_E5M2:
    case WOK_DTYPE_I8:
    case WOK_DTYPE_U8:
    case WOK_DTYPE_BOOL:
        return 1u;
    default:
        return 0u;
    }
}

#endif // WOK_CUDA_UTIL_CUH
