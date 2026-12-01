#ifndef WOK_TENSOR_H
#define WOK_TENSOR_H

#include "wok/wokBasic.h"
#include "wok/wokArena.h"
#include "wok/wokDtype.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef WOK_MAX_NDIM
#define WOK_MAX_NDIM 8
#endif

// A tensor is a value type.  The payload lives in an arena and the caller owns
// the descriptor.  Entries at or beyond ndim are zero in both shape and
// strides; strides are in elements and describe a contiguous row-major layout.
typedef struct wok_tensor {
    void *data;
    size_t shape[WOK_MAX_NDIM];
    size_t strides[WOK_MAX_NDIM];
    int ndim;
    size_t numel;
    wok_dtype dtype;
    wok_backend backend;
    bool is_view;
} wok_tensor;

// Quantization metadata is a sidecar.  It is deliberately not a field of
// wok_tensor, so adding formats never changes the tensor ABI.
typedef struct {
    float scale;
    wok_dtype fmt;
} wok_quant_meta;

// Checked product of shape[0..ndim).  ndim 0 yields numel 1 (a 0-D scalar).
// A NULL shape with ndim > 0, a zero dimension, or an out-of-range ndim is
// WOK_ERR_INVALID; an overflowing product is WOK_ERR_OVERFLOW.
wok_status wok_shape_numel(int ndim, const size_t *shape, size_t *numel);

// Row-major strides in elements.  Writes all WOK_MAX_NDIM entries, with zeros
// at and beyond ndim.  On failure the output array is unchanged.
wok_status wok_shape_strides(int ndim, const size_t *shape, size_t *strides_out);

// Checked numel * sizeof(dtype) for a tensor.  This is the contiguous payload
// size; it does not include arena padding or guard bands.
wok_status wok_tensor_bytes(const wok_tensor *t, size_t *bytes);

// Compares ndim and every shape entry.  NULL tensors are not equal.
bool wok_tensor_same_shape(const wok_tensor *a, const wok_tensor *b);

// True for a valid contiguous tensor.  v0.1 only creates contiguous tensors;
// the API stays so strided views can be added without changing callers.
bool wok_tensor_is_contiguous(const wok_tensor *t);

// Allocates a new tensor payload from an arena with WOK_DEFAULT_ALIGN.
// `zero` selects zeroed storage.  A NULL arena is rejected with
// WOK_ERR_INVALID.  On any failure *out is fully zeroed; on success *out is a
// complete descriptor.
wok_status wok_tensor_create(wok_tensor *out, wok_arena *a, wok_dtype dt, int ndim, const size_t *shape, bool zero);

// Creates a non-owning contiguous view into src.  The dtype may differ from
// src, so this doubles as a byte reinterpretation.  The byte offset is relative
// to src->data and must be aligned for dt.  The whole *out struct is zeroed
// before validation.  Bounds failures are WOK_ERR_RANGE; a bad rank, shape, or
// alignment is WOK_ERR_INVALID; arithmetic overflow is WOK_ERR_OVERFLOW.
//
// A view never owns memory and must not outlive the arena region of src.
// Restoring the arena past src->data invalidates every view built on it.
wok_status wok_tensor_view_nd(wok_tensor *out, const wok_tensor *src, size_t byte_offset, wok_dtype dt, int ndim,
                              const size_t *shape);

wok_status wok_tensor_view_1d(wok_tensor *out, const wok_tensor *src, size_t byte_offset, wok_dtype dt, size_t n);
wok_status wok_tensor_view_2d(wok_tensor *out, const wok_tensor *src, size_t byte_offset, wok_dtype dt, size_t rows,
                              size_t cols);
wok_status wok_tensor_view_3d(wok_tensor *out, const wok_tensor *src, size_t byte_offset, wok_dtype dt, size_t depth,
                              size_t rows, size_t cols);

// Copies between tensors of equal shape and dtype.  CPU-to-CPU uses memcpy;
// a WOK_WITH_CUDA build also supports CPU<->CUDA and CUDA<->CUDA through the
// shim (host-to-device asynchronous, device-to-host synchronous).  A CPU-only
// build returns WOK_ERR_UNSUPPORTED for any device-side pair.  A shape or dtype
// mismatch returns WOK_ERR_MISMATCH.  Partial overlap returns WOK_ERR_INVALID;
// an exact self-copy is a no-op.
wok_status wok_tensor_copy(wok_tensor *dst, const wok_tensor *src);

// Allocates a fresh host tensor and copies src into it.  The result is never a
// view.  On failure *out is zeroed and the host arena is restored to its
// previous offset.
wok_status wok_tensor_to_host(wok_tensor *out, wok_arena *host_arena, const wok_tensor *src);

// Allocates a fresh tensor in dev_arena and copies src into it.  The arena must
// be a CUDA arena, and a CPU-only build returns WOK_ERR_UNSUPPORTED before
// allocating.
wok_status wok_tensor_to_device(wok_tensor *out, wok_arena *dev_arena, const wok_tensor *src);

// Converts `value` to the tensor dtype and fills every element.  Floating
// dtypes are supported; integer and BOOL tensors return WOK_ERR_UNSUPPORTED.
wok_status wok_tensor_fill(wok_tensor *t, double value);

// Fills an F32 tensor from a SplitMix64 stream.  Element i is
// lo + (hi - lo) * u01_f32(mix(state0 + (i + 1) * GAMMA)), and the final state
// is state0 + numel * GAMMA.  That closed form is what the CUDA kernel will
// reproduce, so both backends agree bit for bit.  `lo <= hi` is required.
wok_status wok_tensor_fill_uniform(wok_tensor *t, wok_rng *rng, float lo, float hi);

// Element-wise cast; the destination dtype is used for the result.  Shapes must
// match.  Floating dtypes are supported in v0.1; integers return
// WOK_ERR_UNSUPPORTED.
wok_status wok_tensor_cast(wok_tensor *dst, const wok_tensor *src);

// Element-wise F32 arithmetic.  All three tensors must have equal shapes and
// dtype F32, and out must not overlap either input.
wok_status wok_add(wok_tensor *out, const wok_tensor *a, const wok_tensor *b);
wok_status wok_mul(wok_tensor *out, const wok_tensor *a, const wok_tensor *b);

// Reference 2-D F32 matrix multiply: [M,K] x [K,N] -> [M,N].  Accumulation is
// a strictly ascending k loop with a float accumulator, one rounded multiply
// and one rounded add per step, and no FMA contraction.  c must not overlap a
// or b.  Rank or inner-dimension mismatches return WOK_ERR_INVALID.
wok_status wok_matmul(wok_tensor *c, const wok_tensor *a, const wok_tensor *b);

#ifdef __cplusplus
}
#endif

#endif // WOK_TENSOR_H
