#!/usr/bin/env bash
# Use setup.sh to build in a temporary directory with the native toolchain and Lavapipe.
# run.sh src cull01|cull011|cull02
set -euo pipefail
d=$(dirname "$(realpath "$0")")
src=$(realpath "$1"); version="$2"
[[ -e "$src/.cull-route-disposable" ]] || exit 2
results="${3:-$d/results-$version}"
mkdir -p "$results"
results=$(realpath "$results")
cd "$src/build-native/tests"
ln -f d3d12 re9.exe
[[ d3d12 -ef re9.exe ]] || exit 2
export VKD3D_RE9_UMAX02=1 VKD3D_DEBUG=err VKD3D_SHADER_CACHE_PATH=0 VKD3D_TEST_MATCH=test_cull_route_native
export VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation
run() {
    local name=$1 mode=$2 batch=$3 skip1=$4 skip2=$5 expected=$6 n=$7 width=$8
    (
        unset VKD3D_RE9_CULL01_BATCH
        if [ "$batch" != unset ]; then export VKD3D_RE9_CULL01_BATCH="$batch"; fi
        export VKD3D_RE9_SKIP_SUSPECT="$skip1" VKD3D_RE9_SKIP_SUSPECT2="$skip2"
        export CULL_ROUTE_MODE="$mode" CULL_ROUTE_EXPECT="$expected"
        timeout 40s ./re9.exe > "$results/$name.log" 2>&1
        python3 "$d/verify.py" "$results/$name.log" "$n" "$width" "$expected"
        if [ "$version" = cull011 ]; then
            grep -q 'CULL01\.1 wrapper build=.* core_location=native\.' "$results/$name.log"
            grep -q 'CULL01\.1 core build=' "$results/$name.log"
        elif [ "$version" = cull02 ]; then
            grep -q 'CULL02 wrapper build=10601.* core_location=native\.' "$results/$name.log"
            grep -q 'CULL02 core build=10601' "$results/$name.log"
        fi
    )
}
if [ "$version" = cull02 ]; then
    run local8-recognized active-local local8 1 1 8192 32 8
    run local8-recognized-cached active-local-cached local8 1 1 8192 32 8
    run local8-unrecognized-cached active-cached local8 1 1 0 0 0
    run local8-unrecognized active local8 1 1 0 0 0
    run local8-shadow shadow-local local8 1 1 0 0 0
    run local8-indirect indirect-local local8 1 1 0 0 0
    run local8-shadow-indirect shadow-indirect-local local8 1 1 0 0 0
    run local8-predicated predicated-local local8 1 1 0 0 0
    run local8-wrong-shape wrongshape-local local8 1 1 0 0 0
    run local8-missing-main active-local local8 1 0 0 0 0
    run local8-missing-shadow active-local local8 0 1 0 0 0
    run local8-malformed active-local local8junk 1 1 0 0 0
    run original original 0 1 0 8192 0 0
    exit
fi
run original original 0 1 0 8192 0 0
run numeric-active active 8 1 0 8192 32 8
run numeric-one active 1 1 0 8192 256 1
run numeric-veto active 8 1 1 0 0 0
run wrong-shape wrongshape 8 1 0 0 0 0
run shadow shadow 8 1 0 0 0 0
run predicated predicated 8 1 0 0 0 0
run indirect-original indirect-original 0 1 0 8192 0 0
if [ "$version" = cull011 ]; then
    run guard8-active active guard8 1 1 8192 32 8
    run guard8-invalid-main active guard8 1 0 0 0 0
    run guard8-invalid-shadow active guard8 0 1 0 0 0
    run guard8-wrong-shape wrongshape guard8 1 1 0 0 0
    run guard8-shadow shadow guard8 1 1 0 0 0
    run guard8-indirect indirect guard8 1 1 0 0 0
    run guard8-shadow-indirect shadow-indirect guard8 1 1 0 0 0
    grep -q 'CULL01\.1 rejected ExecuteIndirect hash=b677d48c0873c782 template=0' "$results/guard8-indirect.log"
    grep -q 'CULL01\.1 rejected ExecuteIndirect hash=d4a17001fc5d0f80 template=0' "$results/guard8-shadow-indirect.log"
    run guard8-predicated predicated guard8 1 1 0 0 0
    run default-active active unset 1 0 8192 32 8
    run default-veto active unset 1 1 0 0 0
    run malformed active 8junk 1 0 0 0 0
    run empty active "" 1 0 0 0 0
else
    # This is the historical bug: old CULL01 allowed indirect main work in active mode.
    run indirect-regression indirect 8 1 0 8192 0 0
    echo 'CULL01 regression reproduced: unguarded indirect b677 produced 8192 atomic increments.'
fi
