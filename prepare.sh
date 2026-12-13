#!/usr/bin/env bash
# Unmodified VKD3D-Proton control (does not include the G0 observer).
set -euo pipefail
out=${1:?Usage: bash prepare.sh NEW_OUTPUT_DIRECTORY}
rev=91320c71a02fcd8852d427c73c8e7cd2351cdb14
mkdir -- "$out" # Fail rather than replacing a checkout.
git -C "$out" init
git -C "$out" remote add origin https://github.com/HansKristian-Work/vkd3d-proton.git
git -C "$out" fetch --depth 1 origin "$rev"
git -C "$out" checkout --detach "$rev"
git -C "$out" submodule update --init --recursive
[[ $(git -C "$out" rev-parse HEAD) == "$rev" ]]
git -C "$out" submodule status --recursive | awk 'substr($0,1,1)!=" "{bad=1} END{exit bad}'
