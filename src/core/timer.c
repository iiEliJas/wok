#include "wok/wokBasic.h"

#include <time.h>

uint64_t wok_now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        WOK_ASSERT(0);
        return 0;
    }
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

void wok_timer_start(wok_timer *t) {
    if (t == NULL) {
        return;
    }
    t->start_ns = wok_now_ns();
}

uint64_t wok_timer_elapsed_ns(const wok_timer *t) {
    uint64_t now;
    if (t == NULL) {
        return 0;
    }
    now = wok_now_ns();
    if (now < t->start_ns) {
        return 0;
    }
    return now - t->start_ns;
}

double wok_ns_to_sec(uint64_t ns) {
    return (double)ns * 1e-9;
}
