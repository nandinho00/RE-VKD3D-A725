#!/usr/bin/env bash
# The original synthetic GLSL fixture uses Device scope under the Vulkan
# memory model. The historical probe turns that feature off. Fix only the
# temporary *test device*, never the runtime, archived source or shaders.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
mkdir -p "$out/umax02"
ln -s "$PWD/upstream" "$out/upstream"
cp umax02/{test.sh,lower.c,replay.comp} "$out/umax02/"
sed 's/memory_model.vulkanMemoryModelDeviceScope = VK_FALSE;/if (!memory_model.vulkanMemoryModelDeviceScope) return EXIT_FAILURE;/' \
    umax02/run.c > "$out/umax02/run.c"
cd "$out"
export VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation
bash umax02/test.sh 2>&1 | tee validation.log
test "$(grep -c 'PASS replay' validation.log)" = 2
if grep -Eq 'VUID-|Validation Error|SYNC-HAZARD|UNASSIGNED-' validation.log; then exit 1; fi
