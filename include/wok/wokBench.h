#ifndef WOK_BENCH_H
#define WOK_BENCH_H

#include "wok/wokBasic.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Integer-nanosecond timing summaries.  n == 0 is rejected by
// wok_bench_stats_compute; there is no "empty" statistics value to inspect.
typedef struct {
    size_t n;
    double min_ns;
    double max_ns;
    double mean_ns;
    double stddev_ns; // Population standard deviation (divide by n).
    double p50_ns;    // Nearest-rank percentiles.
    double p90_ns;
    double p99_ns;
} wok_bench_stats;

// Sorts a copy of samples_ns into scratch (n entries) and fills out.
// The input array is never modified.  scratch must not alias samples_ns.
// n == 0, a NULL argument, or scratch == samples_ns returns WOK_ERR_INVALID
// and leaves *out untouched.  The two-pass mean/stddev uses double arithmetic;
// a total above 2^53 ns (about 104 days) can lose integer precision.
wok_status wok_bench_stats_compute(const uint64_t *samples_ns, size_t n, uint64_t *scratch, wok_bench_stats *out);

// Nearest-rank percentile of an ascending array: rank = ceil(p/100 * n),
// clamped to [1, n], result = sorted[rank - 1].  A tiny epsilon absorbs the
// usual binary floating-point error (0.9 * 10 == 9.000000000000002).
// Returns NaN for a NULL array, n == 0, or p outside (0, 100].
double wok_bench_percentile_sorted(const uint64_t *sorted, size_t n, double p);

// A benchmark body.  It must perform any device synchronization itself before
// returning; the harness can only time the host call.
typedef wok_status (*wok_bench_fn)(void *ctx);

typedef struct {
    size_t warmup;
    size_t iters;
    bool discard_cold;
} wok_bench_config;

// warmup = 5, iters = 30, discard_cold = true.
wok_bench_config wok_bench_defaults(void);

// Runs one optional cold pass (only when cfg->discard_cold), cfg->warmup
// untimed calls, then cfg->iters calls each timed with its own wok_timer.
// samples_out must have room for cfg->iters entries.  A non-OK status from fn
// stops the run and is returned unchanged; already recorded samples stay
// written.  cfg->iters == 0 or a NULL argument returns WOK_ERR_INVALID.
wok_status wok_bench_collect(wok_bench_fn fn, void *ctx, const wok_bench_config *cfg, uint64_t *samples_out);

// Decimal GB/s: bytes / seconds / 1e9.
double wok_gbps(double bytes, double seconds);

// Decimal GFLOP/s: flops / seconds / 1e9.
double wok_gflops(double flops, double seconds);

// Fraction of a TFLOPS peak: achieved_tflops / peak_tflops.
double wok_mfu(double achieved_tflops, double peak_tflops);

// Fraction of a GB/s peak: achieved_gbps / peak_gbps.
double wok_mbu(double achieved_gbps, double peak_gbps);

// FLOPs per byte: flops / bytes.
double wok_arithmetic_intensity(double flops, double bytes);

#define WOK_BENCH_MAX_METRICS 16

typedef struct {
    char key[32];
    double value;
} wok_bench_metric;

typedef struct {
    char name[64];
    char tag[64];
    char phase[32];
    wok_bench_stats latency;
    wok_bench_metric metrics[WOK_BENCH_MAX_METRICS];
    size_t num_metrics;
} wok_bench_result;

// Zeroes the record and copies name/tag/phase with safe truncation.  The
// buffers always stay NUL-terminated.  Truncation is not an error.  NULL
// strings become empty strings; a NULL result is a no-op.
void wok_bench_result_init(wok_bench_result *r, const char *name, const char *tag, const char *phase);

// Inserts or replaces a metric by key (the key is truncated to fit).  At most
// WOK_BENCH_MAX_METRICS distinct keys are kept; a new key when full returns
// WOK_ERR_RANGE and leaves the record unchanged.  A NULL result or key, or an
// empty key, returns WOK_ERR_INVALID.
wok_status wok_bench_result_add_metric(wok_bench_result *r, const char *key, double value);

// Renders one JSON object.  Numbers use %.17g with a forced '.' decimal
// separator; NaN and infinities become null.  buf is always NUL-terminated on
// success.  A buffer that cannot hold the whole object returns WOK_ERR_RANGE,
// sets buf[0] = '\0' when cap > 0, and reports the required size (excluding the
// terminator) in *len.  NULL result/buffer/len is WOK_ERR_INVALID.
wok_status wok_bench_result_to_json(const wok_bench_result *r, char *buf, size_t cap, size_t *len);

// Serializes with wok_bench_result_to_json and appends one line through
// wok_file_append_line.  Returns WOK_ERR_INVALID for bad arguments,
// WOK_ERR_OOM if the temporary buffer cannot be allocated, and WOK_ERR_IO when
// the file cannot be opened or written.
wok_status wok_bench_result_append(const wok_bench_result *r, const char *path);

typedef struct {
    const char *name_substr;
    double peak_fp32_tflops;
    double peak_bf16_tflops;
    double peak_fp8_tflops;
    double peak_bw_gbps;
} wok_device_spec;

// Case-insensitive substring lookup.  When several rows match, the longest
// name_substr wins; an exact tie keeps the first row in the table.  Returns
// NULL for a NULL name, an empty name, or no match.
const wok_device_spec *wok_device_lookup(const char *device_name);

// Copies the wok_device_lookup result into *out.  No match, a NULL argument,
// or an unknown device returns WOK_ERR_INVALID and leaves *out unchanged.
wok_status wok_device_resolve(const char *device_name, wok_device_spec *out);

#ifdef __cplusplus
}
#endif

#endif // WOK_BENCH_H
