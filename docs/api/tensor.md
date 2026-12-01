# wokTensor

Arena-backed tensor descriptors, bounds-checked views, host copies, and the CPU
reference arithmetic used as the parity oracle.  `wok/wokTensor.h` is the public
surface; dispatch lives in a private header and never falls back from CUDA to
CPU.

## Module

- **Header:** `wok/wokTensor.h`
- **Since:** `0.1.0`
- **Depends on:** `wokBasic`, `wokArena`, `wokDtype`
- **Source:** `src/tensor/tensor.c`, `src/tensor/ops_cpu.c`, private
  `src/tensor/dispatch.h` and `src/tensor/tensor_internal.h`

## Symbol index

| Symbol | Kind | Summary |
| :-- | :-- | :-- |
| `WOK_MAX_NDIM` | macro | Maximum tensor rank (default 8). |
| `wok_tensor` | struct | Tensor descriptor; payload lives in an arena. |
| `wok_quant_meta` | struct | Optional quantization sidecar. |
| `wok_shape_numel` | function | Checked element count from a shape. |
| `wok_shape_strides` | function | Row-major strides in elements. |
| `wok_tensor_bytes` | function | Checked payload size in bytes. |
| `wok_tensor_same_shape` | function | Compare rank and every dimension. |
| `wok_tensor_is_contiguous` | function | Whether a descriptor is valid and contiguous. |
| `wok_tensor_create` | function | Allocate a tensor from an arena. |
| `wok_tensor_view_nd` | function | Create a bounds-checked N-D view. |
| `wok_tensor_view_1d` | function | One-dimensional view wrapper. |
| `wok_tensor_view_2d` | function | Two-dimensional view wrapper. |
| `wok_tensor_view_3d` | function | Three-dimensional view wrapper. |
| `wok_tensor_copy` | function | Copy between equal descriptors. |
| `wok_tensor_to_host` | function | Allocate and copy into a host arena. |
| `wok_tensor_to_device` | function | Allocate and copy into a device arena. |
| `wok_tensor_fill` | function | Fill every element with a converted scalar. |
| `wok_tensor_fill_uniform` | function | Deterministic F32 uniform fill. |
| `wok_tensor_cast` | function | Element-wise dtype conversion. |
| `wok_add` | function | F32 element-wise addition. |
| `wok_mul` | function | F32 element-wise multiplication. |
| `wok_matmul` | function | Reference 2-D F32 matrix multiplication. |

## Symbols

### WOK_MAX_NDIM

```c
#define WOK_MAX_NDIM 8
```

**Kind:** macro
**Header:** `wok/wokTensor.h`

**Description.** Maximum rank of a `wok_tensor`.  A 0-D scalar and ranks 1
through 8 are valid; rank 9 is rejected.

**Notes:** The value is overridable with `#ifndef WOK_MAX_NDIM` before the
header is included, but the struct layout then changes.  Library builds use the
default so the ABI stays stable.

**See also:** `wok_tensor`

---

### wok_tensor

```c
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
```

**Kind:** struct
**Header:** `wok/wokTensor.h`

**Description.** A caller-held descriptor for contiguous, row-major tensor
data.  The struct is a value type; copying it copies the descriptor, not the
payload.

| Field | Type | Meaning |
| :-- | :-- | :-- |
| `data` | `void *` | Start of the payload. |
| `shape` | `size_t[WOK_MAX_NDIM]` | Dimensions; entries at and beyond `ndim` are zero. |
| `strides` | `size_t[WOK_MAX_NDIM]` | Row-major strides in elements; entries at and beyond `ndim` are zero. |
| `ndim` | `int` | Rank, 0 through `WOK_MAX_NDIM`. |
| `numel` | `size_t` | Product of the dimensions; a 0-D scalar has `numel == 1`. |
| `dtype` | `wok_dtype` | Element storage type. |
| `backend` | `wok_backend` | Where `data` lives. |
| `is_view` | `bool` | True for a non-owning view. |

**Notes:** `wok_tensor` carries no quantization fields.  FP8 scale metadata is
the separate `wok_quant_meta` sidecar.  Public operations validate the full
descriptor, including the zeroed trailing entries and row-major strides.

**See also:** `wok_tensor_create`, `wok_tensor_view_nd`, `wok_quant_meta`

---

### wok_quant_meta

```c
typedef struct {
    float scale;
    wok_dtype fmt;
} wok_quant_meta;
```

**Kind:** struct
**Header:** `wok/wokTensor.h`

**Description.** Optional sidecar for quantized values.  Keeping it out of
`wok_tensor` means quantization formats can grow without changing the tensor
ABI.

| Field | Type | Meaning |
| :-- | :-- | :-- |
| `scale` | `float` | Dequantization scale. |
| `fmt` | `wok_dtype` | Quantized storage format. |

**Notes:** v0.1 defines the type but does not provide quantize/dequantize
tensor helpers.

**See also:** `wok_tensor`

---

### wok_shape_numel

```c
wok_status wok_shape_numel(int ndim, const size_t *shape, size_t *numel);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Computes the checked product of `shape[0..ndim)`.

**Parameters:**
- `ndim` (`int`) — Rank, 0 through `WOK_MAX_NDIM`.
- `shape` (`const size_t *`) — Dimensions; may be `NULL` only when `ndim == 0`.
- `numel` (`size_t *`) — Destination; must not be `NULL`.

**Returns:** `WOK_OK` with `*numel` set.  A 0-D shape yields `1`.

**Errors:** `WOK_ERR_INVALID` for a `NULL` output, an out-of-range rank, a `NULL`
shape with nonzero rank, or any zero dimension.  `WOK_ERR_OVERFLOW` if the
product does not fit in `size_t`.  `*numel` is unchanged on failure.

**See also:** `wok_shape_strides`, `wok_tensor_bytes`

---

### wok_shape_strides

```c
wok_status wok_shape_strides(int ndim, const size_t *shape,
                             size_t *strides_out);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Computes contiguous row-major strides in elements.  The
function writes all `WOK_MAX_NDIM` entries, setting entries at and beyond
`ndim` to zero.

**Parameters:**
- `ndim` (`int`) — Rank, 0 through `WOK_MAX_NDIM`.
- `shape` (`const size_t *`) — Dimensions; may be `NULL` only when `ndim == 0`.
- `strides_out` (`size_t *`) — Destination array of `WOK_MAX_NDIM` entries.

**Returns:** `WOK_OK` on success.  For shape `[2, 3, 4]` the result is
`[12, 4, 1, 0, 0, 0, 0, 0]`.

**Errors:** `WOK_ERR_INVALID` for a `NULL` output, an out-of-range rank, a `NULL`
shape with nonzero rank, or a zero dimension.  `WOK_ERR_OVERFLOW` if an
intermediate product overflows.  The output array is unchanged on failure.

**See also:** `wok_shape_numel`

---

### wok_tensor_bytes

```c
wok_status wok_tensor_bytes(const wok_tensor *t, size_t *bytes);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Computes the checked contiguous payload size
`numel * sizeof(dtype)`.

**Parameters:**
- `t` (`const wok_tensor *`) — Tensor descriptor.
- `bytes` (`size_t *`) — Destination; must not be `NULL`.

**Returns:** `WOK_OK` with `*bytes` set.

**Errors:** `WOK_ERR_INVALID` for a `NULL` argument or an invalid dtype;
`WOK_ERR_OVERFLOW` if the multiplication overflows.  `*bytes` is unchanged on
failure.

**Notes:** This is the logical payload size, not the arena consumption
including alignment padding or guard bands.

**See also:** `wok_shape_numel`

---

### wok_tensor_same_shape

```c
bool wok_tensor_same_shape(const wok_tensor *a, const wok_tensor *b);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Compares the rank and every dimension of two descriptors.

**Parameters:**
- `a` (`const wok_tensor *`) — First tensor; may be `NULL`.
- `b` (`const wok_tensor *`) — Second tensor; may be `NULL`.

**Returns:** `true` when both are non-`NULL`, have the same `ndim`, and every
shape entry matches; otherwise `false`.

**Errors:** None.

**See also:** `wok_tensor_is_contiguous`

---

### wok_tensor_is_contiguous

```c
bool wok_tensor_is_contiguous(const wok_tensor *t);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Returns true when the descriptor passes full validation,
including the row-major stride check.

**Parameters:**
- `t` (`const wok_tensor *`) — Tensor to test.

**Returns:** `true` for a valid contiguous tensor; `false` for `NULL`, an
invalid descriptor, or a non-row-major stride layout.

**Errors:** None.

**Notes:** v0.1 only constructs contiguous tensors, so the function is mostly a
forward-looking guard.

**See also:** `wok_tensor`

---

### wok_tensor_create

```c
wok_status wok_tensor_create(wok_tensor *out, wok_arena *a, wok_dtype dt,
                             int ndim, const size_t *shape, bool zero);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Allocates a contiguous tensor payload from `a` with
`WOK_DEFAULT_ALIGN` alignment and fills a complete descriptor.

**Parameters:**
- `out` (`wok_tensor *`) — Destination descriptor; must not be `NULL`.
- `a` (`wok_arena *`) — Arena that supplies the payload; must not be `NULL`.
- `dt` (`wok_dtype`) — Element dtype.
- `ndim` (`int`) — Rank, 0 through `WOK_MAX_NDIM`.
- `shape` (`const size_t *`) — Dimensions; may be `NULL` only when `ndim == 0`.
- `zero` (`bool`) — Zero the payload when true.

**Returns:** `WOK_OK` with a complete descriptor.  `backend` is copied from the
arena, `is_view` is false, and all trailing shape/stride entries are zero.

**Errors:** `WOK_ERR_INVALID` for a `NULL` destination or arena, an invalid
dtype, an invalid rank or shape, or zero dimensions.  `WOK_ERR_OVERFLOW` for
size arithmetic.  `WOK_ERR_OOM` when the arena cannot satisfy the request.

**Notes:** On any failure `*out` is fully zeroed, not left unchanged.  This is
deliberate: callers cannot accidentally use a stale descriptor.  The arena is
not rolled back by a failed allocation.

**See also:** `wok_tensor_view_nd`, `wok_arena_alloc`

---

### wok_tensor_view_nd

```c
wok_status wok_tensor_view_nd(wok_tensor *out, const wok_tensor *src,
                              size_t byte_offset, wok_dtype dt, int ndim,
                              const size_t *shape);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Creates a non-owning contiguous view into `src`.  The view may
use a different dtype, which makes this a byte reinterpretation as well as a
sub-tensor selector.

**Parameters:**
- `out` (`wok_tensor *`) — Destination descriptor; must not be `NULL`.
- `src` (`const wok_tensor *`) — Valid source tensor.
- `byte_offset` (`size_t`) — Offset relative to `src->data`.
- `dt` (`wok_dtype`) — View dtype.
- `ndim` (`int`) — View rank.
- `shape` (`const size_t *`) — View dimensions.

**Returns:** `WOK_OK` with `is_view` true, `backend` copied from `src`, and all
trailing shape/stride entries zero.

**Errors:** `WOK_ERR_RANGE` when `byte_offset + numel * sizeof(dt)` exceeds the
source payload.  `WOK_ERR_INVALID` for a bad rank, shape, dtype, misaligned
offset, or an invalid source descriptor.  `WOK_ERR_OVERFLOW` for size
arithmetic.  `*out` is fully zeroed before validation.

**Notes:** Views never own memory.  A view of a view uses offsets relative to
the intermediate view's `data`, and both descriptors keep `is_view == true`.
Restoring the source arena past `src->data` invalidates every view built on it.

**See also:** `wok_tensor_view_1d`, `wok_tensor_view_2d`,
`wok_tensor_view_3d`

---

### wok_tensor_view_1d

```c
wok_status wok_tensor_view_1d(wok_tensor *out, const wok_tensor *src,
                              size_t byte_offset, wok_dtype dt, size_t n);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Thin wrapper over `wok_tensor_view_nd` with shape `[n]`.

**Parameters:**
- `out` (`wok_tensor *`) — Destination descriptor.
- `src` (`const wok_tensor *`) — Source tensor.
- `byte_offset` (`size_t`) — Offset relative to `src->data`.
- `dt` (`wok_dtype`) — View dtype.
- `n` (`size_t`) — Number of elements; zero is rejected.

**Returns:** Same as `wok_tensor_view_nd`.

**Errors:** Same as `wok_tensor_view_nd`.

**See also:** `wok_tensor_view_nd`

---

### wok_tensor_view_2d

```c
wok_status wok_tensor_view_2d(wok_tensor *out, const wok_tensor *src,
                              size_t byte_offset, wok_dtype dt, size_t rows,
                              size_t cols);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Thin wrapper over `wok_tensor_view_nd` with shape
`[rows, cols]`.

**Parameters:**
- `out` (`wok_tensor *`) — Destination descriptor.
- `src` (`const wok_tensor *`) — Source tensor.
- `byte_offset` (`size_t`) — Offset relative to `src->data`.
- `dt` (`wok_dtype`) — View dtype.
- `rows` (`size_t`) — First dimension; zero is rejected.
- `cols` (`size_t`) — Second dimension; zero is rejected.

**Returns:** Same as `wok_tensor_view_nd`.

**Errors:** Same as `wok_tensor_view_nd`.

**See also:** `wok_tensor_view_nd`

---

### wok_tensor_view_3d

```c
wok_status wok_tensor_view_3d(wok_tensor *out, const wok_tensor *src,
                              size_t byte_offset, wok_dtype dt, size_t depth,
                              size_t rows, size_t cols);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Thin wrapper over `wok_tensor_view_nd` with shape
`[depth, rows, cols]`.

**Parameters:**
- `out` (`wok_tensor *`) — Destination descriptor.
- `src` (`const wok_tensor *`) — Source tensor.
- `byte_offset` (`size_t`) — Offset relative to `src->data`.
- `dt` (`wok_dtype`) — View dtype.
- `depth` (`size_t`) — First dimension; zero is rejected.
- `rows` (`size_t`) — Second dimension; zero is rejected.
- `cols` (`size_t`) — Third dimension; zero is rejected.

**Returns:** Same as `wok_tensor_view_nd`.

**Errors:** Same as `wok_tensor_view_nd`.

**See also:** `wok_tensor_view_nd`

---

### wok_tensor_copy

```c
wok_status wok_tensor_copy(wok_tensor *dst, const wok_tensor *src);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Copies the payload of `src` into an existing descriptor `dst`.
The descriptors must have equal shape and dtype.

**Parameters:**
- `dst` (`wok_tensor *`) — Destination tensor.
- `src` (`const wok_tensor *`) — Source tensor.

**Returns:** `WOK_OK` after a copy.  Copying a tensor onto itself is a no-op
and succeeds.

**Errors:** `WOK_ERR_MISMATCH` for different shapes or dtypes.
`WOK_ERR_INVALID` for invalid descriptors, partially overlapping payloads, or
an unknown backend.  `WOK_ERR_UNSUPPORTED` for a CPU↔CUDA copy in a CPU-only
build.

**Notes:** CPU-to-CPU uses `memcpy`.  In a `WOK_WITH_CUDA` build, host-to-
device and device-to-device copies are asynchronous on the default stream, and
device-to-host is synchronous.  There is no silent fallback to a host copy.

**See also:** `wok_tensor_to_host`, `wok_tensor_to_device`

---

### wok_tensor_to_host

```c
wok_status wok_tensor_to_host(wok_tensor *out, wok_arena *host_arena,
                              const wok_tensor *src);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Allocates a new tensor in `host_arena` and copies `src` into
it.  The result is never a view.

**Parameters:**
- `out` (`wok_tensor *`) — Destination descriptor; must not be `NULL`.
- `host_arena` (`wok_arena *`) — Arena for the new payload.
- `src` (`const wok_tensor *`) — Source tensor.

**Returns:** `WOK_OK` with a fresh descriptor whose `is_view` is false.

**Errors:** `WOK_ERR_INVALID` for `NULL` arguments, an invalid source, or a
destination arena that is not a host arena.
`WOK_ERR_UNSUPPORTED` for a CUDA source in a CPU-only build.
`WOK_ERR_OOM` when the arena cannot allocate.  On failure `*out` is zeroed and
the arena offset is restored.

**Notes:** The CPU copy is synchronous.  In a CUDA build, a device-to-host
transfer is synchronous and a host-to-host copy remains a `memcpy`.

**See also:** `wok_tensor_copy`, `wok_tensor_to_device`

---

### wok_tensor_to_device

```c
wok_status wok_tensor_to_device(wok_tensor *out, wok_arena *dev_arena,
                                const wok_tensor *src);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Allocates a new tensor in `dev_arena` and copies `src` into it.

**Parameters:**
- `out` (`wok_tensor *`) — Destination descriptor; must not be `NULL`.
- `dev_arena` (`wok_arena *`) — Arena for the new payload.
- `src` (`const wok_tensor *`) — Source tensor.

**Returns:** `WOK_OK` when the source and destination arena are compatible.

**Errors:** `WOK_ERR_UNSUPPORTED` for a device destination in a CPU-only build
or a destination arena that is not a CUDA arena.  `WOK_ERR_INVALID` for `NULL`
arguments, an invalid source, or an unknown backend; `WOK_ERR_OOM` for
allocation failure.  `*out` is zeroed and the arena is restored on failure.

**Notes:** A host-to-device transfer is asynchronous on the default stream.
Synchronize with a later device-to-host copy or `wok_cuda_sync`.  A CPU-only
build never silently copies on the host.

**See also:** `wok_tensor_to_host`, `wok_tensor_copy`

---

### wok_tensor_fill

```c
wok_status wok_tensor_fill(wok_tensor *t, double value);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Converts `value` with the dtype encoder and fills every
element.

**Parameters:**
- `t` (`wok_tensor *`) — Tensor to fill.
- `value` (`double`) — Source value.

**Returns:** `WOK_OK` on success.  F32, F64, BF16, F16, E4M3, and E5M2 are
supported.

**Errors:** `WOK_ERR_INVALID` for a `NULL` or invalid tensor.
`WOK_ERR_UNSUPPORTED` for integer and BOOL tensors or a CUDA tensor in a
CPU-only build.  Data is not touched on failure.

**Notes:** Narrow formats convert through `float` and their integer-only
encoders, so the result matches the scalar `wok_f32_to_*` helpers exactly.  A
`WOK_OP_FILL` override is honoured only when it matches the tensor's backend;
otherwise the call returns `WOK_ERR_UNSUPPORTED`.

**See also:** `wok_tensor_fill_uniform`, `wok_tensor_cast`

---

### wok_tensor_fill_uniform

```c
wok_status wok_tensor_fill_uniform(wok_tensor *t, wok_rng *rng, float lo,
                                   float hi);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Fills an F32 tensor from a caller-owned SplitMix64 stream.
Element `i` is

```text
lo + (hi - lo) * u01_f32(mix(state0 + (i + 1) * GAMMA))
```

and the final state is `state0 + numel * GAMMA`.  Computing each element from
the closed form, rather than by repeated `wok_rng_next_u64` calls, is what lets
a CUDA kernel reproduce the same bits.

**Parameters:**
- `t` (`wok_tensor *`) — F32 tensor to fill.
- `rng` (`wok_rng *`) — Caller-owned RNG state; must not be `NULL`.
- `lo` (`float`) — Inclusive lower bound.
- `hi` (`float`) — Exclusive upper bound; must satisfy `lo <= hi`.

**Returns:** `WOK_OK` on success.  The RNG state advances by `numel` draws.

**Errors:** `WOK_ERR_INVALID` for a `NULL` or invalid tensor, a `NULL` RNG, or
`lo > hi`/NaN bounds.  `WOK_ERR_UNSUPPORTED` for a non-F32 dtype or a CUDA
tensor in a CPU-only build.  Neither the data nor the RNG state changes on
failure.

**Notes:** Two calls from the same seed produce bit-identical payloads.  The
degenerate `lo == hi` case fills with `lo` and still advances the state.  A
`WOK_OP_FILL_UNIFORM` override is honoured only when it matches the tensor's
backend.

**See also:** `wok_tensor_fill`, `wok_rng_seed`

---

### wok_tensor_cast

```c
wok_status wok_tensor_cast(wok_tensor *dst, const wok_tensor *src);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Element-wise conversion from `src` to the destination dtype.
Shapes must match; the destination dtype selects the result format.

**Parameters:**
- `dst` (`wok_tensor *`) — Destination tensor.
- `src` (`const wok_tensor *`) — Source tensor.

**Returns:** `WOK_OK` on success.

**Errors:** `WOK_ERR_MISMATCH` for different shapes.
`WOK_ERR_UNSUPPORTED` when either dtype is integer/BOOL or either tensor is CUDA
in a CPU-only build.  `WOK_ERR_INVALID` for invalid descriptors, mixed
backends, or overlapping payloads.  Data is not touched on failure.

**Notes:** F64 is read and written directly; narrow formats use `float` as the
intermediate and their integer-only encoders.  A `WOK_OP_CAST` override is
honoured only when the destination backend matches it.

**See also:** `wok_tensor_fill`, `wok_tensor_copy`

---

### wok_add

```c
wok_status wok_add(wok_tensor *out, const wok_tensor *a, const wok_tensor *b);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Element-wise F32 addition: `out[i] = a[i] + b[i]`.

**Parameters:**
- `out` (`wok_tensor *`) — Destination tensor.
- `a` (`const wok_tensor *`) — First input.
- `b` (`const wok_tensor *`) — Second input.

**Returns:** `WOK_OK` on success.

**Errors:** `WOK_ERR_MISMATCH` for unequal shapes.  `WOK_ERR_UNSUPPORTED` for
any dtype other than F32 or a CUDA tensor in a CPU-only build.
`WOK_ERR_INVALID` for invalid descriptors, mixed backends, or overlap between
`out` and either input.  Data is not touched on failure.

**Notes:** v0.1 deliberately does not allow in-place operation.  Use a separate
destination and copy afterwards if needed.  A `WOK_OP_ADD` override is honoured
only when the output backend matches it.

**See also:** `wok_mul`, `wok_matmul`

---

### wok_mul

```c
wok_status wok_mul(wok_tensor *out, const wok_tensor *a, const wok_tensor *b);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Element-wise F32 multiplication: `out[i] = a[i] * b[i]`.

**Parameters:**
- `out` (`wok_tensor *`) — Destination tensor.
- `a` (`const wok_tensor *`) — First input.
- `b` (`const wok_tensor *`) — Second input.

**Returns:** `WOK_OK` on success.

**Errors:** `WOK_ERR_MISMATCH` for unequal shapes.  `WOK_ERR_UNSUPPORTED` for
any dtype other than F32 or a CUDA tensor in a CPU-only build.
`WOK_ERR_INVALID` for invalid descriptors, mixed backends, or overlap between
`out` and either input.  Data is not touched on failure.

**See also:** `wok_add`, `wok_matmul`

---

### wok_matmul

```c
wok_status wok_matmul(wok_tensor *c, const wok_tensor *a, const wok_tensor *b);
```

**Kind:** function
**Header:** `wok/wokTensor.h`

**Description.** Reference 2-D F32 matrix multiply: `[M,K] x [K,N] -> [M,N]`.

**Parameters:**
- `c` (`wok_tensor *`) — Destination tensor with shape `[M, N]`.
- `a` (`const wok_tensor *`) — Left input with shape `[M, K]`.
- `b` (`const wok_tensor *`) — Right input with shape `[K, N]`.

**Returns:** `WOK_OK` on success.  The reference loop uses a `float` accumulator
initialised to `0.0f`, a strictly ascending `k` loop, one rounded multiply and
one rounded add per step, and no FMA contraction.

**Errors:** `WOK_ERR_INVALID` for any rank other than 2, an inner-dimension
mismatch, a destination-shape mismatch, invalid descriptors, mixed backends, or
overlap between `c` and `a`/`b`.  `WOK_ERR_UNSUPPORTED` for non-F32 dtypes or a
CUDA tensor in a CPU-only build.  Data is not touched on failure.

**Notes:** A CUDA tensor runs the same order on the device; `wok_matmul_cuda`
uses `__fmul_rn`/`__fadd_rn` under `--fmad=false` and is bit-identical to the
CPU oracle.  A `WOK_OP_MATMUL` override is honoured only when the output
backend matches it.

**See also:** `wok_add`, `wok_mul`
