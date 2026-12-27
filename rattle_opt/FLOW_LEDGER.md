# Flow Ledger: `scandum/wolfsort`

## Step 1: Project Rules & Red Reproducers on Unmodified Upstream (`upstream/master` @ `ec498380`)
- **Effective license:** Unlicense (public domain) at repo root `LICENSE`; `src/wolfsort.c` and `src/wolfsort.h` carry author line only. `rattle-opt` is permissive and may be pushed after sanitization.
- **AI policy:** None present in repository (`README.md`, no `CONTRIBUTING*`, no `.github/`).
- **Issue-first rule:** None.
- **Base branch & PR template:** `master`; no PR template.
- **Required tests / hardware:** `bench.c` (`gcc -O3`, `clang -O3`, `g++ -O3`); no CI workflows.
- **Open/recent overlapping PRs:** None (`[]`).

### Red Reproducers Observed on Unmodified Upstream (`ec498380`)
1. **64-bit truncation silent corruption:**
   - `wolfsort(a, 10000, sizeof(uint64_t), cmp_u64)` on values in `[0, 2^33 + 12345)` -> **1,007 inversions** (e.g. `4298904843 > 4587530` at index 9).
   - `wolfsort_prim(a, 10000, 9)` on same input -> **1,007 inversions**.
   - `wolfsort(a, 1000, sizeof(uint64_t), cmp_u64)` -> **63 inversions**.
2. **Signed overflow UB (`int32`):**
   - `wolfsort_int32` on `n = 200` containing `INT_MIN` and `INT_MAX` under UBSan:
     `src/wolfsort.c:101:8: runtime error: signed integer overflow: 2147483647 - -2147483648 cannot be represented in type 'int'`
3. **Narrow signed range wrap corruption (`short`, `char`):**
   - `wolfsort(a, 200, sizeof(short), cmp_i16)` spanning `[SHRT_MIN, SHRT_MAX]` -> **26 inversions**.
   - `wolfsort(a, 200, sizeof(char), cmp_i8)` spanning `[SCHAR_MIN, SCHAR_MAX]` -> **29 inversions**.
4. **Zero-limit heap-buffer-underflow (32-bit, 16-bit, 8-bit):**
   - `wolfsort(a, 1000, sizeof(uint32_t), cmp_u32)` on values in `[0, 5000)` under ASan:
     `AddressSanitizer: heap-buffer-overflow ... READ of size 4 at ... 4 bytes before 4000-byte region` in `partial_backward_merge_uint32` called from `wolf_partition_uint32` (`wolfsort.c:187`).

## Step 2: Rattle Proofs & FFI Parity
- **Crates:** `//base:wolfsort_base`, `//opt:wolfsort_opt`, `//:wolfsort_bridge`, `//:libwolfsort_rattle.so` (`#![targets("x86_64-linux")]`, `#![total]`, `proved = True`, **0 axioms**, **0 `unsafe`**, **0 `dsp_core` duplicates** via `dup_scan.py`).
- **Bazel test verdict:** `//base:wolfsort_base_test`, `//opt:wolfsort_opt_test`, `@rattle_dsp_proofs//dsp_core:dsp_core_test` — 3/3 PASSED.
- **Disassembly check (`libwolfsort_rattle.so`):** `wolfsort_opt::wolf_scatter_shift_u32` and `wolf_scatter_shift_u64` emit `0` `ud2` bounds traps and `0` `div` instructions (BMI2 `shrx` in 4x-unrolled hot loop).
- **Rattle planted-bug check:** Corrupting `x.wrapping_sub(min) >> shift` to `x.wrapping_sub(min) >> (shift ^ 1)` in `opt/src/lib.rt` caused `bazel test //opt/...` to fail (`wolf_bucket_index_shift_u32` and `wolf_bucket_index_shift_u64` refused); restoring returned to 3/3 PASSED.
- **Direct C FFI parity (`harness/test_rattle_ffi.c`):** 0 diffs between `wolfsort_rattle_choose_params_{u32,u64}` / `signed_diff_{i32,i64}` / `scatter_div_{u32,u64}` / `scatter_shift_{u32,u64}` and C reference across all edge widths and `> 2^32` 64-bit ranges (`rattle_div_u64=14.08us` vs `rattle_shift_u64=11.44us`, `1.23x`).

## Step 3: Native Backport, Verification & Benchmarks
- Pending full interleaved CPU-0 benchmarks, planted-bug checks, stack frame check, and ASan+UBSan regression suite.

## Step 3: Native Backport, Verification & Benchmarks (`fix/wolf-partition-width-and-shift`)
- **Files changed:** `src/wolfsort.c`, `src/wolfsort.h`, `src/test_wolfsort.c`.
- **Red -> Green regression test (`src/test_wolfsort.c`):**
  - Unmodified `upstream/master` (`ec498380`): `FAIL u64 truncation test n=200 span=8589946937` (exit 1); also individual ASan/UBSan failures on signed `int32` overflow, `short`/`char` signed range wrap, and `uint32` zero-limit heap-buffer-underflow.
  - Patched `fix/wolf-partition-width-and-shift`: PASS under `gcc -O2 -fsanitize=address,undefined`, `clang -O2 -fsanitize=address,undefined`, `g++ -O2 -fsanitize=address,undefined`, `gcc -O3`, `clang -O3`.
  - Upstream `src/bench.c` compiles cleanly under `gcc -O3`, `clang -O3`, `g++ -O3` and validates cleanly (`./bench 5000 1 1 12345`: 0 sort/validate errors).
- **Native planted-bug checks (4/4 caught):**
  - A (32-bit cast truncation): `FAIL u64 truncation test n=200 span=8589946937` (exit 1)
  - B (removed `range < nmemb` & `dmemb < nmemb` guards): `AddressSanitizer: heap-buffer-overflow` (exit 1)
  - C (`>> (shift + 1)`): `FAIL 8-bit full range n=1000` (exit 1)
  - D (signed `max - min`): `UBSan runtime error: signed integer overflow` (exit 1)
- **Stack usage & code size (`gcc -O3 -fstack-usage`):**
  - `wolf_partition_{int32,uint32,int64,uint64}` stack: 176 B -> 176 B (0 B delta); `wolf_partition8`: 160 B -> 160 B; `wolf_partition16`: 160 B -> 176 B (+16 B).
  - Symbol size: `wolf_partition_uint32` 1424 -> 1408 B (-16 B); `wolf_partition_uint64` 1441 -> 1424 B (-17 B).
- **Pinned CPU-0 interleaved A/B benchmarks (AMD Ryzen 9 7900X3D, x86-64 Linux, 30 rounds after warmup; 20 rounds for n=1M):**
  - 64-bit random (`bench.c` generator, `n=10,000`): GCC 16.2.1 `-O3` 117.01 us -> 46.28 us (2.53x median; min 113.36 -> 44.96 us); Clang 23.1.5 `-O3` 88.56 us -> 38.87 us (2.28x median; min 87.41 -> 37.36 us).
  - 64-bit random (`n=100,000`): GCC min 1467.52 us -> 588.77 us (2.49x); Clang min 1079.91 us -> 457.94 us (2.36x, paired median 2.33x).
  - 64-bit random (`n=1,000,000`): GCC 50.58 ms -> 22.62 ms (2.24x); Clang 37.28 ms -> 18.29 ms (2.04x).
  - 64-bit `random % 100` (`n=100,000`): GCC 254.66 us -> 179.81 us (1.42x); Clang 139.65 us -> 140.75 us (0.99x).
  - 32-bit `random % 100` (`n=100,000`): GCC 213.68 us -> 162.96 us (1.31x); Clang 127.35 us -> 131.35 us (0.97x).
  - 32-bit random 31-bit (`n=100,000`): GCC 605.38 us -> 604.05 us (1.00x); Clang 471.54 us -> 466.69 us (1.01x).
