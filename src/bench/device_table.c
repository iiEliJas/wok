#include "wok/wokBench.h"

#include <string.h>

// Peak values are vendor datasheet numbers for dense (non-sparse) math.
// Consumer Ada tensor numbers are the dense half of the advertised
// "AI TOPS" figure.  Bandwidth is the decimal GB/s figure vendors quote.
// These are ceilings for utilization metrics, not achievable results.
//
// last verified: 2026-11-30, source: NVIDIA product specifications.
static const wok_device_spec DEVICES[] = {
    // Ada, compute capability 8.9.  Kept first because it is the dev GPU.
    {"RTX 4060 Ti", 22.1, 88.2, 176.4, 288.0}, {"RTX 4060", 15.1, 60.5, 121.0, 272.0},
    {"RTX 4090", 82.6, 330.3, 660.6, 1008.0},  {"H100", 66.9, 989.4, 1978.9, 3350.0}, // SXM figures.
    {"A100", 19.5, 312.0, 0.0, 2039.0},                                               // FP8 is unsupported.
};

static char ascii_lower(char c) {
    if (c >= 'A' && c <= 'Z') {
        return (char)(c - 'A' + 'a');
    }
    return c;
}

static bool contains_ci(const char *haystack, const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0) {
        return true;
    }
    while (*haystack != '\0') {
        size_t i = 0;
        while (i < needle_len && haystack[i] != '\0' && ascii_lower(haystack[i]) == ascii_lower(needle[i])) {
            ++i;
        }
        if (i == needle_len) {
            return true;
        }
        ++haystack;
    }
    return false;
}

const wok_device_spec *wok_device_lookup(const char *device_name) {
    const wok_device_spec *best = NULL;
    size_t best_len = 0;
    size_t i;

    if (device_name == NULL || device_name[0] == '\0') {
        return NULL;
    }

    for (i = 0; i < sizeof(DEVICES) / sizeof(DEVICES[0]); ++i) {
        size_t len;
        if (!contains_ci(device_name, DEVICES[i].name_substr)) {
            continue;
        }
        len = strlen(DEVICES[i].name_substr);
        // Strict > keeps the earlier row when two substrings tie.
        if (best == NULL || len > best_len) {
            best = &DEVICES[i];
            best_len = len;
        }
    }
    return best;
}

wok_status wok_device_resolve(const char *device_name, wok_device_spec *out) {
    const wok_device_spec *spec;

    if (device_name == NULL || out == NULL) {
        return WOK_ERR_INVALID;
    }
    spec = wok_device_lookup(device_name);
    if (spec == NULL) {
        return WOK_ERR_INVALID;
    }
    *out = *spec;
    return WOK_OK;
}
