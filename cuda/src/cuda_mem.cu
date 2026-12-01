#include "cuda_util.cuh"
#include "wok_cuda_shim.h"

wok_status wok_cuda_malloc(void **p, size_t bytes) {
    void *pointer = NULL;

    if (p == NULL || bytes == 0) {
        return WOK_ERR_INVALID;
    }
    WOK_CUDA_CHECK(cudaMalloc(&pointer, bytes));
    *p = pointer;
    return WOK_OK;
}

wok_status wok_cuda_free(void *p) {
    if (p == NULL) {
        return WOK_OK;
    }
    WOK_CUDA_CHECK(cudaFree(p));
    return WOK_OK;
}

wok_status wok_cuda_memset_async(void *p, int v, size_t bytes) {
    if (p == NULL || bytes == 0) {
        return WOK_ERR_INVALID;
    }
    WOK_CUDA_CHECK(cudaMemsetAsync(p, v, bytes, 0));
    return WOK_OK;
}

wok_status wok_cuda_memcpy_h2d_async(void *dst, const void *src, size_t bytes) {
    if (dst == NULL || src == NULL || bytes == 0) {
        return WOK_ERR_INVALID;
    }
    WOK_CUDA_CHECK(cudaMemcpyAsync(dst, src, bytes, cudaMemcpyHostToDevice, 0));
    return WOK_OK;
}

wok_status wok_cuda_memcpy_d2h_sync(void *dst, const void *src, size_t bytes) {
    if (dst == NULL || src == NULL || bytes == 0) {
        return WOK_ERR_INVALID;
    }
    // The name is part of the contract: this call is synchronous.
    WOK_CUDA_CHECK(cudaMemcpy(dst, src, bytes, cudaMemcpyDeviceToHost));
    return WOK_OK;
}

wok_status wok_cuda_memcpy_d2d_async(void *dst, const void *src, size_t bytes) {
    if (dst == NULL || src == NULL || bytes == 0) {
        return WOK_ERR_INVALID;
    }
    WOK_CUDA_CHECK(cudaMemcpyAsync(dst, src, bytes, cudaMemcpyDeviceToDevice, 0));
    return WOK_OK;
}

wok_status wok_cuda_sync(void) {
    WOK_CUDA_CHECK(cudaDeviceSynchronize());
    return WOK_OK;
}
