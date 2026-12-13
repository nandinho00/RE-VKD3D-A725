#!/usr/bin/env bash
# Use prepare.sh first. Does not alter any tracked file or build a local observer.
set -euo pipefail
src=$(cd -- "${1:?Usage: bash build-reference.sh PREPARED_DIRECTORY}" && pwd)
cd "$src"
[[ "$(git rev-parse HEAD)" == 91320c71a02fcd8852d427c73c8e7cd2351cdb14 ]]
[[ -z "$(git status --porcelain)" ]]
git submodule status --recursive | awk 'substr($0,1,1)!=" "{bad=1} END{exit bad}'
git submodule foreach --recursive --quiet 'test -z "$(git status --porcelain)"'
for abi in 64 32; do
    build="reference-build-$abi"
    [[ ! -e "$build" ]] || { echo "Refusing to replace $build" >&2; exit 1; }
    meson setup "$build" --cross-file "build-win$abi.txt" --buildtype=release --strip -Denable_trace=true
    ninja -C "$build" -j "${JOBS:-8}" libs/d3d12/d3d12.dll libs/d3d12core/d3d12core.dll
done
