#include "cuda_util.cuh"
#include "wok_cuda_shim.h"

#include <string.h>

wok_status wok_cuda_probe(int *device_count) {
    int count = 0;
    cudaError_t error;

    if (device_count == NULL) {
        return WOK_ERR_INVALID;
    }

    error = cudaGetDeviceCount(&count);
    if (error != cudaSuccess) {
        // No driver, no device or a driver mismatch is a normal CPU-only
        // situation, not a crash.  Clear the sticky error so later calls see a
        // clean context.
        (void)cudaGetLastError();
        *device_count = 0;
        return WOK_OK;
    }

    *device_count = count;
    return WOK_OK;
}

wok_status wok_cuda_device_name(int idx, char *buf, size_t cap) {
    cudaDeviceProp properties;
    size_t length;

    if (buf == NULL || cap == 0) {
        return WOK_ERR_INVALID;
    }
    buf[0] = '\0';

    WOK_CUDA_CHECK(cudaGetDeviceProperties(&properties, idx));

    length = strlen(properties.name);
    if (length >= cap) {
        memcpy(buf, properties.name, cap - 1u);
        buf[cap - 1u] = '\0';
        return WOK_ERR_RANGE;
    }
    memcpy(buf, properties.name, length + 1u);
    return WOK_OK;
}

wok_status wok_cuda_supports(int idx, wok_dtype dt, bool *out) {
    int major = 0;
    int minor = 0;

    if (out == NULL) {
        return WOK_ERR_INVALID;
    }

    WOK_CUDA_CHECK(cudaDeviceGetAttribute(&major, cudaDevAttrComputeCapabilityMajor, idx));
    WOK_CUDA_CHECK(cudaDeviceGetAttribute(&minor, cudaDevAttrComputeCapabilityMinor, idx));

    switch (dt) {
    case WOK_DTYPE_F32:
    case WOK_DTYPE_F64:
        *out = true;
        break;
    case WOK_DTYPE_F16:
        *out = (major > 5) || (major == 5 && minor >= 3);
        break;
    case WOK_DTYPE_BF16:
        *out = major >= 8;
        break;
    case WOK_DTYPE_FP8_E4M3:
    case WOK_DTYPE_FP8_E5M2:
        *out = (major > 8) || (major == 8 && minor >= 9);
        break;
    default:
        *out = false;
        break;
    }
    return WOK_OK;
}
