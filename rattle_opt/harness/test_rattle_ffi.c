/* SPDX-License-Identifier: Unlicense */
#define _GNU_SOURCE
/* Direct C FFI parity & microbenchmark harness comparing libwolfsort_rattle.so
 * (proved base division vs opt shift kernels) against C reference implementations. */
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "wolfsort_rattle.h"

static inline uint64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC_RAW, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static void check_choose_params(void) {
    const size_t ns[] = {32, 33, 132, 133, 200, 1000, 10000, 65536, 262144, 262145, 1000000};
    const uint32_t r32s[] = {0, 1, 7, 31, 99, 255, 5000, 65535, 65536, 1000000, 0x7fffffffU, 0xffffffffU};
    const uint64_t r64s[] = {
        0ULL, 1ULL, 99ULL, 5000ULL, 65535ULL, 65536ULL,
        0xffffffffULL, (1ULL << 32) + 12345ULL, (1ULL << 33) + 12345ULL,
        (1ULL << 48) - 1ULL, (1ULL << 63) - 1ULL, UINT64_MAX
    };

    for (size_t ni = 0; ni < sizeof(ns) / sizeof(ns[0]); ni++) {
        size_t n = ns[ni];
        for (size_t ri = 0; ri < sizeof(r32s) / sizeof(r32s[0]); ri++) {
            uint32_t range = r32s[ri];
            uint32_t sh = 99, lim = 0;
            size_t b = 0;
            wolfsort_rattle_choose_params_u32(n, range, &sh, 1, &b, 1, &lim, 1);

            /* Reference C parameter computation matching patched wolf_partition */
            uint32_t c_sh;
            size_t c_b;
            if ((((size_t)range >> 16) == 0 && (size_t)range < n) || (size_t)range <= n / 4) {
                c_b = (size_t)range + 1;
                c_sh = 0;
            } else {
                c_b = n <= 4 * 65536 ? n / 4 : 1024;
                for (c_sh = 2; ((uint64_t)1 << c_sh) <= range / c_b; c_sh++) {}
                c_b = (size_t)(range >> c_sh) + 1;
            }
            uint32_t c_lim = (uint32_t)((n / c_b) * 4);
            if (sh != c_sh || b != c_b || lim != c_lim || sh > 29 || b == 0 || b > n || lim < 4) {
                fprintf(stderr, "FAIL choose_params_u32 n=%zu range=%u: rattle=(%u,%zu,%u) c=(%u,%zu,%u)\n",
                        n, range, sh, b, lim, c_sh, c_b, c_lim);
                exit(1);
            }
        }
        for (size_t ri = 0; ri < sizeof(r64s) / sizeof(r64s[0]); ri++) {
            uint64_t range = r64s[ri];
            uint32_t sh = 99, lim = 0;
            size_t b = 0;
            wolfsort_rattle_choose_params_u64(n, range, &sh, 1, &b, 1, &lim, 1);

            uint32_t c_sh;
            size_t c_b;
            if ((((uint64_t)range >> 16) == 0 && range < (uint64_t)n) || range <= (uint64_t)(n / 4)) {
                c_b = (size_t)range + 1;
                c_sh = 0;
            } else {
                c_b = n <= 4 * 65536 ? n / 4 : 1024;
                for (c_sh = 2; ((uint64_t)1 << c_sh) <= range / c_b; c_sh++) {}
                c_b = (size_t)(range >> c_sh) + 1;
            }
            uint32_t c_lim = (uint32_t)((n / c_b) * 4);
            if (sh != c_sh || b != c_b || lim != c_lim || sh > 61 || b == 0 || b > n || lim < 4) {
                fprintf(stderr, "FAIL choose_params_u64 n=%zu range=%llu: rattle=(%u,%zu,%u) c=(%u,%zu,%u)\n",
                        n, (unsigned long long)range, sh, b, lim, c_sh, c_b, c_lim);
                exit(1);
            }
        }
    }

    /* Signed distance extremes */
    if (wolfsort_rattle_signed_diff_i32(INT32_MAX, INT32_MIN) != UINT32_MAX ||
        wolfsort_rattle_signed_diff_i32(100, -100) != 200U ||
        wolfsort_rattle_signed_diff_i64(INT64_MAX, INT64_MIN) != UINT64_MAX ||
        wolfsort_rattle_signed_diff_i64(100LL, -100LL) != 200ULL) {
        fprintf(stderr, "FAIL signed_diff\n");
        exit(1);
    }
    printf("PASS choose_params (u32 + u64) and signed_diff (i32 + i64)\n");
}

static void check_scatter_parity(void) {
    /* 1. 32-bit scatter parity: rattle_div vs rattle_shift vs C shift */
    const size_t n = 10000;
    uint32_t *xs = (uint32_t *)malloc(n * sizeof(uint32_t));
    uint32_t s = 0x12345678U;
    uint32_t mn = UINT32_MAX, mx = 0;
    for (size_t i = 0; i < n; i++) {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        xs[i] = s;
        if (s < mn) mn = s;
        if (s > mx) mx = s;
    }
    uint32_t sh = 0, lim = 0;
    size_t buckets = 0;
    wolfsort_rattle_choose_params_u32(n, mx - mn, &sh, 1, &buckets, 1, &lim, 1);
    uint32_t moduler = 1U << sh;

    uint32_t *c0 = (uint32_t *)calloc(buckets, sizeof(uint32_t));
    uint32_t *c1 = (uint32_t *)calloc(buckets, sizeof(uint32_t));
    uint32_t *sw0 = (uint32_t *)calloc(buckets * lim, sizeof(uint32_t));
    uint32_t *sw1 = (uint32_t *)calloc(buckets * lim, sizeof(uint32_t));
    uint32_t *dr0 = (uint32_t *)calloc(n, sizeof(uint32_t));
    uint32_t *dr1 = (uint32_t *)calloc(n, sizeof(uint32_t));

    size_t dm0 = wolfsort_rattle_scatter_div_u32(xs, n, mn, moduler, buckets, lim, c0, buckets, sw0, buckets * lim, dr0, n);
    size_t dm1 = wolfsort_rattle_scatter_shift_u32(xs, n, mn, sh, buckets, lim, c1, buckets, sw1, buckets * lim, dr1, n);
    if (dm0 != dm1 || memcmp(c0, c1, buckets * sizeof(uint32_t)) != 0 ||
        memcmp(sw0, sw1, buckets * lim * sizeof(uint32_t)) != 0 ||
        memcmp(dr0, dr1, n * sizeof(uint32_t)) != 0) {
        fprintf(stderr, "FAIL scatter_u32 parity: dm0=%zu dm1=%zu\n", dm0, dm1);
        exit(1);
    }
    free(xs); free(c0); free(c1); free(sw0); free(sw1); free(dr0); free(dr1);

    /* 2. 64-bit scatter parity (> 2^32 range — the upstream truncation bug regime!) */
    uint64_t *xs64 = (uint64_t *)malloc(n * sizeof(uint64_t));
    uint64_t s64 = 0x123456789abcdef0ULL;
    uint64_t mn64 = UINT64_MAX, mx64 = 0;
    for (size_t i = 0; i < n; i++) {
        s64 ^= s64 << 13; s64 ^= s64 >> 7; s64 ^= s64 << 17;
        xs64[i] = s64 % ((1ULL << 33) + 12345ULL);
        if (xs64[i] < mn64) mn64 = xs64[i];
        if (xs64[i] > mx64) mx64 = xs64[i];
    }
    wolfsort_rattle_choose_params_u64(n, mx64 - mn64, &sh, 1, &buckets, 1, &lim, 1);
    uint64_t mod64 = 1ULL << sh;

    uint32_t *c60 = (uint32_t *)calloc(buckets, sizeof(uint32_t));
    uint32_t *c61 = (uint32_t *)calloc(buckets, sizeof(uint32_t));
    uint64_t *sw60 = (uint64_t *)calloc(buckets * lim, sizeof(uint64_t));
    uint64_t *sw61 = (uint64_t *)calloc(buckets * lim, sizeof(uint64_t));
    uint64_t *dr60 = (uint64_t *)calloc(n, sizeof(uint64_t));
    uint64_t *dr61 = (uint64_t *)calloc(n, sizeof(uint64_t));

    size_t dm60 = wolfsort_rattle_scatter_div_u64(xs64, n, mn64, mod64, buckets, lim, c60, buckets, sw60, buckets * lim, dr60, n);
    size_t dm61 = wolfsort_rattle_scatter_shift_u64(xs64, n, mn64, sh, buckets, lim, c61, buckets, sw61, buckets * lim, dr61, n);
    if (dm60 != dm61 || memcmp(c60, c61, buckets * sizeof(uint32_t)) != 0 ||
        memcmp(sw60, sw61, buckets * lim * sizeof(uint64_t)) != 0 ||
        memcmp(dr60, dr61, n * sizeof(uint64_t)) != 0) {
        fprintf(stderr, "FAIL scatter_u64 parity: dm60=%zu dm61=%zu\n", dm60, dm61);
        exit(1);
    }

    /* Quick microbenchmark of proved Rattle div vs shift scatter on n=10000 64-bit */
    uint64_t t_div = 0, t_sh = 0;
    for (int r = 0; r < 20; r++) {
        memset(c60, 0, buckets * sizeof(uint32_t));
        uint64_t a = now_ns();
        wolfsort_rattle_scatter_div_u64(xs64, n, mn64, mod64, buckets, lim, c60, buckets, sw60, buckets * lim, dr60, n);
        t_div += now_ns() - a;

        memset(c61, 0, buckets * sizeof(uint32_t));
        a = now_ns();
        wolfsort_rattle_scatter_shift_u64(xs64, n, mn64, sh, buckets, lim, c61, buckets, sw61, buckets * lim, dr61, n);
        t_sh += now_ns() - a;
    }
    printf("PASS scatter parity (u32 + u64, 0 diffs; rattle_div_u64=%.2fus vs rattle_shift_u64=%.2fus, %.2fx)\n",
           t_div / 20000.0, t_sh / 20000.0, (double)t_div / (double)t_sh);

    free(xs64); free(c60); free(c61); free(sw60); free(sw61); free(dr60); free(dr61);
}

int main(void) {
    check_choose_params();
    check_scatter_parity();
    return 0;
}
