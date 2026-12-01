# wokBench

A benchmark layer with integer-nanosecond samples, warmup discipline,
nearest-rank percentiles, throughput and utilization metrics, a JSONL result
record, and a small GPU peak table.  `wokBench` depends only on `wokBasic`; it
has no CUDA headers and no static mutable state, so a benchmark body can be
called from anywhere.

## Module

- **Header:** `wok/wokBench.h`
- **Since:** `0.1.0`
- **Depends on:** `wokBasic`
- **Source:** `src/bench/harness.c`, `src/bench/device_table.c`

## Symbol index

| Symbol | Kind | Summary |
| :-- | :-- | :-- |
| `wok_bench_stats` | struct | Count, min/max, mean, population stddev, p50/p90/p99. |
| `wok_bench_stats_compute` | function | Sort a copy and fill a statistics report. |
| `wok_bench_percentile_sorted` | function | Nearest-rank percentile of an ascending array. |
| `wok_bench_fn` | typedef | Benchmark body returning `wok_status`. |
| `wok_bench_config` | struct | Warmup count, timed iterations, cold-pass policy. |
| `wok_bench_defaults` | function | `{5, 30, true}`. |
| `wok_bench_collect` | function | Cold pass, warmup, then timed iterations. |
| `wok_gbps` | function | Decimal GB/s. |
| `wok_gflops` | function | Decimal GFLOP/s. |
| `wok_mfu` | function | Fraction of a TFLOPS peak. |
| `wok_mbu` | function | Fraction of a GB/s peak. |
| `wok_arithmetic_intensity` | function | FLOPs per byte. |
| `WOK_BENCH_MAX_METRICS` | macro | Maximum distinct metrics in one result (16). |
| `wok_bench_metric` | struct | One key/value metric. |
| `wok_bench_result` | struct | Name, tag, phase, latency, metrics. |
| `wok_bench_result_init` | function | Zero and label a result with safe truncation. |
| `wok_bench_result_add_metric` | function | Upsert a metric by key. |
| `wok_bench_result_to_json` | function | Render one JSON object into a caller buffer. |
| `wok_bench_result_append` | function | Serialize and append one JSONL line. |
| `wok_device_spec` | struct | Peak FP32/BF16/FP8 TFLOPS and bandwidth for one GPU row. |
| `wok_device_lookup` | function | Case-insensitive longest-substring device lookup. |
| `wok_device_resolve` | function | Copying wrapper around `wok_device_lookup`. |

## Symbols

### wok_bench_stats

```c
typedef struct {
    size_t n;
    double min_ns;
    double max_ns;
    double mean_ns;
    double stddev_ns;
    double p50_ns;
    double p90_ns;
    double p99_ns;
} wok_bench_stats;
```

**Kind:** struct
**Header:** `wok/wokBench.h`

**Description.** Latency summary in integer nanoseconds.  `stddev_ns` is the
population standard deviation (divide by `n`).  Percentiles are nearest-rank,
which is the correct definition for a small sample count and does not
interpolate between neighbours.

**Notes:** A p90 needs roughly 10 samples and a p99 roughly 100 before either
is meaningful.  The functions still compute a value for smaller `n`; the
warning is a reporting rule, not an error.

---

### wok_bench_stats_compute

```c
wok_status wok_bench_stats_compute(const uint64_t *samples_ns, size_t n,
                                   uint64_t *scratch, wok_bench_stats *out);
```

**Kind:** function
**Header:** `wok/wokBench.h`

**Description.** Copies `samples_ns` into the caller-supplied `scratch` (the
same number of entries), sorts the copy, and fills `out`.  The input array is
never modified, and no internal allocation is performed.

The mean is computed first and the squared deviations in a second pass, which
is more stable than a one-pass sum of squares.  Sums above 2^53 ns (about 104
days) can lose integer precision in `double`.

**Returns:** `WOK_OK`; `WOK_ERR_INVALID` for a NULL pointer, `n == 0`, or
`scratch == samples_ns`; `WOK_ERR_OVERFLOW` if `n * sizeof(uint64_t)` does not
fit in `size_t`.  On failure `*out` is untouched.

**See also:** `wok_bench_percentile_sorted`

---

### wok_bench_percentile_sorted

```c
double wok_bench_percentile_sorted(const uint64_t *sorted, size_t n, double p);
```

**Kind:** function
**Header:** `wok/wokBench.h`

**Description.** Returns the nearest-rank percentile of an ascending array:

```text
rank   = ceil(p / 100 * n), clamped to [1, n]
result = sorted[rank - 1]
```

The rank is computed in `long double` with a `1e-9` epsilon, so the binary
representation of `0.9 * 10 == 9.000000000000002` still produces rank 9 rather
than 10.

**Returns:** the selected sample, or `NaN` for a NULL array, `n == 0`, or `p`
outside `(0, 100]` (including a NaN `p`).

**See also:** `wok_bench_stats_compute`

---

### wok_bench_fn

```c
typedef wok_status (*wok_bench_fn)(void *ctx);
```

**Kind:** typedef
**Header:** `wok/wokBench.h`

**Description.** A benchmark body.  It must synchronize any device work before
returning; the harness times the host call and cannot know that an asynchronous
kernel is still running.

**See also:** `wok_bench_collect`

---

### wok_bench_config

```c
typedef struct {
    size_t warmup;
    size_t iters;
    bool discard_cold;
} wok_bench_config;
```

**Kind:** struct
**Header:** `wok/wokBench.h`

**Description.** Controls `wok_bench_collect`.  `warmup` untimed calls follow an
optional cold pass, then `iters` calls are timed.  `discard_cold` selects
whether the extra cold call is made and discarded.

**See also:** `wok_bench_defaults`, `wok_bench_collect`

---

### wok_bench_defaults

```c
wok_bench_config wok_bench_defaults(void);
```

**Kind:** function
**Header:** `wok/wokBench.h`

**Description.** Returns `{warmup = 5, iters = 30, discard_cold = true}`.

**See also:** `wok_bench_config`

---

### wok_bench_collect

```c
wok_status wok_bench_collect(wok_bench_fn fn, void *ctx,
                             const wok_bench_config *cfg,
                             uint64_t *samples_out);
```

**Kind:** function
**Header:** `wok/wokBench.h`

**Description.** Runs the sequence:

1. If `cfg->discard_cold`, one untimed call that is not recorded.
2. `cfg->warmup` untimed calls.
3. `cfg->iters` timed calls, each with its own `wok_timer`.

There is no static timer state, so nested or concurrent collections are safe.
`samples_out` must have room for `cfg->iters` entries; each successful timed
call writes one duration in nanoseconds.

**Returns:** `WOK_OK`; the callback's status unchanged if it fails (the run
stops immediately, and earlier samples remain written); `WOK_ERR_INVALID` for a
NULL argument or `cfg->iters == 0`.

**See also:** `wok_bench_config`, `wok_bench_fn`

---

### wok_gbps

```c
double wok_gbps(double bytes, double seconds);
```

**Kind:** function
**Header:** `wok/wokBench.h`

**Description.** `bytes / seconds / 1e9`: decimal GB/s, not GiB/s.

**Returns:** `NaN` when `seconds <= 0`, `bytes < 0`, or either value is NaN.

---

### wok_gflops

```c
double wok_gflops(double flops, double seconds);
```

**Kind:** function
**Header:** `wok/wokBench.h`

**Description.** `flops / seconds / 1e9`: decimal GFLOP/s, not GFLOP/s in
powers of 1024.

**Returns:** `NaN` when `seconds <= 0`, `flops < 0`, or either value is NaN.

---

### wok_mfu

```c
double wok_mfu(double achieved_tflops, double peak_tflops);
```

**Kind:** function
**Header:** `wok/wokBench.h`

**Description.** `achieved_tflops / peak_tflops`: the fraction of peak math
throughput, using whatever TFLOPS definition both arguments share.

**Returns:** `NaN` when `peak_tflops <= 0`, `achieved_tflops < 0`, or either
value is NaN.

---

### wok_mbu

```c
double wok_mbu(double achieved_gbps, double peak_gbps);
```

**Kind:** function
**Header:** `wok/wokBench.h`

**Description.** `achieved_gbps / peak_gbps`: the fraction of peak memory
bandwidth.

**Returns:** `NaN` when `peak_gbps <= 0`, `achieved_gbps < 0`, or either value
is NaN.

---

### wok_arithmetic_intensity

```c
double wok_arithmetic_intensity(double flops, double bytes);
```

**Kind:** function
**Header:** `wok/wokBench.h`

**Description.** `flops / bytes`: FLOPs per byte.

**Returns:** `NaN` when `bytes <= 0`, `flops < 0`, or either value is NaN.

---

### WOK_BENCH_MAX_METRICS

```c
#define WOK_BENCH_MAX_METRICS 16
```

**Kind:** macro
**Header:** `wok/wokBench.h`

**Description.** Capacity of the metric array in `wok_bench_result`.

**See also:** `wok_bench_result_add_metric`

---

### wok_bench_metric

```c
typedef struct {
    char key[32];
    double value;
} wok_bench_metric;
```

**Kind:** struct
**Header:** `wok/wokBench.h`

**Description.** One named metric.  Keys are NUL-terminated and truncated to 31
bytes when added.

**See also:** `wok_bench_result_add_metric`

---

### wok_bench_result

```c
typedef struct {
    char name[64];
    char tag[64];
    char phase[32];
    wok_bench_stats latency;
    wok_bench_metric metrics[WOK_BENCH_MAX_METRICS];
    size_t num_metrics;
} wok_bench_result;
```

**Kind:** struct
**Header:** `wok/wokBench.h`

**Description.** The record written as one JSONL line.  `name`, `tag`, and
`phase` are informational labels; `num_metrics` bounds the used prefix of
`metrics`.

**See also:** `wok_bench_result_init`, `wok_bench_result_to_json`

---

### wok_bench_result_init

```c
void wok_bench_result_init(wok_bench_result *r, const char *name,
                           const char *tag, const char *phase);
```

**Kind:** function
**Header:** `wok/wokBench.h`

**Description.** Zeroes the whole record and copies the three labels, truncating
each to one less than its field size.  The buffers always stay NUL-terminated.
A NULL string becomes `""`.  A NULL `r` is a no-op.

**See also:** `wok_bench_result`

---

### wok_bench_result_add_metric

```c
wok_status wok_bench_result_add_metric(wok_bench_result *r, const char *key,
                                       double value);
```

**Kind:** function
**Header:** `wok/wokBench.h`

**Description.** Inserts a metric, or replaces the value when a metric with the
same truncated key already exists.  NaN and infinities are stored as given; the
JSON writer serializes them as `null`.

**Returns:** `WOK_OK`; `WOK_ERR_INVALID` for a NULL result/key or an empty key;
`WOK_ERR_RANGE` when a new key arrives with all 16 slots used.  On
`WOK_ERR_RANGE` the record is unchanged.

**See also:** `WOK_BENCH_MAX_METRICS`

---

### wok_bench_result_to_json

```c
wok_status wok_bench_result_to_json(const wok_bench_result *r, char *buf,
                                    size_t cap, size_t *len);
```

**Kind:** function
**Header:** `wok/wokBench.h`

**Description.** Renders one object with this shape:

```json
{"name":"...","tag":"...","phase":"...",
 "latency":{"n":30,"min_ns":1,"max_ns":2,"mean_ns":1.5,"stddev_ns":0.25,
            "p50_ns":1,"p90_ns":2,"p99_ns":2},
 "metrics":{"gflops":4.25,"mbu":0.75}}
```

Strings escape `"`, `\`, newline, tab, carriage return, and the remaining
bytes below `0x20` as `\u00XX`.  Bytes at or above `0x20` are passed through
unchanged, including non-UTF-8 sequences.  Numbers use `%.17g`, always with a
`.` decimal separator even when `LC_NUMERIC` uses a comma; NaN and infinities
become `null`.

**Returns:** `WOK_OK` and the object length in `*len`; `WOK_ERR_RANGE` when
`cap` cannot hold the object plus its NUL (then `buf[0]` is set to `'\0'` when
`cap > 0`, and `*len` reports the required size); `WOK_ERR_INVALID` for a NULL
result/buffer/len.

**See also:** `wok_bench_result_append`

---

### wok_bench_result_append

```c
wok_status wok_bench_result_append(const wok_bench_result *r, const char *path);
```

**Kind:** function
**Header:** `wok/wokBench.h`

**Description.** Calls `wok_bench_result_to_json` and appends one line through
`wok_file_append_line`, which uses `O_APPEND` and a single `write` so lines from
separate processes do not interleave on local filesystems.

**Returns:** `WOK_OK`; `WOK_ERR_INVALID` for a NULL argument; `WOK_ERR_OOM` if
the temporary buffer cannot be allocated; `WOK_ERR_IO` if the file cannot be
opened or written.

**See also:** `wok_bench_result_to_json`

---

### wok_device_spec

```c
typedef struct {
    const char *name_substr;
    double peak_fp32_tflops;
    double peak_bf16_tflops;
    double peak_fp8_tflops;
    double peak_bw_gbps;
} wok_device_spec;
```

**Kind:** struct
**Header:** `wok/wokBench.h`

**Description.** One row of the built-in GPU peak table.  Values are dense
(non-sparse) vendor datasheet ceilings, recorded with a verification date in
`src/bench/device_table.c`.  A peak of zero means the hardware does not support
that format (for example FP8 on A100).

**Notes:** The table lives outside CUDA headers.  Capability probes such as
`supports_bf16`/`supports_fp8` belong to the CUDA shim, not here.

**See also:** `wok_device_lookup`

---

### wok_device_lookup

```c
const wok_device_spec *wok_device_lookup(const char *device_name);
```

**Kind:** function
**Header:** `wok/wokBench.h`

**Description.** Searches the table case-insensitively for rows whose
`name_substr` occurs in `device_name`.  The longest matching `name_substr`
wins, so `"RTX 4060 Ti"` beats `"RTX 4060"` for
`"NVIDIA GeForce RTX 4060 Ti"`.  A tie keeps the earlier row.

**Returns:** a pointer to a static table row; `NULL` for a NULL name, an empty
name, or no match.

**See also:** `wok_device_resolve`

---

### wok_device_resolve

```c
wok_status wok_device_resolve(const char *device_name, wok_device_spec *out);
```

**Kind:** function
**Header:** `wok/wokBench.h`

**Description.** Copies the lookup result into `*out`.

**Returns:** `WOK_OK`; `WOK_ERR_INVALID` for a NULL argument or no match, with
`*out` left unchanged.

**See also:** `wok_device_lookup`

## Example

`examples/bench.c` times a deterministic floating-point loop, builds a result,
and prints its JSON:

```bash
cmake --build build/debug-asan-local --target wok_example_bench
./build/debug-asan-local/wok_example_bench
```
