#!/usr/bin/env bash
# setup.sh /absolute/or/relative/upstream/path cull01|cull011|cull02
set -euo pipefail
d=$(dirname "$(realpath "$0")")
src=$(realpath "$1"); version="${2:-cull011}"
[[ "$version" == cull011 || "$version" == cull01 || "$version" == cull02 ]] || exit 2
tmp=$(mktemp -d "${TMPDIR:-/tmp}/cull-route.XXXXXXXX")
work="$tmp/src"
mkdir "$work"
touch "$work/.cull-route-disposable"
echo "CULL route results/build workspace: $tmp"
(cd "$src"; tar --exclude='./.git' --exclude='./build-*' --exclude='*/.git' -cf - .) | tar -xf - -C "$work"
cd "$work"
python3 "$d/instrument.py" "$work"
if [ ! -e build-native/build.ninja ]; then
    meson setup build-native --buildtype release -Denable_trace=true -Denable_tests=true -Denable_extras=false > "$tmp/setup-$version.log" 2>&1
fi
ninja -C build-native -j "${JOBS:-8}" tests/d3d12 > "$tmp/compiler-$version.log" 2>&1
bash "$d/run.sh" "$work" "$version" "$tmp/results"
