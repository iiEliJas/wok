#ifndef WOK_BASIC_H
#define WOK_BASIC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "wok/wokVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

/* CUDA's host/device annotation; expands to nothing under plain GCC. */
#if defined(__CUDACC__)
#  define WOK_HD __host__ __device__
#else
#  define WOK_HD
#endif

/* ------------------------------------------------------------------------- */
/* A. Status & diagnostics                                                   */
/* ------------------------------------------------------------------------- */

/*
 * Numeric values are frozen: they may be logged and serialized.  Never
 * renumber or insert values in the middle of this enum.
 */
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

/* Returns a static string.  Never NULL; "unknown" for out-of-range values. */
const char *wok_status_str(wok_status s);

/* ------------------------------------------------------------------------- */
/* B. Assertions & propagation macros                                        */
/* ------------------------------------------------------------------------- */

/*
 * Assertion hook.  The default handler prints a diagnostic and terminates the
 * process through wok_fatal_impl().  A custom handler may return; it is
 * intended for tests that want to observe a failed assertion without dying.
 * Passing NULL restores the default handler.  Returns the previous handler.
 *
 * This is the only mutable global in wokBasic and is not thread-safe.
 */
typedef void (*wok_assert_handler)(const char *file, int line,
                                   const char *expr, const char *msg);

wok_assert_handler wok_set_assert_handler(wok_assert_handler h);

/* Reports a failed assertion to the active handler. */
void wok_assert_fail(const char *file, int line, const char *expr,
                     const char *msg);

/* The only function in the library that terminates the process. */
#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 3, 4)))
#endif
void wok_fatal_impl(const char *file, int line, const char *fmt, ...);

#ifdef WOK_DEBUG
#  define WOK_ASSERT(cond)                                                   \
    do {                                                                     \
        if (!(cond)) {                                                       \
            wok_assert_fail(__FILE__, __LINE__, #cond, NULL);                \
        }                                                                    \
    } while (0)
#  define WOK_ASSERT_MSG(cond, msg)                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            wok_assert_fail(__FILE__, __LINE__, #cond, (msg));               \
        }                                                                    \
    } while (0)
#else
#  define WOK_ASSERT(cond) ((void)0)
#  define WOK_ASSERT_MSG(cond, msg) ((void)0)
#endif

/* Evaluates expr exactly once and returns it from the enclosing function. */
#define WOK_CHECK(expr)                                                      \
    do {                                                                     \
        wok_status wok_check_status_ = (expr);                               \
        if (wok_check_status_ != WOK_OK) {                                   \
            return wok_check_status_;                                        \
        }                                                                    \
    } while (0)

/* Returns the given status from the enclosing function when cond is false. */
#define WOK_REQUIRE(cond, status)                                            \
    do {                                                                     \
        if (!(cond)) {                                                       \
            return (status);                                                 \
        }                                                                    \
    } while (0)

/* Tests and tools only: print a fatal diagnostic and terminate. */
#define WOK_FATAL(msg) wok_fatal_impl(__FILE__, __LINE__, "%s", (msg))
#define WOK_FATALF(...) wok_fatal_impl(__FILE__, __LINE__, __VA_ARGS__)

/* ------------------------------------------------------------------------- */
/* C. Alignment, bit and overflow helpers                                    */
/* ------------------------------------------------------------------------- */

/* x must be unsigned.  Evaluates x twice; WOK_IS_POW2(0) is false. */
#define WOK_IS_POW2(x) ((x) != 0 && (((x) & ((x) - 1)) == 0))

/* Unchecked alignment.  a must be a power of two.  May wrap near SIZE_MAX. */
#define WOK_ALIGN_UP(x, a)                                                   \
    (((x) + (size_t)(a) - 1u) & ~((size_t)(a) - 1u))

#define WOK_DEFAULT_ALIGN ((size_t)64)

/* Checked size arithmetic.  *out is written only on success. */
static inline bool wok_mul_size(size_t a, size_t b, size_t *out) {
    if (a != 0 && b > SIZE_MAX / a) {
        return false;
    }
    *out = a * b;
    return true;
}

static inline bool wok_add_size(size_t a, size_t b, size_t *out) {
    if (b > SIZE_MAX - a) {
        return false;
    }
    *out = a + b;
    return true;
}

static inline bool wok_align_up_checked(size_t x, size_t a, size_t *out) {
    size_t sum;
    if (a == 0 || !WOK_IS_POW2(a)) {
        return false;
    }
    if (!wok_add_size(x, a - 1u, &sum)) {
        return false;
    }
    *out = sum & ~(a - 1u);
    return true;
}

/* ------------------------------------------------------------------------- */
/* D. Numeric helper shared by wokTest and wokParity                         */
/* ------------------------------------------------------------------------- */

/*
 * |a - b| <= atol + rtol * max(|a|, |b|).
 * Both NaN -> false.  Equal infinities -> true.  Inf vs finite -> false.
 */
static inline bool wok_close_f64(double a, double b, double atol, double rtol) {
    double diff;
    double scale;
    if (a != a || b != b) {
        return false;
    }
    if (a == b) {
        return true;
    }
    if (a - a != 0.0 || b - b != 0.0) {
        /* One or both are infinite, and they are not equal. */
        return false;
    }
    diff = (a > b) ? (a - b) : (b - a);
    scale = (a > 0.0 ? a : -a);
    if (b > scale) {
        scale = b;
    } else if (-b > scale) {
        scale = -b;
    }
    return diff <= atol + rtol * scale;
}

/* ------------------------------------------------------------------------- */
/* E. Timer (Linux, CLOCK_MONOTONIC)                                         */
/* ------------------------------------------------------------------------- */

typedef struct {
    uint64_t start_ns;
} wok_timer;

uint64_t wok_now_ns(void);
void wok_timer_start(wok_timer *t);
uint64_t wok_timer_elapsed_ns(const wok_timer *t);
double wok_ns_to_sec(uint64_t ns);

/* ------------------------------------------------------------------------- */
/* F. SplitMix64                                                             */
/* ------------------------------------------------------------------------- */

typedef struct {
    uint64_t state;
} wok_rng;

#define WOK_SPLITMIX_GAMMA 0x9E3779B97F4A7C15ull

/* SplitMix64 finalizer.  Integer-only and usable from CUDA kernels. */
WOK_HD static inline uint64_t wok_splitmix_mix(uint64_t z) {
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

void wok_rng_seed(wok_rng *r, uint64_t seed);
uint64_t wok_rng_next_u64(wok_rng *r);
double wok_rng_uniform01(wok_rng *r);
float wok_rng_uniform01_f32(wok_rng *r);
double wok_rng_uniform_symmetric(wok_rng *r);
uint64_t wok_rng_derive(uint64_t seed, uint64_t call_id, uint64_t tid);

/* ------------------------------------------------------------------------- */
/* G. File append (JSONL support)                                            */
/* ------------------------------------------------------------------------- */

/*
 * Appends line[0..len) plus a trailing newline when one is missing.
 * Uses O_APPEND and a single write for the whole buffer, so appends from
 * separate processes do not interleave on local filesystems.  Atomicity is
 * not guaranteed on NFS.  Does not fsync.  Returns WOK_ERR_IO on failure.
 */
wok_status wok_file_append_line(const char *path, const char *line, size_t len);

/* ------------------------------------------------------------------------- */
/* H. Runtime and backend selection                                          */
/* ------------------------------------------------------------------------- */

typedef enum {
    WOK_BACKEND_CPU = 0,
    WOK_BACKEND_CUDA = 1
} wok_backend;

typedef enum {
    WOK_BACKEND_AUTO = 0,
    WOK_BACKEND_REQ_CPU,
    WOK_BACKEND_REQ_CUDA
} wok_backend_request;

typedef struct {
    bool cuda_available;
    int cuda_device_count;
    wok_backend_request requested;
    wok_backend resolved;
    bool strict;
    bool deterministic;
    char project[32];
} wok_runtime;

/*
 * Environment strings used to resolve the runtime.  A NULL/absent value means
 * "not set".  wok_runtime_init fills this from getenv and a device probe; the
 * pure resolver takes it directly so it can be tested without touching the
 * process environment.
 */
typedef struct {
    const char *wok_backend;       // WOK_BACKEND
    const char *project_backend;   // <PROJECT>_BACKEND
    const char *strict;            // WOK_STRICT_BACKEND
    const char *deterministic;     // WOK_DETERMINISTIC
    bool cuda_compiled;            // WOK_WITH_CUDA at build time
    int cuda_device_count;         // from the device probe
} wok_runtime_inputs;

wok_runtime wok_runtime_defaults(void);

/*
 * Pure resolver.  Precedence is project_backend, then wok_backend, then AUTO.
 * Values are auto|cpu|cuda, case-insensitive; anything else is
 * WOK_ERR_INVALID.  project is NULL to skip the project step, otherwise it
 * must be uppercase [A-Z0-9_], 1..31 bytes.  A CUDA request without a usable
 * device resolves to CPU unless strict is set, in which case the result is
 * WOK_ERR_UNSUPPORTED.  On failure *out is unchanged.
 */
wok_status wok_runtime_resolve(const wok_runtime_inputs *in, const char *project, wok_runtime *out);

/*
 * Fills *rt, probes CUDA when compiled in, and installs the process-wide
 * runtime.  Calling it again replaces the installed runtime; it is safe but
 * not additive.  An invalid project prefix returns WOK_ERR_INVALID and leaves
 * *rt unchanged.
 */
wok_status wok_runtime_init(wok_runtime *rt, const char *project_prefix);
const wok_runtime *wok_runtime_get(void);

/*
 * Backend for one operation.  Reads WOK_OP_<OP> (op_name uppercased).  When
 * the variable is absent, returns rt->resolved.  *st_opt, when non-NULL,
 * receives WOK_OK, WOK_ERR_INVALID for a bad override value or op name, or
 * WOK_ERR_UNSUPPORTED when a strict CUDA request has no device.  The return
 * value is still a usable backend (CPU on error) so callers never branch on an
 * uninitialised enum.
 */
wok_backend wok_runtime_backend_for_op(const wok_runtime *rt, const char *op_name, wok_status *st_opt);

#ifdef __cplusplus
}
#endif

#endif /* WOK_BASIC_H */
