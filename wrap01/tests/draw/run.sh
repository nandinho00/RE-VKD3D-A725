#!/usr/bin/env bash
set -euo pipefail
base=$(dirname "$(realpath "$0")")
src=$(realpath "$1")
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
work="$out/src"
mkdir -p "$work"
(cd "$src"; tar --exclude='./.git' --exclude='./build-*' --exclude='*/.git' -cf - .) | tar -xf - -C "$work"
cd "$work"
echo >> tests/d3d12_command.c
cat "$base/consumer_test.c" >> tests/d3d12_command.c
printf '\ndecl_test(test_cull_consumers_native);\n' >> tests/d3d12_tests.h
if [[ ! -e build-native/build.ninja ]]; then
    meson setup build-native --buildtype release -Denable_trace=true -Denable_tests=true -Denable_extras=false >"$out/setup.log" 2>&1
fi
ninja -C build-native -j "${JOBS:-8}" tests/d3d12 >"$out/build.log" 2>&1
export VKD3D_DEBUG=err VKD3D_SHADER_CACHE_PATH=0 VKD3D_TEST_MATCH=test_cull_consumers_native VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation
export VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT
for mode in legacy enhanced; do
    (
        unset CULL_ENHANCED_CONSUMERS
        [[ "$mode" == legacy ]] || export CULL_ENHANCED_CONSUMERS=1
        timeout 60s build-native/tests/d3d12 2>&1 | tee "$out/$mode.log"
        grep -Eq '[1-9][0-9]* tests executed \(0 failures' "$out/$mode.log"
        if grep -E 'VUID-|Validation Error|SYNC-HAZARD|VK_ERROR_DEVICE_LOST' "$out/$mode.log"; then exit 1; fi
    )
done
