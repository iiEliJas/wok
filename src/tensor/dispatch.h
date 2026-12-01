#ifndef WOK_TENSOR_DISPATCH_H
#define WOK_TENSOR_DISPATCH_H

#include "wok/wokTensor.h"

// Routes a status-returning operation by the backend where the bytes live.
// The backend expression is evaluated exactly once.  A CUDA tensor never falls
// back to the CPU implementation: without WOK_WITH_CUDA the CUDA arm returns
// WOK_ERR_UNSUPPORTED, and with it the caller must supply a real CUDA arm.
#ifdef WOK_WITH_CUDA
#define WOK_DISPATCH(backend_expr, cpu_expr, cuda_expr)                                                                \
    do {                                                                                                               \
        wok_backend wok_dispatch_backend_ = (backend_expr);                                                            \
        switch (wok_dispatch_backend_) {                                                                               \
        case WOK_BACKEND_CPU:                                                                                          \
            return (cpu_expr);                                                                                         \
        case WOK_BACKEND_CUDA:                                                                                         \
            return (cuda_expr);                                                                                        \
        default:                                                                                                       \
            return WOK_ERR_INVALID;                                                                                    \
        }                                                                                                              \
    } while (0)
#else
#define WOK_DISPATCH(backend_expr, cpu_expr, cuda_expr)                                                                \
    do {                                                                                                               \
        wok_backend wok_dispatch_backend_ = (backend_expr);                                                            \
        switch (wok_dispatch_backend_) {                                                                               \
        case WOK_BACKEND_CPU:                                                                                          \
            return (cpu_expr);                                                                                         \
        case WOK_BACKEND_CUDA:                                                                                         \
            return WOK_ERR_UNSUPPORTED;                                                                                \
        default:                                                                                                       \
            return WOK_ERR_INVALID;                                                                                    \
        }                                                                                                              \
    } while (0)
#endif

#endif // WOK_TENSOR_DISPATCH_H
