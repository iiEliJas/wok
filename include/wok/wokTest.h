#ifndef WOK_TEST_H
#define WOK_TEST_H

/*
 * wokTest — a deliberately small test framework.
 *
 * Suites are explicit tables; there is no auto-registration.  Test functions
 * return wok_test_result and use the WOK_TEST_* macros, which print a
 * diagnostic and return WOK_TEST_FAIL on the spot.
 *
 * This is the only public header allowed to include <stdio.h>.
 */

#include "wok/wokBasic.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { WOK_TEST_PASS = 0, WOK_TEST_FAIL = 1, WOK_TEST_SKIP = 2 } wok_test_result;

typedef wok_test_result (*wok_test_fn)(void);

typedef struct {
    const char *name;
    wok_test_fn fn;
} wok_test_case;

typedef struct {
    const char *suite;
    const wok_test_case *cases;
    size_t count;
} wok_test_suite;

typedef struct {
    size_t passed;
    size_t failed;
    size_t skipped;
} wok_test_stats;

#define WOK_TEST_CASE(fn) {#fn, fn}

#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 4, 5)))
#endif
static inline void wok_test_print_failure(const char *file, int line, const char *macro, const char *fmt, ...) {
    va_list ap;
    fprintf(stderr, "%s:%d: %s: ", file, line, macro);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}

#define WOK_TEST_ASSERT(cond)                                                                                          \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            wok_test_print_failure(__FILE__, __LINE__, "WOK_TEST_ASSERT", "%s", #cond);                                \
            return WOK_TEST_FAIL;                                                                                      \
        }                                                                                                              \
    } while (0)

#define WOK_TEST_ASSERT_STATUS(expr, expected)                                                                         \
    do {                                                                                                               \
        wok_status wok_test_actual_ = (expr);                                                                          \
        wok_status wok_test_expected_ = (expected);                                                                    \
        if (wok_test_actual_ != wok_test_expected_) {                                                                  \
            wok_test_print_failure(__FILE__, __LINE__, "WOK_TEST_ASSERT_STATUS", "got %s, expected %s",                \
                                   wok_status_str(wok_test_actual_), wok_status_str(wok_test_expected_));              \
            return WOK_TEST_FAIL;                                                                                      \
        }                                                                                                              \
    } while (0)

#define WOK_TEST_ASSERT_OK(expr) WOK_TEST_ASSERT_STATUS((expr), WOK_OK)

#define WOK_TEST_ASSERT_EQ_U64(a, b)                                                                                   \
    do {                                                                                                               \
        uint64_t wok_test_a_ = (uint64_t)(a);                                                                          \
        uint64_t wok_test_b_ = (uint64_t)(b);                                                                          \
        if (wok_test_a_ != wok_test_b_) {                                                                              \
            wok_test_print_failure(__FILE__, __LINE__, "WOK_TEST_ASSERT_EQ_U64", "%llu != %llu",                       \
                                   (unsigned long long)wok_test_a_, (unsigned long long)wok_test_b_);                  \
            return WOK_TEST_FAIL;                                                                                      \
        }                                                                                                              \
    } while (0)

#define WOK_TEST_ASSERT_EQ_I64(a, b)                                                                                   \
    do {                                                                                                               \
        int64_t wok_test_a_ = (int64_t)(a);                                                                            \
        int64_t wok_test_b_ = (int64_t)(b);                                                                            \
        if (wok_test_a_ != wok_test_b_) {                                                                              \
            wok_test_print_failure(__FILE__, __LINE__, "WOK_TEST_ASSERT_EQ_I64", "%lld != %lld",                       \
                                   (long long)wok_test_a_, (long long)wok_test_b_);                                    \
            return WOK_TEST_FAIL;                                                                                      \
        }                                                                                                              \
    } while (0)

#define WOK_TEST_ASSERT_PTR_ALIGNED(p, a)                                                                              \
    do {                                                                                                               \
        const void *wok_test_ptr_ = (const void *)(p);                                                                 \
        size_t wok_test_align_ = (size_t)(a);                                                                          \
        if (wok_test_align_ == 0 || ((uintptr_t)wok_test_ptr_ % wok_test_align_) != 0) {                               \
            wok_test_print_failure(__FILE__, __LINE__, "WOK_TEST_ASSERT_PTR_ALIGNED", "%p is not aligned to %llu",     \
                                   wok_test_ptr_, (unsigned long long)wok_test_align_);                                \
            return WOK_TEST_FAIL;                                                                                      \
        }                                                                                                              \
    } while (0)

#define WOK_TEST_ASSERT_CLOSE(a, b, atol, rtol)                                                                        \
    do {                                                                                                               \
        double wok_test_a_ = (double)(a);                                                                              \
        double wok_test_b_ = (double)(b);                                                                              \
        double wok_test_atol_ = (double)(atol);                                                                        \
        double wok_test_rtol_ = (double)(rtol);                                                                        \
        if (!wok_close_f64(wok_test_a_, wok_test_b_, wok_test_atol_, wok_test_rtol_)) {                                \
            wok_test_print_failure(__FILE__, __LINE__, "WOK_TEST_ASSERT_CLOSE", "%.17g !~ %.17g (atol=%g rtol=%g)",    \
                                   wok_test_a_, wok_test_b_, wok_test_atol_, wok_test_rtol_);                          \
            return WOK_TEST_FAIL;                                                                                      \
        }                                                                                                              \
    } while (0)

#define WOK_TEST_SKIP(reason)                                                                                          \
    do {                                                                                                               \
        printf("  skip: %s\n", (reason));                                                                              \
        return WOK_TEST_SKIP;                                                                                          \
    } while (0)

#define WOK_TEST_SKIP_IF_NO_CUDA()                                                                                     \
    do {                                                                                                               \
        if (!wok_runtime_get()->cuda_available) {                                                                      \
            WOK_TEST_SKIP("no CUDA device");                                                                           \
        }                                                                                                              \
    } while (0)

// Tensor-aware assertions are opt-in.  Define WOK_TEST_WITH_PARITY before
// including this header; the macro then pulls in wokParity.h.
#ifdef WOK_TEST_WITH_PARITY
#include "wok/wokParity.h"
#define WOK_TEST_ASSERT_TENSOR_CLOSE(a, b, tol)                                                                        \
    do {                                                                                                               \
        wok_diff wok_test_diff_;                                                                                       \
        if (!wok_check_close((a), (b), (tol), &wok_test_diff_)) {                                                      \
            char wok_test_detail_[512];                                                                                \
            if (wok_diff_format(&wok_test_diff_, "tensor", wok_test_detail_, sizeof wok_test_detail_) != WOK_OK) {     \
                wok_test_detail_[0] = '\0';                                                                            \
            }                                                                                                          \
            wok_test_print_failure(__FILE__, __LINE__, "WOK_TEST_ASSERT_TENSOR_CLOSE", "%s", wok_test_detail_);        \
            return WOK_TEST_FAIL;                                                                                      \
        }                                                                                                              \
    } while (0)
#endif

static inline wok_test_stats wok_test_run_suite(const wok_test_suite *suite, const char *case_filter) {
    wok_test_stats stats;
    size_t i;
    stats.passed = 0;
    stats.failed = 0;
    stats.skipped = 0;
    if (suite == NULL) {
        return stats;
    }
    for (i = 0; i < suite->count; ++i) {
        const wok_test_case *test_case = &suite->cases[i];
        wok_test_result result;
        if (case_filter != NULL && strcmp(case_filter, test_case->name) != 0) {
            continue;
        }
        result = test_case->fn();
        switch (result) {
        case WOK_TEST_PASS:
            ++stats.passed;
            printf("[PASS] %s.%s\n", suite->suite, test_case->name);
            break;
        case WOK_TEST_FAIL:
            ++stats.failed;
            printf("[FAIL] %s.%s\n", suite->suite, test_case->name);
            break;
        case WOK_TEST_SKIP:
            ++stats.skipped;
            printf("[SKIP] %s.%s\n", suite->suite, test_case->name);
            break;
        default:
            ++stats.failed;
            printf("[FAIL] %s.%s (invalid result %d)\n", suite->suite, test_case->name, (int)result);
            break;
        }
    }
    printf("== %s: %llu passed, %llu failed, %llu skipped\n", suite->suite, (unsigned long long)stats.passed,
           (unsigned long long)stats.failed, (unsigned long long)stats.skipped);
    return stats;
}

static inline int wok_test_exit_code(const wok_test_stats *total) {
    if (total == NULL) {
        return 0;
    }
    if (total->failed != 0) {
        return 1;
    }
    if (total->passed != 0) {
        return 0;
    }
    if (total->skipped != 0) {
        return 77;
    }
    return 0;
}

#ifdef __cplusplus
}
#endif

#endif /* WOK_TEST_H */
