#include "wok/wokBench.h"

#include <locale.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---------------------------------------------------------------------------
// Statistics
// ---------------------------------------------------------------------------

static int compare_u64(const void *a, const void *b) {
    uint64_t av = *(const uint64_t *)a;
    uint64_t bv = *(const uint64_t *)b;
    if (av < bv) {
        return -1;
    }
    if (av > bv) {
        return 1;
    }
    return 0;
}

double wok_bench_percentile_sorted(const uint64_t *sorted, size_t n, double p) {
    long double scaled;
    long double base;
    long double frac;
    size_t rank;

    if (sorted == NULL || n == 0) {
        return NAN;
    }
    // The negated comparisons also reject NaN.
    if (!(p > 0.0) || !(p <= 100.0)) {
        return NAN;
    }

    // rank = ceil(p / 100 * n).  A tiny epsilon treats a value that is one or
    // two ULPs below an integer as that integer, so 0.9 * 10 does not become
    // rank 10.  The epsilon is far smaller than any meaningful rank step.
    scaled = ((long double)p * (long double)n) / 100.0L;
    base = floorl(scaled);
    frac = scaled - base;
    if (frac < 1e-9L) {
        rank = (size_t)base;
    } else {
        rank = (size_t)base + 1u;
    }

    if (rank < 1u) {
        rank = 1u;
    }
    if (rank > n) {
        rank = n;
    }
    return (double)sorted[rank - 1u];
}

wok_status wok_bench_stats_compute(const uint64_t *samples_ns, size_t n, uint64_t *scratch, wok_bench_stats *out) {
    wok_bench_stats stats;
    double sum;
    double mean;
    double acc;
    size_t i;

    if (samples_ns == NULL || scratch == NULL || out == NULL || n == 0) {
        return WOK_ERR_INVALID;
    }
    if (scratch == samples_ns) {
        return WOK_ERR_INVALID;
    }
    if (n > SIZE_MAX / sizeof(*scratch)) {
        return WOK_ERR_OVERFLOW;
    }

    memcpy(scratch, samples_ns, n * sizeof(*scratch));
    qsort(scratch, n, sizeof(*scratch), compare_u64);

    stats.n = n;
    stats.min_ns = (double)scratch[0];
    stats.max_ns = (double)scratch[n - 1u];

    // Two-pass: the mean first, then squared deviations.  This avoids the
    // cancellation that a one-pass sum of squares suffers on large timings.
    sum = 0.0;
    for (i = 0; i < n; ++i) {
        sum += (double)scratch[i];
    }
    mean = sum / (double)n;
    acc = 0.0;
    for (i = 0; i < n; ++i) {
        double d = (double)scratch[i] - mean;
        acc += d * d;
    }

    stats.mean_ns = mean;
    stats.stddev_ns = sqrt(acc / (double)n);
    stats.p50_ns = wok_bench_percentile_sorted(scratch, n, 50.0);
    stats.p90_ns = wok_bench_percentile_sorted(scratch, n, 90.0);
    stats.p99_ns = wok_bench_percentile_sorted(scratch, n, 99.0);

    *out = stats;
    return WOK_OK;
}

// ---------------------------------------------------------------------------
// Sample collection
// ---------------------------------------------------------------------------

wok_bench_config wok_bench_defaults(void) {
    wok_bench_config cfg;
    cfg.warmup = 5u;
    cfg.iters = 30u;
    cfg.discard_cold = true;
    return cfg;
}

wok_status wok_bench_collect(wok_bench_fn fn, void *ctx, const wok_bench_config *cfg, uint64_t *samples_out) {
    wok_status status;
    size_t i;

    if (fn == NULL || cfg == NULL || samples_out == NULL || cfg->iters == 0) {
        return WOK_ERR_INVALID;
    }

    if (cfg->discard_cold) {
        status = fn(ctx);
        if (status != WOK_OK) {
            return status;
        }
    }

    for (i = 0; i < cfg->warmup; ++i) {
        status = fn(ctx);
        if (status != WOK_OK) {
            return status;
        }
    }

    for (i = 0; i < cfg->iters; ++i) {
        wok_timer timer;
        wok_timer_start(&timer);
        status = fn(ctx);
        if (status != WOK_OK) {
            return status;
        }
        samples_out[i] = wok_timer_elapsed_ns(&timer);
    }

    return WOK_OK;
}

// ---------------------------------------------------------------------------
// Metrics
// ---------------------------------------------------------------------------

double wok_gbps(double bytes, double seconds) {
    if (!(seconds > 0.0) || !(bytes >= 0.0)) {
        return NAN;
    }
    return bytes / seconds / 1e9;
}

double wok_gflops(double flops, double seconds) {
    if (!(seconds > 0.0) || !(flops >= 0.0)) {
        return NAN;
    }
    return flops / seconds / 1e9;
}

double wok_mfu(double achieved_tflops, double peak_tflops) {
    if (!(peak_tflops > 0.0) || !(achieved_tflops >= 0.0)) {
        return NAN;
    }
    return achieved_tflops / peak_tflops;
}

double wok_mbu(double achieved_gbps, double peak_gbps) {
    if (!(peak_gbps > 0.0) || !(achieved_gbps >= 0.0)) {
        return NAN;
    }
    return achieved_gbps / peak_gbps;
}

double wok_arithmetic_intensity(double flops, double bytes) {
    if (!(bytes > 0.0) || !(flops >= 0.0)) {
        return NAN;
    }
    return flops / bytes;
}

// ---------------------------------------------------------------------------
// Result record
// ---------------------------------------------------------------------------

static void copy_truncated(char *dst, size_t cap, const char *src) {
    size_t len;
    if (cap == 0) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    len = strlen(src);
    if (len >= cap) {
        len = cap - 1u;
    }
    if (len != 0) {
        memcpy(dst, src, len);
    }
    dst[len] = '\0';
}

void wok_bench_result_init(wok_bench_result *r, const char *name, const char *tag, const char *phase) {
    if (r == NULL) {
        return;
    }
    memset(r, 0, sizeof(*r));
    copy_truncated(r->name, sizeof(r->name), name);
    copy_truncated(r->tag, sizeof(r->tag), tag);
    copy_truncated(r->phase, sizeof(r->phase), phase);
}

wok_status wok_bench_result_add_metric(wok_bench_result *r, const char *key, double value) {
    char truncated[sizeof(r->metrics[0].key)];
    size_t count;
    size_t i;

    if (r == NULL || key == NULL || key[0] == '\0') {
        return WOK_ERR_INVALID;
    }
    copy_truncated(truncated, sizeof(truncated), key);
    if (truncated[0] == '\0') {
        return WOK_ERR_INVALID;
    }

    count = r->num_metrics;
    if (count > WOK_BENCH_MAX_METRICS) {
        count = WOK_BENCH_MAX_METRICS;
    }
    for (i = 0; i < count; ++i) {
        if (strcmp(r->metrics[i].key, truncated) == 0) {
            r->metrics[i].value = value;
            return WOK_OK;
        }
    }

    if (r->num_metrics >= WOK_BENCH_MAX_METRICS) {
        return WOK_ERR_RANGE;
    }
    memcpy(r->metrics[r->num_metrics].key, truncated, sizeof(truncated));
    r->metrics[r->num_metrics].value = value;
    ++r->num_metrics;
    return WOK_OK;
}

// ---------------------------------------------------------------------------
// JSON serialization
//
// Every writer increments `len` whether or not it has storage.  Rendering once
// with buf == NULL therefore measures the exact size, and the public entry
// points only write once the whole object is known to fit.  That is what makes
// WOK_ERR_RANGE leave the caller's buffer untouched except for the NUL.
// ---------------------------------------------------------------------------

typedef struct {
    char *buf;
    size_t cap;
    size_t len;
} json_writer;

static void jw_putc(json_writer *w, char c) {
    if (w->buf != NULL && w->len < w->cap) {
        w->buf[w->len] = c;
    }
    ++w->len;
}

static void jw_puts(json_writer *w, const char *s) {
    while (*s != '\0') {
        jw_putc(w, *s);
        ++s;
    }
}

static void jw_write_hex_control(json_writer *w, unsigned char c) {
    const char HEX[] = "0123456789abcdef";
    jw_puts(w, "\\u00");
    jw_putc(w, HEX[(c >> 4) & 0x0Fu]);
    jw_putc(w, HEX[c & 0x0Fu]);
}

static void jw_string(json_writer *w, const char *s) {
    jw_putc(w, '"');
    while (*s != '\0') {
        unsigned char c = (unsigned char)*s;
        switch (c) {
        case '"':
            jw_puts(w, "\\\"");
            break;
        case '\\':
            jw_puts(w, "\\\\");
            break;
        case '\n':
            jw_puts(w, "\\n");
            break;
        case '\t':
            jw_puts(w, "\\t");
            break;
        case '\r':
            jw_puts(w, "\\r");
            break;
        default:
            if (c < 0x20u) {
                jw_write_hex_control(w, c);
            } else {
                // Bytes >= 0x20 pass through, including non-UTF-8 sequences.
                jw_putc(w, (char)c);
            }
            break;
        }
        ++s;
    }
    jw_putc(w, '"');
}

// snprintf follows the current LC_NUMERIC decimal separator.  JSON always
// requires '.', so rewrite whatever localeconv reports.  glibc prints ASCII
// digits without the POSIX I flag, which keeps the rest of the number valid.
static void normalize_decimal(char *s) {
    struct lconv *lc = localeconv();
    const char *decimal = (lc != NULL && lc->decimal_point != NULL) ? lc->decimal_point : ".";
    size_t decimal_len = strlen(decimal);
    char *hit;

    if (decimal_len == 0 || (decimal_len == 1 && decimal[0] == '.')) {
        return;
    }
    while ((hit = strstr(s, decimal)) != NULL) {
        *hit = '.';
        if (decimal_len > 1) {
            memmove(hit + 1, hit + decimal_len, strlen(hit + decimal_len) + 1u);
        }
    }
}

static void format_number(double value, char *buf, size_t cap) {
    if (!isfinite(value)) {
        (void)snprintf(buf, cap, "null");
        return;
    }
    (void)snprintf(buf, cap, "%.17g", value);
    normalize_decimal(buf);
}

static void jw_number(json_writer *w, double value) {
    char tmp[64];
    format_number(value, tmp, sizeof(tmp));
    jw_puts(w, tmp);
}

static void jw_size(json_writer *w, size_t value) {
    char tmp[32];
    (void)snprintf(tmp, sizeof(tmp), "%llu", (unsigned long long)value);
    jw_puts(w, tmp);
}

static wok_status bench_json_render(const wok_bench_result *r, char *buf, size_t cap, size_t *len_out) {
    json_writer w;
    size_t i;

    w.buf = buf;
    w.cap = cap;
    w.len = 0;

    jw_puts(&w, "{\"name\":");
    jw_string(&w, r->name);
    jw_puts(&w, ",\"tag\":");
    jw_string(&w, r->tag);
    jw_puts(&w, ",\"phase\":");
    jw_string(&w, r->phase);

    jw_puts(&w, ",\"latency\":{\"n\":");
    jw_size(&w, r->latency.n);
    jw_puts(&w, ",\"min_ns\":");
    jw_number(&w, r->latency.min_ns);
    jw_puts(&w, ",\"max_ns\":");
    jw_number(&w, r->latency.max_ns);
    jw_puts(&w, ",\"mean_ns\":");
    jw_number(&w, r->latency.mean_ns);
    jw_puts(&w, ",\"stddev_ns\":");
    jw_number(&w, r->latency.stddev_ns);
    jw_puts(&w, ",\"p50_ns\":");
    jw_number(&w, r->latency.p50_ns);
    jw_puts(&w, ",\"p90_ns\":");
    jw_number(&w, r->latency.p90_ns);
    jw_puts(&w, ",\"p99_ns\":");
    jw_number(&w, r->latency.p99_ns);

    jw_puts(&w, "},\"metrics\":{");
    for (i = 0; i < r->num_metrics && i < WOK_BENCH_MAX_METRICS; ++i) {
        if (i != 0) {
            jw_putc(&w, ',');
        }
        jw_string(&w, r->metrics[i].key);
        jw_putc(&w, ':');
        jw_number(&w, r->metrics[i].value);
    }
    jw_puts(&w, "}}");

    *len_out = w.len;
    return WOK_OK;
}

wok_status wok_bench_result_to_json(const wok_bench_result *r, char *buf, size_t cap, size_t *len) {
    wok_status status;
    size_t need = 0;

    if (r == NULL || buf == NULL || len == NULL) {
        return WOK_ERR_INVALID;
    }
    *len = 0;

    status = bench_json_render(r, NULL, 0, &need);
    if (status != WOK_OK) {
        return status;
    }
    if (cap < need + 1u) {
        if (cap > 0) {
            buf[0] = '\0';
        }
        *len = need;
        return WOK_ERR_RANGE;
    }

    status = bench_json_render(r, buf, cap, &need);
    if (status != WOK_OK) {
        if (cap > 0) {
            buf[0] = '\0';
        }
        *len = need;
        return status;
    }
    buf[need] = '\0';
    *len = need;
    return WOK_OK;
}

wok_status wok_bench_result_append(const wok_bench_result *r, const char *path) {
    wok_status status;
    size_t need = 0;
    char *buf;

    if (r == NULL || path == NULL) {
        return WOK_ERR_INVALID;
    }

    status = bench_json_render(r, NULL, 0, &need);
    if (status != WOK_OK) {
        return status;
    }
    buf = (char *)malloc(need + 1u);
    if (buf == NULL) {
        return WOK_ERR_OOM;
    }

    status = bench_json_render(r, buf, need + 1u, &need);
    if (status == WOK_OK) {
        buf[need] = '\0';
        status = wok_file_append_line(path, buf, need);
    }
    free(buf);
    return status;
}
