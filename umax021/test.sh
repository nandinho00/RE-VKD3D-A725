#!/bin/bash
# Run from repo root with original UMAX01 directory. No real game dispatch.
set -eu
tmp=$(mktemp -d)
echo "Output $tmp"
cc -Iupstream/libs/vkd3d umax02/lower.c -o "$tmp/lower"
cc -Iupstream/khronos/Vulkan-Headers/include umax021/physical.c -l:libvulkan.so.1 -o "$tmp/physical"
for h in 07e43d096e42a457 2da56519650e5bc6 714a4b300eafeae8 0ba12036091e60e2 1cdc3417fdb87b17 75815e8c51168802 86b7ac3c3ba8ff47 a6abd6924b9550dc; do
    echo "$h"
    s=c
    if [ "$h" = a6abd6924b9550dc ]; then s=p; fi
    spirv-val --target-env vulkan1.3 "$1/$h.spv"
    for m in h l; do
        "$tmp/lower" "$m" "$s" <"$1/$h.spv" >"$tmp/$h.$m"
        spirv-val --target-env vulkan1.3 "$tmp/$h.$m"
        if spirv-dis "$tmp/$h.$m" |grep -q 'OpCapability Int64Atomics'; then exit 1; fi
    done
    if [ "$s" = c ]; then "$tmp/physical" "$tmp/$h.h" "$tmp/$h.l"; fi
done
