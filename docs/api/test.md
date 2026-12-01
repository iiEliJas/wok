# wokTest

A deliberately small, header-only test framework.  Suites are explicit tables;
there is no auto-registration.  Test functions return `wok_test_result` and use
the `WOK_TEST_*` macros, which print a diagnostic and return `WOK_TEST_FAIL` on
the spot.

## Module

- **Header:** `wok/wokTest.h`
- **Since:** `0.1.0`
- **Depends on:** `wokBasic`
- **Source:** header-only

## Symbol index

| Symbol | Kind | Summary |
| :-- | :-- | :-- |
| `wok_test_result` | enum | Result of one test case. |
| `wok_test_fn` | typedef | Signature of a test case. |
| `wok_test_case` | struct | One named test case. |
| `wok_test_suite` | struct | A named table of test cases. |
| `wok_test_stats` | struct | Passed/failed/skipped counters. |
| `WOK_TEST_CASE` | macro | Build a `wok_test_case` from a function name. |
| `wok_test_print_failure` | function | Shared diagnostic printer. |
| `WOK_TEST_ASSERT` | macro | Boolean assertion. |
| `WOK_TEST_ASSERT_STATUS` | macro | Status equality assertion. |
| `WOK_TEST_ASSERT_OK` | macro | Assert that a status is `WOK_OK`. |
| `WOK_TEST_ASSERT_EQ_U64` | macro | Unsigned 64-bit equality assertion. |
| `WOK_TEST_ASSERT_EQ_I64` | macro | Signed 64-bit equality assertion. |
| `WOK_TEST_ASSERT_PTR_ALIGNED` | macro | Pointer-alignment assertion. |
| `WOK_TEST_ASSERT_CLOSE` | macro | Scalar closeness assertion. |
| `WOK_TEST_SKIP` | macro | Skip the current case with a reason. |
| `WOK_TEST_SKIP_IF_NO_CUDA` | macro | Skip when no CUDA device is available. |
| `WOK_TEST_ASSERT_TENSOR_CLOSE` | macro | Tensor comparison assertion; opt-in. |
| `wok_test_run_suite` | function | Run a suite, optionally filtering by case name. |
| `wok_test_exit_code` | function | Map statistics to the ctest exit-code contract. |

## Symbols

### wok_test_result

```c
typedef enum {
    WOK_TEST_PASS = 0,
    WOK_TEST_FAIL = 1,
    WOK_TEST_SKIP = 2
} wok_test_result;
```

**Kind:** enum
**Header:** `wok/wokTest.h`

**Description.** Result returned by every test case.

| Enumerator | Value | Meaning |
| :-- | :-: | :-- |
| `WOK_TEST_PASS` | 0 | The case succeeded. |
| `WOK_TEST_FAIL` | 1 | The case failed. |
| `WOK_TEST_SKIP` | 2 | The case was skipped, for example because hardware is absent. |

**Notes:** Any value outside the enum is treated as a failure by
`wok_test_run_suite`.

**See also:** `wok_test_fn`, `wok_test_run_suite`

---

### wok_test_fn

```c
typedef wok_test_result (*wok_test_fn)(void);
```

**Kind:** typedef
**Header:** `wok/wokTest.h`

**Description.** Signature of a test case.  The function takes no arguments and
returns `wok_test_result`.  The assertion macros return `WOK_TEST_FAIL` from
this function.

**See also:** `wok_test_case`

---

### wok_test_case

```c
typedef struct {
    const char *name;
    wok_test_fn fn;
} wok_test_case;
```

**Kind:** struct
**Header:** `wok/wokTest.h`

**Description.** One named test case.

| Field | Type | Meaning |
| :-- | :-- | :-- |
| `name` | `const char *` | Case name printed in results and used by the case filter. |
| `fn` | `wok_test_fn` | Function to call. |

**See also:** `WOK_TEST_CASE`

---

### wok_test_suite

```c
typedef struct {
    const char *suite;
    const wok_test_case *cases;
    size_t count;
} wok_test_suite;
```

**Kind:** struct
**Header:** `wok/wokTest.h`

**Description.** A named table of test cases.  Suites are registered explicitly
in `tests/test_main.c`.

| Field | Type | Meaning |
| :-- | :-- | :-- |
| `suite` | `const char *` | Suite name used in result lines and by the suite filter. |
| `cases` | `const wok_test_case *` | Array of cases. |
| `count` | `size_t` | Number of entries in `cases`. |

**Example:**

```c
static const wok_test_case CASES[] = {
    WOK_TEST_CASE(my_case),
};

const wok_test_suite wok_suite_mine = {
    "mine", CASES, sizeof(CASES) / sizeof(CASES[0])
};
```

**See also:** `wok_test_run_suite`

---

### wok_test_stats

```c
typedef struct {
    size_t passed;
    size_t failed;
    size_t skipped;
} wok_test_stats;
```

**Kind:** struct
**Header:** `wok/wokTest.h`

**Description.** Counters returned by `wok_test_run_suite` and consumed by
`wok_test_exit_code`.

| Field | Type | Meaning |
| :-- | :-- | :-- |
| `passed` | `size_t` | Number of cases that returned `WOK_TEST_PASS`. |
| `failed` | `size_t` | Number of cases that returned `WOK_TEST_FAIL` or an invalid result. |
| `skipped` | `size_t` | Number of cases that returned `WOK_TEST_SKIP`. |

**See also:** `wok_test_run_suite`, `wok_test_exit_code`

---

### WOK_TEST_CASE

```c
#define WOK_TEST_CASE(fn) {#fn, fn}
```

**Kind:** macro
**Header:** `wok/wokTest.h`

**Description.** Expands to a `wok_test_case` initializer whose name is the
stringified function name.

**Parameters:**
- `fn` (`wok_test_fn`) — Test function.

**Returns:** A brace-enclosed initializer.

**Errors:** None.

**Notes:** The name is exactly `#fn`, so renaming the function renames the case
and any `--case` filter must follow.

**See also:** `wok_test_case`

---

### wok_test_print_failure

```c
static inline void wok_test_print_failure(const char *file, int line,
                                          const char *macro,
                                          const char *fmt, ...);
```

**Kind:** function
**Header:** `wok/wokTest.h`

**Description.** Prints a diagnostic to standard error in the form

```text
file:line: macro: message
```

It is public so custom assertion helpers can use the same format.

**Parameters:**
- `file` (`const char *`) — Source file, normally `__FILE__`.
- `line` (`int`) — Source line, normally `__LINE__`.
- `macro` (`const char *`) — Assertion macro name.
- `fmt` (`const char *`) — `printf` format string.
- `...` — Format arguments.

**Returns:** Nothing.

**Errors:** None.  Output failures are ignored.

**See also:** `WOK_TEST_ASSERT`

---

### WOK_TEST_ASSERT

```c
#define WOK_TEST_ASSERT(cond)
```

**Kind:** macro
**Header:** `wok/wokTest.h`

**Description.** Evaluates `cond` once.  When it is false, prints the expression
with `wok_test_print_failure` and returns `WOK_TEST_FAIL` from the enclosing
test function.

**Parameters:**
- `cond` (`bool`) — Condition that must be true.

**Returns:** Nothing on success; `WOK_TEST_FAIL` on failure.

**Errors:** Fails the current test case.

**Notes:** Always active; it is independent of `WOK_DEBUG`.

**See also:** `WOK_TEST_ASSERT_MSG` (not provided), `wok_test_print_failure`

---

### WOK_TEST_ASSERT_STATUS

```c
#define WOK_TEST_ASSERT_STATUS(expr, expected)
```

**Kind:** macro
**Header:** `wok/wokTest.h`

**Description.** Evaluates `expr` and `expected` once each and compares them as
`wok_status`.  On mismatch, prints both names and returns `WOK_TEST_FAIL`.

**Parameters:**
- `expr` (`wok_status`) — Expression under test.
- `expected` (`wok_status`) — Expected status.

**Returns:** Nothing on success; `WOK_TEST_FAIL` on failure.

**Errors:** Fails the current test case.

**See also:** `WOK_TEST_ASSERT_OK`

---

### WOK_TEST_ASSERT_OK

```c
#define WOK_TEST_ASSERT_OK(expr)
```

**Kind:** macro
**Header:** `wok/wokTest.h`

**Description.** Shorthand for `WOK_TEST_ASSERT_STATUS((expr), WOK_OK)`.

**Parameters:**
- `expr` (`wok_status`) — Expression that must succeed.

**Returns:** Nothing on success; `WOK_TEST_FAIL` on failure.

**Errors:** Fails the current test case.

**See also:** `WOK_TEST_ASSERT_STATUS`

---

### WOK_TEST_ASSERT_EQ_U64

```c
#define WOK_TEST_ASSERT_EQ_U64(a, b)
```

**Kind:** macro
**Header:** `wok/wokTest.h`

**Description.** Casts both arguments to `uint64_t`, compares them, and prints
both values on mismatch.

**Parameters:**
- `a` (`uint64_t`) — Actual value.
- `b` (`uint64_t`) — Expected value.

**Returns:** Nothing on success; `WOK_TEST_FAIL` on failure.

**Errors:** Fails the current test case.

**Notes:** Each argument is evaluated once.

**See also:** `WOK_TEST_ASSERT_EQ_I64`

---

### WOK_TEST_ASSERT_EQ_I64

```c
#define WOK_TEST_ASSERT_EQ_I64(a, b)
```

**Kind:** macro
**Header:** `wok/wokTest.h`

**Description.** Casts both arguments to `int64_t`, compares them, and prints
both values on mismatch.

**Parameters:**
- `a` (`int64_t`) — Actual value.
- `b` (`int64_t`) — Expected value.

**Returns:** Nothing on success; `WOK_TEST_FAIL` on failure.

**Errors:** Fails the current test case.

**Notes:** Each argument is evaluated once.

**See also:** `WOK_TEST_ASSERT_EQ_U64`

---

### WOK_TEST_ASSERT_PTR_ALIGNED

```c
#define WOK_TEST_ASSERT_PTR_ALIGNED(p, a)
```

**Kind:** macro
**Header:** `wok/wokTest.h`

**Description.** Checks that `(uintptr_t)p % a == 0`.

**Parameters:**
- `p` (`const void *`) — Pointer to check.
- `a` (`size_t`) — Required alignment; must be non-zero.

**Returns:** Nothing on success; `WOK_TEST_FAIL` on failure.

**Errors:** Fails the current test case when `a == 0` or the pointer is
misaligned.

**See also:** `wok_arena_alloc`

---

### WOK_TEST_ASSERT_CLOSE

```c
#define WOK_TEST_ASSERT_CLOSE(a, b, atol, rtol)
```

**Kind:** macro
**Header:** `wok/wokTest.h`

**Description.** Converts all four arguments to `double` and checks
`wok_close_f64(a, b, atol, rtol)`.  On failure it prints both values and the
tolerances.

**Parameters:**
- `a` (`double`) — Actual value.
- `b` (`double`) — Expected value.
- `atol` (`double`) — Absolute tolerance.
- `rtol` (`double`) — Relative tolerance.

**Returns:** Nothing on success; `WOK_TEST_FAIL` on failure.

**Errors:** Fails the current test case.

**See also:** `wok_close_f64`

---

### WOK_TEST_SKIP

```c
#define WOK_TEST_SKIP(reason)
```

**Kind:** macro
**Header:** `wok/wokTest.h`

**Description.** Prints `  skip: <reason>` and returns `WOK_TEST_SKIP` from the
enclosing test function.

**Parameters:**
- `reason` (`const char *`) — Human-readable reason.

**Returns:** `WOK_TEST_SKIP`.

**Errors:** None; this is not a failure.

**Notes:** Use it for missing hardware or an unimplemented phase.

**See also:** `WOK_TEST_SKIP_IF_NO_CUDA`

---

### WOK_TEST_SKIP_IF_NO_CUDA

```c
#define WOK_TEST_SKIP_IF_NO_CUDA()
```

**Kind:** macro
**Header:** `wok/wokTest.h`

**Description.** Reads `wok_runtime_get()->cuda_available`; when it is false,
skips the current case with the reason `"no CUDA device"`.

**Returns:** Nothing when CUDA is available; `WOK_TEST_SKIP` otherwise.

**Errors:** None.

**Notes:** The runtime must have been initialised (the test entry point does
this) for the probe result to be meaningful.

**See also:** `WOK_TEST_SKIP`, `wok_runtime_get`

---

### WOK_TEST_ASSERT_TENSOR_CLOSE

```c
#define WOK_TEST_ASSERT_TENSOR_CLOSE(a, b, tol)
```

**Kind:** macro
**Header:** `wok/wokTest.h`

**Description.** Compares two tensors through `wok_check_close` and returns
`WOK_TEST_FAIL` when the comparison does not return `WOK_OK`.

**Parameters:**
- `a` (`wok_tensor`) — Actual tensor.
- `b` (`wok_tensor`) — Expected tensor.
- `tol` (`double`) — Tolerance.

**Returns:** Nothing on success; `WOK_TEST_FAIL` on failure.

**Errors:** Fails the current test case.

**Conditional:** Only defined when `WOK_TEST_WITH_PARITY` is defined before
including `wok/wokTest.h`.  It includes `wok/wokParity.h` and calls
`wok_check_close` from `wokParity`.

**See also:** `wok_check_close`, `WOK_TEST_ASSERT_CLOSE`

---

### wok_test_run_suite

```c
static inline wok_test_stats wok_test_run_suite(const wok_test_suite *suite,
                                                const char *case_filter);
```

**Kind:** function
**Header:** `wok/wokTest.h`

**Description.** Runs every case in `suite` whose name exactly matches
`case_filter`, or every case when `case_filter` is `NULL`.  Prints one line per
case and a summary line:

```text
[PASS] basic.status_str
[FAIL] basic.check_macro
[SKIP] cuda_parity.parity_matmul
== basic: 16 passed, 1 failed, 0 skipped
```

**Parameters:**
- `suite` (`const wok_test_suite *`) — Suite to run; `NULL` returns zero
  statistics.
- `case_filter` (`const char *`) — Exact case name, or `NULL` for all cases.

**Returns:** The `wok_test_stats` for the cases that ran.

**Errors:** A test case that returns an invalid result is counted as failed.

**Notes:** The filter is exact, not a substring or glob.  A case that returns
`WOK_TEST_SKIP` still counts as skipped even if other cases pass.

**See also:** `wok_test_exit_code`

---

### wok_test_exit_code

```c
static inline int wok_test_exit_code(const wok_test_stats *total);
```

**Kind:** function
**Header:** `wok/wokTest.h`

**Description.** Maps aggregate statistics to the ctest exit-code contract.

**Parameters:**
- `total` (`const wok_test_stats *`) — Aggregate counters; `NULL` returns `0`.

**Returns:** One of:

| Condition | Exit code |
| :-- | :-: |
| Any failure | 1 |
| No failure, at least one pass | 0 |
| No failure, no pass, at least one skip | 77 |
| Empty run | 0 |

**Errors:** None.

**Notes:** `77` is ctest's `SKIP_RETURN_CODE`, so a suite that is entirely
skipped is reported as **Skipped**, not **Passed**.

**See also:** `wok_test_run_suite`
