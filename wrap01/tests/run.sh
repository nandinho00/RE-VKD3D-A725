#!/usr/bin/env bash
# Translated Windows builds are not a prerequisite for the CPU Vulkan probes.
set -euo pipefail
cd "$(dirname "$0")/../.."
python3 wrap01/tests/smoke.py
bash wrap01/tests/strict_gate.sh
VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation bash wrap01/tests/consumers/check.sh upstream/khronos/Vulkan-Headers/include
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
python3 cull01/tests/check_recorder.py upstream
python3 -B -m unittest discover -s cull01/tests
bash cull01/tests/check_vulkan.sh .
bash cull02/tests/queue/check_queue.sh upstream
if [[ -n "${CULL01_SPV:-}" ]]; then
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror -O2 -Iupstream/libs/vkd3d cull02/tests/lower.c -o "$out/lower"
    "$out/lower" < "$CULL01_SPV" > "$out/local32.spv"
    echo "896015266ef8d7750d5a338e5a94a19d8e7fff7f5a6b7c311320b13ae8b23455  $out/local32.spv" | sha256sum -c -
    state=upstream/libs/vkd3d/state.c
    sed -n '/^static bool cull02_prepare(/,/^}/p; /^static HRESULT vkd3d_setup_shader_stage(/,/^}/p' "$state" > "$out/prepare.h"
    python3 - "$state" "$out/accept.h" <<'PY'
import sys
from pathlib import Path
s=Path(sys.argv[1]).read_text()
start=s.index('    if (device->cull02_local && spirv_code->meta.hash == CULL02_MAIN_HASH)\n    {')
Path(sys.argv[2]).write_text(s[start:s.index('\n    }',start)+6]+'\n')
PY
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror -O2 -I"$out" -Iupstream/libs/vkd3d \
        -Iupstream/khronos/Vulkan-Headers/include cull02/tests/prepare.c -o "$out/prepare"
    "$out/prepare" < "$CULL01_SPV" > "$out/stage.spv"
    cmp "$out/local32.spv" "$out/stage.spv"
    echo "PASS: captured shader through production PSO preparation and wave64 selector with API test doubles"
    LP_NUM_THREADS=${LP_NUM_THREADS:-4} bash cull02/tests/production_miter.sh upstream "$CULL01_SPV" "$out/local32.spv"
else
    echo "SKIP: private shader differential, CULL01_SPV not provided."
fi
if [[ -n "${UMAX01_DIR:-}" ]]; then
    VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation bash umax021/test.sh "$UMAX01_DIR" 2>&1 | tee "$out/pairs"
    test "$(grep -c 'PASS compute pair creation' "$out/pairs")" = 7
    if grep -Eq 'VUID-|Validation Error|SYNC-HAZARD|UNASSIGNED-' "$out/pairs"; then exit 1; fi
    if [[ -f upstream/build-native/libs/vkd3d-shader/libvkd3d-shader.a && -f "$UMAX01_DIR/07e43d096e42a457.txt" ]]; then
        bash wrap01/tests/translate/miter.sh . "$UMAX01_DIR" "$out/miter"
    else
        echo "SKIP: no native converter archive or private bindings for translation miter."
    fi
else
    echo "SKIP: seven private UMAX fixtures, UMAX01_DIR not provided."
fi
