#!/usr/bin/env bash
set -euo pipefail
# Usage: bash miter.sh /path/to/wrap01-src /path/to/private/captures /path/to/private/output
here="$(cd "$(dirname "$0")" && pwd)"
base="$(realpath "$1")"
cap="$(realpath "$2")"
mkdir -p "$3"
out="$(realpath "$3")"
bash "$here/build.sh" "$base/upstream" "$out"
cc -I"$base/upstream/khronos/Vulkan-Headers/include" "$base/umax021/physical.c" -l:libvulkan.so.1 -o "$out/pipeline"
cc -std=c11 -Wall -Wextra -Werror -I"$base/upstream/libs/vkd3d" "$base/umax02/lower.c" -o "$out/umax-lower"
unset DXIL_SPIRV_CONFIG VKD3D_SHADER_OVERRIDE VKD3D_SHADER_DUMP_PATH
names=(07e43d096e42a457 0ba12036091e60e2 1cdc3417fdb87b17 2da56519650e5bc6 714a4b300eafeae8 75815e8c51168802 86b7ac3c3ba8ff47)
for n in "${names[@]}"; do
    "$out/translate" "$cap/$n.dxil" "$cap/$n.txt" "$out/$n.unmasked.spv" unmasked
    "$out/translate" "$cap/$n.dxil" "$cap/$n.txt" "$out/$n.strict.spv" strict
    spirv-opt --compact-ids "$cap/$n.spv" -o "$out/$n.held.ids.spv"
    spirv-opt --compact-ids "$out/$n.unmasked.spv" -o "$out/$n.unmasked.ids.spv"
    cmp "$out/$n.held.ids.spv" "$out/$n.unmasked.ids.spv"
    spirv-dis "$out/$n.unmasked.spv" -o "$out/$n.unmasked.spvasm"
    spirv-dis "$out/$n.strict.spv" -o "$out/$n.strict.spvasm"
    if grep -q 'OpFunctionCall .*ByteAddressMask' "$out/$n.unmasked.spvasm"; then exit 1; fi
    expected=5
    case "$n" in 07e43d096e42a457|0ba12036091e60e2|1cdc3417fdb87b17) expected=2;; esac
    test "$(grep -c 'OpFunctionCall .*ByteAddressMask' "$out/$n.strict.spvasm")" = "$expected"
    for mode in strict unmasked; do
        spirv-val --target-env vulkan1.3 "$out/$n.$mode.spv"
        for phase in high low; do
            "$out/umax-lower" "$phase" compute <"$out/$n.$mode.spv" >"$out/$n.$mode.$phase.spv"
            spirv-val --target-env vulkan1.3 "$out/$n.$mode.$phase.spv"
        done
    done
    VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation "$out/pipeline" "$out/$n.strict.high.spv" "$out/$n.strict.low.spv" 2>&1 | tee "$out/$n.strict.log"
    grep -q 'PASS compute pair creation' "$out/$n.strict.log"
    if grep -Eq 'VUID-|Validation Error|SYNC-HAZARD|UNASSIGNED-' "$out/$n.strict.log"; then exit 1; fi
    echo "PASS $n: capture alpha identity, $expected strict wrap calls, both replay phases validated"
done
