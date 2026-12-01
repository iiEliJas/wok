#ifndef WOK_ARENA_H
#define WOK_ARENA_H

#include "wok/wokBasic.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * A bump allocator.  The struct layout is identical in debug and release
 * builds; high_water and num_allocs are cheap counters, not debug fields.
 *
 * base points at the backing memory.  offset is the first unused byte.
 * generation is bumped by reset so stale marks can be rejected.
 */
typedef struct wok_arena {
    uint8_t *base;
    size_t capacity;
    size_t offset;
    size_t high_water;
    size_t num_allocs;
    uint64_t generation;
    wok_backend backend;
    bool owns_memory;
} wok_arena;

typedef struct wok_arena_mark {
    wok_arena *arena;
    size_t offset;
    uint64_t generation;
} wok_arena_mark;

/*
 * Owning arena.  Host memory uses WOK_DEFAULT_ALIGN alignment.  capacity 0 is
 * rejected.  A CUDA backend is accepted only in a WOK_WITH_CUDA build and
 * allocates device memory; otherwise it returns WOK_ERR_UNSUPPORTED.
 */
wok_status wok_arena_init(wok_arena *a, size_t capacity, wok_backend backend);

/*
 * Non-owning arena over caller memory.  destroy() never frees buf.
 */
wok_status wok_arena_init_from_buffer(wok_arena *a, void *buf, size_t cap,
                                      wok_backend backend);

/* Idempotent: frees owned memory and zeroes the struct. */
void wok_arena_destroy(wok_arena *a);

/*
 * Allocates bytes with the requested alignment.  Alignment is applied to the
 * absolute address, so it works even when align exceeds the backing
 * alignment.  bytes == 0 and invalid alignment are rejected.  On any error
 * the arena state and *out are unchanged.
 */
wok_status wok_arena_alloc(wok_arena *a, size_t bytes, size_t align, void **out);

/* Same as alloc, then zeroes exactly the user bytes (not padding). */
wok_status wok_arena_alloc_zeroed(wok_arena *a, size_t bytes, size_t align,
                                  void **out);

/* Sets offset to 0, bumps generation, keeps high_water and num_allocs. */
void wok_arena_reset(wok_arena *a);

wok_arena_mark wok_arena_mark_save(wok_arena *a);

/*
 * Restores a mark.  The mark must belong to this arena, must have the current
 * generation, and must not be newer than the current offset.  On error nothing
 * changes.
 */
wok_status wok_arena_restore(wok_arena_mark m);

size_t wok_arena_used(const wok_arena *a);
size_t wok_arena_remaining(const wok_arena *a);

/*
 * Validates invariants and, when WOK_ARENA_GUARDS is enabled for owning
 * arenas, walks the recorded allocations and checks their guard bands.
 * Returns WOK_ERR_CORRUPT on failure.
 */
wok_status wok_arena_check(const wok_arena *a);

/*
 * Scoped allocation helper:
 *
 *     WOK_ARENA_SCOPE(&scratch) {
 *         ... allocations are released at the closing brace ...
 *     }
 *
 * Documented limitation: the restore runs in the for-loop increment, so
 * break, goto, or return from the body skips it.  Use explicit
 * wok_arena_mark_save()/wok_arena_restore() in functions that return early.
 */
#define WOK_ARENA_SCOPE(arena_ptr)                                           \
    for (wok_arena_mark wok_scope_mark_ = wok_arena_mark_save(arena_ptr);    \
         wok_scope_mark_.arena != NULL;                                      \
         (void)wok_arena_restore(wok_scope_mark_),                           \
             wok_scope_mark_.arena = NULL)

#ifdef __cplusplus
}
#endif

#endif /* WOK_ARENA_H */
