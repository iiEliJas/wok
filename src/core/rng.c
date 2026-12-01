#include "wok/wokBasic.h"

void wok_rng_seed(wok_rng *r, uint64_t seed) {
    if (r == NULL) {
        return;
    }
    r->state = seed;
}

uint64_t wok_rng_next_u64(wok_rng *r) {
    WOK_ASSERT(r != NULL);
    if (r == NULL) {
        return 0;
    }
    r->state += WOK_SPLITMIX_GAMMA;
    return wok_splitmix_mix(r->state);
}

double wok_rng_uniform01(wok_rng *r) {
    return (double)(wok_rng_next_u64(r) >> 11) * 0x1.0p-53;
}

float wok_rng_uniform01_f32(wok_rng *r) {
    return (float)(wok_rng_next_u64(r) >> 40) * 0x1.0p-24f;
}

double wok_rng_uniform_symmetric(wok_rng *r) {
    return 2.0 * wok_rng_uniform01(r) - 1.0;
}

uint64_t wok_rng_derive(uint64_t seed, uint64_t call_id, uint64_t tid) {
    uint64_t z = wok_splitmix_mix(seed + WOK_SPLITMIX_GAMMA * (call_id + 1u));
    z ^= wok_splitmix_mix(tid + WOK_SPLITMIX_GAMMA);
    return wok_splitmix_mix(z);
}
