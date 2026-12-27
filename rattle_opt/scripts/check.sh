#!/usr/bin/env bash
# SPDX-License-Identifier: Unlicense
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
RATTLE_DSP="${RATTLE_DSP:-$HOME/rattle}"
DISK_CACHE="${RATTLE_BAZEL_DISK_CACHE:-$HOME/.cache/rattle-bazel-disk-cache}"

cd "$ROOT_DIR"

echo "=== 1. Check 0 axioms and 0 proved=False ==="
if grep -rnE '^\s*(axiom|postulate|admit|sorry)\b|proved\s*=\s*False' base/ opt/ src/ BUILD.bazel "$RATTLE_DSP/proofs/dsp_core/"; then
    echo "ERROR: Found forbidden axiom or proved=False" >&2
    exit 1
fi
echo "OK: 0 axioms, 0 proved=False"

echo "=== 2. Bazel proofs and unit tests ==="
bazel test \
    --disk_cache="$DISK_CACHE" \
    --jobs=4 \
    --nocache_test_results \
    --override_module=rattle="$RATTLE_DSP/rattle" \
    --override_module=rattle_dsp_proofs="$RATTLE_DSP/proofs" \
    @rattle_dsp_proofs//dsp_core:dsp_core_test //base/... //opt/...

echo "=== 3. Build C ABI FFI bridge (.so) ==="
bazel build \
    --disk_cache="$DISK_CACHE" \
    --jobs=4 \
    --override_module=rattle="$RATTLE_DSP/rattle" \
    --override_module=rattle_dsp_proofs="$RATTLE_DSP/proofs" \
    //:wolfsort_bridge //:libwolfsort_rattle.so

echo "=== 4. Duplicate scan vs dsp_core ==="
python3 "$RATTLE_DSP/docs/dsp/tools/dup_scan.py" --min 2 --extra "$ROOT_DIR"

echo "=== 5. Build and run C FFI parity harness ==="
mkdir -p build
install -m 0755 bazel-bin/libwolfsort_rattle.so build/libwolfsort_rattle.so
cc -O3 -std=c11 -Wall -Wextra -Iinclude harness/test_rattle_ffi.c \
    -Lbuild -Wl,-rpath,"$ROOT_DIR/build" -lwolfsort_rattle \
    -o build/test_rattle_ffi
./build/test_rattle_ffi
