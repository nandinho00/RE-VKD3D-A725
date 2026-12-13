#!/usr/bin/env bash
# Usage: check_vulkan.sh CULL_PROJECT_ROOT
set -euo pipefail
src=$(realpath "$1")
here=$(dirname "$(realpath "$0")")
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
# Input synthetic shader; exact source lowerer from applied checkout.
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -I"$src/upstream/libs/vkd3d" "$src/umax02/lower.c" -o "$out/lower"
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -I"$src/upstream/khronos/Vulkan-Headers/include" \
   "$here/vulkan_replay.c" -l:libvulkan.so.1 -o "$out/run"
for name in visibility args; do
   "${GLSLANG:-glslangValidator}" -Os -V --target-env vulkan1.2 "$here/$name.comp" -o "$out/$name.spv"
   "${SPIRV_VAL:-spirv-val}" --target-env vulkan1.3 "$out/$name.spv"
done
for mode in h l; do
   "$out/lower" "$mode" c < "$out/visibility.spv" > "$out/$mode.spv"
   "${SPIRV_VAL:-spirv-val}" --target-env vulkan1.3 "$out/$mode.spv"
   "${SPIRV_DIS:-spirv-dis}" "$out/$mode.spv" > "$out/$mode.asm"
   if grep -qw Int64Atomics "$out/$mode.asm"; then
      echo "64-bit atomics remained in lowered shader" >&2; exit 1
   fi
done
# The runner explicitly enables the validation layer and synchronization validation.
"$out/run" "$out/args.spv" "$out/h.spv" "$out/l.spv"
