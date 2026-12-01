# wokCuda

The optional CUDA backend: a pure-C shim over the CUDA runtime plus the device
arms of the tensor operations.  Both headers live in `cuda/include/`, are only
compiled when `WOK_WITH_CUDA` is on, and are not part of the public `include/`
tree.

## Module

- **Header:** `wok_cuda_shim.h`, `wok_cuda_ops.h`
- **Since:** `0.1.0`
- **Depends on:** `wokBasic`, `wokDtype`, `wokTensor`
- **Source:** `cuda/src/*.cu`
- **Conditional:** `WOK_WITH_CUDA`

## Symbol index

| Symbol | Kind | Summary |
| :-- | :-- | :-- |
| `wok_cuda_probe` | function | Count the available devices. |
| `wok_cuda_device_name` | function | Copy a device name into a caller buffer. |
| `wok_cuda_supports` | function | Report whether a device executes a dtype natively. |
| `wok_cuda_malloc` | function | Allocate device memory. |
| `wok_cuda_free` | function | Free device memory. |
| `wok_cuda_memset_async` | function | Fill device memory asynchronously. |
| `wok_cuda_memcpy_h2d_async` | function | Host-to-device copy on the default stream. |
| `wok_cuda_memcpy_d2h_sync` | function | Synchronous device-to-host copy. |
| `wok_cuda_memcpy_d2d_async` | function | Device-to-device copy on the default stream. |
| `wok_cuda_sync` | function | Wait for all outstanding work. |
| `wok_tensor_fill_cuda` | function | Device arm of `wok_tensor_fill`. |
| `wok_tensor_fill_uniform_cuda` | function | Device arm of `wok_tensor_fill_uniform`. |
| `wok_tensor_cast_cuda` | function | Device arm of `wok_tensor_cast`. |
| `wok_add_cuda` | function | Device arm of `wok_add`. |
| `wok_mul_cuda` | function | Device arm of `wok_mul`. |
| `wok_matmul_cuda` | function | Device arm of `wok_matmul`. |

## Symbols

### Error mapping

Every shim function maps `cudaError_t` to `WOK_ERR_CUDA`, except
`cudaErrorMemoryAllocation`, which becomes `WOK_ERR_OOM`.  Device 0 and the
default stream are used throughout.  The shim keeps no static state.

### wok_cuda_probe

```c
wok_status wok_cuda_probe(int *device_count);
```

**Kind:** function
**Header:** `wok_cuda_shim.h`

**Description.** Writes the number of visible devices to `*device_count`.  A
missing driver, missing device, or driver mismatch is not an error: the count
is set to `0` and `WOK_OK` is returned.

**Errors:** `WOK_ERR_INVALID` when `device_count` is `NULL`.

**See also:** `wok_cuda_device_name`, `wok_cuda_supports`

---

### wok_cuda_device_name

```c
wok_status wok_cuda_device_name(int idx, char *buf, size_t cap);
```

**Kind:** function
**Header:** `wok_cuda_shim.h`

**Description.** Copies the name of device `idx` into `buf` with NUL
termination.

**Errors:** `WOK_ERR_INVALID` for a `NULL` buffer or zero capacity;
`WOK_ERR_RANGE` when the name does not fit, in which case the truncated prefix
is still written; `WOK_ERR_CUDA` for an invalid index.

---

### wok_cuda_supports

```c
wok_status wok_cuda_supports(int idx, wok_dtype dt, bool *out);
```

**Kind:** function
**Header:** `wok_cuda_shim.h`

**Description.** Reports whether device `idx` can execute `dt` natively.  F32
and F64 are always supported; F16 needs sm_5.3, BF16 needs sm_8.0, and FP8
needs sm_8.9.  Every other dtype is reported as false.

**Errors:** `WOK_ERR_INVALID` when `out` is `NULL`; `WOK_ERR_CUDA` for a device
query failure.

---

### wok_cuda_malloc

```c
wok_status wok_cuda_malloc(void **p, size_t bytes);
```

**Kind:** function
**Header:** `wok_cuda_shim.h`

**Description.** Allocates `bytes` of device memory and stores the pointer in
`*p`.  `*p` is written only on success.

**Errors:** `WOK_ERR_INVALID` for a `NULL` output or zero size; `WOK_ERR_OOM`
when the allocation fails.

---

### wok_cuda_free

```c
wok_status wok_cuda_free(void *p);
```

**Kind:** function
**Header:** `wok_cuda_shim.h`

**Description.** Frees device memory.  A `NULL` pointer is a no-op.

**Errors:** `WOK_ERR_CUDA` when the runtime rejects the pointer.

---

### wok_cuda_memset_async

```c
wok_status wok_cuda_memset_async(void *p, int v, size_t bytes);
```

**Kind:** function
**Header:** `wok_cuda_shim.h`

**Description.** Fills `bytes` at device pointer `p` with the byte `v` on the
default stream.

**Errors:** `WOK_ERR_INVALID` for a `NULL` pointer or zero size;
`WOK_ERR_CUDA` on failure.

---

### wok_cuda_memcpy_h2d_async

```c
wok_status wok_cuda_memcpy_h2d_async(void *dst, const void *src, size_t bytes);
```

**Kind:** function
**Header:** `wok_cuda_shim.h`

**Description.** Copies host memory to device memory on the default stream.
The caller synchronizes with `wok_cuda_sync` or a later device-to-host copy.

**Errors:** `WOK_ERR_INVALID` for a `NULL` pointer or zero size;
`WOK_ERR_CUDA` on failure.

---

### wok_cuda_memcpy_d2h_sync

```c
wok_status wok_cuda_memcpy_d2h_sync(void *dst, const void *src, size_t bytes);
```

**Kind:** function
**Header:** `wok_cuda_shim.h`

**Description.** Copies device memory to host memory and returns only after the
copy completes.

**Errors:** `WOK_ERR_INVALID` for a `NULL` pointer or zero size;
`WOK_ERR_CUDA` on failure.

---

### wok_cuda_memcpy_d2d_async

```c
wok_status wok_cuda_memcpy_d2d_async(void *dst, const void *src, size_t bytes);
```

**Kind:** function
**Header:** `wok_cuda_shim.h`

**Description.** Copies between two device pointers on the default stream.

**Errors:** `WOK_ERR_INVALID` for a `NULL` pointer or zero size;
`WOK_ERR_CUDA` on failure.

---

### wok_cuda_sync

```c
wok_status wok_cuda_sync(void);
```

**Kind:** function
**Header:** `wok_cuda_shim.h`

**Description.** Blocks until all work on the default stream has completed.

**Errors:** `WOK_ERR_CUDA` when a kernel or copy failed.

---

### wok_tensor_fill_cuda

```c
wok_status wok_tensor_fill_cuda(wok_tensor *t, double value);
```

**Kind:** function
**Header:** `wok_cuda_ops.h`

**Description.** Device arm of `wok_tensor_fill`.  Each element goes through the
same `WOK_HD` dtype encoder as the CPU implementation, so the bytes match.
The launch is asynchronous.

**Errors:** `WOK_ERR_INVALID` for a `NULL` tensor or empty payload;
`WOK_ERR_UNSUPPORTED` for a non-floating dtype; `WOK_ERR_CUDA` on launch
failure.

---

### wok_tensor_fill_uniform_cuda

```c
wok_status wok_tensor_fill_uniform_cuda(wok_tensor *t, wok_rng *rng,
                                        float lo, float hi);
```

**Kind:** function
**Header:** `wok_cuda_ops.h`

**Description.** Device arm of `wok_tensor_fill_uniform`.  Each element uses
its own SplitMix64 draw derived from the starting state, and the host advances
`rng->state` by `numel * GAMMA` after a successful launch.  The multiplication
and addition use `__fmul_rn`/`__fadd_rn`, so the result is bit-identical to the
CPU loop.

**Errors:** `WOK_ERR_INVALID` for a `NULL` tensor or RNG, or an empty payload;
`WOK_ERR_UNSUPPORTED` for a non-F32 tensor; `WOK_ERR_CUDA` on launch failure.

---

### wok_tensor_cast_cuda

```c
wok_status wok_tensor_cast_cuda(wok_tensor *dst, const wok_tensor *src);
```

**Kind:** function
**Header:** `wok_cuda_ops.h`

**Description.** Device arm of `wok_tensor_cast`.  Reads through the source
dtype and writes through the destination dtype using the shared `WOK_HD`
converters.

**Errors:** `WOK_ERR_INVALID` for a `NULL` tensor or mismatched element count;
`WOK_ERR_UNSUPPORTED` for an unknown dtype; `WOK_ERR_CUDA` on launch failure.

---

### wok_add_cuda

```c
wok_status wok_add_cuda(wok_tensor *out, const wok_tensor *a,
                        const wok_tensor *b);
```

**Kind:** function
**Header:** `wok_cuda_ops.h`

**Description.** Device arm of `wok_add`: `out[i] = a[i] + b[i]`.  The
dispatcher has already checked F32, equal shapes, and backend residency.

**Errors:** `WOK_ERR_INVALID` for a `NULL` tensor or payload; `WOK_ERR_CUDA` on
launch failure.

---

### wok_mul_cuda

```c
wok_status wok_mul_cuda(wok_tensor *out, const wok_tensor *a,
                        const wok_tensor *b);
```

**Kind:** function
**Header:** `wok_cuda_ops.h`

**Description.** Device arm of `wok_mul`: `out[i] = a[i] * b[i]`.

**Errors:** `WOK_ERR_INVALID` for a `NULL` tensor or payload; `WOK_ERR_CUDA` on
launch failure.

---

### wok_matmul_cuda

```c
wok_status wok_matmul_cuda(wok_tensor *c, const wok_tensor *a,
                           const wok_tensor *b);
```

**Kind:** function
**Header:** `wok_cuda_ops.h`

**Description.** Device arm of the 2-D F32 `[M,K] x [K,N] -> [M,N]` matmul.
One thread owns one output element, `k` ascends strictly, and each step uses
`__fmul_rn` followed by `__fadd_rn`.  With `--fmad=false` this reproduces the
CPU oracle bit for bit.

**Errors:** `WOK_ERR_INVALID` for a `NULL` tensor, a missing payload, or a
non-2-D operand; `WOK_ERR_CUDA` on launch failure.
