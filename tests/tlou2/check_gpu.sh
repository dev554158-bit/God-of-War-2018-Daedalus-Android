#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../../gpu"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CXX:-c++}" -std=c++23 -O2 -ffunction-sections -fdata-sections -DBOOST_ASIO_STANDALONE \
    -I. -Ishim -Ishadps4 -Ithird_party/gcn/include -Ithird_party/half/include \
    -Ithird_party/magic_enum/include -Ithird_party/imgui -Ithird_party/miniz "$@" -UNDEBUG \
    ../tests/tlou2/gpu_ir.cpp shadps4/shader_recompiler/frontend/fetch_shader.cpp \
    shadps4/shader_recompiler/ir/{ir_emitter,basic_block,microinstruction,value,type,opcodes}.cpp \
    shim/common/{assert,logging/log}.cpp "${FMT_SOURCE:--lfmt}" -Wl,--gc-sections -o "$tmp/test"
DAEDALUS_TLOU2_GPU=0 "$tmp/test"
DAEDALUS_TLOU2_GPU=1 "$tmp/test" active
"${CXX:-c++}" -std=c++23 -O2 -Ishadps4 "$@" -UNDEBUG ../tests/tlou2/htile.cpp -o "$tmp/htile"
"$tmp/htile"
echo "HTile ownership OK"
