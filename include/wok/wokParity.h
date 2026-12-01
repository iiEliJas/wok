#ifndef WOK_PARITY_H
#define WOK_PARITY_H

#include "wok/wokTensor.h"

#ifdef __cplusplus
extern "C" {
#endif

// NaN policy applied before any subtraction.  Naive |a-b| loops silently
// accept (NaN, NaN) because every comparison with NaN is false.
typedef enum {
    WOK_NAN_MATCH = 0, // NaN and NaN at the same index are equal (default).
    WOK_NAN_FAIL,      // Any NaN on either side is a mismatch.
    WOK_NAN_IGNORE     // An index with a NaN on either side is skipped.
} wok_nan_policy;

typedef struct {
    double atol;
    double rtol;
    wok_nan_policy nan;
} wok_tol;

// Sets atol/rtol and nan = WOK_NAN_MATCH.  Negative or NaN tolerances are not
// rejected here; wok_diff_compute and wok_diff_element return WOK_ERR_INVALID.
wok_tol wok_tol_make(double atol, double rtol);

// Named starting points.  Calibrate against your own sweeps; a loosened
// tolerance hides regressions as effectively as a broken comparator.
extern const wok_tol WOK_TOL_EXACT;           // Equality, no slack.
extern const wok_tol WOK_TOL_F32_ELEMENTWISE; // Single f32 op, short chains.
extern const wok_tol WOK_TOL_F32_GEMM;        // F32 matmul with K up to ~4096.
extern const wok_tol WOK_TOL_F32_MODEL;       // Multi-layer f32 model output.
extern const wok_tol WOK_TOL_BF16_GEMM;       // BF16 inputs, f32 accumulate.

// Table lookup by operation class and dtype.  Recognised op_class values are
// "exact", "elementwise", "gemm"/"matmul", and "model"; NULL or an unknown
// value selects a dtype-based default.  The returned value is a starting point,
// not a calibrated guarantee.
wok_tol wok_tol_for(const char *op_class, wok_dtype dt);

// Result of comparing one scalar pair.  abs_diff/rel_diff/excess are zero for
// NaN and infinite pairs except that a mismatch caused by NaN or Inf sets
// excess to infinity.  skipped is true only under WOK_NAN_IGNORE when either
// side is NaN.
typedef struct {
    bool match;
    bool skipped;
    bool nan_a;
    bool nan_b;
    bool inf_a;
    bool inf_b;
    double abs_diff;
    double rel_diff;
    double excess;
} wok_element_diff;

// Pure per-element classifier.  The bound is atol + rtol * max(|a|, |b|);
// excess is abs_diff divided by that bound.  The function never subtracts a
// NaN and never divides by zero.
wok_status wok_diff_element(double a, double b, wok_tol tol, wok_element_diff *out);

// Aggregate report.  n is the number of element positions visited (the tensor
// numel), including skipped positions.  max_abs and max_rel cover finite,
// non-skipped pairs only; Inf never enters either.  worst_index is the position
// with the largest normalized excess, with ties resolved in favour of the
// earlier index.
typedef struct {
    size_t n;
    size_t num_mismatch;
    size_t num_skipped;
    size_t num_nan_a;
    size_t num_nan_b;
    size_t num_inf_a;
    size_t num_inf_b;
    double max_abs;
    double max_rel;
    size_t worst_index;
    double worst_a;
    double worst_b;
    double worst_excess;
} wok_diff;

// Compares two host tensors.  Shapes and dtypes must match.  The backend must be
// WOK_BACKEND_CPU; CUDA tensors return WOK_ERR_UNSUPPORTED and are never
// dereferenced.  A pair of zero-numel descriptors is accepted as an empty
// comparison, although wok_tensor_create rejects zero dimensions.
//
// The scan is exhaustive: there is no early exit, so counts and worst_* are
// deterministic.  *out is zeroed before validation and on every failure.
wok_status wok_diff_compute(const wok_tensor *a, const wok_tensor *b, wok_tol tol, wok_diff *out);

// Convenience wrapper: returns true only when the comparison succeeded and
// num_mismatch is zero.  When out_opt is not NULL it receives the full report
// even on a mismatch.
bool wok_check_close(const wok_tensor *a, const wok_tensor *b, wok_tol tol, wok_diff *out_opt);

// Formats a one-line report into buf.  The result is always NUL-terminated.
// label may be NULL.  Returns WOK_ERR_INVALID for a NULL buffer, a NULL diff,
// or cap == 0, and WOK_ERR_RANGE when the output was truncated.
wok_status wok_diff_format(const wok_diff *d, const char *label, char *buf, size_t cap);

// Golden file v1: magic "WOKG", version 1, dtype tag, ndim, reserved, u64
// dims, then the raw row-major payload.  See docs/GOLDEN_FORMAT.md.
//
// The loader rejects a wrong magic/version/dtype/rank, zero dimensions, a
// truncated or oversized file, and any size overflow.  On failure *out is
// zeroed and the arena is restored to its entry mark.
wok_status wok_golden_load(wok_tensor *out, wok_arena *a, const char *path);
wok_status wok_golden_save(const wok_tensor *t, const char *path);

// Legacy fast_BLT format: u32 ndim, u32 dims[ndim], f32 payload.  Loaded as
// WOK_DTYPE_F32.  Same failure guarantees as wok_golden_load.
wok_status wok_golden_load_legacy_f32(wok_tensor *out, wok_arena *a, const char *path);

#ifdef __cplusplus
}
#endif

#endif // WOK_PARITY_H
