#include "wok/wokBasic.h"

#include "runtime_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef WOK_WITH_CUDA
#include "wok_cuda_shim.h"
#endif

static const wok_runtime WOK_RUNTIME_FALLBACK = {
    false,            /* cuda_available */
    0,                /* cuda_device_count */
    WOK_BACKEND_AUTO, /* requested */
    WOK_BACKEND_CPU,  /* resolved */
    false,            /* strict */
    false,            /* deterministic */
    ""                /* project */
};

static wok_runtime wok_runtime_current;
static bool wok_runtime_initialized = false;
static bool wok_runtime_warned = false;

// One process-wide notice when a CUDA request has to fall back to CPU.
static void wok_runtime_warn_cuda_fallback(void) {
    if (!wok_runtime_warned) {
        fprintf(stderr, "wok: CUDA requested but unavailable; using CPU\n");
        wok_runtime_warned = true;
    }
}

static char ascii_lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; }

static bool ascii_equal_ci(const char *a, const char *b) {
    if (a == NULL || b == NULL) {
        return false;
    }
    while (*a != '\0' && *b != '\0') {
        if (ascii_lower(*a) != ascii_lower(*b)) {
            return false;
        }
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

static bool valid_project(const char *project) {
    const char *p;

    if (project == NULL || project[0] == '\0') {
        return false;
    }
    for (p = project; *p != '\0'; ++p) {
        bool ok = (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '_';
        if (!ok) {
            return false;
        }
        if ((size_t)(p - project) >= sizeof(((wok_runtime *)0)->project) - 1u) {
            return false;
        }
    }
    return true;
}

static wok_status parse_request(const char *value, wok_backend_request *out) {
    if (value == NULL || value[0] == '\0') {
        *out = WOK_BACKEND_AUTO;
        return WOK_OK;
    }
    if (ascii_equal_ci(value, "auto")) {
        *out = WOK_BACKEND_AUTO;
        return WOK_OK;
    }
    if (ascii_equal_ci(value, "cpu")) {
        *out = WOK_BACKEND_REQ_CPU;
        return WOK_OK;
    }
    if (ascii_equal_ci(value, "cuda")) {
        *out = WOK_BACKEND_REQ_CUDA;
        return WOK_OK;
    }
    return WOK_ERR_INVALID;
}

static wok_status parse_flag(const char *value, bool *out) {
    if (value == NULL || value[0] == '\0') {
        *out = false;
        return WOK_OK;
    }
    if (strcmp(value, "1") == 0 || ascii_equal_ci(value, "true")) {
        *out = true;
        return WOK_OK;
    }
    if (strcmp(value, "0") == 0 || ascii_equal_ci(value, "false")) {
        *out = false;
        return WOK_OK;
    }
    return WOK_ERR_INVALID;
}

static void copy_project(char *dst, size_t cap, const char *project) {
    size_t n;

    if (project == NULL || cap == 0) {
        if (cap != 0) {
            dst[0] = '\0';
        }
        return;
    }
    n = strlen(project);
    if (n >= cap) {
        n = cap - 1u;
    }
    memcpy(dst, project, n);
    dst[n] = '\0';
}

wok_runtime wok_runtime_defaults(void) {
    wok_runtime rt;
    memset(&rt, 0, sizeof rt);
    rt.cuda_available = false;
    rt.cuda_device_count = 0;
    rt.requested = WOK_BACKEND_AUTO;
    rt.resolved = WOK_BACKEND_CPU;
    rt.strict = false;
    rt.deterministic = false;
    rt.project[0] = '\0';
    return rt;
}

wok_status wok_runtime_resolve(const wok_runtime_inputs *in, const char *project, wok_runtime *out) {
    wok_runtime rt;
    wok_backend_request request;
    const char *requested;
    bool strict;
    bool deterministic;
    bool cuda_ready;
    wok_status status;

    if (in == NULL || out == NULL) {
        return WOK_ERR_INVALID;
    }
    if (project != NULL && !valid_project(project)) {
        return WOK_ERR_INVALID;
    }

    requested = (project != NULL && in->project_backend != NULL) ? in->project_backend : in->wok_backend;
    status = parse_request(requested, &request);
    if (status != WOK_OK) {
        return status;
    }
    status = parse_flag(in->strict, &strict);
    if (status != WOK_OK) {
        return status;
    }
    status = parse_flag(in->deterministic, &deterministic);
    if (status != WOK_OK) {
        return status;
    }

    rt = wok_runtime_defaults();
    rt.cuda_device_count = in->cuda_device_count;
    rt.cuda_available = in->cuda_compiled && in->cuda_device_count > 0;
    rt.requested = request;
    rt.strict = strict;
    rt.deterministic = deterministic;
    copy_project(rt.project, sizeof rt.project, project);

    cuda_ready = rt.cuda_available;
    switch (request) {
    case WOK_BACKEND_REQ_CPU:
        rt.resolved = WOK_BACKEND_CPU;
        break;
    case WOK_BACKEND_REQ_CUDA:
        if (cuda_ready) {
            rt.resolved = WOK_BACKEND_CUDA;
        } else if (strict) {
            return WOK_ERR_UNSUPPORTED;
        } else {
            rt.resolved = WOK_BACKEND_CPU;
        }
        break;
    case WOK_BACKEND_AUTO:
    default:
        rt.resolved = cuda_ready ? WOK_BACKEND_CUDA : WOK_BACKEND_CPU;
        break;
    }

    *out = rt;
    return WOK_OK;
}

wok_status wok_runtime_init(wok_runtime *rt, const char *project_prefix) {
    wok_runtime_inputs in;
    wok_runtime resolved;
    char project_key[64];
    const char *project_backend = NULL;
    wok_status status;
    int device_count = 0;

    if (rt == NULL) {
        return WOK_ERR_INVALID;
    }
    if (project_prefix != NULL && !valid_project(project_prefix)) {
        return WOK_ERR_INVALID;
    }

    if (project_prefix != NULL) {
        (void)snprintf(project_key, sizeof project_key, "%s_BACKEND", project_prefix);
        project_backend = getenv(project_key);
    }

    in.wok_backend = getenv("WOK_BACKEND");
    in.project_backend = project_backend;
    in.strict = getenv("WOK_STRICT_BACKEND");
    in.deterministic = getenv("WOK_DETERMINISTIC");
    in.cuda_compiled = false;
    in.cuda_device_count = 0;

#ifdef WOK_WITH_CUDA
    in.cuda_compiled = true;
    if (wok_cuda_probe(&device_count) == WOK_OK) {
        in.cuda_device_count = device_count;
    }
#else
    (void)device_count;
#endif

    status = wok_runtime_resolve(&in, project_prefix, &resolved);
    if (status != WOK_OK) {
        return status;
    }

    // The resolver is pure; the process-wide notice belongs to installation.
    if (resolved.requested == WOK_BACKEND_REQ_CUDA && resolved.resolved == WOK_BACKEND_CPU) {
        wok_runtime_warn_cuda_fallback();
    }

    *rt = resolved;
    wok_runtime_current = resolved;
    wok_runtime_initialized = true;
    return WOK_OK;
}

const wok_runtime *wok_runtime_get(void) {
    if (!wok_runtime_initialized) {
        return &WOK_RUNTIME_FALLBACK;
    }
    return &wok_runtime_current;
}

static wok_status make_op_key(const char *op_name, char *key, size_t cap) {
    size_t n = 0;
    const char *p;

    if (op_name == NULL || op_name[0] == '\0') {
        return WOK_ERR_INVALID;
    }
    if (cap < 8u) {
        return WOK_ERR_INVALID;
    }
    memcpy(key, "WOK_OP_", 7u);
    n = 7u;
    for (p = op_name; *p != '\0'; ++p) {
        char c = *p;
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
        if (!ok) {
            return WOK_ERR_INVALID;
        }
        if (n + 1u >= cap) {
            return WOK_ERR_INVALID;
        }
        key[n++] = (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
    }
    key[n] = '\0';
    return WOK_OK;
}

wok_backend wok_runtime_backend_for_op(const wok_runtime *rt, const char *op_name, wok_status *st_opt) {
    char key[64];
    const char *value;
    wok_backend_request request;
    wok_backend backend;
    wok_status status;

    if (st_opt != NULL) {
        *st_opt = WOK_OK;
    }
    if (rt == NULL) {
        if (st_opt != NULL) {
            *st_opt = WOK_ERR_INVALID;
        }
        return WOK_BACKEND_CPU;
    }

    status = make_op_key(op_name, key, sizeof key);
    if (status != WOK_OK) {
        if (st_opt != NULL) {
            *st_opt = status;
        }
        return WOK_BACKEND_CPU;
    }

    value = getenv(key);
    if (value == NULL || value[0] == '\0') {
        return rt->resolved;
    }

    status = parse_request(value, &request);
    if (status != WOK_OK) {
        if (st_opt != NULL) {
            *st_opt = status;
        }
        return WOK_BACKEND_CPU;
    }

    switch (request) {
    case WOK_BACKEND_REQ_CPU:
        backend = WOK_BACKEND_CPU;
        break;
    case WOK_BACKEND_REQ_CUDA:
        if (rt->cuda_available) {
            backend = WOK_BACKEND_CUDA;
        } else if (rt->strict) {
            backend = WOK_BACKEND_CPU;
            if (st_opt != NULL) {
                *st_opt = WOK_ERR_UNSUPPORTED;
            }
        } else {
            backend = WOK_BACKEND_CPU;
        }
        break;
    case WOK_BACKEND_AUTO:
    default:
        backend = rt->cuda_available ? WOK_BACKEND_CUDA : WOK_BACKEND_CPU;
        break;
    }
    return backend;
}

bool wok_runtime_op_override(const wok_runtime *rt, const char *op_name, wok_backend *out, wok_status *st) {
    char key[64];
    const char *value;

    if (rt == NULL || out == NULL) {
        return false;
    }
    if (make_op_key(op_name, key, sizeof key) != WOK_OK) {
        return false;
    }
    value = getenv(key);
    if (value == NULL || value[0] == '\0') {
        return false;
    }
    *out = wok_runtime_backend_for_op(rt, op_name, st);
    return true;
}
