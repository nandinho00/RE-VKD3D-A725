#!/usr/bin/env bash
# check_queue.sh PATCHED-UPSTREAM; requires Vulkan, glslang, SPIR-V Tools, validation.
set -euo pipefail
here=$(dirname "$(realpath "$0")")
src=$(realpath "$1")
out=$(mktemp -d "${TMPDIR:-/tmp}/cull-queue.XXXXXXXX")
trap 'rm -rf "$out"' EXIT
sed -n '/^static void cull01_dispatch_workers(/,/^}/p' "$src/libs/vkd3d/command.c" > "$out/worker.h"
test -s "$out/worker.h"
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -I"$out" -I"$src/khronos/Vulkan-Headers/include" \
    "$here/queue_test.c" -l:libvulkan.so.1 -o "$out/queue_test"
for n in seed workers args finish; do
    glslangValidator -V --target-env vulkan1.2 "$here/queue_${n}.comp" -o "$out/$n.spv"
    spirv-val --target-env vulkan1.3 "$out/$n.spv"
done
spirv-dis "$out/workers.spv" > "$out/workers.asm"
grep -q 'OpMemoryModel Logical Vulkan' "$out/workers.asm"
grep -Eq 'OpAtomicCompareExchange .* %int_5 %uint_0 %uint_0 ' "$out/workers.asm"
for w in 256 8 1; do timeout 60s "$out/queue_test" "$w" "$out/"{seed,workers,args,finish}.spv; done | tee "$out/run.log"
[[ $(sed -n 's/.*same-output-digest=//p' "$out/run.log" | sort -u | wc -l) -eq 1 ]]
