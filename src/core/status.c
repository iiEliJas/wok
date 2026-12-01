#include "wok/wokBasic.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

static const char *const WOK_STATUS_NAMES[] = {
    "ok",       "invalid", "oom",      "overflow", "range",
    "unsupported", "io",   "cuda",     "corrupt",  "mismatch"};

const char *wok_status_str(wok_status s) {
    const size_t count = sizeof(WOK_STATUS_NAMES) / sizeof(WOK_STATUS_NAMES[0]);
    const unsigned index = (unsigned)s;
    if (index >= count) {
        return "unknown";
    }
    return WOK_STATUS_NAMES[index];
}

static wok_assert_handler wok_assert_handler_current = NULL;

wok_assert_handler wok_set_assert_handler(wok_assert_handler h) {
    wok_assert_handler previous = wok_assert_handler_current;
    wok_assert_handler_current = h;
    return previous;
}

void wok_fatal_impl(const char *file, int line, const char *fmt, ...) {
    va_list ap;
    fprintf(stderr, "wok fatal [%s:%d]: ", file, line);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    fflush(stderr);
    exit(EXIT_FAILURE);
}

void wok_assert_fail(const char *file, int line, const char *expr,
                     const char *msg) {
    wok_assert_handler handler = wok_assert_handler_current;
    if (handler != NULL) {
        handler(file, line, expr, msg);
        return;
    }
    if (msg != NULL) {
        wok_fatal_impl(file, line, "assertion failed: %s (%s)", expr, msg);
    } else {
        wok_fatal_impl(file, line, "assertion failed: %s", expr);
    }
}
