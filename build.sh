#!/usr/bin/env bash
set -euo pipefail
src=$(cd -- "${1:?Usage: bash build.sh PREPARED_DIRECTORY}" && pwd)
cd "$src"
for abi in 64 32; do
    build="control-build-$abi"
    [[ ! -e "$build" ]] || { echo "Refusing to replace $build" >&2; exit 1; }
    meson setup "$build" --cross-file "build-win$abi.txt" --buildtype=release --strip -Denable_trace=false
    ninja -C "$build" -j "${JOBS:-8}" libs/d3d12/d3d12.dll libs/d3d12core/d3d12core.dll
done
