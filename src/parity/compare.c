#include "wok/wokParity.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// Named starting points.  Each comment records what the value was calibrated
// against; treat them as a place to begin a sweep, not as a proof.
const wok_tol WOK_TOL_EXACT = {0.0, 0.0, WOK_NAN_MATCH};

// Short f32 element-wise chains: a few ULPs of drift between the reference loop
// and a vectorized kernel.
const wok_tol WOK_TOL_F32_ELEMENTWISE = {1e-6, 1e-6, WOK_NAN_MATCH};

// f32 matmul with K up to a few thousand.  The atol floor matters when the
// output is near zero; rtol covers accumulation-order differences.
const wok_tol WOK_TOL_F32_GEMM = {1e-5, 1e-4, WOK_NAN_MATCH};

// Multi-layer f32 model output, where every layer compounds a little error.
const wok_tol WOK_TOL_F32_MODEL = {1e-3, 1e-3, WOK_NAN_MATCH};

// BF16 inputs with f32 accumulation.  BF16 relative epsilon is 2^-8, so a GEMM
// over K terms needs a far looser relative bound than f32.
const wok_tol WOK_TOL_BF16_GEMM = {1e-3, 2e-2, WOK_NAN_MATCH};

static bool wok_tol_valid(wok_tol tol) {
    if (!(tol.atol >= 0.0) || !(tol.rtol >= 0.0)) {
        return false;
    }
    switch (tol.nan) {
    case WOK_NAN_MATCH:
    case WOK_NAN_FAIL:
    case WOK_NAN_IGNORE:
        return true;
    default:
        return false;
    }
}

static double wok_abs_d(double x) { return x < 0.0 ? -x : x; }

static bool wok_is_nan(double x) { return x != x; }

static bool wok_is_inf(double x) { return !wok_is_nan(x) && (x - x) != 0.0; }

wok_tol wok_tol_make(double atol, double rtol) {
    wok_tol tol;
    tol.atol = atol;
    tol.rtol = rtol;
    tol.nan = WOK_NAN_MATCH;
    return tol;
}

wok_tol wok_tol_for(const char *op_class, wok_dtype dt) {
    if (op_class != NULL) {
        if (strcmp(op_class, "exact") == 0) {
            return WOK_TOL_EXACT;
        }
        if (strcmp(op_class, "elementwise") == 0) {
            return WOK_TOL_F32_ELEMENTWISE;
        }
        if (strcmp(op_class, "gemm") == 0 || strcmp(op_class, "matmul") == 0) {
            return dt == WOK_DTYPE_BF16 ? WOK_TOL_BF16_GEMM : WOK_TOL_F32_GEMM;
        }
        if (strcmp(op_class, "model") == 0) {
            return WOK_TOL_F32_MODEL;
        }
    }

    switch (dt) {
    case WOK_DTYPE_I8:
    case WOK_DTYPE_I16:
    case WOK_DTYPE_I32:
    case WOK_DTYPE_I64:
    case WOK_DTYPE_U8:
    case WOK_DTYPE_BOOL:
        return WOK_TOL_EXACT;
    case WOK_DTYPE_BF16:
        return WOK_TOL_BF16_GEMM;
    case WOK_DTYPE_F16:
        return WOK_TOL_F32_MODEL;
    case WOK_DTYPE_FP8_E4M3:
    case WOK_DTYPE_FP8_E5M2: {
        wok_tol fp8 = {1e-2, 1e-1, WOK_NAN_MATCH};
        return fp8;
    }
    case WOK_DTYPE_F32:
    case WOK_DTYPE_F64:
    default:
        return WOK_TOL_F32_ELEMENTWISE;
    }
}

wok_status wok_diff_element(double a, double b, wok_tol tol, wok_element_diff *out) {
    if (out == NULL) {
        return WOK_ERR_INVALID;
    }
    memset(out, 0, sizeof *out);
    if (!wok_tol_valid(tol)) {
        return WOK_ERR_INVALID;
    }

    out->nan_a = wok_is_nan(a);
    out->nan_b = wok_is_nan(b);
    if (out->nan_a || out->nan_b) {
        if (out->nan_a && out->nan_b) {
            switch (tol.nan) {
            case WOK_NAN_MATCH:
                out->match = true;
                break;
            case WOK_NAN_FAIL:
                out->match = false;
                out->excess = INFINITY;
                break;
            case WOK_NAN_IGNORE:
                out->match = true;
                out->skipped = true;
                break;
            default:
                return WOK_ERR_INVALID;
            }
        } else if (tol.nan == WOK_NAN_IGNORE) {
            out->match = true;
            out->skipped = true;
        } else {
            out->match = false;
            out->excess = INFINITY;
        }
        return WOK_OK;
    }

    out->inf_a = wok_is_inf(a);
    out->inf_b = wok_is_inf(b);
    if (out->inf_a || out->inf_b) {
        if (out->inf_a && out->inf_b && (a > 0.0) == (b > 0.0)) {
            out->match = true;
        } else {
            out->match = false;
            out->excess = INFINITY;
        }
        return WOK_OK;
    }

    {
        double abs_a = wok_abs_d(a);
        double abs_b = wok_abs_d(b);
        double scale = abs_a > abs_b ? abs_a : abs_b;
        double diff = wok_abs_d(a - b);
        double bound = tol.atol + tol.rtol * scale;

        out->abs_diff = diff;
        out->rel_diff = scale == 0.0 ? 0.0 : diff / scale;
        if (bound == 0.0) {
            out->excess = diff == 0.0 ? 0.0 : INFINITY;
        } else {
            out->excess = diff / bound;
        }
        out->match = wok_close_f64(a, b, tol.atol, tol.rtol);
    }
    return WOK_OK;
}

static wok_status wok_parity_read_double(const void *ptr, wok_dtype dtype, double *out) {
    switch (dtype) {
    case WOK_DTYPE_F64: {
        double value;
        memcpy(&value, ptr, sizeof value);
        *out = value;
        return WOK_OK;
    }
    case WOK_DTYPE_F32: {
        float value;
        memcpy(&value, ptr, sizeof value);
        *out = (double)value;
        return WOK_OK;
    }
    case WOK_DTYPE_BF16: {
        uint16_t value;
        memcpy(&value, ptr, sizeof value);
        *out = (double)wok_bf16_to_f32(value);
        return WOK_OK;
    }
    case WOK_DTYPE_F16: {
        uint16_t value;
        memcpy(&value, ptr, sizeof value);
        *out = (double)wok_f16_to_f32(value);
        return WOK_OK;
    }
    case WOK_DTYPE_FP8_E4M3: {
        uint8_t value;
        memcpy(&value, ptr, sizeof value);
        *out = (double)wok_e4m3_to_f32(value);
        return WOK_OK;
    }
    case WOK_DTYPE_FP8_E5M2: {
        uint8_t value;
        memcpy(&value, ptr, sizeof value);
        *out = (double)wok_e5m2_to_f32(value);
        return WOK_OK;
    }
    case WOK_DTYPE_I8: {
        int8_t value;
        memcpy(&value, ptr, sizeof value);
        *out = (double)value;
        return WOK_OK;
    }
    case WOK_DTYPE_I16: {
        int16_t value;
        memcpy(&value, ptr, sizeof value);
        *out = (double)value;
        return WOK_OK;
    }
    case WOK_DTYPE_I32: {
        int32_t value;
        memcpy(&value, ptr, sizeof value);
        *out = (double)value;
        return WOK_OK;
    }
    case WOK_DTYPE_I64: {
        int64_t value;
        memcpy(&value, ptr, sizeof value);
        *out = (double)value;
        return WOK_OK;
    }
    case WOK_DTYPE_U8: {
        uint8_t value;
        memcpy(&value, ptr, sizeof value);
        *out = (double)value;
        return WOK_OK;
    }
    case WOK_DTYPE_BOOL: {
        uint8_t value;
        memcpy(&value, ptr, sizeof value);
        *out = value != 0 ? 1.0 : 0.0;
        return WOK_OK;
    }
    default:
        return WOK_ERR_UNSUPPORTED;
    }
}

wok_status wok_diff_compute(const wok_tensor *a, const wok_tensor *b, wok_tol tol, wok_diff *out) {
    size_t element_size;
    size_t i;
    const uint8_t *pa;
    const uint8_t *pb;
    bool have_worst = false;

    if (out == NULL) {
        return WOK_ERR_INVALID;
    }
    memset(out, 0, sizeof *out);
    if (!wok_tol_valid(tol)) {
        return WOK_ERR_INVALID;
    }
    if (a == NULL || b == NULL) {
        return WOK_ERR_INVALID;
    }
    if (a->ndim < 0 || a->ndim > WOK_MAX_NDIM || b->ndim < 0 || b->ndim > WOK_MAX_NDIM) {
        return WOK_ERR_INVALID;
    }
    if (!wok_dtype_is_valid(a->dtype) || !wok_dtype_is_valid(b->dtype)) {
        return WOK_ERR_INVALID;
    }
    if (a->dtype != b->dtype) {
        return WOK_ERR_MISMATCH;
    }
    if (!wok_tensor_same_shape(a, b)) {
        return WOK_ERR_MISMATCH;
    }
    if (a->backend != WOK_BACKEND_CPU || b->backend != WOK_BACKEND_CPU) {
        if (a->backend == WOK_BACKEND_CUDA || b->backend == WOK_BACKEND_CUDA) {
            return WOK_ERR_UNSUPPORTED;
        }
        return WOK_ERR_INVALID;
    }

    // wok_tensor_create rejects zero dimensions, but a hand-built descriptor can
    // still represent an empty comparison.  Accept it without touching data.
    if (a->numel == 0 || b->numel == 0) {
        return a->numel == b->numel ? WOK_OK : WOK_ERR_MISMATCH;
    }
    if (!wok_tensor_is_contiguous(a) || !wok_tensor_is_contiguous(b)) {
        return WOK_ERR_INVALID;
    }
    if (a->numel != b->numel) {
        return WOK_ERR_MISMATCH;
    }

    out->n = a->numel;
    element_size = wok_dtype_sizeof(a->dtype);
    pa = (const uint8_t *)a->data;
    pb = (const uint8_t *)b->data;

    for (i = 0; i < a->numel; ++i) {
        double va;
        double vb;
        wok_element_diff ed;
        wok_status status;

        status = wok_parity_read_double(pa, a->dtype, &va);
        if (status != WOK_OK) {
            memset(out, 0, sizeof *out);
            return status;
        }
        status = wok_parity_read_double(pb, b->dtype, &vb);
        if (status != WOK_OK) {
            memset(out, 0, sizeof *out);
            return status;
        }
        status = wok_diff_element(va, vb, tol, &ed);
        if (status != WOK_OK) {
            memset(out, 0, sizeof *out);
            return status;
        }

        if (ed.nan_a) {
            ++out->num_nan_a;
        }
        if (ed.nan_b) {
            ++out->num_nan_b;
        }
        if (ed.inf_a) {
            ++out->num_inf_a;
        }
        if (ed.inf_b) {
            ++out->num_inf_b;
        }
        if (ed.skipped) {
            ++out->num_skipped;
        } else {
            if (!ed.match) {
                ++out->num_mismatch;
            }
            if (!ed.nan_a && !ed.nan_b && !ed.inf_a && !ed.inf_b) {
                if (ed.abs_diff > out->max_abs) {
                    out->max_abs = ed.abs_diff;
                }
                if (ed.rel_diff > out->max_rel) {
                    out->max_rel = ed.rel_diff;
                }
            }
            if (!have_worst || ed.excess > out->worst_excess) {
                have_worst = true;
                out->worst_index = i;
                out->worst_a = va;
                out->worst_b = vb;
                out->worst_excess = ed.excess;
            }
        }

        pa += element_size;
        pb += element_size;
    }
    return WOK_OK;
}

bool wok_check_close(const wok_tensor *a, const wok_tensor *b, wok_tol tol, wok_diff *out_opt) {
    wok_diff diff;
    wok_status status = wok_diff_compute(a, b, tol, &diff);

    if (out_opt != NULL) {
        *out_opt = diff;
    }
    return status == WOK_OK && diff.num_mismatch == 0;
}

wok_status wok_diff_format(const wok_diff *d, const char *label, char *buf, size_t cap) {
    int written;

    if (d == NULL || buf == NULL || cap == 0) {
        return WOK_ERR_INVALID;
    }
    written = snprintf(buf, cap,
                       "%s: n=%zu mismatches=%zu skipped=%zu nan_a=%zu nan_b=%zu inf_a=%zu inf_b=%zu "
                       "max_abs=%.17g max_rel=%.17g worst[%zu]=(a=%.17g, b=%.17g, excess=%.17g)",
                       label != NULL ? label : "diff", d->n, d->num_mismatch, d->num_skipped, d->num_nan_a,
                       d->num_nan_b, d->num_inf_a, d->num_inf_b, d->max_abs, d->max_rel, d->worst_index, d->worst_a,
                       d->worst_b, d->worst_excess);
    if (written < 0) {
        return WOK_ERR_INVALID;
    }
    if ((size_t)written >= cap) {
        return WOK_ERR_RANGE;
    }
    return WOK_OK;
}
