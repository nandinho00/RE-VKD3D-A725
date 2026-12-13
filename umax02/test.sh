#!/bin/bash
# Run from repository root after applying the patches to upstream.
# Optional inputs: directory of original DXIL pairs and Meson native build path.
set -eu
source_dir=$PWD/upstream
probe_dir=$PWD/umax02
output_dir=$(mktemp -d)
echo "Output $output_dir"
cc -Iupstream/libs/vkd3d umax02/lower.c -o "$output_dir/lower"
cc -Iupstream/khronos/Vulkan-Headers/include umax02/run.c -l:libvulkan.so.1 -o "$output_dir/run"
lower(){
    for m in h l; do
        "$output_dir/lower" "$m" "$2" <"$1" >"$1.$m"
        spirv-val --target-env vulkan1.3 "$1.$m"
        if spirv-dis "$1.$m" | grep -q 'OpCapability Int64Atomics'; then exit 1; fi
    done
}
glslangValidator -Os -V --target-env vulkan1.2 -o "$output_dir/replay" umax02/replay.comp
lower "$output_dir/replay" c
"$output_dir/run" "$output_dir/replay.h" "$output_dir/replay.l"
INDIRECT=1 "$output_dir/run" "$output_dir/replay.h" "$output_dir/replay.l"
if [ $# -ne 2 ];then exit 0;fi
vkd_build=$2
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -c \
    -I"$source_dir/include" -I"$source_dir/include/private" \
    -I"$source_dir/khronos/Vulkan-Headers/include" \
    -I"$vkd_build/libs/vkd3d-common/libvkd3d_common.a.p" \
    "$probe_dir/translate.c" -o "$output_dir/translate-dxil.o"
"${CXX:-c++}" "$output_dir/translate-dxil.o" -Wl,--start-group \
    "$vkd_build/libs/vkd3d-shader/libvkd3d-shader.a" \
    "$vkd_build/libs/vkd3d-common/libvkd3d_common.a" \
    "$vkd_build/subprojects/dxil-spirv/libdxil-spirv.a" \
    "$vkd_build/subprojects/dxil-spirv/libdxbc_spv_module.a" \
    "$vkd_build/subprojects/dxil-spirv/subprojects/dxbc-spirv/libdxbc_spv.a" \
    -Wl,--end-group -pthread -ldl -o "$output_dir/translate-dxil"
for h in 07e43d096e42a457 0ba12036091e60e2 1cdc3417fdb87b17 a6abd6924b9550dc;do
    stage=c
    args=()
    if [ "$h" = a6abd6924b9550dc ];then stage=p; args=(pixel);fi
    if [ -f "$1/$h.spv" ];then
        cp "$1/$h.spv" "$output_dir/$h.orig"
        lower "$output_dir/$h.orig" "$stage"
    fi
    "$output_dir/translate-dxil" "$1/$h.dxil" "$output_dir/$h" "${args[@]}"
    lower "$output_dir/$h" "$stage"
    if [ "$stage" = c ];then
        PSO_ONLY=1 "$output_dir/run" "$output_dir/$h.h" "$output_dir/$h.l"
    fi
done
