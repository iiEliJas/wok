#include "wok/wokParity.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

// The v1 format stores integers little-endian and copies payload bytes verbatim.
// Refuse to build on a big-endian host rather than write files that only one
// machine can read.
#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__)
#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error "wok golden files require a little-endian host"
#endif
#endif

#define WOK_GOLDEN_MAGIC "WOKG"
#define WOK_GOLDEN_VERSION 1u
#define WOK_GOLDEN_FIXED_HEADER 20u

static wok_status wok_read_exact(FILE *f, void *buf, size_t n) {
    return fread(buf, 1, n, f) == n ? WOK_OK : WOK_ERR_IO;
}

static wok_status wok_write_exact(FILE *f, const void *buf, size_t n) {
    return fwrite(buf, 1, n, f) == n ? WOK_OK : WOK_ERR_IO;
}

static wok_status wok_read_u32(FILE *f, uint32_t *out) {
    uint8_t bytes[4];
    wok_status status = wok_read_exact(f, bytes, sizeof bytes);
    if (status != WOK_OK) {
        return status;
    }
    *out = (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
    return WOK_OK;
}

static wok_status wok_write_u32(FILE *f, uint32_t value) {
    uint8_t bytes[4];
    bytes[0] = (uint8_t)(value & 0xFFu);
    bytes[1] = (uint8_t)((value >> 8) & 0xFFu);
    bytes[2] = (uint8_t)((value >> 16) & 0xFFu);
    bytes[3] = (uint8_t)((value >> 24) & 0xFFu);
    return wok_write_exact(f, bytes, sizeof bytes);
}

static wok_status wok_read_u64(FILE *f, uint64_t *out) {
    uint8_t bytes[8];
    size_t i;
    uint64_t value = 0;
    wok_status status = wok_read_exact(f, bytes, sizeof bytes);
    if (status != WOK_OK) {
        return status;
    }
    for (i = 0; i < sizeof bytes; ++i) {
        value |= (uint64_t)bytes[i] << (8u * i);
    }
    *out = value;
    return WOK_OK;
}

static wok_status wok_write_u64(FILE *f, uint64_t value) {
    uint8_t bytes[8];
    size_t i;
    for (i = 0; i < sizeof bytes; ++i) {
        bytes[i] = (uint8_t)((value >> (8u * i)) & 0xFFu);
    }
    return wok_write_exact(f, bytes, sizeof bytes);
}

static wok_status wok_file_size(FILE *f, uint64_t *out) {
    long end;
    if (fseek(f, 0, SEEK_END) != 0) {
        return WOK_ERR_IO;
    }
    end = ftell(f);
    if (end < 0) {
        return WOK_ERR_IO;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        return WOK_ERR_IO;
    }
    *out = (uint64_t)end;
    return WOK_OK;
}

static wok_status wok_golden_read_header(FILE *f, uint64_t actual_size, wok_dtype *dtype, int *ndim, size_t *dims,
                                         size_t *payload_size) {
    uint8_t magic[4];
    uint32_t version;
    uint32_t dtype_tag;
    uint32_t ndim_tag;
    uint32_t reserved;
    uint32_t i;
    size_t numel = 0;
    size_t dtype_size;
    size_t dims_bytes;
    size_t header_size;
    size_t expected_size;
    wok_status status;

    status = wok_read_exact(f, magic, sizeof magic);
    if (status != WOK_OK) {
        return status;
    }
    if (memcmp(magic, WOK_GOLDEN_MAGIC, sizeof magic) != 0) {
        return WOK_ERR_IO;
    }
    if (wok_read_u32(f, &version) != WOK_OK || version != WOK_GOLDEN_VERSION) {
        return WOK_ERR_IO;
    }
    if (wok_read_u32(f, &dtype_tag) != WOK_OK || !wok_dtype_is_valid((wok_dtype)dtype_tag)) {
        return WOK_ERR_IO;
    }
    if (wok_read_u32(f, &ndim_tag) != WOK_OK || ndim_tag > (uint32_t)WOK_MAX_NDIM) {
        return WOK_ERR_IO;
    }
    if (wok_read_u32(f, &reserved) != WOK_OK || reserved != 0u) {
        return WOK_ERR_IO;
    }

    for (i = 0; i < ndim_tag; ++i) {
        uint64_t dim;
        if (wok_read_u64(f, &dim) != WOK_OK || dim == 0u || dim > (uint64_t)SIZE_MAX) {
            return WOK_ERR_IO;
        }
        dims[i] = (size_t)dim;
    }

    if (wok_shape_numel((int)ndim_tag, ndim_tag > 0u ? dims : NULL, &numel) != WOK_OK) {
        return WOK_ERR_IO;
    }
    dtype_size = wok_dtype_sizeof((wok_dtype)dtype_tag);
    if (dtype_size == 0) {
        return WOK_ERR_IO;
    }
    if (!wok_mul_size((size_t)ndim_tag, sizeof(uint64_t), &dims_bytes) ||
        !wok_add_size(WOK_GOLDEN_FIXED_HEADER, dims_bytes, &header_size) ||
        !wok_mul_size(numel, dtype_size, payload_size) || !wok_add_size(header_size, *payload_size, &expected_size)) {
        return WOK_ERR_IO;
    }
    if ((uint64_t)expected_size != actual_size) {
        return WOK_ERR_IO;
    }

    *dtype = (wok_dtype)dtype_tag;
    *ndim = (int)ndim_tag;
    return WOK_OK;
}

wok_status wok_golden_load(wok_tensor *out, wok_arena *a, const char *path) {
    FILE *f = NULL;
    wok_arena_mark mark;
    wok_dtype dtype;
    int ndim;
    size_t dims[WOK_MAX_NDIM];
    size_t payload_size = 0;
    uint64_t actual_size;
    wok_tensor fresh;
    wok_status status = WOK_ERR_IO;

    if (out == NULL) {
        return WOK_ERR_INVALID;
    }
    memset(out, 0, sizeof *out);
    if (a == NULL || path == NULL) {
        return WOK_ERR_INVALID;
    }
    if (a->backend != WOK_BACKEND_CPU) {
        return WOK_ERR_UNSUPPORTED;
    }
    mark = wok_arena_mark_save(a);

    f = fopen(path, "rb");
    if (f == NULL) {
        return WOK_ERR_IO;
    }
    if (wok_file_size(f, &actual_size) != WOK_OK) {
        goto fail;
    }
    if (wok_golden_read_header(f, actual_size, &dtype, &ndim, dims, &payload_size) != WOK_OK) {
        goto fail;
    }
    status = wok_tensor_create(&fresh, a, dtype, ndim, ndim > 0 ? dims : NULL, false);
    if (status != WOK_OK) {
        goto fail;
    }
    status = wok_read_exact(f, fresh.data, payload_size);
    if (status != WOK_OK) {
        goto fail;
    }
    *out = fresh;
    (void)fclose(f);
    return WOK_OK;

fail:
    memset(out, 0, sizeof *out);
    (void)wok_arena_restore(mark);
    if (f != NULL) {
        (void)fclose(f);
    }
    return status;
}

wok_status wok_golden_save(const wok_tensor *t, const char *path) {
    FILE *f;
    size_t payload_size;
    size_t i;
    wok_status status;

    if (t == NULL || path == NULL) {
        return WOK_ERR_INVALID;
    }
    if (!wok_tensor_is_contiguous(t)) {
        return WOK_ERR_INVALID;
    }
    if (t->backend != WOK_BACKEND_CPU) {
        return WOK_ERR_UNSUPPORTED;
    }
    status = wok_tensor_bytes(t, &payload_size);
    if (status != WOK_OK) {
        return status;
    }

    f = fopen(path, "wb");
    if (f == NULL) {
        return WOK_ERR_IO;
    }
    status = wok_write_exact(f, WOK_GOLDEN_MAGIC, 4);
    if (status == WOK_OK) {
        status = wok_write_u32(f, WOK_GOLDEN_VERSION);
    }
    if (status == WOK_OK) {
        status = wok_write_u32(f, (uint32_t)t->dtype);
    }
    if (status == WOK_OK) {
        status = wok_write_u32(f, (uint32_t)t->ndim);
    }
    if (status == WOK_OK) {
        status = wok_write_u32(f, 0u);
    }
    for (i = 0; status == WOK_OK && i < (size_t)t->ndim; ++i) {
        status = wok_write_u64(f, (uint64_t)t->shape[i]);
    }
    if (status == WOK_OK) {
        status = wok_write_exact(f, t->data, payload_size);
    }
    if (fclose(f) != 0 && status == WOK_OK) {
        status = WOK_ERR_IO;
    }
    return status;
}

wok_status wok_golden_load_legacy_f32(wok_tensor *out, wok_arena *a, const char *path) {
    FILE *f = NULL;
    wok_arena_mark mark;
    uint32_t ndim_tag;
    uint32_t i;
    size_t dims[WOK_MAX_NDIM];
    size_t numel = 0;
    size_t payload_size;
    size_t header_size;
    size_t expected_size;
    uint64_t actual_size;
    wok_tensor fresh;
    wok_status status = WOK_ERR_IO;

    if (out == NULL) {
        return WOK_ERR_INVALID;
    }
    memset(out, 0, sizeof *out);
    if (a == NULL || path == NULL) {
        return WOK_ERR_INVALID;
    }
    if (a->backend != WOK_BACKEND_CPU) {
        return WOK_ERR_UNSUPPORTED;
    }
    mark = wok_arena_mark_save(a);

    f = fopen(path, "rb");
    if (f == NULL) {
        return WOK_ERR_IO;
    }
    if (wok_file_size(f, &actual_size) != WOK_OK) {
        goto fail;
    }
    if (wok_read_u32(f, &ndim_tag) != WOK_OK || ndim_tag > (uint32_t)WOK_MAX_NDIM) {
        goto fail;
    }
    for (i = 0; i < ndim_tag; ++i) {
        uint32_t dim;
        if (wok_read_u32(f, &dim) != WOK_OK || dim == 0u) {
            goto fail;
        }
        dims[i] = (size_t)dim;
    }
    if (wok_shape_numel((int)ndim_tag, ndim_tag > 0u ? dims : NULL, &numel) != WOK_OK) {
        goto fail;
    }
    if (!wok_mul_size((size_t)ndim_tag, sizeof(uint32_t), &header_size) ||
        !wok_add_size(sizeof(uint32_t), header_size, &header_size) ||
        !wok_mul_size(numel, sizeof(float), &payload_size) ||
        !wok_add_size(header_size, payload_size, &expected_size)) {
        goto fail;
    }
    if ((uint64_t)expected_size != actual_size) {
        goto fail;
    }
    status = wok_tensor_create(&fresh, a, WOK_DTYPE_F32, (int)ndim_tag, ndim_tag > 0u ? dims : NULL, false);
    if (status != WOK_OK) {
        goto fail;
    }
    status = wok_read_exact(f, fresh.data, payload_size);
    if (status != WOK_OK) {
        goto fail;
    }
    *out = fresh;
    (void)fclose(f);
    return WOK_OK;

fail:
    memset(out, 0, sizeof *out);
    (void)wok_arena_restore(mark);
    if (f != NULL) {
        (void)fclose(f);
    }
    return status;
}
