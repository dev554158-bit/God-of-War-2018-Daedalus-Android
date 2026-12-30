#!/bin/bash
set -euo pipefail
src=$(realpath "$1")
cd "$(dirname "$0")"
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
unset TLOU2_JOB_SPIN GOW3_DMEM_MB DAEDALUS_RETAIL_MEMORY
cc -std=c11 -I"$src" -I"$src/src" -fsyntax-only "$src/src/probe.c"
cc -O2 -I"$src/src" memory.c -pthread -o "$temp/mem"
"$temp/mem"
for neo in 0 1; do for ext in 0 1; do "$temp/mem" "$neo" "$ext"; done; done
cc -O2 -I"$src/src" flex_split.c -pthread -o "$temp/split"
for offset in 2 37 84; do "$temp/split" "$offset"; done
cc -O2 -I"$src/src" upload.c -pthread -o "$temp/upload"
(ulimit -c 0; "$temp/upload")
python3 shader.py "$src"
python3 fences.py "$src"
python3 pool_refresh.py "$src"
python3 wait_progress.py "$src"
python3 boot_imports.py "$src"
cc -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections "$src/tests/r147/prt.c" -o "$temp/prt"
printf '1100000000 98304\n1300000000 262144\n4210000000 262144\n' | "$temp/prt"
c++ -std=c++20 -O2 -fsanitize=undefined "$src/tests/r147/sparse.cpp" -o "$temp/sparse"
"$temp/sparse"
c++ -std=c++20 -I"$src" lights.cpp -o "$temp/lights"
"$temp/lights"
PYTHONPATH="$src/scripts:$src/tests" python3 mobile.py
sh -n "$src/tools/android/bionic/run-bionic.sh"
for test in services content locks images http dates unwind; do
    cc -O2 -I"$src" -I"$src/src" -pthread -ffunction-sections -fdata-sections \
        -Wl,--gc-sections "$test.c" -o "$temp/$test"
    "$temp/$test"
done
runner="$src/tools/android/bionic/run-bionic.sh"
grep -q 'GOW3_DRAW_PIPE=0 GOW3_VK_RECORD_THREAD=1' "$runner"
grep -q 'LD_LIBRARY_PATH="\$runtime/lib:' "$runner"
if grep -q '^export LD_LIBRARY_PATH=.*runtime/parallel' "$runner"; then exit 1; fi
# Check both the launch policy and the enum that consumes it.
grep -q ' GOW3_READBACKS=2 ' "$src/tools/android/bionic/run-bionic.sh"
grep -q 'GpuReadbacksMode : int { Disabled, Relaxed, Precise }' "$src/gpu/shim/core/emulator_settings.h"
for test in "$src/tests/test_fiber_bionic.cpp" fiber.cpp; do
    c++ -std=c++20 -O2 -pthread -I"$src/src" "$test" -o "$temp/fiber"
    "$temp/fiber"
done
cc -std=c11 -O2 -I"$src/src" -I"$src" audio.c -pthread -lm -o "$temp/audio"
"$temp/audio"
