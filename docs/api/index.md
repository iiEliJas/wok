# wok API reference

**Version 0.1.0**

This directory is the reference documentation for the public `wok` API.  It is
split by module so a documentation tool can load one module at a time, the way
`pydoc` loads one Python module.

| Module | Header | Implementation | Summary |
| :-- | :-- | :-- | :-- |
| [`wokBasic`](basic.md) | `wok/wokBasic.h` | `src/core/*.c` | Status, diagnostics, checked arithmetic, timer, RNG, file append, runtime. |
| [`wokVersion`](basic.md) | `wok/wokVersion.h` | `src/core/version.c` | Semantic version macros and `wok_version`; included by `wokBasic.h`. |
| [`wokTest`](test.md) | `wok/wokTest.h` | header-only | Test suites, assertions, skip helpers, exit-code policy. |
| [`wokArena`](arena.md) | `wok/wokArena.h` | `src/mem/arena.c` | Bump allocator with alignment, overflow checks, and marks. |
| [`wokDtype`](dtype.md) | `wok/wokDtype.h` | `src/dtype/dtype.c`, `include/wok/dtype/*.h` | Dtype table, predicates, BF16/F16/FP8 conversions, quant helpers. |
| [`wokTensor`](tensor.md) | `wok/wokTensor.h` | `src/tensor/tensor.c`, `src/tensor/ops_cpu.c` | Arena-backed descriptors, views, copies, CPU reference ops. |
| [`wokParity`](parity.md) | `wok/wokParity.h` | `src/parity/compare.c`, `src/parity/golden.c` | Tolerances, NaN/Inf policy, tensor comparison, golden files. |
| [`wokBench`](bench.md) | `wok/wokBench.h` | `src/bench/harness.c`, `src/bench/device_table.c` | Statistics, sample collection, metrics, JSONL results, device peaks. |
| [`wokCuda`](cuda.md) | `wok_cuda_shim.h`, `wok_cuda_ops.h` | `cuda/src/*.cu` | Optional CUDA backend: C shim over the runtime and device tensor arms (`WOK_WITH_CUDA`). |
| `wok` (umbrella) | `wok/wok.h` | — | Includes `wokBasic`, `wokArena`, `wokDtype`, `wokTensor`, `wokParity`, `wokBench`, and `wokTest`. |
| `wokMem` (alias) | `wok/wokMem.h` | — | Historical forwarder to `wokArena.h`. |

Every module depends on `wokBasic`.  `wokTest` additionally calls the runtime
descriptor for `WOK_TEST_SKIP_IF_NO_CUDA`; `wokArena` uses `wok_backend` and the
checked-size helpers; `wokDtype` uses `wok_status` and the bit-cast helpers;
`wokTensor` uses the arena, dtype table, and RNG; `wokParity` uses the tensor
and dtype layers and reads every dtype through `wokDtype`; `wokBench` uses the
timer, checked arithmetic, and file-append helpers in `wokBasic`; `wokCuda` is
a leaf whose `.cu` files never reference `libwok` symbols.

---

## Documentation format

The files in this directory use one fixed layout so a script can parse them
without a full Markdown parser.

### Module header

Each file starts with:

```text
# <module name>

<one-paragraph summary>

## Module

- **Header:** `<include path>`
- **Since:** `<version>`
- **Depends on:** `<module list>`
- **Source:** `<source path or "header-only">`
```

### Symbol index

Immediately after the metadata:

```text
## Symbol index

| Symbol | Kind | Summary |
| :-- | :-- | :-- |
| `<name>` | `<kind>` | <one-line summary> |
```

`Kind` is one of `enum`, `struct`, `typedef`, `function`, `macro`, or
`constant`.

### Symbol sections

Every symbol then gets its own level-3 section:

````text
## Symbols

### <name>

```c
<declaration>
```

**Kind:** <kind>
**Header:** `<include path>`

**Description.** <paragraphs>

**Parameters:**
- `<name>` (`<type>`) — <description>

**Returns:** <description>
**Errors:** <description>
**Notes:** <paragraphs>
**Example:** <paragraphs or code>
**See also:** `<symbol>`, `<symbol>`
````

Rules:

- `### ` headings are symbol names.  They are unique inside a module.
- The first fenced C code block is the declaration.
- Field labels are bold (`**Label:**`) and appear in the order shown above.
- Only `Parameters`, `Returns`, `Errors`, `Notes`, `Example`, `See also`, and
  `Conditional` are optional.
- `Parameters` entries are single lines of the form
  ``- `name` (`type`) — description``.
- Enumerators and struct fields are rows in a Markdown table inside the
  symbol's section, not separate `###` sections.
- `Conditional` names the compile-time flag that must be defined for the
  symbol to exist.

This is deliberately close to a man page: `Description` is prose, `Parameters`
and `Returns` are the call contract, and `Errors` enumerates every failure the
implementation can report.

---

## Conventions used by every module

### Status values

Fallible functions return `wok_status`.  `WOK_OK` is `0`.  Numeric values are
frozen because they appear in logs and golden files.

| Value | Numeric | Meaning |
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

### Ownership

- `wok` does not allocate hidden global or thread-local scratch memory.
- An arena owns its backing memory only after `wok_arena_init`; a buffer arena
  is a non-owning view.
- Strings returned by `wok_status_str` and `wok_dtype_name` are static.

### Threading

All functions are reentrant except `wok_runtime_init`, `wok_set_assert_handler`,
and `wok_runtime_get` before the first `wok_runtime_init`.

### C and C++

Every public header has an `extern "C"` guard and compiles standalone as C99 and
C++17.  The library is C99.
