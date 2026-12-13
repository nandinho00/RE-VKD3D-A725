#!/usr/bin/env bash
# Translated Windows builds are not a prerequisite for the CPU Vulkan probes.
set -euo pipefail
cd "$(dirname "$0")/../.."
python3 cull011/tests/smoke.py
python3 cull01/tests/check_recorder.py upstream
python3 -B -m unittest discover -s cull01/tests
bash cull01/tests/check_vulkan.sh .
if [[ -n "${CULL01_SPV:-}" ]]; then
    bash cull01/tests/b677.sh "$CULL01_SPV"
fi
if [[ -n "${UMAX01_DIR:-}" ]]; then
    out=$(mktemp -d)
    trap 'rm -rf "$out"' EXIT
    VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation bash umax021/test.sh "$UMAX01_DIR" 2>&1 | tee "$out/pairs"
    test "$(grep -c 'PASS compute pair creation' "$out/pairs")" = 7
    if grep -Eq 'VUID-|Validation Error|SYNC-HAZARD|UNASSIGNED-' "$out/pairs"; then exit 1; fi
fi
