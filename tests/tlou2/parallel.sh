#!/bin/bash
# Check both directions of the actual Bionic patch stack before fetching the NDK dependencies.
set -euo pipefail
root=$(realpath "$1")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
cp -a "$root/gpu" "$root/src" "$root/tools" .
mapfile -t variants < <(sed -n 's|^    [a-z0-9_]*=\(tools/.*patch\)$|\1|p' tools/android/bionic/build_gpu.sh)
[[ ${#variants[@]} -gt 0 ]]
apply_variant() {
    local patch_file="$1"
    shift
    if [[ $patch_file == *parallel.patch ]]; then
        git apply --recount "$@" "$patch_file"
    else
        git apply "$@" "$patch_file"
    fi
}
for p in "${variants[@]}"; do apply_variant "$p"; done
grep -q 'Shader::Tlou2::OrderedFences' gpu/shadps4/video_core/amdgpu/liverpool.cpp
grep -q 'void Rasterizer::SyncSrtRead' gpu/shadps4/video_core/renderer_vulkan/vk_rasterizer.cpp
for ((i=${#variants[@]}-1;i>=0;i--)); do apply_variant "${variants[i]}" -R; done
diff -qr "$root/gpu" gpu
echo "${#variants[@]} parallel patches applied and reversed"
