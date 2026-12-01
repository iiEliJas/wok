#include "wok/wokTensor.h"

#include "tensor_internal.h"

#include <string.h>

#ifdef WOK_WITH_CUDA
#include "wok_cuda_shim.h"
#endif

wok_status wok_shape_numel(int ndim, const size_t *shape, size_t *numel) {
    size_t product = 1;
    int i;

    if (numel == NULL) {
        return WOK_ERR_INVALID;
    }
    if (ndim < 0 || ndim > WOK_MAX_NDIM) {
        return WOK_ERR_INVALID;
    }
    if (ndim > 0 && shape == NULL) {
        return WOK_ERR_INVALID;
    }
    for (i = 0; i < ndim; ++i) {
        if (shape[i] == 0) {
            return WOK_ERR_INVALID;
        }
        if (!wok_mul_size(product, shape[i], &product)) {
            return WOK_ERR_OVERFLOW;
        }
    }
    *numel = product;
    return WOK_OK;
}

wok_status wok_shape_strides(int ndim, const size_t *shape, size_t *strides_out) {
    size_t strides[WOK_MAX_NDIM];
    size_t stride = 1;
    int i;

    if (strides_out == NULL) {
        return WOK_ERR_INVALID;
    }
    if (ndim < 0 || ndim > WOK_MAX_NDIM) {
        return WOK_ERR_INVALID;
    }
    if (ndim > 0 && shape == NULL) {
        return WOK_ERR_INVALID;
    }
    memset(strides, 0, sizeof strides);
    for (i = ndim; i > 0; --i) {
        if (shape[i - 1] == 0) {
            return WOK_ERR_INVALID;
        }
        strides[i - 1] = stride;
        if (!wok_mul_size(stride, shape[i - 1], &stride)) {
            return WOK_ERR_OVERFLOW;
        }
    }
    memcpy(strides_out, strides, sizeof strides);
    return WOK_OK;
}

wok_status wok_tensor_bytes(const wok_tensor *t, size_t *bytes) {
    size_t element_size;
    size_t total;

    if (t == NULL || bytes == NULL) {
        return WOK_ERR_INVALID;
    }
    element_size = wok_dtype_sizeof(t->dtype);
    if (element_size == 0) {
        return WOK_ERR_INVALID;
    }
    if (!wok_mul_size(t->numel, element_size, &total)) {
        return WOK_ERR_OVERFLOW;
    }
    *bytes = total;
    return WOK_OK;
}

bool wok_tensor_same_shape(const wok_tensor *a, const wok_tensor *b) {
    int i;

    if (a == NULL || b == NULL || a->ndim != b->ndim) {
        return false;
    }
    for (i = 0; i < a->ndim; ++i) {
        if (a->shape[i] != b->shape[i]) {
            return false;
        }
    }
    return true;
}

wok_status wok_tensor_validate(const wok_tensor *t) {
    size_t stride = 1;
    size_t product = 1;
    int i;

    if (t == NULL || t->data == NULL) {
        return WOK_ERR_INVALID;
    }
    if (t->ndim < 0 || t->ndim > WOK_MAX_NDIM) {
        return WOK_ERR_INVALID;
    }
    if (!wok_dtype_is_valid(t->dtype)) {
        return WOK_ERR_INVALID;
    }
    if (t->backend != WOK_BACKEND_CPU && t->backend != WOK_BACKEND_CUDA) {
        return WOK_ERR_INVALID;
    }

    for (i = 0; i < t->ndim; ++i) {
        if (t->shape[i] == 0) {
            return WOK_ERR_INVALID;
        }
        if (!wok_mul_size(product, t->shape[i], &product)) {
            return WOK_ERR_OVERFLOW;
        }
    }
    for (i = t->ndim; i < WOK_MAX_NDIM; ++i) {
        if (t->shape[i] != 0 || t->strides[i] != 0) {
            return WOK_ERR_INVALID;
        }
    }
    if (t->numel != product) {
        return WOK_ERR_INVALID;
    }

    for (i = t->ndim; i > 0; --i) {
        if (t->strides[i - 1] != stride) {
            return WOK_ERR_INVALID;
        }
        if (!wok_mul_size(stride, t->shape[i - 1], &stride)) {
            return WOK_ERR_OVERFLOW;
        }
    }
    return WOK_OK;
}

bool wok_tensor_is_contiguous(const wok_tensor *t) { return wok_tensor_validate(t) == WOK_OK; }

bool wok_tensor_backend_match(const wok_tensor *a, const wok_tensor *b) {
    return a != NULL && b != NULL && a->backend == b->backend;
}

bool wok_tensor_overlap(const wok_tensor *a, const wok_tensor *b) {
    size_t a_bytes;
    size_t b_bytes;
    uintptr_t a_start;
    uintptr_t a_end;
    uintptr_t b_start;
    uintptr_t b_end;

    if (a == NULL || b == NULL) {
        return false;
    }
    if (wok_tensor_bytes(a, &a_bytes) != WOK_OK || wok_tensor_bytes(b, &b_bytes) != WOK_OK) {
        return true;
    }
    a_start = (uintptr_t)a->data;
    b_start = (uintptr_t)b->data;
    a_end = a_start + a_bytes;
    b_end = b_start + b_bytes;
    return a_start < b_end && b_start < a_end;
}

static wok_status wok_tensor_create_impl(wok_tensor *out, wok_arena *a, wok_dtype dt, int ndim, const size_t *shape,
                                         bool zero) {
    wok_tensor fresh;
    size_t numel;
    size_t strides[WOK_MAX_NDIM];
    size_t bytes;
    size_t element_size;
    void *data = NULL;
    wok_status status;

    if (out == NULL) {
        return WOK_ERR_INVALID;
    }
    memset(out, 0, sizeof *out);
    memset(&fresh, 0, sizeof fresh);

    if (a == NULL || !wok_dtype_is_valid(dt)) {
        return WOK_ERR_INVALID;
    }
    status = wok_shape_numel(ndim, shape, &numel);
    if (status != WOK_OK) {
        return status;
    }
    status = wok_shape_strides(ndim, shape, strides);
    if (status != WOK_OK) {
        return status;
    }
    element_size = wok_dtype_sizeof(dt);
    if (!wok_mul_size(numel, element_size, &bytes)) {
        return WOK_ERR_OVERFLOW;
    }

    if (zero) {
        status = wok_arena_alloc_zeroed(a, bytes, WOK_DEFAULT_ALIGN, &data);
    } else {
        status = wok_arena_alloc(a, bytes, WOK_DEFAULT_ALIGN, &data);
    }
    if (status != WOK_OK) {
        return status;
    }

    fresh.data = data;
    if (ndim > 0) {
        memcpy(fresh.shape, shape, (size_t)ndim * sizeof(size_t));
    }
    memcpy(fresh.strides, strides, sizeof strides);
    fresh.ndim = ndim;
    fresh.numel = numel;
    fresh.dtype = dt;
    fresh.backend = a->backend;
    fresh.is_view = false;
    *out = fresh;
    return WOK_OK;
}

wok_status wok_tensor_create(wok_tensor *out, wok_arena *a, wok_dtype dt, int ndim, const size_t *shape, bool zero) {
    return wok_tensor_create_impl(out, a, dt, ndim, shape, zero);
}

wok_status wok_tensor_view_nd(wok_tensor *out, const wok_tensor *src, size_t byte_offset, wok_dtype dt, int ndim,
                              const size_t *shape) {
    wok_tensor fresh;
    size_t numel;
    size_t strides[WOK_MAX_NDIM];
    size_t view_bytes;
    size_t src_bytes;
    size_t end;
    size_t element_size;
    size_t element_align;
    wok_status status;

    if (out == NULL) {
        return WOK_ERR_INVALID;
    }
    memset(out, 0, sizeof *out);
    memset(&fresh, 0, sizeof fresh);

    if (src == NULL || !wok_dtype_is_valid(dt)) {
        return WOK_ERR_INVALID;
    }
    status = wok_tensor_validate(src);
    if (status != WOK_OK) {
        return status;
    }
    status = wok_shape_numel(ndim, shape, &numel);
    if (status != WOK_OK) {
        return status;
    }
    status = wok_shape_strides(ndim, shape, strides);
    if (status != WOK_OK) {
        return status;
    }
    status = wok_tensor_bytes(src, &src_bytes);
    if (status != WOK_OK) {
        return status;
    }
    element_size = wok_dtype_sizeof(dt);
    element_align = wok_dtype_alignof(dt);
    if (!wok_mul_size(numel, element_size, &view_bytes)) {
        return WOK_ERR_OVERFLOW;
    }
    if (!wok_add_size(byte_offset, view_bytes, &end)) {
        return WOK_ERR_OVERFLOW;
    }
    if (end > src_bytes) {
        return WOK_ERR_RANGE;
    }
    if (byte_offset % element_align != 0) {
        return WOK_ERR_INVALID;
    }
    if ((uintptr_t)((uint8_t *)src->data + byte_offset) % element_align != 0) {
        return WOK_ERR_INVALID;
    }

    fresh.data = (uint8_t *)src->data + byte_offset;
    if (ndim > 0) {
        memcpy(fresh.shape, shape, (size_t)ndim * sizeof(size_t));
    }
    memcpy(fresh.strides, strides, sizeof strides);
    fresh.ndim = ndim;
    fresh.numel = numel;
    fresh.dtype = dt;
    fresh.backend = src->backend;
    fresh.is_view = true;
    *out = fresh;
    return WOK_OK;
}

wok_status wok_tensor_view_1d(wok_tensor *out, const wok_tensor *src, size_t byte_offset, wok_dtype dt, size_t n) {
    size_t shape[1];
    shape[0] = n;
    return wok_tensor_view_nd(out, src, byte_offset, dt, 1, shape);
}

wok_status wok_tensor_view_2d(wok_tensor *out, const wok_tensor *src, size_t byte_offset, wok_dtype dt, size_t rows,
                              size_t cols) {
    size_t shape[2];
    shape[0] = rows;
    shape[1] = cols;
    return wok_tensor_view_nd(out, src, byte_offset, dt, 2, shape);
}

wok_status wok_tensor_view_3d(wok_tensor *out, const wok_tensor *src, size_t byte_offset, wok_dtype dt, size_t depth,
                              size_t rows, size_t cols) {
    size_t shape[3];
    shape[0] = depth;
    shape[1] = rows;
    shape[2] = cols;
    return wok_tensor_view_nd(out, src, byte_offset, dt, 3, shape);
}

wok_status wok_tensor_copy(wok_tensor *dst, const wok_tensor *src) {
    size_t bytes;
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
    if (!wok_tensor_same_shape(dst, src) || dst->dtype != src->dtype) {
        return WOK_ERR_MISMATCH;
    }
    if ((dst->backend != WOK_BACKEND_CPU && dst->backend != WOK_BACKEND_CUDA) ||
        (src->backend != WOK_BACKEND_CPU && src->backend != WOK_BACKEND_CUDA)) {
        return WOK_ERR_INVALID;
    }
    status = wok_tensor_bytes(dst, &bytes);
    if (status != WOK_OK) {
        return status;
    }
    if (dst->data == src->data) {
        return WOK_OK;
    }
    if (wok_tensor_overlap(dst, src)) {
        return WOK_ERR_INVALID;
    }

#ifdef WOK_WITH_CUDA
    if (dst->backend == WOK_BACKEND_CPU && src->backend == WOK_BACKEND_CPU) {
        memcpy(dst->data, src->data, bytes);
        return WOK_OK;
    }
    if (dst->backend == WOK_BACKEND_CUDA && src->backend == WOK_BACKEND_CPU) {
        return wok_cuda_memcpy_h2d_async(dst->data, src->data, bytes);
    }
    if (dst->backend == WOK_BACKEND_CPU && src->backend == WOK_BACKEND_CUDA) {
        return wok_cuda_memcpy_d2h_sync(dst->data, src->data, bytes);
    }
    return wok_cuda_memcpy_d2d_async(dst->data, src->data, bytes);
#else
    if (dst->backend != WOK_BACKEND_CPU || src->backend != WOK_BACKEND_CPU) {
        return WOK_ERR_UNSUPPORTED;
    }
    memcpy(dst->data, src->data, bytes);
    return WOK_OK;
#endif
}

static wok_status wok_tensor_transfer(wok_tensor *out, wok_arena *arena, const wok_tensor *src) {
    wok_tensor fresh;
    wok_arena_mark mark;
    wok_status status;

    if (out == NULL) {
        return WOK_ERR_INVALID;
    }
    memset(out, 0, sizeof *out);
    if (arena == NULL || src == NULL) {
        return WOK_ERR_INVALID;
    }
    status = wok_tensor_validate(src);
    if (status != WOK_OK) {
        return status;
    }
    if (arena->backend != WOK_BACKEND_CPU && arena->backend != WOK_BACKEND_CUDA) {
        return WOK_ERR_INVALID;
    }

    mark = wok_arena_mark_save(arena);
    status = wok_tensor_create(&fresh, arena, src->dtype, src->ndim, src->shape, false);
    if (status != WOK_OK) {
        return status;
    }
    status = wok_tensor_copy(&fresh, src);
    if (status != WOK_OK) {
        (void)wok_arena_restore(mark);
        return status;
    }
    fresh.is_view = false;
    *out = fresh;
    return WOK_OK;
}

wok_status wok_tensor_to_host(wok_tensor *out, wok_arena *host_arena, const wok_tensor *src) {
    if (out == NULL) {
        return WOK_ERR_INVALID;
    }
    if (host_arena == NULL || src == NULL) {
        memset(out, 0, sizeof *out);
        return WOK_ERR_INVALID;
    }
    if (host_arena->backend != WOK_BACKEND_CPU) {
        memset(out, 0, sizeof *out);
        return WOK_ERR_INVALID;
    }
    return wok_tensor_transfer(out, host_arena, src);
}

wok_status wok_tensor_to_device(wok_tensor *out, wok_arena *dev_arena, const wok_tensor *src) {
    if (out == NULL) {
        return WOK_ERR_INVALID;
    }
    if (dev_arena == NULL || src == NULL) {
        memset(out, 0, sizeof *out);
        return WOK_ERR_INVALID;
    }
    if (dev_arena->backend != WOK_BACKEND_CUDA) {
        memset(out, 0, sizeof *out);
        return WOK_ERR_UNSUPPORTED;
    }
#ifndef WOK_WITH_CUDA
    memset(out, 0, sizeof *out);
    return WOK_ERR_UNSUPPORTED;
#else
    return wok_tensor_transfer(out, dev_arena, src);
#endif
}
