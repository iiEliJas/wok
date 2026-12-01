# wokArena

A bump allocator with checked alignment and overflow, strong error guarantees,
generation-checked marks, and optional guard bands.  `wok/wokMem.h` is a
compatibility forwarder to the same header.

## Module

- **Header:** `wok/wokArena.h` (alias: `wok/wokMem.h`)
- **Since:** `0.1.0`
- **Depends on:** `wokBasic`
- **Source:** `src/mem/arena.c`

## Symbol index

| Symbol | Kind | Summary |
| :-- | :-- | :-- |
| `wok_arena` | struct | Bump-allocator state. |
| `wok_arena_mark` | struct | Saved offset and generation for restore. |
| `wok_arena_init` | function | Create an owning host arena. |
| `wok_arena_init_from_buffer` | function | Create a non-owning arena over caller memory. |
| `wok_arena_destroy` | function | Free owned memory and zero the struct. |
| `wok_arena_alloc` | function | Allocate aligned bytes. |
| `wok_arena_alloc_zeroed` | function | Allocate aligned bytes and zero them. |
| `wok_arena_reset` | function | Release all allocations and bump the generation. |
| `wok_arena_mark_save` | function | Save the current offset. |
| `wok_arena_restore` | function | Return to a saved offset. |
| `wok_arena_used` | function | Bytes consumed, including padding and guards. |
| `wok_arena_remaining` | function | Bytes still available. |
| `wok_arena_check` | function | Validate invariants and guard bands. |
| `WOK_ARENA_SCOPE` | macro | Scope-based save/restore helper. |

## Symbols

### wok_arena

```c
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
```

**Kind:** struct
**Header:** `wok/wokArena.h`

**Description.** Bump-allocator state.  The layout is identical in debug and
release builds; `high_water` and `num_allocs` are always maintained.

| Field | Type | Meaning |
| :-- | :-- | :-- |
| `base` | `uint8_t *` | Start of the backing memory. |
| `capacity` | `size_t` | Size of the backing memory in bytes. |
| `offset` | `size_t` | First unused byte. |
| `high_water` | `size_t` | Largest `offset` ever reached; never reset by `wok_arena_reset`. |
| `num_allocs` | `size_t` | Number of successful allocations since initialisation. |
| `generation` | `uint64_t` | Bumped by `wok_arena_reset`; marks from older generations are stale. |
| `backend` | `wok_backend` | Backend of the backing memory. |
| `owns_memory` | `bool` | Whether `wok_arena_destroy` should free `base`. |

**Notes:** Treat the fields as read-only.  Only the functions in this module may
change `offset`, `generation`, or the counters.

**See also:** `wok_arena_init`, `wok_arena_init_from_buffer`

---

### wok_arena_mark

```c
typedef struct wok_arena_mark {
    wok_arena *arena;
    size_t offset;
    uint64_t generation;
} wok_arena_mark;
```

**Kind:** struct
**Header:** `wok/wokArena.h`

**Description.** A saved arena position.  `wok_arena_restore` accepts it only
when the arena pointer matches, the generation is current, and the saved offset
is not beyond the current offset.

| Field | Type | Meaning |
| :-- | :-- | :-- |
| `arena` | `wok_arena *` | Arena this mark belongs to; `NULL` for a failed save. |
| `offset` | `size_t` | Saved `offset`. |
| `generation` | `uint64_t` | Generation at save time. |

**Notes:** A mark holds a raw pointer; the arena struct must not move while
marks exist.

**See also:** `wok_arena_mark_save`, `wok_arena_restore`

---

### wok_arena_init

```c
wok_status wok_arena_init(wok_arena *a, size_t capacity, wok_backend backend);
```

**Kind:** function
**Header:** `wok/wokArena.h`

**Description.** Creates an owning arena.  Host memory is allocated with
`posix_memalign(..., WOK_DEFAULT_ALIGN, capacity)`, so `base` is 64-byte
aligned.  In a `WOK_WITH_CUDA` build, `WOK_BACKEND_CUDA` allocates device
memory with `cudaMalloc` instead.  The new arena starts at `offset = 0`,
`high_water = 0`, `num_allocs = 0`, `generation = 1`, and
`owns_memory = true`.

**Parameters:**
- `a` (`wok_arena *`) — Destination; must not be `NULL`.
- `capacity` (`size_t`) — Backing size in bytes; must be non-zero.
- `backend` (`wok_backend`) — `WOK_BACKEND_CPU`, or `WOK_BACKEND_CUDA` in a
  CUDA build.

**Returns:** `WOK_OK` on success.

**Errors:**
- `WOK_ERR_INVALID` — `a` is `NULL`, `capacity` is `0`, or `backend` is not a
  known value.
- `WOK_ERR_UNSUPPORTED` — `backend` is `WOK_BACKEND_CUDA` in a CPU-only build.
- `WOK_ERR_OOM` — The host or device allocation failed.

**Notes:** On failure, `*a` is unchanged.

**Example:**

```c
wok_arena scratch;
WOK_CHECK(wok_arena_init(&scratch, 4096, WOK_BACKEND_CPU));
```

**See also:** `wok_arena_init_from_buffer`, `wok_arena_destroy`

---

### wok_arena_init_from_buffer

```c
wok_status wok_arena_init_from_buffer(wok_arena *a, void *buf, size_t cap,
                                      wok_backend backend);
```

**Kind:** function
**Header:** `wok/wokArena.h`

**Description.** Creates a non-owning arena over caller memory
`buf[0..cap)`.  `wok_arena_destroy` never frees the buffer.

**Parameters:**
- `a` (`wok_arena *`) — Destination; must not be `NULL`.
- `buf` (`void *`) — Backing memory; must not be `NULL`.
- `cap` (`size_t`) — Backing size in bytes; must be non-zero.
- `backend` (`wok_backend`) — `WOK_BACKEND_CPU`, or `WOK_BACKEND_CUDA` in a
  CUDA build.

**Returns:** `WOK_OK` on success.

**Errors:**
- `WOK_ERR_INVALID` — `a` or `buf` is `NULL`, `cap` is `0`, or `backend` is not
  a known value.
- `WOK_ERR_UNSUPPORTED` — `backend` is `WOK_BACKEND_CUDA` in a CPU-only build.

**Notes:** On failure, `*a` is unchanged.  The buffer's alignment limits the
alignment of allocations, although `wok_arena_alloc` still aligns absolute
addresses and may add padding.  With `WOK_BACKEND_CUDA`, `buf` must be device
memory (from `wok_cuda_malloc` or another CUDA allocation); the arena uses the
pointer as-is and the CPU must never dereference it.

**See also:** `wok_arena_init`

---

### wok_arena_destroy

```c
void wok_arena_destroy(wok_arena *a);
```

**Kind:** function
**Header:** `wok/wokArena.h`

**Description.** Frees owned memory and zeroes the struct.  It is idempotent:
calling it twice is safe.

**Parameters:**
- `a` (`wok_arena *`) — Arena to destroy; `NULL` is ignored.

**Returns:** Nothing.

**Errors:** None.

**Notes:** Marks become invalid after destroy because `generation` becomes `0`
and `arena` is cleared.  For a CUDA arena, call `wok_cuda_sync` first if device
work may still be reading or writing the backing memory.

**See also:** `wok_arena_init`

---

### wok_arena_alloc

```c
wok_status wok_arena_alloc(wok_arena *a, size_t bytes, size_t align, void **out);
```

**Kind:** function
**Header:** `wok/wokArena.h`

**Description.** Allocates `bytes` bytes aligned to `align` and returns the
pointer in `*out`.  Alignment is applied to the absolute address, not merely to
the offset, so it works even when `align` exceeds the alignment of `base`.

**Parameters:**
- `a` (`wok_arena *`) — Arena; must not be `NULL`.
- `bytes` (`size_t`) — Size in bytes; must be non-zero.
- `align` (`size_t`) — Power-of-two alignment; must be non-zero.
- `out` (`void **`) — Destination pointer; must not be `NULL`.

**Returns:** `WOK_OK` on success.

**Errors:** Checked in this order:
1. `WOK_ERR_INVALID` — `a` or `out` is `NULL`, `bytes == 0`, or `align` is `0`
   or not a power of two.
2. `WOK_ERR_OVERFLOW` — `offset + padding` overflows `size_t`.
3. `WOK_ERR_OOM` — The aligned allocation does not fit.

**Notes:** Strong guarantee: on any error, `offset`, `high_water`,
`num_allocs`, and `*out` are unchanged.

With `WOK_ARENA_GUARDS`, owning arenas reserve an intrusive header (magic, user
offset, user size, span), a front guard filled with `0xDE`, the user region,
and a 16-byte back guard filled with `0xAD`.  Guard bands consume capacity, so
an allocation that fits exactly in a plain arena may not fit with guards
enabled.  Non-owning arenas use the plain layout.

**Example:**

```c
void *p = NULL;
WOK_CHECK(wok_arena_alloc(&scratch, 256, 64, &p));
memset(p, 0, 256);
```

**See also:** `wok_arena_alloc_zeroed`, `WOK_ARENA_GUARDS`

---

### wok_arena_alloc_zeroed

```c
wok_status wok_arena_alloc_zeroed(wok_arena *a, size_t bytes, size_t align,
                                  void **out);
```

**Kind:** function
**Header:** `wok/wokArena.h`

**Description.** Calls `wok_arena_alloc` and then zeroes exactly the `bytes` user
bytes.  Alignment padding and guard bands are not touched.

**Parameters:**
- `a` (`wok_arena *`) — Arena; must not be `NULL`.
- `bytes` (`size_t`) — Size in bytes; must be non-zero.
- `align` (`size_t`) — Power-of-two alignment; must be non-zero.
- `out` (`void **`) — Destination pointer; must not be `NULL`.

**Returns:** `WOK_OK` on success.

**Errors:** Same as `wok_arena_alloc`.  On failure `*out` is unchanged.

**See also:** `wok_arena_alloc`

---

### wok_arena_reset

```c
void wok_arena_reset(wok_arena *a);
```

**Kind:** function
**Header:** `wok/wokArena.h`

**Description.** Sets `offset = 0`, increments `generation`, and keeps
`high_water` and `num_allocs`.

**Parameters:**
- `a` (`wok_arena *`) — Arena; `NULL` is ignored.

**Returns:** Nothing.

**Errors:** None.

**Notes:** In debug builds it runs `wok_arena_check` first and asserts on
corruption.  Existing marks from the previous generation become stale and
`wok_arena_restore` will reject them.  For a CUDA arena, call `wok_cuda_sync`
before resetting so reused offsets cannot overlap in-flight device work.

**See also:** `wok_arena_mark_save`, `wok_arena_restore`

---

### wok_arena_mark_save

```c
wok_arena_mark wok_arena_mark_save(wok_arena *a);
```

**Kind:** function
**Header:** `wok/wokArena.h`

**Description.** Records `(arena, offset, generation)` in a `wok_arena_mark`.

**Parameters:**
- `a` (`wok_arena *`) — Arena to mark; `NULL` produces a mark with
  `arena == NULL`.

**Returns:** The saved mark.

**Errors:** None.

**See also:** `wok_arena_restore`, `WOK_ARENA_SCOPE`

---

### wok_arena_restore

```c
wok_status wok_arena_restore(wok_arena_mark mark);
```

**Kind:** function
**Header:** `wok/wokArena.h`

**Description.** Returns the arena to a saved offset, releasing every allocation
made after the mark.

**Parameters:**
- `mark` (`wok_arena_mark`) — Mark returned by `wok_arena_mark_save`.

**Returns:** `WOK_OK` on success.

**Errors:** `WOK_ERR_INVALID` when any of these holds:
- `mark.arena == NULL`,
- `mark.generation != mark.arena->generation`,
- `mark.offset > mark.arena->offset`.

On error nothing changes.

**Notes:** Restoring an outer mark before an inner mark makes the inner mark
stale, which is detected by the generation and offset checks.  A mark from a
different arena is rejected only if its generation or offset does not match;
keep marks paired with their arena.

**Example:**

```c
wok_arena_mark mark = wok_arena_mark_save(&scratch);
WOK_CHECK(wok_arena_alloc(&scratch, 128, 16, &p));
/* ... */
WOK_CHECK(wok_arena_restore(mark)); /* release the 128 bytes */
```

**See also:** `wok_arena_mark_save`

---

### wok_arena_used

```c
size_t wok_arena_used(const wok_arena *a);
```

**Kind:** function
**Header:** `wok/wokArena.h`

**Description.** Returns `a->offset`, the number of bytes consumed.

**Parameters:**
- `a` (`const wok_arena *`) — Arena; `NULL` returns `0`.

**Returns:** Bytes consumed, including alignment padding and guard bands.

**Errors:** None.

**See also:** `wok_arena_remaining`

---

### wok_arena_remaining

```c
size_t wok_arena_remaining(const wok_arena *a);
```

**Kind:** function
**Header:** `wok/wokArena.h`

**Description.** Returns `capacity - offset`.

**Parameters:**
- `a` (`const wok_arena *`) — Arena; `NULL` returns `0`.

**Returns:** Bytes still available, or `0` if `offset > capacity`.

**Errors:** None.

**See also:** `wok_arena_used`

---

### wok_arena_check

```c
wok_status wok_arena_check(const wok_arena *a);
```

**Kind:** function
**Header:** `wok/wokArena.h`

**Description.** Validates the arena invariants:

- `base != NULL` and `capacity != 0`,
- `offset <= capacity` and `high_water <= capacity`,
- `high_water >= offset`,
- the backend is `WOK_BACKEND_CPU` or `WOK_BACKEND_CUDA`.

With `WOK_ARENA_GUARDS` and an owning CPU arena, it also walks the allocation
headers and verifies every front and back guard byte.  Device arenas have no
host-visible guard bands, so only the structural fields are checked.

**Parameters:**
- `a` (`const wok_arena *`) — Arena to check.

**Returns:** `WOK_OK` when the arena is consistent.

**Errors:**
- `WOK_ERR_INVALID` — `a` is `NULL`.
- `WOK_ERR_CORRUPT` — An invariant or guard byte is damaged.

**Notes:** In release builds without guards this is a cheap structural check.
`wok_arena_reset` calls it in debug builds.

**See also:** `WOK_ARENA_GUARDS`

---

### WOK_ARENA_SCOPE

```c
#define WOK_ARENA_SCOPE(arena_ptr)
```

**Kind:** macro
**Header:** `wok/wokArena.h`

**Description.** Saves a mark, runs the body once, and restores the mark in the
loop increment expression.

**Parameters:**
- `arena_ptr` (`wok_arena *`) — Arena to scope.

**Returns:** Nothing.

**Errors:** None.

**Notes:** The macro is a `for` loop.  **`break`, `goto`, or `return` from the
body skips the restore.**  Use explicit `wok_arena_mark_save` /
`wok_arena_restore` in functions that return early.

**Example:**

```c
WOK_ARENA_SCOPE(&scratch) {
    void *p = NULL;
    WOK_CHECK(wok_arena_alloc(&scratch, 64, 8, &p));
    /* ... */
} /* restore happens here on normal fallthrough */
```

**See also:** `wok_arena_mark_save`, `wok_arena_restore`
