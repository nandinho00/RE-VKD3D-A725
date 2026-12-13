#!/usr/bin/env bash
set -euo pipefail
o="$(cd "$(dirname "$0")" && pwd)"
u="$(realpath "$1")"
b="$u/build-native"
out="$(realpath "$2")"
sed -n '/^static bool wrap01_strict_addressing(/,/^}/p' "$u/libs/vkd3d/state.c" > "$out/wrap01.h"
test -s "$out/wrap01.h"
cc -std=c11 -O2 -Wall -Wextra -Werror -D_GNU_SOURCE -I"$out" -I"$u/include" -I"$u/include/private" -I"$u/khronos/Vulkan-Headers/include" -I"$b/libs/vkd3d-common/libvkd3d_common.a.p" -c "$o/translate.c" -o "$out/translate.o"
c++ -o "$out/translate" "$out/translate.o" -Wl,--start-group "$b/libs/vkd3d-shader/libvkd3d-shader.a" "$b/libs/vkd3d-common/libvkd3d_common.a" "$b/subprojects/dxil-spirv/libdxil-spirv.a" "$b/subprojects/dxil-spirv/libdxbc_spv_module.a" "$b/subprojects/dxil-spirv/subprojects/dxbc-spirv/libdxbc_spv.a" -Wl,--end-group -ldl -pthread
