#!/usr/bin/env bash
# Optional: Meson native toolchain (including widl), CPU Vulkan, Khronos layer.
set -euo pipefail
cd "$(dirname "$0")/../../upstream"
if [[ ! -e build-native/build.ninja ]]; then
  meson setup build-native --buildtype release -Denable_trace=true -Denable_tests=true -Denable_extras=false
fi
ninja -C build-native -j "${JOBS:-4}" tests/d3d12
export VKD3D_DEBUG=err VKD3D_SHADER_CACHE_PATH=0 VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation
unset VKD3D_TEST_FILTER VKD3D_TEST_EXCLUDE
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
for name in gpu_virtual_address index_buffer_edge_case_stream_output execute_indirect execute_indirect_state \
    execute_indirect_state_vbo_offsets execute_indirect_multi_dispatch \
    execute_indirect_multi_dispatch_root_constants execute_indirect_multi_dispatch_root_descriptors \
    execute_indirect_state_predication; do
    VKD3D_TEST_MATCH="test_$name" timeout 360s build-native/tests/d3d12 2>&1 | tee "$out/log"
    grep -Eq '[1-9][0-9]* tests executed \(0 failures' "$out/log"
    if grep -Eq 'VUID-|Validation Error|SYNC-HAZARD|VK_ERROR_DEVICE_LOST' "$out/log"; then exit 1; fi
done
