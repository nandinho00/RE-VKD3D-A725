#!/usr/bin/env bash
set -euo pipefail
# Usage: production_miter.sh UPSTREAM_DIR ORIGINAL_PRIVATE_SPV LOWERED_PRIVATE_SPV
# Neither SPIR-V blob is included. Generate the lowerer result privately.
here="$(cd -- "$(dirname -- "$0")" && pwd)"
root="$(cd -- "$1" && pwd)"
source_spv="$(realpath -- "$2")"
lowered_spv="$(realpath -- "$3")"
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
unset LOWERED HEAD ROTATED PREFILL PREFILL_FULL UNEVEN MIXED STALE_PENDING STALE_ACTIVE
export LP_NATIVE_VECTOR_WIDTH=512 MESA_SHADER_CACHE_DISABLE=true
for spv in "$source_spv" "$lowered_spv"; do
    spirv-val --target-env vulkan1.3 "$spv"
done
python3 - "$source_spv" "$lowered_spv" "$out" <<'PY'
import struct, sys
from pathlib import Path
for name,arg in zip(('source','lowered'),sys.argv[1:3]):
    raw=Path(arg).read_bytes()
    words=list(struct.unpack('<%dI'%(len(raw)//4),raw))
    i=5
    changed=0
    while i<len(words):
        n,op=divmod(words[i],65536)
        assert n>0
        if op==16 and n==6 and words[i+2:i+6]==[17,32,1,1]:
            words[i+3]=16
            changed+=1
        i+=n
    assert changed==1 and i==len(words)
    (Path(sys.argv[3])/(name+'16.spv')).write_bytes(struct.pack('<%dI'%len(words),*words))
PY
for module in source lowered; do spirv-val --target-env vulkan1.3 "$out/${module}16.spv"; done
sed -n '/^static void cull01_dispatch_workers(/,/^}/p' "$root/libs/vkd3d/command.c" >"$out/worker.h"
test -s "$out/worker.h"
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -I"$out" \
  -I"$root/khronos/Vulkan-Headers/include" "$here/production_miter.c" \
  -l:libvulkan.so.1 -o "$out/run"
run() {
    local name=$1; shift
    echo "case $name"
    "$@" >"$out/$name.log" 2>&1 || { cat "$out/$name.log"; return 1; }
    tail -n 2 "$out/$name.log"
}
run source32 env LP_NUM_THREADS=0 timeout 75s "$out/run" "$source_spv"
run lower32 env LP_NUM_THREADS=0 LOWERED=1 timeout 75s "$out/run" "$lowered_spv"
for kind in source lowered; do
    e=(); if [[ $kind == lowered ]]; then e=(LOWERED=1); fi
    m="$out/${kind}16.spv"
    run "$kind-uneven" env "${e[@]}" UNEVEN=1 timeout 75s "$out/run" "$m" single
    run "$kind-rotated" env "${e[@]}" PREFILL=0 ROTATED=1 HEAD=0x12345678 timeout 60s "$out/run" "$m" single
    run "$kind-rotated-mixed" env "${e[@]}" PREFILL=0 ROTATED=1 MIXED=1 HEAD=0x12345678 timeout 60s "$out/run" "$m" single
    run "$kind-rotated-full" env "${e[@]}" PREFILL=0 ROTATED=1 MIXED=1 PREFILL_FULL=1 HEAD=0x12345678 timeout 60s "$out/run" "$m" single
    run "$kind-overflow" env "${e[@]}" PREFILL=0 ROTATED=1 MIXED=1 PREFILL_FULL=1 HEAD=0xffffff80 timeout 60s "$out/run" "$m" single
    run "$kind-dense" env "${e[@]}" timeout 75s "$out/run" "$m" single
    run "$kind-sparse-1" env "${e[@]}" PREFILL=1 timeout 30s "$out/run" "$m" single
    run "$kind-sparse-511" env "${e[@]}" PREFILL=511 timeout 30s "$out/run" "$m" single
    run "$kind-full" env "${e[@]}" PREFILL=511 PREFILL_FULL=1 timeout 30s "$out/run" "$m" single
    run "$kind-mixed" env "${e[@]}" PREFILL=511 PREFILL_FULL=1 MIXED=1 timeout 30s "$out/run" "$m" single
    run "$kind-mixed-sparse" env "${e[@]}" PREFILL=511 MIXED=1 timeout 30s "$out/run" "$m" single
done
run lower-stale-pending env LOWERED=1 PREFILL=511 STALE_PENDING=1 timeout 30s "$out/run" "$out/lowered16.spv" single
run lower-stale-active env LOWERED=1 PREFILL=511 STALE_ACTIVE=1 timeout 30s "$out/run" "$out/lowered16.spv" single
# Liveness falsifier: intentionally broken synthetic metadata, not a claim it
# occurs in RE9. The unmodified program spins (separate process/fence).
set +e
PREFILL=511 STALE_ACTIVE=1 timeout 16s "$out/run" "$out/source16.spv" single >"$out/source-stale-active.log" 2>&1
rc=$?
set -e
test "$rc" = 2
grep -E 'vkWaitForFences.*VkResult 2$' "$out/source-stale-active.log"
if grep -Eq 'VUID-|Validation Error|SYNC-HAZARD|UNASSIGNED-' "$out"/*.log; then
    echo "Vulkan validation errors" >&2
    exit 1
fi
echo "PASS: source/lowered output multisets + raster remaps and bounded synthetic liveness."
