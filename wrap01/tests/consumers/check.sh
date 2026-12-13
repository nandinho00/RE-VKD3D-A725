#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Usage: check.sh [directory containing vulkan/vulkan.h]
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
inc=()
if (($#)); then inc=(-I"$1"); fi
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror "${inc[@]}" "$here/consumer.c" -l:libvulkan.so.1 -o "$out/test"
glslangValidator -V --target-env vulkan1.2 "$here/consumer.comp" -o "$out/consumer.spv"
spirv-val --target-env vulkan1.2 "$out/consumer.spv"
timeout 20s "$out/test" "$out/consumer.spv" 2>&1 | tee "$out/test.log"
! grep -Eiq 'VUID-|Validation Error|SYNC-HAZARD|UNASSIGNED-' "$out/test.log"
