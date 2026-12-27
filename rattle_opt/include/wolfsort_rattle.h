/* SPDX-License-Identifier: Unlicense */
#ifndef WOLFSORT_RATTLE_H
#define WOLFSORT_RATTLE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Preconditions: 32 <= nmemb < 2^30; output slices have length >= 1, non-NULL, non-aliasing. */
void wolfsort_rattle_choose_params_u32(
    size_t nmemb,
    uint32_t range,
    uint32_t *out_shift_ptr, size_t out_shift_len,
    size_t *out_buckets_ptr, size_t out_buckets_len,
    uint32_t *out_limit_ptr, size_t out_limit_len
);

/* Preconditions: 32 <= nmemb < 2^30; output slices have length >= 1, non-NULL, non-aliasing. */
void wolfsort_rattle_choose_params_u64(
    size_t nmemb,
    uint64_t range,
    uint32_t *out_shift_ptr, size_t out_shift_len,
    size_t *out_buckets_ptr, size_t out_buckets_len,
    uint32_t *out_limit_ptr, size_t out_limit_len
);

/* Precondition: min <= x (signed). */
uint32_t wolfsort_rattle_signed_diff_i32(int32_t x, int32_t min);

/* Precondition: min <= x (signed). */
uint64_t wolfsort_rattle_signed_diff_i64(int64_t x, int64_t min);

/* Preconditions: moduler > 0, buckets > 0, limit > 0, count_len == buckets,
 * swap_len >= buckets * limit, dropped_len >= xs_len, all bucket indices < buckets, non-aliasing. */
size_t wolfsort_rattle_scatter_div_u32(
    const uint32_t *xs_ptr, size_t xs_len,
    uint32_t min,
    uint32_t moduler,
    size_t buckets,
    uint32_t limit,
    uint32_t *count_ptr, size_t count_len,
    uint32_t *swap_ptr, size_t swap_len,
    uint32_t *dropped_ptr, size_t dropped_len
);

/* Preconditions: shift < 32, buckets > 0, limit > 0, count_len == buckets,
 * swap_len >= buckets * limit, dropped_len >= xs_len, all bucket indices < buckets, non-aliasing. */
size_t wolfsort_rattle_scatter_shift_u32(
    const uint32_t *xs_ptr, size_t xs_len,
    uint32_t min,
    uint32_t shift,
    size_t buckets,
    uint32_t limit,
    uint32_t *count_ptr, size_t count_len,
    uint32_t *swap_ptr, size_t swap_len,
    uint32_t *dropped_ptr, size_t dropped_len
);

/* Preconditions: moduler > 0, buckets > 0, limit > 0, count_len == buckets,
 * swap_len >= buckets * limit, dropped_len >= xs_len, all bucket indices < buckets, non-aliasing. */
size_t wolfsort_rattle_scatter_div_u64(
    const uint64_t *xs_ptr, size_t xs_len,
    uint64_t min,
    uint64_t moduler,
    size_t buckets,
    uint32_t limit,
    uint32_t *count_ptr, size_t count_len,
    uint64_t *swap_ptr, size_t swap_len,
    uint64_t *dropped_ptr, size_t dropped_len
);

/* Preconditions: shift < 64, buckets > 0, limit > 0, count_len == buckets,
 * swap_len >= buckets * limit, dropped_len >= xs_len, all bucket indices < buckets, non-aliasing. */
size_t wolfsort_rattle_scatter_shift_u64(
    const uint64_t *xs_ptr, size_t xs_len,
    uint64_t min,
    uint32_t shift,
    size_t buckets,
    uint32_t limit,
    uint32_t *count_ptr, size_t count_len,
    uint64_t *swap_ptr, size_t swap_len,
    uint64_t *dropped_ptr, size_t dropped_len
);

#ifdef __cplusplus
}
#endif

#endif /* WOLFSORT_RATTLE_H */
