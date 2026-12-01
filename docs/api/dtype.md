# wokDtype

The dtype table and its predicates, plus integer-only BF16, IEEE FP16, and OCP
FP8 conversions and a few quantization helpers.  `wok/wokDtype.h` aggregates
`wok/dtype/bf16.h`, `wok/dtype/fp16.h`, and `wok/dtype/fp8.h`.

## Module

- **Header:** `wok/wokDtype.h`
- **Since:** `0.1.0`
- **Depends on:** `wokBasic`
- **Source:** `src/dtype/dtype.c`; conversions are inline in `include/wok/dtype/*.h`

## Symbol index

| Symbol | Kind | Summary |
| :-- | :-- | :-- |
| `wok_dtype` | enum | Storage dtype tags. |
| `wok_dtype_sizeof` | function | Size in bytes. |
| `wok_dtype_alignof` | function | Alignment in bytes. |
| `wok_dtype_name` | function | Static lowercase name. |
| `wok_dtype_is_valid` | function | Whether a tag is in range. |
| `wok_dtype_is_float` | function | Whether a tag is a floating type. |
| `wok_dtype_is_fp8` | function | Whether a tag is E4M3 or E5M2. |
| `wok_dtype_is_fp16` | function | Whether a tag is IEEE binary16. |
| `wok_dtype_is_bf16` | function | Whether a tag is BF16. |
| `wok_dtype_is_16bit_float` | function | Whether a tag is F16 or BF16. |
| `wok_dtype_is_integer` | function | Whether a tag is a signed/unsigned integer. |
| `wok_dtype_is_signed` | function | Whether a tag is signed. |
| `wok_fp8_max` | function | Largest finite value of an FP8 format. |
| `wok_amax_f32` | function | Largest magnitude in an `f32` array. |
| `wok_fp8_scale` | function | Compute a quantization scale for FP8. |
| `wok_fp8_pair_fmt` | function | Pick the activation format paired with a weight format. |
| `wok_f32_bits` | function | Reinterpret `float` bits as `uint32_t`. |
| `wok_bits_f32` | function | Reinterpret `uint32_t` bits as `float`. |
| `wok_f32_to_bf16` | function | Convert `f32` to BF16 with RNE. |
| `wok_bf16_to_f32` | function | Convert BF16 to `f32`. |
| `wok_round_shift_right` | function | Round a significand right with RNE. |
| `wok_f32_to_f16` | function | Convert `f32` to IEEE binary16 with RNE. |
| `wok_f16_to_f32` | function | Convert IEEE binary16 to `f32`. |
| `wok_f32_to_fp8_generic` | function | Shared FP8 encoder. |
| `wok_f32_to_e4m3` | function | Convert `f32` to E4M3. |
| `wok_e4m3_to_f32` | function | Convert E4M3 to `f32`. |
| `wok_f32_to_e5m2` | function | Convert `f32` to E5M2. |
| `wok_e5m2_to_f32` | function | Convert E5M2 to `f32`. |

## Symbols

### wok_dtype

```c
typedef enum {
    WOK_DTYPE_INVALID = 0,
    WOK_DTYPE_F32 = 1,
    WOK_DTYPE_F64 = 2,
    WOK_DTYPE_BF16 = 3,
    WOK_DTYPE_F16 = 4,
    WOK_DTYPE_FP8_E4M3 = 5,
    WOK_DTYPE_FP8_E5M2 = 6,
    WOK_DTYPE_I8 = 7,
    WOK_DTYPE_I16 = 8,
    WOK_DTYPE_I32 = 9,
    WOK_DTYPE_I64 = 10,
    WOK_DTYPE_U8 = 11,
    WOK_DTYPE_BOOL = 12,
    WOK_DTYPE_COUNT
} wok_dtype;
```

**Kind:** enum
**Header:** `wok/wokDtype.h`

**Description.** Storage dtype tags used by the dtype table and, later, tensors.

| Enumerator | Value | Meaning |
| :-- | :-: | :-- |
| `WOK_DTYPE_INVALID` | 0 | No dtype; sentinel. |
| `WOK_DTYPE_F32` | 1 | IEEE binary32. |
| `WOK_DTYPE_F64` | 2 | IEEE binary64. |
| `WOK_DTYPE_BF16` | 3 | bfloat16 (1-8-7). |
| `WOK_DTYPE_F16` | 4 | IEEE binary16. |
| `WOK_DTYPE_FP8_E4M3` | 5 | OCP FP8 E4M3 (1-4-3, finite). |
| `WOK_DTYPE_FP8_E5M2` | 6 | OCP FP8 E5M2 (1-5-2, IEEE-like). |
| `WOK_DTYPE_I8` | 7 | Signed 8-bit integer. |
| `WOK_DTYPE_I16` | 8 | Signed 16-bit integer. |
| `WOK_DTYPE_I32` | 9 | Signed 32-bit integer. |
| `WOK_DTYPE_I64` | 10 | Signed 64-bit integer. |
| `WOK_DTYPE_U8` | 11 | Unsigned 8-bit integer. |
| `WOK_DTYPE_BOOL` | 12 | Boolean storage byte. |
| `WOK_DTYPE_COUNT` | 13 | Number of real dtypes; not valid. |

**Notes:** The numeric values are frozen because they appear in golden files.
New dtypes are appended before `WOK_DTYPE_COUNT`; the compile-time table check
in `src/dtype/dtype.c` catches a forgotten entry.

**See also:** `wok_dtype_sizeof`, `wok_dtype_name`

---

### wok_dtype_sizeof

```c
size_t wok_dtype_sizeof(wok_dtype dtype);
```

**Kind:** function
**Header:** `wok/wokDtype.h`

**Description.** Returns the storage size of a dtype.

**Parameters:**
- `dtype` (`wok_dtype`) — Dtype to query.

**Returns:** Size in bytes:

| Dtype | Size |
| :-- | :-: |
| `F32`, `I32` | 4 |
| `F64`, `I64` | 8 |
| `BF16`, `F16`, `I16` | 2 |
| `FP8_E4M3`, `FP8_E5M2`, `I8`, `U8`, `BOOL` | 1 |

**Errors:** Returns `0` for `WOK_DTYPE_INVALID`, `WOK_DTYPE_COUNT`, and any
out-of-range value.

**See also:** `wok_dtype_alignof`

---

### wok_dtype_alignof

```c
size_t wok_dtype_alignof(wok_dtype dtype);
```

**Kind:** function
**Header:** `wok/wokDtype.h`

**Description.** Returns the natural alignment of a dtype.

**Parameters:**
- `dtype` (`wok_dtype`) — Dtype to query.

**Returns:** Alignment in bytes; it equals the size for every valid dtype.

**Errors:** Returns `0` for `WOK_DTYPE_INVALID`, `WOK_DTYPE_COUNT`, and any
out-of-range value.

**See also:** `wok_dtype_sizeof`

---

### wok_dtype_name

```c
const char *wok_dtype_name(wok_dtype dtype);
```

**Kind:** function
**Header:** `wok/wokDtype.h`

**Description.** Returns a static lowercase name for a dtype.

**Parameters:**
- `dtype` (`wok_dtype`) — Dtype to name.

**Returns:** One of `"f32"`, `"f64"`, `"bf16"`, `"f16"`, `"fp8_e4m3"`,
`"fp8_e5m2"`, `"i8"`, `"i16"`, `"i32"`, `"i64"`, `"u8"`, or `"bool"`.
Invalid values return `"invalid"`.

**Errors:** Never fails.

**Notes:** The string is static; do not free it.

**See also:** `wok_dtype`

---

### wok_dtype_is_valid

```c
bool wok_dtype_is_valid(wok_dtype dtype);
```

**Kind:** function
**Header:** `wok/wokDtype.h`

**Description.** Returns true for every dtype from `WOK_DTYPE_F32` through
`WOK_DTYPE_BOOL`.

**Parameters:**
- `dtype` (`wok_dtype`) — Dtype to test.

**Returns:** `true` for valid dtypes; `false` for `WOK_DTYPE_INVALID`,
`WOK_DTYPE_COUNT`, and out-of-range values.

**Errors:** None.

**See also:** `wok_dtype_is_float`

---

### wok_dtype_is_float

```c
bool wok_dtype_is_float(wok_dtype dtype);
```

**Kind:** function
**Header:** `wok/wokDtype.h`

**Description.** Tests whether a dtype is floating point.

**Parameters:**
- `dtype` (`wok_dtype`) — Dtype to test.

**Returns:** `true` for `F32`, `F64`, `BF16`, `F16`, `FP8_E4M3`, and
`FP8_E5M2`.

**Errors:** None.

**See also:** `wok_dtype_is_fp8`, `wok_dtype_is_16bit_float`

---

### wok_dtype_is_fp8

```c
bool wok_dtype_is_fp8(wok_dtype dtype);
```

**Kind:** function
**Header:** `wok/wokDtype.h`

**Description.** Tests whether a dtype is an FP8 format.

**Parameters:**
- `dtype` (`wok_dtype`) — Dtype to test.

**Returns:** `true` for `FP8_E4M3` and `FP8_E5M2`.

**Errors:** None.

**See also:** `wok_dtype_is_float`, `wok_fp8_max`

---

### wok_dtype_is_fp16

```c
bool wok_dtype_is_fp16(wok_dtype dtype);
```

**Kind:** function
**Header:** `wok/wokDtype.h`

**Description.** Tests whether a dtype is IEEE binary16.  BF16 is deliberately
excluded.

**Parameters:**
- `dtype` (`wok_dtype`) — Dtype to test.

**Returns:** `true` only for `F16`.

**Errors:** None.

**See also:** `wok_dtype_is_bf16`, `wok_dtype_is_16bit_float`

---

### wok_dtype_is_bf16

```c
bool wok_dtype_is_bf16(wok_dtype dtype);
```

**Kind:** function
**Header:** `wok/wokDtype.h`

**Description.** Tests whether a dtype is BF16.

**Parameters:**
- `dtype` (`wok_dtype`) — Dtype to test.

**Returns:** `true` only for `BF16`.

**Errors:** None.

**See also:** `wok_dtype_is_fp16`

---

### wok_dtype_is_16bit_float

```c
bool wok_dtype_is_16bit_float(wok_dtype dtype);
```

**Kind:** function
**Header:** `wok/wokDtype.h`

**Description.** Tests whether a dtype is a 16-bit floating type.

**Parameters:**
- `dtype` (`wok_dtype`) — Dtype to test.

**Returns:** `true` for `F16` and `BF16`.

**Errors:** None.

**See also:** `wok_dtype_is_fp16`, `wok_dtype_is_bf16`

---

### wok_dtype_is_integer

```c
bool wok_dtype_is_integer(wok_dtype dtype);
```

**Kind:** function
**Header:** `wok/wokDtype.h`

**Description.** Tests whether a dtype is an integer type.

**Parameters:**
- `dtype` (`wok_dtype`) — Dtype to test.

**Returns:** `true` for `I8`, `I16`, `I32`, `I64`, and `U8`.

**Errors:** None.

**Notes:** `BOOL` is a storage type, not an integer, and returns `false`.

**See also:** `wok_dtype_is_signed`

---

### wok_dtype_is_signed

```c
bool wok_dtype_is_signed(wok_dtype dtype);
```

**Kind:** function
**Header:** `wok/wokDtype.h`

**Description.** Tests whether a dtype can represent negative values.

**Parameters:**
- `dtype` (`wok_dtype`) — Dtype to test.

**Returns:** `true` for all floating types and the signed integers `I8`, `I16`,
`I32`, `I64`; `false` for `U8`, `BOOL`, `INVALID`, and out-of-range values.

**Errors:** None.

**See also:** `wok_dtype_is_integer`

---

### wok_fp8_max

```c
wok_status wok_fp8_max(wok_dtype dtype, float *out);
```

**Kind:** function
**Header:** `wok/wokDtype.h`

**Description.** Writes the largest finite magnitude of an FP8 format.

**Parameters:**
- `dtype` (`wok_dtype`) — `FP8_E4M3` or `FP8_E5M2`.
- `out` (`float *`) — Destination; must not be `NULL`.

**Returns:** `WOK_OK` on success.  `*out` becomes `448.0f` for E4M3 or
`57344.0f` for E5M2.

**Errors:** `WOK_ERR_INVALID` for a `NULL` out pointer or any dtype other than
the two FP8 formats.  `*out` is unchanged on failure.

**See also:** `wok_fp8_scale`

---

### wok_amax_f32

```c
float wok_amax_f32(const float *x, size_t n);
```

**Kind:** function
**Header:** `wok/wokDtype.h`

**Description.** Returns the largest magnitude in `x[0..n)`.

**Parameters:**
- `x` (`const float *`) — Input array; may be `NULL`.
- `n` (`size_t`) — Number of elements.

**Returns:** The largest `|x[i]|`.  NaNs are ignored.  Infinities propagate.
Returns `0.0f` when `x` is `NULL`, `n` is `0`, or every element is NaN.

**Errors:** None.

**Notes:** The comparison is done on the raw bit patterns with the sign bit
cleared, so it does not depend on the floating-point rounding mode.

**See also:** `wok_fp8_scale`

---

### wok_fp8_scale

```c
wok_status wok_fp8_scale(float amax, wok_dtype format, float min_scale,
                         float *scale);
```

**Kind:** function
**Header:** `wok/wokDtype.h`

**Description.** Computes

```text
*scale = max(amax / max_finite(format), min_scale)
```

for FP8 quantization.

**Parameters:**
- `amax` (`float`) — Largest magnitude in the data; must be non-negative and
  not NaN.
- `format` (`wok_dtype`) — `FP8_E4M3` or `FP8_E5M2`.
- `min_scale` (`float`) — Lower bound for the result.
- `scale` (`float *`) — Destination; must not be `NULL`.

**Returns:** `WOK_OK` on success.

**Errors:** `WOK_ERR_INVALID` when `scale` is `NULL`, `format` is not an FP8
format, or `amax` is negative or NaN.  `*scale` is unchanged on failure.

**Notes:** `min_scale` is not range-checked; a negative `min_scale` simply never
raises the result.  An infinite `amax` yields an infinite scale.

**See also:** `wok_amax_f32`, `wok_fp8_max`

---

### wok_fp8_pair_fmt

```c
bool wok_fp8_pair_fmt(wok_dtype weight_fmt, wok_dtype *activation_fmt);
```

**Kind:** function
**Header:** `wok/wokDtype.h`

**Description.** Selects the activation format paired with a weight format.
Both `FP8_E4M3` and `FP8_E5M2` weights use `FP8_E4M3` activations.

**Parameters:**
- `weight_fmt` (`wok_dtype`) — Weight format.
- `activation_fmt` (`wok_dtype *`) — Destination; must not be `NULL`.

**Returns:** `true` on success, with `*activation_fmt = WOK_DTYPE_FP8_E4M3`.
`false` for a non-FP8 weight format or a `NULL` destination.

**Errors:** None; failure is reported through the boolean return.

**See also:** `wok_dtype_is_fp8`

---

### wok_f32_bits

```c
WOK_HD static inline uint32_t wok_f32_bits(float x);
```

**Kind:** function
**Header:** `wok/dtype/bf16.h`

**Description.** Reinterprets a `float` as its 32-bit pattern.  Host code uses
`memcpy`; device code (`__CUDA_ARCH__`) uses `__float_as_uint`.

**Parameters:**
- `x` (`float`) — Value to reinterpret.

**Returns:** The IEEE bit pattern.

**Errors:** None.

**See also:** `wok_bits_f32`

---

### wok_bits_f32

```c
WOK_HD static inline float wok_bits_f32(uint32_t bits);
```

**Kind:** function
**Header:** `wok/dtype/bf16.h`

**Description.** Reinterprets a 32-bit pattern as a `float`.  Host code uses
`memcpy`; device code (`__CUDA_ARCH__`) uses `__uint_as_float`.

**Parameters:**
- `bits` (`uint32_t`) — IEEE bit pattern.

**Returns:** The corresponding `float`.

**Errors:** None.

**See also:** `wok_f32_bits`

---

### wok_f32_to_bf16

```c
WOK_HD static inline uint16_t wok_f32_to_bf16(float x);
```

**Kind:** function
**Header:** `wok/dtype/bf16.h`

**Description.** Converts `f32` to BF16 with round-to-nearest-even.  The
implementation adds a rounding bias to the high 16 bits.

**Parameters:**
- `x` (`float`) — Value to convert.

**Returns:** The BF16 bit pattern.  NaN stays NaN with its sign preserved and is
quieted.  Infinities keep their top 16 bits.  Values near `FLT_MAX` round to
infinity.

**Errors:** None.

**See also:** `wok_bf16_to_f32`

---

### wok_bf16_to_f32

```c
WOK_HD static inline float wok_bf16_to_f32(uint16_t b);
```

**Kind:** function
**Header:** `wok/dtype/bf16.h`

**Description.** Decodes BF16 exactly: the payload becomes the high 16 bits of
an `f32`.

**Parameters:**
- `b` (`uint16_t`) — BF16 bit pattern.

**Returns:** The corresponding `float`.

**Errors:** None.

**See also:** `wok_f32_to_bf16`

---

### wok_round_shift_right

```c
WOK_HD static inline uint32_t wok_round_shift_right(uint32_t value,
                                                    unsigned shift);
```

**Kind:** function
**Header:** `wok/dtype/fp16.h`

**Description.** Shifts a 24-bit significand right by `shift` bits with
round-to-nearest-even.  It is the shared rounding primitive for FP16 and FP8.

**Parameters:**
- `value` (`uint32_t`) — Significand.
- `shift` (`unsigned`) — Number of bits to shift.

**Returns:** The rounded result.  `shift == 0` returns `value`; `shift >= 32`
returns `0`.

**Errors:** None.

**Notes:** Integer-only, so results do not depend on the floating-point rounding
mode.

**See also:** `wok_f32_to_f16`

---

### wok_f32_to_f16

```c
WOK_HD static inline uint16_t wok_f32_to_f16(float x);
```

**Kind:** function
**Header:** `wok/dtype/fp16.h`

**Description.** Converts `f32` to IEEE binary16 (1-5-10) with
round-to-nearest-even.  Handles subnormals, ties, overflow to infinity, and NaN.

**Parameters:**
- `x` (`float`) — Value to convert.

**Returns:** The binary16 bit pattern.  NaN becomes a quiet NaN (`0x7E00`).
Overflow becomes infinity.  `65520`, the tie between `65504` and `65536`, rounds
to infinity.

**Errors:** None.

**See also:** `wok_f16_to_f32`, `wok_round_shift_right`

---

### wok_f16_to_f32

```c
WOK_HD static inline float wok_f16_to_f32(uint16_t h);
```

**Kind:** function
**Header:** `wok/dtype/fp16.h`

**Description.** Decodes IEEE binary16 to `f32`, normalizing subnormals and
preserving Inf/NaN.

**Parameters:**
- `h` (`uint16_t`) — Binary16 bit pattern.

**Returns:** The corresponding `float`.

**Errors:** None.

**See also:** `wok_f32_to_f16`

---

### wok_f32_to_fp8_generic

```c
WOK_HD static inline uint8_t wok_f32_to_fp8_generic(
    float x, int mantissa_bits, int bias, int max_exponent,
    uint8_t nan_code, uint8_t max_finite);
```

**Kind:** function
**Header:** `wok/dtype/fp8.h`

**Description.** Shared encoder for the OCP FP8 formats.  Prefer the
format-specific wrappers unless you are implementing a new FP8 layout.

**Parameters:**
- `x` (`float`) — Value to convert.
- `mantissa_bits` (`int`) — Number of mantissa bits (3 for E4M3, 2 for E5M2).
- `bias` (`int`) — Exponent bias (7 for E4M3, 15 for E5M2).
- `max_exponent` (`int`) — Largest finite exponent field (15 for E4M3, 30 for
  E5M2).
- `nan_code` (`uint8_t`) — Canonical positive NaN code.
- `max_finite` (`uint8_t`) — Largest finite magnitude code.

**Returns:** The 8-bit encoding.  Finite overflow and ±Inf saturate to
±`max_finite`.  NaN becomes `nan_code`.  `-0` is preserved.

**Errors:** None.

**Notes:** Rounding is round-to-nearest-even.  For E4M3, a finite result that
would land on the NaN code `0x7F` is clamped to `max_finite` (`0x7E`).

**See also:** `wok_f32_to_e4m3`, `wok_f32_to_e5m2`

---

### wok_f32_to_e4m3

```c
WOK_HD static inline uint8_t wok_f32_to_e4m3(float x);
```

**Kind:** function
**Header:** `wok/dtype/fp8.h`

**Description.** Converts `f32` to OCP FP8 E4M3 (1-4-3, bias 7, max finite 448,
no infinity) with round-to-nearest-even.

**Parameters:**
- `x` (`float`) — Value to convert.

**Returns:** The E4M3 byte.  Finite overflow and ±Inf saturate to ±448
(`0x7E`/`0xFE`).  NaN becomes `0x7F`.  `-0` becomes `0x80`.

**Errors:** None.

**See also:** `wok_e4m3_to_f32`

---

### wok_e4m3_to_f32

```c
WOK_HD static inline float wok_e4m3_to_f32(uint8_t b);
```

**Kind:** function
**Header:** `wok/dtype/fp8.h`

**Description.** Decodes an E4M3 byte to `f32`, normalizing subnormals.

**Parameters:**
- `b` (`uint8_t`) — E4M3 byte.

**Returns:** The corresponding `float`.  `0x7F` and `0xFF` decode to a quiet NaN
(`0x7FC00000`).  Signed zero is preserved.

**Errors:** None.

**See also:** `wok_f32_to_e4m3`

---

### wok_f32_to_e5m2

```c
WOK_HD static inline uint8_t wok_f32_to_e5m2(float x);
```

**Kind:** function
**Header:** `wok/dtype/fp8.h`

**Description.** Converts `f32` to OCP FP8 E5M2 (1-5-2, bias 15, max finite
57344, infinities at `0x7C`/`0xFC`) with round-to-nearest-even.

**Parameters:**
- `x` (`float`) — Value to convert.

**Returns:** The E5M2 byte.  Finite overflow and ±Inf saturate to ±57344
(`0x7B`/`0xFB`).  NaN becomes `0x7F`.  `-0` becomes `0x80`.

**Errors:** None.

**Notes:** The encoder never emits the infinity codes; it saturates instead.
Decoding still accepts them.

**See also:** `wok_e5m2_to_f32`

---

### wok_e5m2_to_f32

```c
WOK_HD static inline float wok_e5m2_to_f32(uint8_t b);
```

**Kind:** function
**Header:** `wok/dtype/fp8.h`

**Description.** Decodes an E5M2 byte to `f32`, normalizing subnormals and
preserving Inf/NaN.

**Parameters:**
- `b` (`uint8_t`) — E5M2 byte.

**Returns:** The corresponding `float`.  `0x7C`/`0xFC` decode to ±Inf;
`0x7D`–`0x7F` and `0xFD`–`0xFF` decode to a quiet NaN (`0x7FC00000`).

**Errors:** None.

**See also:** `wok_f32_to_e5m2`
