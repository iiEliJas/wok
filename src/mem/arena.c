#include "wok/wokArena.h"

#include <stdlib.h>
#include <string.h>

#ifdef WOK_WITH_CUDA
#include "wok_cuda_shim.h"
#endif

#ifdef WOK_ARENA_GUARDS
/*
 * Guard bands are optional because they consume arena capacity.  Enable them
 * with -DWOK_ARENA_GUARDS=ON.  They apply to owning host arenas only; the
 * host cannot inspect device memory.
 */
typedef struct {
    uint32_t magic;
    uint32_t reserved;
    size_t user_offset;
    size_t user_size;
    size_t span;
} wok_guard_header;

#  define WOK_GUARD_MAGIC 0x574F4B41u
#  define WOK_GUARD_ALIGN ((size_t)8)
#  define WOK_GUARD_BACK ((size_t)16)
#  define WOK_GUARD_FRONT_BYTE ((uint8_t)0xDE)
#  define WOK_GUARD_BACK_BYTE ((uint8_t)0xAD)
#endif

static bool wok_arena_uses_guards(const wok_arena *a) {
#ifdef WOK_ARENA_GUARDS
    // Guard bands live in host memory; the host cannot inspect a device slab.
    return a->owns_memory && a->backend == WOK_BACKEND_CPU;
#else
    (void)a;
    return false;
#endif
}

static wok_status wok_align_address(uintptr_t address, size_t align,
                                    uintptr_t *out) {
    size_t aligned;
    if (!wok_align_up_checked((size_t)address, align, &aligned)) {
        return WOK_ERR_OVERFLOW;
    }
    *out = (uintptr_t)aligned;
    return WOK_OK;
}

static wok_status wok_arena_alloc_plain(wok_arena *a, size_t bytes, size_t align,
                                        void **out) {
    uintptr_t base = (uintptr_t)a->base;
    uintptr_t current = base + a->offset;
    uintptr_t aligned_address;
    size_t padding;
    size_t aligned_offset;
    wok_status status = wok_align_address(current, align, &aligned_address);
    if (status != WOK_OK) {
        return status;
    }
    padding = (size_t)(aligned_address - current);
    if (!wok_add_size(a->offset, padding, &aligned_offset)) {
        return WOK_ERR_OVERFLOW;
    }
    if (aligned_offset > a->capacity) {
        return WOK_ERR_OOM;
    }
    if (bytes > a->capacity - aligned_offset) {
        return WOK_ERR_OOM;
    }
    *out = a->base + aligned_offset;
    a->offset = aligned_offset + bytes;
    if (a->offset > a->high_water) {
        a->high_water = a->offset;
    }
    ++a->num_allocs;
    return WOK_OK;
}

#ifdef WOK_ARENA_GUARDS
static wok_status wok_arena_alloc_guarded(wok_arena *a, size_t bytes,
                                          size_t align, void **out) {
    size_t header_offset;
    size_t header_end;
    size_t user_offset;
    size_t user_end;
    size_t span;
    size_t new_offset;
    uintptr_t base = (uintptr_t)a->base;
    uintptr_t header_address;
    uintptr_t user_address;
    wok_guard_header *header;
    wok_status status;
    size_t i;

    if (!wok_align_up_checked(a->offset, WOK_GUARD_ALIGN, &header_offset)) {
        return WOK_ERR_OVERFLOW;
    }
    if (!wok_add_size(header_offset, sizeof(wok_guard_header), &header_end)) {
        return WOK_ERR_OVERFLOW;
    }
    header_address = base + header_offset;
    status = wok_align_address((uintptr_t)(base + header_end), align,
                               &user_address);
    if (status != WOK_OK) {
        return status;
    }
    user_offset = (size_t)(user_address - header_address);
    if (!wok_add_size(user_offset, bytes, &user_end)) {
        return WOK_ERR_OVERFLOW;
    }
    if (!wok_add_size(user_end, WOK_GUARD_BACK, &span)) {
        return WOK_ERR_OVERFLOW;
    }
    if (!wok_add_size(header_offset, span, &new_offset)) {
        return WOK_ERR_OVERFLOW;
    }
    if (new_offset > a->capacity) {
        return WOK_ERR_OOM;
    }

    header = (wok_guard_header *)(a->base + header_offset);
    header->magic = WOK_GUARD_MAGIC;
    header->reserved = 0;
    header->user_offset = user_offset;
    header->user_size = bytes;
    header->span = span;

    for (i = sizeof(wok_guard_header); i < user_offset; ++i) {
        a->base[header_offset + i] = WOK_GUARD_FRONT_BYTE;
    }
    for (i = user_end; i < span; ++i) {
        a->base[header_offset + i] = WOK_GUARD_BACK_BYTE;
    }

    *out = a->base + header_offset + user_offset;
    a->offset = new_offset;
    if (a->offset > a->high_water) {
        a->high_water = a->offset;
    }
    ++a->num_allocs;
    return WOK_OK;
}

static wok_status wok_arena_check_guards(const wok_arena *a) {
    size_t position = 0;
    while (position < a->offset) {
        size_t header_offset;
        const wok_guard_header *header;
        size_t user_end;
        size_t span_end;
        size_t i;

        if (!wok_align_up_checked(position, WOK_GUARD_ALIGN, &header_offset)) {
            return WOK_ERR_CORRUPT;
        }
        if (header_offset >= a->offset) {
            return (header_offset == a->offset) ? WOK_OK : WOK_ERR_CORRUPT;
        }
        if (a->offset - header_offset < sizeof(wok_guard_header)) {
            return WOK_ERR_CORRUPT;
        }
        header = (const wok_guard_header *)(a->base + header_offset);
        if (header->magic != WOK_GUARD_MAGIC) {
            return WOK_ERR_CORRUPT;
        }
        if (header->user_offset < sizeof(wok_guard_header)) {
            return WOK_ERR_CORRUPT;
        }
        if (header->user_size == 0) {
            return WOK_ERR_CORRUPT;
        }
        if (!wok_add_size(header->user_offset, header->user_size, &user_end)) {
            return WOK_ERR_CORRUPT;
        }
        if (!wok_add_size(user_end, WOK_GUARD_BACK, &span_end)) {
            return WOK_ERR_CORRUPT;
        }
        if (header->span < span_end) {
            return WOK_ERR_CORRUPT;
        }
        if (header->span > a->offset - header_offset) {
            return WOK_ERR_CORRUPT;
        }
        for (i = sizeof(wok_guard_header); i < header->user_offset; ++i) {
            if (a->base[header_offset + i] != WOK_GUARD_FRONT_BYTE) {
                return WOK_ERR_CORRUPT;
            }
        }
        for (i = user_end; i < header->span; ++i) {
            if (a->base[header_offset + i] != WOK_GUARD_BACK_BYTE) {
                return WOK_ERR_CORRUPT;
            }
        }
        position = header_offset + header->span;
    }
    return (position == a->offset) ? WOK_OK : WOK_ERR_CORRUPT;
}
#endif /* WOK_ARENA_GUARDS */

wok_status wok_arena_init(wok_arena *a, size_t capacity, wok_backend backend) {
    wok_arena fresh;
    void *memory = NULL;
    if (a == NULL || capacity == 0) {
        return WOK_ERR_INVALID;
    }
    if (backend == WOK_BACKEND_CUDA) {
#ifdef WOK_WITH_CUDA
        wok_status status = wok_cuda_malloc(&memory, capacity);
        if (status != WOK_OK) {
            return status;
        }
#else
        return WOK_ERR_UNSUPPORTED;
#endif
    } else if (backend != WOK_BACKEND_CPU) {
        return WOK_ERR_INVALID;
    } else if (posix_memalign(&memory, WOK_DEFAULT_ALIGN, capacity) != 0) {
        return WOK_ERR_OOM;
    }
    fresh.base = (uint8_t *)memory;
    fresh.capacity = capacity;
    fresh.offset = 0;
    fresh.high_water = 0;
    fresh.num_allocs = 0;
    fresh.generation = 1;
    fresh.backend = backend;
    fresh.owns_memory = true;
    *a = fresh;
    return WOK_OK;
}

wok_status wok_arena_init_from_buffer(wok_arena *a, void *buf, size_t cap,
                                      wok_backend backend) {
    wok_arena fresh;
    if (a == NULL || buf == NULL || cap == 0) {
        return WOK_ERR_INVALID;
    }
    if (backend == WOK_BACKEND_CUDA) {
#ifndef WOK_WITH_CUDA
        return WOK_ERR_UNSUPPORTED;
#endif
    } else if (backend != WOK_BACKEND_CPU) {
        return WOK_ERR_INVALID;
    }
    fresh.base = (uint8_t *)buf;
    fresh.capacity = cap;
    fresh.offset = 0;
    fresh.high_water = 0;
    fresh.num_allocs = 0;
    fresh.generation = 1;
    fresh.backend = backend;
    fresh.owns_memory = false;
    *a = fresh;
    return WOK_OK;
}

void wok_arena_destroy(wok_arena *a) {
    if (a == NULL) {
        return;
    }
    if (a->owns_memory && a->base != NULL) {
        if (a->backend == WOK_BACKEND_CUDA) {
#ifdef WOK_WITH_CUDA
            (void)wok_cuda_free(a->base);
#endif
        } else {
            free(a->base);
        }
    }
    memset(a, 0, sizeof *a);
}

wok_status wok_arena_alloc(wok_arena *a, size_t bytes, size_t align,
                           void **out) {
    if (a == NULL || out == NULL) {
        return WOK_ERR_INVALID;
    }
    if (bytes == 0 || align == 0 || !WOK_IS_POW2(align)) {
        return WOK_ERR_INVALID;
    }
    if (wok_arena_uses_guards(a)) {
#ifdef WOK_ARENA_GUARDS
        return wok_arena_alloc_guarded(a, bytes, align, out);
#endif
    }
    return wok_arena_alloc_plain(a, bytes, align, out);
}

wok_status wok_arena_alloc_zeroed(wok_arena *a, size_t bytes, size_t align,
                                  void **out) {
    void *pointer = NULL;
    size_t offset = 0;
    size_t high_water = 0;
    size_t num_allocs = 0;
    wok_status status;

    if (a == NULL || out == NULL) {
        return WOK_ERR_INVALID;
    }
    offset = a->offset;
    high_water = a->high_water;
    num_allocs = a->num_allocs;

    status = wok_arena_alloc(a, bytes, align, &pointer);
    if (status != WOK_OK) {
        return status;
    }
    if (a->backend == WOK_BACKEND_CUDA) {
#ifdef WOK_WITH_CUDA
        status = wok_cuda_memset_async(pointer, 0, bytes);
        if (status != WOK_OK) {
            a->offset = offset;
            a->high_water = high_water;
            a->num_allocs = num_allocs;
            return status;
        }
#else
        a->offset = offset;
        a->high_water = high_water;
        a->num_allocs = num_allocs;
        return WOK_ERR_UNSUPPORTED;
#endif
    } else {
        memset(pointer, 0, bytes);
    }
    *out = pointer;
    return WOK_OK;
}

void wok_arena_reset(wok_arena *a) {
    if (a == NULL) {
        return;
    }
    WOK_ASSERT(wok_arena_check(a) == WOK_OK);
    a->offset = 0;
    ++a->generation;
}

wok_arena_mark wok_arena_mark_save(wok_arena *a) {
    wok_arena_mark mark;
    if (a == NULL) {
        mark.arena = NULL;
        mark.offset = 0;
        mark.generation = 0;
        return mark;
    }
    mark.arena = a;
    mark.offset = a->offset;
    mark.generation = a->generation;
    return mark;
}

wok_status wok_arena_restore(wok_arena_mark mark) {
    if (mark.arena == NULL) {
        return WOK_ERR_INVALID;
    }
    if (mark.generation != mark.arena->generation) {
        return WOK_ERR_INVALID;
    }
    if (mark.offset > mark.arena->offset) {
        return WOK_ERR_INVALID;
    }
    mark.arena->offset = mark.offset;
    return WOK_OK;
}

size_t wok_arena_used(const wok_arena *a) {
    return (a == NULL) ? 0 : a->offset;
}

size_t wok_arena_remaining(const wok_arena *a) {
    if (a == NULL || a->offset > a->capacity) {
        return 0;
    }
    return a->capacity - a->offset;
}

wok_status wok_arena_check(const wok_arena *a) {
    if (a == NULL) {
        return WOK_ERR_INVALID;
    }
    if (a->base == NULL || a->capacity == 0) {
        return WOK_ERR_CORRUPT;
    }
    if (a->offset > a->capacity || a->high_water > a->capacity) {
        return WOK_ERR_CORRUPT;
    }
    if (a->high_water < a->offset) {
        return WOK_ERR_CORRUPT;
    }
    if (a->backend != WOK_BACKEND_CPU && a->backend != WOK_BACKEND_CUDA) {
        return WOK_ERR_CORRUPT;
    }
#ifdef WOK_ARENA_GUARDS
    if (a->owns_memory && a->backend == WOK_BACKEND_CPU) {
        return wok_arena_check_guards(a);
    }
#endif
    return WOK_OK;
}
