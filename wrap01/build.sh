#!/usr/bin/env bash
# Run from a clean checkout (does not overwrite any published WCP).
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e upstream || { echo 'Refusing to overwrite upstream; use a fresh checkout.' >&2; exit 1; }
sha256sum -c umax021/SHA256SUMS
sha256sum -c cull01/SHA256SUMS
sha256sum -c cull011/SHA256SUMS
sha256sum -c cull02/SHA256SUMS
sha256sum -c wrap01/SHA256SUMS
git init -q upstream
(
  cd upstream
  git remote add origin https://github.com/HansKristian-Work/vkd3d-proton.git
  git fetch --depth=1 origin 91320c71a02fcd8852d427c73c8e7cd2351cdb14
  git checkout --detach FETCH_HEAD
  git submodule update --init --recursive --depth 1 --jobs 4
  git apply ../umax021/full-from-91320c71.patch
  git apply ../cull01/CULL01.patch
  git apply ../cull011/CULL01.1.patch
  git apply ../cull02/CULL02.patch
  git apply ../wrap01/WRAP01.patch
  git add -N include/private/vkd3d_gs01.h libs/vkd3d/{cull02,nx02,umax02,umax02_targets}.h
  git diff --check
  for arch in 64 32; do
      meson setup "build-$arch" --cross-file "build-win$arch.txt" --buildtype release \
          -Denable_trace=true -Denable_tests=false -Denable_extras=false
      ninja -C "build-$arch" -j "${JOBS:-4}"
  done
)
bash wrap01/tests/run.sh
python3 wrap01/package.py --out upstream/build-wrap01
