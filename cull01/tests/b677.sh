#!/usr/bin/env bash
set -euo pipefail
# From repo root: bash cull01/tests/b677.sh /path/to/b677d48c0873c782.spv
# Requires Lavapipe, VK_LAYER_KHRONOS_validation and the private, user-owned capture.
export LP_NATIVE_VECTOR_WIDTH=512 MESA_SHADER_CACHE_DISABLE=true
test "$(sha256sum "$1" | cut -d' ' -f1)" = 289c85f64cb33b2176925033c99622540f741b0dce79ae21e9c7ca06119b1f6e
spirv-val --target-env vulkan1.3 "$1"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
sed -n '/^static void cull01_dispatch_workers(/,/^}/p' upstream/libs/vkd3d/command.c > "$out/worker.h"
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -I"$out" -Iupstream/khronos/Vulkan-Headers/include cull01/tests/b677.c -l:libvulkan.so.1 -o "$out/run"
LP_NUM_THREADS=0 timeout 60s "$out/run" "$1" 2>&1 | tee "$out/result"
python3 - "$1" "$out/sg16.spv" <<'PY2'
import struct, sys
from pathlib import Path
raw=Path(sys.argv[1]).read_bytes()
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
assert changed == 1
Path(sys.argv[2]).write_bytes(struct.pack('<%dI'%len(words),*words))
PY2
spirv-val --target-env vulkan1.3 "$out/sg16.spv"
timeout 60s "$out/run" "$out/sg16.spv" adjusted 2>&1 | tee -a "$out/result"
if grep -Eq 'VUID-|Validation Error|SYNC-HAZARD|UNASSIGNED-' "$out/result"; then exit 1; fi
