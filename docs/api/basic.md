# wokBasic

Status values, diagnostics, checked arithmetic, a monotonic timer, SplitMix64,
atomic-ish file appends, the process-wide runtime/backend descriptor, and the
library version.  This is the bottom of the dependency graph: every other
module includes it.

## Module

- **Header:** `wok/wokBasic.h` (includes `wok/wokVersion.h`)
- **Since:** `0.1.0`
- **Depends on:** nothing (C99 standard library only)
- **Source:** `src/core/status.c`, `src/core/platform.c`, `src/core/timer.c`, `src/core/rng.c`, `src/core/runtime.c`, `src/core/version.c`

## Symbol index

| Symbol | Kind | Summary |
| :-- | :-- | :-- |
| `WOK_VERSION_MAJOR` | macro | Major version number. |
| `WOK_VERSION_MINOR` | macro | Minor version number. |
| `WOK_VERSION_PATCH` | macro | Patch version number. |
| `WOK_VERSION_STRING` | macro | Dot-separated version string. |
| `wok_version` | function | Return the library version string. |
| `WOK_HD` | macro | Host/device annotation; empty under a plain C compiler. |
| `wok_status` | enum | Error code returned by fallible functions. |
| `wok_status_str` | function | Static name for a status value. |
| `wok_assert_handler` | typedef | Signature of the assertion hook. |
| `wok_set_assert_handler` | function | Install an assertion hook; returns the previous one. |
| `wok_assert_fail` | function | Report a failed assertion to the active hook. |
| `wok_fatal_impl` | function | Print a fatal diagnostic and terminate. |
| `WOK_ASSERT` | macro | Debug-only assertion. |
| `WOK_ASSERT_MSG` | macro | Debug-only assertion with a message. |
| `WOK_CHECK` | macro | Return a failing status from the enclosing function. |
| `WOK_REQUIRE` | macro | Return a given status when a condition is false. |
| `WOK_FATAL` | macro | Fatal message and terminate; tests and tools only. |
| `WOK_FATALF` | macro | Formatted fatal message and terminate. |
| `WOK_IS_POW2` | macro | Power-of-two test. |
| `WOK_ALIGN_UP` | macro | Unchecked round-up to a power-of-two alignment. |
| `WOK_DEFAULT_ALIGN` | constant | Default arena alignment (64). |
| `wok_mul_size` | function | Checked `size_t` multiplication. |
| `wok_add_size` | function | Checked `size_t` addition. |
| `wok_align_up_checked` | function | Checked round-up to an alignment. |
| `wok_close_f64` | function | Scalar closeness test with absolute and relative tolerance. |
| `wok_timer` | struct | Monotonic timer value. |
| `wok_now_ns` | function | Current monotonic time in nanoseconds. |
| `wok_timer_start` | function | Record the current time. |
| `wok_timer_elapsed_ns` | function | Nanoseconds since the timer started. |
| `wok_ns_to_sec` | function | Convert nanoseconds to seconds. |
| `wok_rng` | struct | SplitMix64 state. |
| `WOK_SPLITMIX_GAMMA` | constant | SplitMix64 increment (`0x9E3779B97F4A7C15`). |
| `wok_splitmix_mix` | function | SplitMix64 finalizer. |
| `wok_rng_seed` | function | Seed a generator. |
| `wok_rng_next_u64` | function | Draw the next 64-bit value. |
| `wok_rng_uniform01` | function | Draw a `double` in `[0, 1)`. |
| `wok_rng_uniform01_f32` | function | Draw a `float` in `[0, 1)`. |
| `wok_rng_uniform_symmetric` | function | Draw a `double` in `[-1, 1)`. |
| `wok_rng_derive` | function | Derive an independent value from `(seed, call, thread)`. |
| `wok_file_append_line` | function | Append one JSONL-style record with a single `write`. |
| `wok_backend` | enum | Execution backend. |
| `wok_backend_request` | enum | Requested backend policy. |
| `wok_runtime` | struct | Process-wide runtime descriptor. |
| `wok_runtime_inputs` | struct | Environment strings and probe result for the pure resolver. |
| `wok_runtime_defaults` | function | Return a CPU-only runtime descriptor. |
| `wok_runtime_resolve` | function | Resolve inputs and project prefix without touching the environment. |
| `wok_runtime_init` | function | Probe, gather the environment, and install the runtime. |
| `wok_runtime_get` | function | Read the installed runtime. |
| `wok_runtime_backend_for_op` | function | Read `WOK_OP_<OP>` and return the backend for one operation. |

## Symbols

### WOK_VERSION_MAJOR

```c
#define WOK_VERSION_MAJOR 0
```

**Kind:** macro
**Header:** `wok/wokVersion.h`

**Description.** Major component of the semantic version.  A consumer pinned to
a submodule tag can compare it at compile time.

**See also:** `WOK_VERSION_MINOR`, `WOK_VERSION_PATCH`, `wok_version`

---

### WOK_VERSION_MINOR

```c
#define WOK_VERSION_MINOR 1
```

**Kind:** macro
**Header:** `wok/wokVersion.h`

**Description.** Minor component of the semantic version.

**See also:** `WOK_VERSION_MAJOR`, `WOK_VERSION_PATCH`, `wok_version`

---

### WOK_VERSION_PATCH

```c
#define WOK_VERSION_PATCH 0
```

**Kind:** macro
**Header:** `wok/wokVersion.h`

**Description.** Patch component of the semantic version.

**See also:** `WOK_VERSION_MAJOR`, `WOK_VERSION_MINOR`, `wok_version`

---

### WOK_VERSION_STRING

```c
#define WOK_VERSION_STRING "0.1.0"
```

**Kind:** macro
**Header:** `wok/wokVersion.h`

**Description.** The three components joined by dots, without a leading `v`.
This is what `wok_version` returns.

**See also:** `wok_version`

---

### wok_version

```c
const char *wok_version(void);
```

**Kind:** function
**Header:** `wok/wokVersion.h`

**Description.** Returns the version string of the compiled library.  The
headers and the library are built together, so it always equals
`WOK_VERSION_STRING` for a consistent build.

**Returns:** A static, NUL-terminated string such as `"0.1.0"`.  Never `NULL`
and must not be freed.

**Errors:** None.

**Notes:** Include `wok/wokBasic.h` to get both the macros and the function;
including `wok/wokVersion.h` alone keeps the dependency surface small.

**See also:** `WOK_VERSION_STRING`

---

### WOK_HD

```c
#define WOK_HD
```

**Kind:** macro
**Header:** `wok/wokBasic.h`

**Description.** Expands to `__host__ __device__` when compiling with
`__CUDACC__`, and to nothing otherwise.  It marks inline helpers that may be
called from CUDA kernels.

**Notes:** `WOK_HD` carries no ABI meaning.  Public non-inline functions are
host-only; device kernels use only `WOK_HD` helpers and never call `libwok`
symbols.

**See also:** `wok_splitmix_mix`

---

### wok_status

```c
typedef enum {
    WOK_OK = 0,
    WOK_ERR_INVALID,
    WOK_ERR_OOM,
    WOK_ERR_OVERFLOW,
    WOK_ERR_RANGE,
    WOK_ERR_UNSUPPORTED,
    WOK_ERR_IO,
    WOK_ERR_CUDA,
    WOK_ERR_CORRUPT,
    WOK_ERR_MISMATCH
} wok_status;
```

**Kind:** enum
**Header:** `wok/wokBasic.h`

**Description.** Error code returned by every fallible `wok` function.
`WOK_OK` is zero, so a call can be tested as a boolean when only success
matters.

| Enumerator | Value | Meaning |
| :-- | :-: | :-- |
| `WOK_OK` | 0 | Success. |
| `WOK_ERR_INVALID` | 1 | Bad argument, invalid alignment, zero-size allocation, stale mark. |
| `WOK_ERR_OOM` | 2 | Allocation or capacity failure. |
| `WOK_ERR_OVERFLOW` | 3 | Checked size arithmetic would overflow. |
| `WOK_ERR_RANGE` | 4 | Value outside the accepted range. |
| `WOK_ERR_UNSUPPORTED` | 5 | Feature not compiled in or not available on this backend. |
| `WOK_ERR_IO` | 6 | File or OS operation failed. |
| `WOK_ERR_CUDA` | 7 | CUDA runtime error. |
| `WOK_ERR_CORRUPT` | 8 | Internal invariant or guard-band check failed. |
| `WOK_ERR_MISMATCH` | 9 | Shape or dtype mismatch during comparison. |

**Notes:** The numeric values are frozen: they are logged and may appear in
golden files.  Never renumber them or insert a value in the middle.

**See also:** `wok_status_str`

---

### wok_status_str

```c
const char *wok_status_str(wok_status s);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Returns a static, never-`NULL` string for a status value.
Out-of-range values, including negative ones, return `"unknown"`.

**Parameters:**
- `s` (`wok_status`) — Status value to name.

**Returns:** A static string such as `"ok"`, `"oom"`, or `"unknown"`.  The
caller must not free it.

**Errors:** Never fails.

**Example:**

```c
printf("%s\n", wok_status_str(WOK_ERR_OOM)); /* "oom" */
```

**See also:** `wok_status`

---

### wok_assert_handler

```c
typedef void (*wok_assert_handler)(const char *file, int line,
                                   const char *expr, const char *msg);
```

**Kind:** typedef
**Header:** `wok/wokBasic.h`

**Description.** Signature of the process-wide assertion hook.  `file`, `line`,
and `expr` identify the failed assertion; `msg` is an optional message and may
be `NULL`.

**Notes:** A handler may return.  The default handler does not: it prints a
diagnostic and terminates.

**See also:** `wok_set_assert_handler`, `wok_assert_fail`

---

### wok_set_assert_handler

```c
wok_assert_handler wok_set_assert_handler(wok_assert_handler h);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Installs `h` as the active assertion hook and returns the
previous hook.  Passing `NULL` restores the default handler.

**Parameters:**
- `h` (`wok_assert_handler`) — New hook, or `NULL` for the default.

**Returns:** The previously installed hook.  This is never `NULL` after the
first call because the default handler is always installed.

**Errors:** Never fails.

**Notes:** The hook is a single mutable global and is not thread-safe.  Install
it before creating threads.  A custom hook may return, which is intended for
tests that want to observe a failed assertion without terminating.

**Example:**

```c
static void record(const char *file, int line, const char *expr,
                   const char *msg) {
    (void)file; (void)line; (void)expr; (void)msg;
}

wok_assert_handler old = wok_set_assert_handler(record);
WOK_ASSERT(1 == 2);              /* calls record(), then continues */
wok_set_assert_handler(old);
```

**See also:** `wok_assert_handler`, `wok_assert_fail`, `WOK_ASSERT`

---

### wok_assert_fail

```c
void wok_assert_fail(const char *file, int line, const char *expr,
                     const char *msg);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Reports a failed assertion to the active handler.  This is the
function behind `WOK_ASSERT` and `WOK_ASSERT_MSG`; call it directly only from a
custom assertion macro.

**Parameters:**
- `file` (`const char *`) — Source file, normally `__FILE__`.
- `line` (`int`) — Source line, normally `__LINE__`.
- `expr` (`const char *`) — Failed expression text, normally `#cond`.
- `msg` (`const char *`) — Optional message; may be `NULL`.

**Returns:** Nothing.  Whether it returns depends on the active handler.

**Errors:** Never reports a status.  The default handler terminates.

**See also:** `wok_set_assert_handler`, `WOK_ASSERT`

---

### wok_fatal_impl

```c
void wok_fatal_impl(const char *file, int line, const char *fmt, ...);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Prints `wok fatal [file:line]: ...` to standard error and
terminates the process with `EXIT_FAILURE`.  It accepts `printf`-style
formatting; GCC and Clang check the format string.

**Parameters:**
- `file` (`const char *`) — Source file, normally `__FILE__`.
- `line` (`int`) — Source line, normally `__LINE__`.
- `fmt` (`const char *`) — `printf` format string; must not be `NULL`.
- `...` — Format arguments.

**Returns:** Never returns.

**Errors:** Never reports a status.

**Notes:** This is the only function in the library that terminates the
process.  It is intended for test and tool entry points, not library code.
Prefer `WOK_CHECK` or returning `wok_status` inside the library.

**See also:** `WOK_FATAL`, `WOK_FATALF`

---

### WOK_ASSERT

```c
#define WOK_ASSERT(cond)
```

**Kind:** macro
**Header:** `wok/wokBasic.h`

**Description.** When `WOK_DEBUG` is defined, evaluates `cond` once and, if it
is false, calls `wok_assert_fail(__FILE__, __LINE__, #cond, NULL)`.  When
`WOK_DEBUG` is not defined, expands to `((void)0)` and does not evaluate
`cond`.

**Parameters:**
- `cond` (`bool`) — Condition that must be true.

**Returns:** Nothing.

**Errors:** The default handler terminates.  A custom handler may return.

**Notes:** `WOK_DEBUG` is a compile definition, not a numeric value; test it
with `#ifdef WOK_DEBUG`.  Do not put required side effects in `cond`, because
release builds remove the evaluation.

**See also:** `WOK_ASSERT_MSG`, `wok_assert_fail`

---

### WOK_ASSERT_MSG

```c
#define WOK_ASSERT_MSG(cond, msg)
```

**Kind:** macro
**Header:** `wok/wokBasic.h`

**Description.** Like `WOK_ASSERT`, but passes `msg` to the handler.

**Parameters:**
- `cond` (`bool`) — Condition that must be true.
- `msg` (`const char *`) — Message passed to the handler; may be `NULL`.

**Returns:** Nothing.

**Errors:** The default handler terminates.

**See also:** `WOK_ASSERT`

---

### WOK_CHECK

```c
#define WOK_CHECK(expr)
```

**Kind:** macro
**Header:** `wok/wokBasic.h`

**Description.** Evaluates `expr` exactly once, stores the result in a local
`wok_status`, and returns that status from the enclosing function when it is not
`WOK_OK`.

**Parameters:**
- `expr` (`wok_status`) — Expression to evaluate once.

**Returns:** Nothing on success.  On failure, the enclosing function returns
the failing status.

**Errors:** Propagates whatever `expr` returned.

**Notes:** The enclosing function must return `wok_status`.  Do not use it in a
function with a different return type.

**Example:**

```c
static wok_status load(wok_arena *a, void **p) {
    WOK_CHECK(wok_arena_alloc(a, 64, 8, p));
    return WOK_OK;
}
```

**See also:** `WOK_REQUIRE`

---

### WOK_REQUIRE

```c
#define WOK_REQUIRE(cond, status)
```

**Kind:** macro
**Header:** `wok/wokBasic.h`

**Description.** When `cond` is false, returns `status` from the enclosing
function.  `cond` is evaluated once.

**Parameters:**
- `cond` (`bool`) — Condition that must hold.
- `status` (`wok_status`) — Value returned when `cond` is false.

**Returns:** Nothing when `cond` is true; otherwise the enclosing function
returns `status`.

**Errors:** Returns the caller-supplied `status`.

**Notes:** The enclosing function must return `wok_status`.

**See also:** `WOK_CHECK`

---

### WOK_FATAL

```c
#define WOK_FATAL(msg)
```

**Kind:** macro
**Header:** `wok/wokBasic.h`

**Description.** Calls `wok_fatal_impl(__FILE__, __LINE__, "%s", msg)`.

**Parameters:**
- `msg` (`const char *`) — Message to print.

**Returns:** Never returns.

**Errors:** Terminates the process with `EXIT_FAILURE`.

**Notes:** Tests and tools only.  Library code must return a `wok_status`
instead.

**See also:** `WOK_FATALF`, `wok_fatal_impl`

---

### WOK_FATALF

```c
#define WOK_FATALF(fmt, ...)
```

**Kind:** macro
**Header:** `wok/wokBasic.h`

**Description.** Calls `wok_fatal_impl(__FILE__, __LINE__, fmt, ...)`.

**Parameters:**
- `fmt` (`const char *`) — `printf` format string.
- `...` — Format arguments.

**Returns:** Never returns.

**Errors:** Terminates the process with `EXIT_FAILURE`.

**Notes:** Tests and tools only.

**See also:** `WOK_FATAL`, `wok_fatal_impl`

---

### WOK_IS_POW2

```c
#define WOK_IS_POW2(x)
```

**Kind:** macro
**Header:** `wok/wokBasic.h`

**Description.** Expands to `(x) != 0 && ((x) & ((x) - 1)) == 0`.

**Parameters:**
- `x` (`unsigned integer`) — Value to test.

**Returns:** A boolean expression.

**Errors:** None.

**Notes:** `x` is evaluated twice, so do not pass an expression with side
effects.  `WOK_IS_POW2(0)` is false.  `x` must be unsigned.

**See also:** `wok_align_up_checked`

---

### WOK_ALIGN_UP

```c
#define WOK_ALIGN_UP(x, a)
```

**Kind:** macro
**Header:** `wok/wokBasic.h`

**Description.** Unchecked round-up: `(x + a - 1) & ~(a - 1)`.

**Parameters:**
- `x` (`size_t`) — Value to round up.
- `a` (`size_t`) — Alignment; must be a power of two.

**Returns:** The rounded value.

**Errors:** None.  May wrap near `SIZE_MAX`.

**Notes:** Use `wok_align_up_checked` whenever `x` or `a` is untrusted.  This
macro is only for values already known not to overflow.

**See also:** `wok_align_up_checked`, `WOK_IS_POW2`

---

### WOK_DEFAULT_ALIGN

```c
#define WOK_DEFAULT_ALIGN ((size_t)64)
```

**Kind:** constant
**Header:** `wok/wokBasic.h`

**Description.** Default alignment for arena backing memory and other
allocation sites.

**Returns:** `64` as a `size_t`.

**See also:** `wok_arena_init`

---

### wok_mul_size

```c
static inline bool wok_mul_size(size_t a, size_t b, size_t *out);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Multiplies `a` and `b`, rejecting overflow.

**Parameters:**
- `a` (`size_t`) — First factor.
- `b` (`size_t`) — Second factor.
- `out` (`size_t *`) — Destination; must not be `NULL`.

**Returns:** `true` on success, `false` on overflow.

**Errors:** Returns `false` when `a != 0 && b > SIZE_MAX / a`.

**Notes:** `*out` is written only on success.  Passing `NULL` is undefined.

**Example:**

```c
size_t bytes;
if (!wok_mul_size(count, sizeof(float), &bytes)) {
    return WOK_ERR_OVERFLOW;
}
```

**See also:** `wok_add_size`

---

### wok_add_size

```c
static inline bool wok_add_size(size_t a, size_t b, size_t *out);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Adds `a` and `b`, rejecting overflow.

**Parameters:**
- `a` (`size_t`) — First addend.
- `b` (`size_t`) — Second addend.
- `out` (`size_t *`) — Destination; must not be `NULL`.

**Returns:** `true` on success, `false` on overflow.

**Errors:** Returns `false` when `b > SIZE_MAX - a`.

**Notes:** `*out` is written only on success.  Passing `NULL` is undefined.

**See also:** `wok_mul_size`

---

### wok_align_up_checked

```c
static inline bool wok_align_up_checked(size_t x, size_t a, size_t *out);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Rounds `x` up to a multiple of `a`, rejecting invalid
alignments and overflow.

**Parameters:**
- `x` (`size_t`) — Value to round up.
- `a` (`size_t`) — Alignment; must be a non-zero power of two.
- `out` (`size_t *`) — Destination; must not be `NULL`.

**Returns:** `true` on success, `false` if `a` is invalid or the addition would
overflow.

**Errors:** Returns `false` for `a == 0` or a non-power-of-two `a`, and when
`x + a - 1` overflows.

**Notes:** `*out` is written only on success.

**See also:** `WOK_ALIGN_UP`, `WOK_IS_POW2`

---

### wok_close_f64

```c
static inline bool wok_close_f64(double a, double b, double atol, double rtol);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Tests whether `a` and `b` are close under

```text
|a - b| <= atol + rtol * max(|a|, |b|)
```

**Parameters:**
- `a` (`double`) — First value.
- `b` (`double`) — Second value.
- `atol` (`double`) — Absolute tolerance.
- `rtol` (`double`) — Relative tolerance.

**Returns:** `true` when the values are close, with these special cases:

- Both NaN → `false`.
- Equal infinities → `true`.
- Infinity versus a finite value → `false`.
- `a == b` → `true` (including `-0` versus `+0`).

**Errors:** None.

**Notes:** Host-only.  Uses plain IEEE arithmetic and comparisons; it does not
call `<math.h>` or any libm routine.  Shared by `wokTest` and the future
`wokParity` so both use one definition.

**Example:**

```c
WOK_ASSERT(wok_close_f64(0.1 + 0.2, 0.3, 1e-12, 1e-9));
```

**See also:** `WOK_TEST_ASSERT_CLOSE`

---

### wok_timer

```c
typedef struct {
    uint64_t start_ns;
} wok_timer;
```

**Kind:** struct
**Header:** `wok/wokBasic.h`

**Description.** A monotonic timer value.  It has no hidden state, so timers can
be nested, copied, or used from different threads.

| Field | Type | Meaning |
| :-- | :-- | :-- |
| `start_ns` | `uint64_t` | Monotonic timestamp recorded by `wok_timer_start`. |

**See also:** `wok_timer_start`, `wok_timer_elapsed_ns`

---

### wok_now_ns

```c
uint64_t wok_now_ns(void);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Reads `CLOCK_MONOTONIC` and returns integer nanoseconds.

**Returns:** Nanoseconds since an unspecified monotonic epoch.  Returns `0` if
the clock call fails.

**Errors:** Does not report a status.  In debug builds a clock failure trips
`WOK_ASSERT(0)`; release builds return `0`.

**Notes:** The epoch is not the Unix epoch; only differences are meaningful.

**See also:** `wok_timer_start`

---

### wok_timer_start

```c
void wok_timer_start(wok_timer *t);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Records the current monotonic time in `t->start_ns`.

**Parameters:**
- `t` (`wok_timer *`) — Timer to start; `NULL` is ignored.

**Returns:** Nothing.

**Errors:** None.

**See also:** `wok_timer_elapsed_ns`

---

### wok_timer_elapsed_ns

```c
uint64_t wok_timer_elapsed_ns(const wok_timer *t);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Returns the time elapsed since `t` started.

**Parameters:**
- `t` (`const wok_timer *`) — Timer to read; `NULL` returns `0`.

**Returns:** `now - start_ns` in nanoseconds.  Returns `0` if the clock moved
backwards.

**Errors:** None.

**See also:** `wok_timer_start`, `wok_ns_to_sec`

---

### wok_ns_to_sec

```c
double wok_ns_to_sec(uint64_t ns);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Converts integer nanoseconds to `double` seconds.

**Parameters:**
- `ns` (`uint64_t`) — Nanoseconds.

**Returns:** `ns * 1e-9`.

**Errors:** None.

---

### wok_rng

```c
typedef struct {
    uint64_t state;
} wok_rng;
```

**Kind:** struct
**Header:** `wok/wokBasic.h`

**Description.** SplitMix64 generator state.

| Field | Type | Meaning |
| :-- | :-- | :-- |
| `state` | `uint64_t` | Counter advanced by `WOK_SPLITMIX_GAMMA` on each draw. |

**Notes:** After `n` draws, `state == seed + n * WOK_SPLITMIX_GAMMA`.  This
counter property lets a CUDA thread compute output *i* without generating
outputs `0..i-1`.

**See also:** `wok_rng_seed`, `wok_rng_next_u64`

---

### WOK_SPLITMIX_GAMMA

```c
#define WOK_SPLITMIX_GAMMA 0x9E3779B97F4A7C15ull
```

**Kind:** constant
**Header:** `wok/wokBasic.h`

**Description.** The SplitMix64 increment (the 64-bit golden-ratio constant).

**Returns:** `0x9E3779B97F4A7C15` as a `uint64_t`.

**See also:** `wok_rng_next_u64`

---

### wok_splitmix_mix

```c
WOK_HD static inline uint64_t wok_splitmix_mix(uint64_t z);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** The SplitMix64 finalizer.  It applies the standard xor-shift
and multiply rounds and returns the mixed value.

**Parameters:**
- `z` (`uint64_t`) — Input state.

**Returns:** The mixed 64-bit value.

**Errors:** None.

**Notes:** Integer-only and marked `WOK_HD`, so it is safe in CUDA kernels.  It
does not advance a generator; use `wok_rng_next_u64` for that.

**See also:** `WOK_SPLITMIX_GAMMA`, `wok_rng_next_u64`

---

### wok_rng_seed

```c
void wok_rng_seed(wok_rng *r, uint64_t seed);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Sets `r->state = seed`.

**Parameters:**
- `r` (`wok_rng *`) — Generator to seed; `NULL` is ignored.
- `seed` (`uint64_t`) — Initial state.

**Returns:** Nothing.

**Errors:** None.

**See also:** `wok_rng_next_u64`

---

### wok_rng_next_u64

```c
uint64_t wok_rng_next_u64(wok_rng *r);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Advances `r->state` by `WOK_SPLITMIX_GAMMA` and returns
`wok_splitmix_mix(r->state)`.

**Parameters:**
- `r` (`wok_rng *`) — Generator; must not be `NULL`.

**Returns:** The next 64-bit output.

**Errors:** `NULL` asserts in debug builds and returns `0` in release builds.

**Example:**

```c
wok_rng r;
wok_rng_seed(&r, 7);
uint64_t first = wok_rng_next_u64(&r);
WOK_ASSERT(first == wok_splitmix_mix(7 + WOK_SPLITMIX_GAMMA));
```

**See also:** `wok_rng_seed`, `wok_rng_uniform01`

---

### wok_rng_uniform01

```c
double wok_rng_uniform01(wok_rng *r);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Draws a `double` uniformly from `[0, 1)` using the top 53 bits
of one 64-bit output.

**Parameters:**
- `r` (`wok_rng *`) — Generator; must not be `NULL`.

**Returns:** A value in `[0, 1)`.  Never returns `1.0`.

**Errors:** Same as `wok_rng_next_u64`.

**See also:** `wok_rng_uniform01_f32`, `wok_rng_uniform_symmetric`

---

### wok_rng_uniform01_f32

```c
float wok_rng_uniform01_f32(wok_rng *r);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Draws a `float` uniformly from `[0, 1)` using the top 24 bits
of one 64-bit output.

**Parameters:**
- `r` (`wok_rng *`) — Generator; must not be `NULL`.

**Returns:** A value in `[0, 1)`.  Never returns `1.0f`.

**Errors:** Same as `wok_rng_next_u64`.

**See also:** `wok_rng_uniform01`

---

### wok_rng_uniform_symmetric

```c
double wok_rng_uniform_symmetric(wok_rng *r);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Returns `2 * wok_rng_uniform01(r) - 1`.

**Parameters:**
- `r` (`wok_rng *`) — Generator; must not be `NULL`.

**Returns:** A value in `[-1, 1)`.

**Errors:** Same as `wok_rng_next_u64`.

**See also:** `wok_rng_uniform01`

---

### wok_rng_derive

```c
uint64_t wok_rng_derive(uint64_t seed, uint64_t call_id, uint64_t tid);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Derives one independent-looking 64-bit value from a seed, a
call index, and a thread index.  The implementation is

```text
mix(seed + GAMMA * (call_id + 1)) XOR mix(tid + GAMMA)
```

followed by a final `mix`.  It is intended for per-call or per-thread streams
that must not share state.

**Parameters:**
- `seed` (`uint64_t`) — Base seed.
- `call_id` (`uint64_t`) — Call or iteration index.
- `tid` (`uint64_t`) — Thread index.

**Returns:** A 64-bit derived value.

**Errors:** None.

**Notes:** Distinct `(call_id, tid)` pairs are designed to produce distinct
streams, but this is a mixer, not a cryptographic hash.

**See also:** `wok_splitmix_mix`

---

### wok_file_append_line

```c
wok_status wok_file_append_line(const char *path, const char *line, size_t len);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Appends `line[0..len)` to `path`, adding a trailing `'\n'` when
the input does not already end with one.  The whole record is built in one
buffer and written with one `write` call, so appends from separate processes do
not interleave on local filesystems.

**Parameters:**
- `path` (`const char *`) — File to append to; must not be `NULL`.
- `line` (`const char *`) — Bytes to append; must not be `NULL`.
- `len` (`size_t`) — Number of bytes in `line`.

**Returns:** `WOK_OK` on success.

**Errors:**
- `WOK_ERR_INVALID` — `path` or `line` is `NULL`.
- `WOK_ERR_OVERFLOW` — `len + 1` overflows `size_t`.
- `WOK_ERR_OOM` — The temporary buffer cannot be allocated.
- `WOK_ERR_IO` — `open`, `write`, or `close` failed.

**Notes:** Opens with `O_WRONLY | O_CREAT | O_APPEND` and mode `0644`.  Retries
short writes and `EINTR`.  Atomicity is not guaranteed on NFS.  The function
does not call `fsync`.

**Example:**

```c
WOK_CHECK(wok_file_append_line("run.jsonl", "{\"step\":1}", 10));
```

**See also:** `wok_status`

---

### wok_backend

```c
typedef enum {
    WOK_BACKEND_CPU = 0,
    WOK_BACKEND_CUDA = 1
} wok_backend;
```

**Kind:** enum
**Header:** `wok/wokBasic.h`

**Description.** Execution backend for arenas and, later, tensors.

| Enumerator | Value | Meaning |
| :-- | :-: | :-- |
| `WOK_BACKEND_CPU` | 0 | Host memory. |
| `WOK_BACKEND_CUDA` | 1 | Device memory; available only with `WOK_WITH_CUDA`. |

**Notes:** A CPU-only build rejects `WOK_BACKEND_CUDA` with
`WOK_ERR_UNSUPPORTED`.  A `WOK_WITH_CUDA` build accepts it and allocates device
memory.

**See also:** `wok_runtime`, `wok_arena_init`

---

### wok_backend_request

```c
typedef enum {
    WOK_BACKEND_AUTO = 0,
    WOK_BACKEND_REQ_CPU,
    WOK_BACKEND_REQ_CUDA
} wok_backend_request;
```

**Kind:** enum
**Header:** `wok/wokBasic.h`

**Description.** Backend policy requested by the caller or environment.

| Enumerator | Value | Meaning |
| :-- | :-: | :-- |
| `WOK_BACKEND_AUTO` | 0 | Choose the best available backend. |
| `WOK_BACKEND_REQ_CPU` | 1 | Require CPU. |
| `WOK_BACKEND_REQ_CUDA` | 2 | Require CUDA. |

**Notes:** Resolution lives in `wok_runtime_resolve`.

**See also:** `wok_runtime`

---

### wok_runtime

```c
typedef struct {
    bool cuda_available;
    int cuda_device_count;
    wok_backend_request requested;
    wok_backend resolved;
    bool strict;
    bool deterministic;
    char project[32];
} wok_runtime;
```

**Kind:** struct
**Header:** `wok/wokBasic.h`

**Description.** Process-wide runtime descriptor.  It is a plain value type; the
process-wide copy is installed by `wok_runtime_init`.

| Field | Type | Meaning |
| :-- | :-- | :-- |
| `cuda_available` | `bool` | Whether a usable CUDA device was found. |
| `cuda_device_count` | `int` | Number of CUDA devices; `0` when unavailable. |
| `requested` | `wok_backend_request` | Backend policy that was requested. |
| `resolved` | `wok_backend` | Backend actually selected. |
| `strict` | `bool` | Whether an unavailable request is an error. |
| `deterministic` | `bool` | Whether deterministic algorithms are required. |
| `project[32]` | `char[32]` | Short project prefix used in diagnostics. |

**Notes:** `cuda_available` is true only when the build defines
`WOK_WITH_CUDA` and the probe found at least one device.  `requested` records
the effective environment request after project/global precedence.

**See also:** `wok_runtime_defaults`, `wok_runtime_resolve`, `wok_runtime_init`,
`wok_runtime_get`

---

### wok_runtime_defaults

```c
wok_runtime wok_runtime_defaults(void);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Returns a fully initialised CPU-only descriptor:
`cuda_available = false`, `cuda_device_count = 0`,
`requested = WOK_BACKEND_AUTO`, `resolved = WOK_BACKEND_CPU`,
`strict = false`, `deterministic = false`, and an empty `project`.

**Returns:** The descriptor by value.

**Errors:** None.

**See also:** `wok_runtime`

---

### wok_runtime_init

```c
wok_status wok_runtime_init(wok_runtime *rt, const char *project_prefix);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Reads `WOK_BACKEND`, `<PROJECT>_BACKEND`,
`WOK_STRICT_BACKEND`, and `WOK_DETERMINISTIC`, probes CUDA when the build
defines `WOK_WITH_CUDA`, resolves the runtime with `wok_runtime_resolve`, and
installs the result as the process-wide runtime.

**Parameters:**
- `rt` (`wok_runtime *`) — Destination; must not be `NULL`.
- `project_prefix` (`const char *`) — Uppercase project prefix used for
  `<PROJECT>_BACKEND`; `NULL` skips the project variable.

**Returns:** `WOK_OK` on success.

**Errors:** `WOK_ERR_INVALID` for a `NULL` destination, a malformed prefix, or
an unparsable environment value; `WOK_ERR_UNSUPPORTED` when a strict CUDA
request finds no device.  On failure `*rt` is unchanged.

**Notes:** Call once, before creating threads.  Later calls replace the
installed runtime.  A CUDA request without a device falls back to CPU with one
process-wide warning unless strict mode is on.

**See also:** `wok_runtime_resolve`, `wok_runtime_get`

---

### wok_runtime_inputs

```c
typedef struct {
    const char *wok_backend;
    const char *project_backend;
    const char *strict;
    const char *deterministic;
    bool cuda_compiled;
    int cuda_device_count;
} wok_runtime_inputs;
```

**Kind:** struct
**Header:** `wok/wokBasic.h`

**Description.** Environment strings and probe results consumed by
`wok_runtime_resolve`.  A `NULL` string means the variable is not set.
`cuda_compiled` reports whether the build defines `WOK_WITH_CUDA`, and
`cuda_device_count` is the device-probe count.

| Field | Type | Meaning |
| :-- | :-- | :-- |
| `wok_backend` | `const char *` | Value of `WOK_BACKEND`. |
| `project_backend` | `const char *` | Value of `<PROJECT>_BACKEND`. |
| `strict` | `const char *` | Value of `WOK_STRICT_BACKEND`. |
| `deterministic` | `const char *` | Value of `WOK_DETERMINISTIC`. |
| `cuda_compiled` | `bool` | Whether the build defines `WOK_WITH_CUDA`. |
| `cuda_device_count` | `int` | Number of devices reported by the probe. |

**Notes:** `wok_runtime_init` fills this struct from `getenv` and the probe;
tests can fill it directly to exercise resolution without touching the process
environment.

**See also:** `wok_runtime_resolve`

---

### wok_runtime_resolve

```c
wok_status wok_runtime_resolve(const wok_runtime_inputs *in,
                               const char *project,
                               wok_runtime *out);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Pure resolver.  Precedence is `project_backend`, then
`wok_backend`, then `WOK_BACKEND_AUTO`.  Backend values are `auto`, `cpu`, or
`cuda`, case-insensitive.  Flags accept `1`/`true` and `0`/`false`; an empty
string means false.

**Parameters:**
- `in` (`const wok_runtime_inputs *`) — Environment and probe inputs.
- `project` (`const char *`) — Uppercase `[A-Z0-9_]` prefix of 1..31 bytes, or
  `NULL` to skip the project variable.
- `out` (`wok_runtime *`) — Destination; must not be `NULL`.

**Returns:** `WOK_OK` on success.

**Errors:** `WOK_ERR_INVALID` for a `NULL` argument, a malformed prefix, or a
bad backend/flag value; `WOK_ERR_UNSUPPORTED` when strict mode requests CUDA
without a usable device.  On failure `*out` is unchanged.

**Notes:** `cuda_available` is true only when `cuda_compiled` is true and
`cuda_device_count > 0`.  Without strict mode an unavailable CUDA request
resolves to CPU; the fallback warning is emitted by `wok_runtime_init`, so this
function itself has no side effects.

**See also:** `wok_runtime_init`, `wok_runtime_inputs`

---

### wok_runtime_backend_for_op

```c
wok_backend wok_runtime_backend_for_op(const wok_runtime *rt,
                                       const char *op_name,
                                       wok_status *st_opt);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Returns the backend for one operation.  When
`WOK_OP_<OP>` is absent, returns `rt->resolved`; otherwise resolves the
override with the same grammar as the global backend variables.

**Parameters:**
- `rt` (`const wok_runtime *`) — Installed runtime; must not be `NULL`.
- `op_name` (`const char *`) — Lowercase operation name such as `matmul` or
  `add`; it is uppercased to form the variable name.
- `st_opt` (`wok_status *`) — Optional status output.

**Returns:** A usable backend.  On error the return value is CPU.

**Errors:** Reported through `st_opt` as `WOK_ERR_INVALID` for a `NULL` runtime,
a bad override value, or a bad operation name, or `WOK_ERR_UNSUPPORTED` when a
strict CUDA override has no device.  The return value is still a usable backend
(CPU on error).

**Notes:** An override only redirects work between already-resident backends;
a tensor whose bytes live elsewhere is rejected with `WOK_ERR_UNSUPPORTED`
rather than copied implicitly.  A non-strict `cuda` override without a device
resolves to CPU without changing the tensor's backend.

**See also:** `wok_runtime_init`

---

### wok_runtime_get

```c
const wok_runtime *wok_runtime_get(void);
```

**Kind:** function
**Header:** `wok/wokBasic.h`

**Description.** Returns a pointer to the installed runtime.  If
`wok_runtime_init` was never called, returns a pointer to a static CPU-only
fallback.

**Returns:** A non-`NULL` pointer that is never freed.  The caller must not
modify it.

**Errors:** Never fails.

**Notes:** Read-only after `wok_runtime_init`; safe to call from multiple
threads once initialisation is complete.

**See also:** `wok_runtime_init`
