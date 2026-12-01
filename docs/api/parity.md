# wokParity

One comparator for tensor results: a combined `atol + rtol` bound, explicit
NaN/Inf handling, shape and dtype validation, a worst-element report, named
tolerance starting points, and a typed golden-file format.  `wokParity` depends
on `wokTensor` and reads every dtype through the dtype layer into `double`.

## Module

- **Header:** `wok/wokParity.h`
- **Since:** `0.1.0`
- **Depends on:** `wokBasic`, `wokDtype`, `wokTensor`
- **Source:** `src/parity/compare.c`, `src/parity/golden.c`

## Symbol index

| Symbol | Kind | Summary |
| :-- | :-- | :-- |
| `wok_nan_policy` | enum | NaN handling before comparison. |
| `wok_tol` | struct | Absolute tolerance, relative tolerance, NaN policy. |
| `wok_tol_make` | function | Build a tolerance with the default NaN policy. |
| `WOK_TOL_EXACT` | constant | Zero tolerance. |
| `WOK_TOL_F32_ELEMENTWISE` | constant | Starting point for short f32 chains. |
| `WOK_TOL_F32_GEMM` | constant | Starting point for f32 matmul. |
| `WOK_TOL_F32_MODEL` | constant | Starting point for multi-layer f32 output. |
| `WOK_TOL_BF16_GEMM` | constant | Starting point for BF16 inputs with f32 accumulation. |
| `wok_tol_for` | function | Table lookup by operation class and dtype. |
| `wok_element_diff` | struct | Result of classifying one scalar pair. |
| `wok_diff_element` | function | Pure per-element classifier. |
| `wok_diff` | struct | Aggregate comparison report. |
| `wok_diff_compute` | function | Compare two host tensors exhaustively. |
| `wok_check_close` | function | Boolean wrapper around `wok_diff_compute`. |
| `wok_diff_format` | function | Format a report into a caller buffer. |
| `wok_golden_load` | function | Load a v1 golden into an arena. |
| `wok_golden_save` | function | Save a tensor as a v1 golden. |
| `wok_golden_load_legacy_f32` | function | Load the legacy `fast_BLT` F32 format. |

## Symbols

### wok_nan_policy

```c
typedef enum {
    WOK_NAN_MATCH = 0,
    WOK_NAN_FAIL,
    WOK_NAN_IGNORE
} wok_nan_policy;
```

**Kind:** enum
**Header:** `wok/wokParity.h`

**Description.** Selects what happens when one or both elements are NaN.  The
policy is applied before any subtraction, because `|NaN - NaN| > tol` is false
and a naive loop silently accepts NaNs.

| Enumerator | Meaning |
| :-- | :-- |
| `WOK_NAN_MATCH` | NaN at the same index on both sides matches.  A single NaN is a mismatch.  This is the default. |
| `WOK_NAN_FAIL` | Any NaN on either side is a mismatch. |
| `WOK_NAN_IGNORE` | An index with a NaN on either side is skipped and counted in `num_skipped`. |

**See also:** `wok_tol`, `wok_diff_compute`

---

### wok_tol

```c
typedef struct {
    double atol;
    double rtol;
    wok_nan_policy nan;
} wok_tol;
```

**Kind:** struct
**Header:** `wok/wokParity.h`

**Description.** Tolerance for the finite comparison
`|a - b| <= atol + rtol * max(|a|, |b|)`.

| Field | Type | Meaning |
| :-- | :-- | :-- |
| `atol` | `double` | Absolute floor; must be non-negative and not NaN. |
| `rtol` | `double` | Relative scale; must be non-negative and not NaN. |
| `nan` | `wok_nan_policy` | NaN handling. |

**Notes:** The struct is a value type.  `wok_tol_make` sets `nan` to
`WOK_NAN_MATCH`; assign the field directly for another policy.

**See also:** `wok_tol_make`, `wok_tol_for`

---

### wok_tol_make

```c
wok_tol wok_tol_make(double atol, double rtol);
```

**Kind:** function
**Header:** `wok/wokParity.h`

**Description.** Constructs a tolerance with `nan = WOK_NAN_MATCH`.

**Parameters:**
- `atol` (`double`) — Absolute floor.
- `rtol` (`double`) — Relative scale.

**Returns:** A fully initialized `wok_tol`.

**Notes:** The constructor does not validate.  Negative or NaN values are
rejected later by `wok_diff_element` and `wok_diff_compute` with
`WOK_ERR_INVALID`.

**See also:** `WOK_TOL_EXACT`, `wok_tol_for`

---

### WOK_TOL_EXACT

```c
extern const wok_tol WOK_TOL_EXACT;
```

**Kind:** constant
**Header:** `wok/wokParity.h`

**Description.** `{0, 0, WOK_NAN_MATCH}`.  Values must be bit-identical for
finite numbers, +0 and -0 compare equal, equal infinities match, and equal NaNs
match under the default policy.

**Notes:** Used by golden round-trips and integer comparisons.  Do not use it
for a kernel that legitimately reorders floating-point additions.

**See also:** `WOK_TOL_F32_ELEMENTWISE`

---

### WOK_TOL_F32_ELEMENTWISE

```c
extern const wok_tol WOK_TOL_F32_ELEMENTWISE;
```

**Kind:** constant
**Header:** `wok/wokParity.h`

**Description.** `{1e-6, 1e-6, WOK_NAN_MATCH}`.  A starting point for one f32
add/mul or a short element-wise chain, where a few ULPs of drift are expected.

**Notes:** Calibrate against the actual operation; a looser value hides
regressions as effectively as a broken comparator.

**See also:** `WOK_TOL_F32_GEMM`

---

### WOK_TOL_F32_GEMM

```c
extern const wok_tol WOK_TOL_F32_GEMM;
```

**Kind:** constant
**Header:** `wok/wokParity.h`

**Description.** `{1e-5, 1e-4, WOK_NAN_MATCH}`.  A starting point for f32
matrix multiplication with K up to a few thousand.  The absolute floor matters
when the output is near zero; the relative term covers accumulation order.

**See also:** `WOK_TOL_F32_MODEL`, `wok_matmul`

---

### WOK_TOL_F32_MODEL

```c
extern const wok_tol WOK_TOL_F32_MODEL;
```

**Kind:** constant
**Header:** `wok/wokParity.h`

**Description.** `{1e-3, 1e-3, WOK_NAN_MATCH}`.  A starting point for
multi-layer f32 output, where each layer compounds a little error.

**See also:** `WOK_TOL_F32_GEMM`

---

### WOK_TOL_BF16_GEMM

```c
extern const wok_tol WOK_TOL_BF16_GEMM;
```

**Kind:** constant
**Header:** `wok/wokParity.h`

**Description.** `{1e-3, 2e-2, WOK_NAN_MATCH}`.  BF16 has an 8-bit significand,
so its relative epsilon is about `2^-8`; a GEMM over K terms needs a far looser
relative bound than f32.

**Notes:** Treat this as the beginning of a sweep.  The right value depends on
K, the input distribution, and whether accumulation is f32 or BF16.

**See also:** `wok_tol_for`

---

### wok_tol_for

```c
wok_tol wok_tol_for(const char *op_class, wok_dtype dt);
```

**Kind:** function
**Header:** `wok/wokParity.h`

**Description.** Returns a named starting point by operation class and dtype.

**Parameters:**
- `op_class` (`const char *`) — `"exact"`, `"elementwise"`, `"gemm"`,
  `"matmul"`, `"model"`, `NULL`, or an unknown string.
- `dt` (`wok_dtype`) — Dtype of the values being compared.

**Returns:** A `wok_tol` value.

**Notes:** `"gemm"` and `"matmul"` select `WOK_TOL_BF16_GEMM` for BF16 and
`WOK_TOL_F32_GEMM` otherwise.  With a `NULL` or unknown class, integers and BOOL
select `WOK_TOL_EXACT`, BF16 selects `WOK_TOL_BF16_GEMM`, F16 selects
`WOK_TOL_F32_MODEL`, FP8 selects `{1e-2, 1e-1}`, and other floating types select
`WOK_TOL_F32_ELEMENTWISE`.

**See also:** `wok_tol_make`

---

### wok_element_diff

```c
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
```

**Kind:** struct
**Header:** `wok/wokParity.h`

**Description.** Classifies one scalar pair.

| Field | Type | Meaning |
| :-- | :-- | :-- |
| `match` | `bool` | Whether the pair satisfies the policy and bound. |
| `skipped` | `bool` | True only under `WOK_NAN_IGNORE` when either side is NaN. |
| `nan_a`, `nan_b` | `bool` | Whether each side is NaN. |
| `inf_a`, `inf_b` | `bool` | Whether each side is infinite. |
| `abs_diff` | `double` | `|a - b|` for finite pairs; zero for NaN/Inf pairs. |
| `rel_diff` | `double` | `abs_diff / max(|a|, |b|)`, or zero when both are zero. |
| `excess` | `double` | Normalized excess `abs_diff / (atol + rtol*max(|a|,|b|))`; infinity for a NaN/Inf mismatch. |

**Notes:** `excess` is the ranking key for `wok_diff.worst_index`.  A matched
pair has excess at most one.

**See also:** `wok_diff_element`, `wok_diff`

---

### wok_diff_element

```c
wok_status wok_diff_element(double a, double b, wok_tol tol, wok_element_diff *out);
```

**Kind:** function
**Header:** `wok/wokParity.h`

**Description.** Pure classifier for one pair.  NaN is classified before any
subtraction, and infinities are classified before the finite bound, so
`Inf - Inf` never becomes a NaN comparison.

**Parameters:**
- `a` (`double`) — Left value.
- `b` (`double`) — Right value.
- `tol` (`wok_tol`) — Tolerance and NaN policy.
- `out` (`wok_element_diff *`) — Destination; must not be `NULL`.

**Returns:** `WOK_OK` with `*out` filled.

**Errors:** `WOK_ERR_INVALID` for a `NULL` output, a negative/NaN tolerance, or
an unknown NaN policy.  `*out` is zeroed before validation.

**Notes:** For two finite values the match uses `wok_close_f64`.  When the
bound is zero, equal values have excess zero and unequal values have infinite
excess; there is no division by zero.  `rel_diff` divides by `max(|a|, |b|)` and
is zero when both values are zero.

**See also:** `wok_diff_compute`, `wok_close_f64`

---

### wok_diff

```c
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
```

**Kind:** struct
**Header:** `wok/wokParity.h`

**Description.** Aggregate report for a tensor comparison.

| Field | Type | Meaning |
| :-- | :-- | :-- |
| `n` | `size_t` | Element positions visited (the tensor numel), including skipped ones. |
| `num_mismatch` | `size_t` | Positions that violated the policy or bound. |
| `num_skipped` | `size_t` | Positions skipped by `WOK_NAN_IGNORE`. |
| `num_nan_a`, `num_nan_b` | `size_t` | NaN counts in each tensor. |
| `num_inf_a`, `num_inf_b` | `size_t` | Infinity counts in each tensor. |
| `max_abs` | `double` | Largest absolute difference over finite, non-skipped pairs. |
| `max_rel` | `double` | Largest relative difference over finite, non-skipped pairs. |
| `worst_index` | `size_t` | Position with the largest normalized excess; first wins on ties. |
| `worst_a`, `worst_b` | `double` | Values at `worst_index`. |
| `worst_excess` | `double` | Normalized excess at `worst_index`. |

**Notes:** Infinities never enter `max_abs` or `max_rel`.  The scan is
exhaustive, so the report is deterministic.  For an `n == 0` comparison the
counts and maxima are zero and `worst_index` is zero.

**See also:** `wok_diff_compute`, `wok_diff_format`

---

### wok_diff_compute

```c
wok_status wok_diff_compute(const wok_tensor *a, const wok_tensor *b, wok_tol tol, wok_diff *out);
```

**Kind:** function
**Header:** `wok/wokParity.h`

**Description.** Compares two host tensors element by element and fills a
report.  Every dtype is read through `wokDtype` and converted to `double`.

**Parameters:**
- `a` (`const wok_tensor *`) — Left tensor.
- `b` (`const wok_tensor *`) — Right tensor.
- `tol` (`wok_tol`) — Tolerance and NaN policy.
- `out` (`wok_diff *`) — Destination; must not be `NULL`.

**Returns:** `WOK_OK` with the full report.

**Errors:** `WOK_ERR_MISMATCH` for different shapes or dtypes.
`WOK_ERR_UNSUPPORTED` when either tensor is CUDA-resident; the data pointer is
not dereferenced.  `WOK_ERR_INVALID` for a `NULL` argument, an invalid
descriptor, a non-CPU backend value, or an invalid tolerance.  `*out` is zeroed
before validation and on failure.

**Notes:** A pair of zero-numel descriptors is accepted as an empty comparison,
although `wok_tensor_create` rejects zero dimensions.  Download CUDA tensors
with `wok_tensor_to_host` into a scratch arena before comparing.  There is no
early exit, so the report is reproducible.

**See also:** `wok_check_close`, `wok_tensor_to_host`

---

### wok_check_close

```c
bool wok_check_close(const wok_tensor *a, const wok_tensor *b, wok_tol tol, wok_diff *out_opt);
```

**Kind:** function
**Header:** `wok/wokParity.h`

**Description.** Boolean convenience wrapper.  Returns true only when the
comparison succeeded and `num_mismatch` is zero.

**Parameters:**
- `a` (`const wok_tensor *`) — Left tensor.
- `b` (`const wok_tensor *`) — Right tensor.
- `tol` (`wok_tol`) — Tolerance and NaN policy.
- `out_opt` (`wok_diff *`) — Optional report destination; may be `NULL`.

**Returns:** `true` on a successful comparison with no mismatches; `false` on a
mismatch or any error.

**Notes:** When `out_opt` is not `NULL` it receives the full report even when
the return value is false.

**See also:** `wok_diff_compute`

---

### wok_diff_format

```c
wok_status wok_diff_format(const wok_diff *d, const char *label, char *buf, size_t cap);
```

**Kind:** function
**Header:** `wok/wokParity.h`

**Description.** Formats a one-line report containing counts, maxima, and the
worst index with both values.  The result is always NUL-terminated.

**Parameters:**
- `d` (`const wok_diff *`) — Report to format.
- `label` (`const char *`) — Optional prefix; `NULL` becomes `"diff"`.
- `buf` (`char *`) — Destination buffer.
- `cap` (`size_t`) — Buffer capacity in bytes.

**Returns:** `WOK_OK` when the whole report fit.

**Errors:** `WOK_ERR_INVALID` for a `NULL` report, `NULL` buffer, or zero
capacity; `WOK_ERR_RANGE` when the output was truncated (the buffer still holds
a NUL-terminated prefix).

**Notes:** This is the formatter used by `WOK_TEST_ASSERT_TENSOR_CLOSE`; it
keeps `<stdio.h>` out of the public header.

**See also:** `wok_diff`, `WOK_TEST_ASSERT_TENSOR_CLOSE`

---

### wok_golden_load

```c
wok_status wok_golden_load(wok_tensor *out, wok_arena *a, const char *path);
```

**Kind:** function
**Header:** `wok/wokParity.h`

**Description.** Loads a v1 golden file into a fresh tensor allocated from `a`.

**Parameters:**
- `out` (`wok_tensor *`) — Destination descriptor; must not be `NULL`.
- `a` (`wok_arena *`) — CPU arena for the payload.
- `path` (`const char *`) — File path.

**Returns:** `WOK_OK` with a non-view descriptor whose backend is copied from
the arena.

**Errors:** `WOK_ERR_INVALID` for `NULL` arguments or an invalid descriptor
state; `WOK_ERR_UNSUPPORTED` for a non-CPU arena; `WOK_ERR_OOM` when the arena
cannot allocate; `WOK_ERR_IO` for a missing file, a bad magic/version/dtype/rank,
a zero dimension, a truncated or oversized file, or a size overflow.

**Notes:** On failure `*out` is zeroed and the arena is restored to its entry
mark.  The loader validates the exact file size before reading the payload and
never reads past it.

**See also:** `wok_golden_save`, `docs/GOLDEN_FORMAT.md`

---

### wok_golden_save

```c
wok_status wok_golden_save(const wok_tensor *t, const char *path);
```

**Kind:** function
**Header:** `wok/wokParity.h`

**Description.** Writes a tensor as a v1 golden file.

**Parameters:**
- `t` (`const wok_tensor *`) — Valid, contiguous, CPU-resident tensor.
- `path` (`const char *`) — Destination path.

**Returns:** `WOK_OK` after the header and payload are written.

**Errors:** `WOK_ERR_INVALID` for `NULL` arguments or an invalid/non-contiguous
tensor; `WOK_ERR_UNSUPPORTED` for a CUDA tensor; `WOK_ERR_IO` for file creation,
write, or close failure.

**Notes:** Fields are written one at a time as little-endian bytes, so struct
padding and host endianness do not affect the file.  Saving a view writes its
contiguous payload and does not preserve view metadata.

**See also:** `wok_golden_load`, `docs/GOLDEN_FORMAT.md`

---

### wok_golden_load_legacy_f32

```c
wok_status wok_golden_load_legacy_f32(wok_tensor *out, wok_arena *a, const char *path);
```

**Kind:** function
**Header:** `wok/wokParity.h`

**Description.** Loads the legacy `fast_BLT` format: `u32 ndim`, `u32 dims[ndim]`,
then an f32 payload.  The result is always F32.

**Parameters:**
- `out` (`wok_tensor *`) — Destination descriptor; must not be `NULL`.
- `a` (`wok_arena *`) — CPU arena for the payload.
- `path` (`const char *`) — File path.

**Returns:** `WOK_OK` with a fresh F32 tensor.

**Errors:** Same classes as `wok_golden_load`.  A bad rank, a zero dimension, a
size overflow, a short read, or an oversized file is `WOK_ERR_IO`.

**Notes:** `wok_golden_load_legacy_f32` has no magic or version field, so it
accepts the file structure only; a corrupt file with plausible integers can
still load.  Convert legacy data once if provenance matters.

**See also:** `wok_golden_load`, `docs/GOLDEN_FORMAT.md`
