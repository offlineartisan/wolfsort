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
