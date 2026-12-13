#!/usr/bin/env bash
# Reuse the unchanged CULL02 COM/Vulkan fixture with the new gate and markers.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
cp -r cull02/tests/route "$out/"
cd "$out/route"
sed -i 's/CULL02 wrapper build=10601/WRAP01 wrapper build=10701/g;s/CULL02 core build=10601/WRAP01 core build=10701/g' run.sh
sed -i '/^    run local8-recognized active-local /a\    grep -q "WRAP01 strict_meshlet=1 local8=1" "$results/local8-recognized.log"\n    VKD3D_RE9_STRICT_MESHLET=0 run local8-off active-local local8 1 1 8192 32 8\n    grep -q "WRAP01 strict_meshlet=0 local8=1" "$results/local8-off.log"' run.sh
cd - >/dev/null
export VKD3D_RE9_STRICT_MESHLET=1
bash "$out/route/setup.sh" upstream cull02
