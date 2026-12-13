#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
state=upstream/libs/vkd3d/state.c
sed -n '/^enum vkd3d_shader_target_extension$/,/^};/p' upstream/include/vkd3d_shader.h > "$out/extensions.inc"
sed -n '/^static bool umax02_target(.*) *$/,/^}/p; /^static bool wrap01_strict_addressing(/,/^}/p' "$state" > "$out/selector.inc"
sed -n '/^            if (device->wrap01_strict && stage == VK_SHADER_STAGE_COMPUTE_BIT/,/^            }/p' "$state" > "$out/gate.inc"
grep -Fq 'if (!umax02_target(device, hash) && !(device->cull02_local && hash == CULL02_MAIN_HASH))' "$state"
grep -Fq '".wrap01-meshlet-v1-%u"' upstream/libs/vkd3d/cache.c
cc -std=c11 -Wall -Wextra -Werror -O2 -I"$out" -Iupstream/libs/vkd3d \
    -Iupstream/khronos/Vulkan-Headers/include wrap01/tests/strict_gate.c -o "$out/gate"
"$out/gate"
