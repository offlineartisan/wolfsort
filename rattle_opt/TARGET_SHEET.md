# Target Sheet: `scandum/wolfsort`

## 1. Repository & Policy
- **Upstream:** `scandum/wolfsort` (default branch: `master`, HEAD at clone: `ec49838091241f01ee7d7b424ddb076bbe399c7b`)
- **License:** Public domain / Unlicense (`LICENSE`, permissive). Target files `src/wolfsort.c` and `src/wolfsort.h` carry author banner `// wolfsort 1.2.1.3 - Igor van den Hoven ivdhoven@gmail.com` under repo root `LICENSE` (Unlicense).
- **Rattle proof publication:** Permissive -> `rattle-opt` MAY be pushed (after `sanitize_rattle_opt.py`).
- **AI / Contribution policy:** None found (`CONTRIBUTING*`, `AGENTS.md`, `CLAUDE.md`, `.github/` absent; `README.md` has no AI restriction or DCO/CLA requirement).
- **Open / recent PRs:** 0 open PRs, 0 PRs on repo (`gh pr list --state all` returned `[]`).
- **Build / test commands:**
  - `gcc -O3 src/bench.c -o bench`
  - `clang -O3 src/bench.c -o bench`
  - `g++ -O3 src/bench.c -o bench`
  - `./bench 1000 1 1` (and standalone regression tests under ASan+UBSan)

## 2. Target Kernel & Shipped Callers
- **Target location:** `src/wolfsort.c:90-194` (`FUNC(wolf_partition)`) and width-matched unsigned type macro `UVAR` in `src/wolfsort.h`
- **Shipped callers:**
  - `wolfsort(array, nmemb, size, cmp)` -> `wolfsort8` / `wolfsort16` / `wolfsort_uint32` / `wolfsort_uint64` -> `wolf_analyze` -> `wolf_partition`
  - `wolfsort_prim(array, nmemb, size)` -> `wolfsort_uint32` / `wolfsort_uint64` -> `wolf_analyze` -> `wolf_partition`
  - `wolfsort_int32` / `wolfsort_int64` / `wolfsort_swap_*` -> `wolf_analyze` -> `wolf_partition`

## 3. Defects Found & Numerical Contract (Regime A — Exact Integer)
1. **64-bit bucket-index truncation (`src/wolfsort.c:144`):**
   - `index = (unsigned int) (max - min) / moduler;` truncates 64-bit differences to 32 bits.
   - When `range >= 2^32` and `moduler < 2^32`, elements wrap into wrong buckets -> **silent sort corruption** (1,007 inversions on `n = 10,000` 64-bit values in `[0, 2^33 + 12345)` via both `wolfsort` and `wolfsort_prim`).
   - When `moduler >= 2^32` (as in `bench.c`'s 64-bit `random order` benchmark), every element maps to bucket 0, overflows `limit`, and falls back to `fluxsort_swap` + `partial_backward_merge` (defeating 64-bit radix partitioning).
2. **Signed overflow UB & narrow signed range wrap (`src/wolfsort.c:101, 112`):**
   - `range = max - min;` triggers signed integer overflow UB on `wolfsort_int32` / `wolfsort_int64` when spanning `INT_MIN..INT_MAX` / `LLONG_MIN..LLONG_MAX` (caught by UBSan).
   - On `char` (`wolfsort8`) and `short` (`wolfsort16`), `max - min` wraps negative on full signed ranges `[-128, 127]` / `[-32768, 32767]`, causing silent sort inversions (29 / 26 inversions).
3. **Zero bucket-limit heap-buffer-underflow (`src/wolfsort.c:103, 117, 187`):**
   - When `range < 65536` and `nmemb < range + 1` (e.g., `n = 1000` `uint32_t` values in `[0, 5000)`, or `short` with `n = 200`, or `char` with `n = 200`), `buckets = range + 1 > nmemb`, so `limit = (nmemb / buckets) * 4 == 0`.
   - Every element is dropped (`dmemb == nmemb`), `nmemb - dmemb == 0`, and `partial_backward_merge(..., block = 0, cmp)` reads `array[-1]` (ASan heap-buffer-overflow / 4-byte underflow).
4. **Per-element hardware `div` (`src/wolfsort.c:112, 144`):**
   - `moduler` is always `1` or a power of 2 (`4, 8, 16, ...`). GCC 16 `-O3` emits `div %r12d` every iteration of the scatter loop, while Clang 23 already strength-reduces to `shr`. Replacing `moduler` / `/ moduler` with `shift` / `>> shift` eliminates the hardware `div` on GCC and avoids `moduler *= 2` overflow.

## 4. Contract Summary
- **Regime A (Exact Integer):**
  - Width-matched unsigned difference `(UVAR)((UVAR)x - (UVAR)min)` equals exact integer distance `x - min` for both signed two's-complement and unsigned `w`-bit integers (`w in {8, 16, 32, 64}`), with 0 signed overflow UB and 0 truncation.
  - For `nmemb >= 32`, parameter selection guarantees `shift < w` (`shift <= w - 3`), `1 <= buckets <= nmemb`, `limit = (nmemb / buckets) * 4 >= 4`, and for every `min <= x <= max`, `((UVAR)((UVAR)x - (UVAR)min) >> shift) == ((UVAR)((UVAR)x - (UVAR)min) / (1 << shift)) < buckets`.
  - Scatter pass with `>> shift` is bit-exact identical to scatter pass with `/ (1 << shift)`, conserves element counts (`sum(count) + dmemb == nmemb`), and satisfies `dmemb < nmemb`.
