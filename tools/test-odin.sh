#!/usr/bin/env bash
# OdinStation - builds the Odin core for this PC (tools/build-odin.sh with the host's clang) and runs
# cores/odin/test/odin_smoke.c on a set: the core's loading, frames, sound and state size, before the PS5.
# SPDX-License-Identifier: GPL-3.0-or-later
#
#   tools/test-odin.sh                                  the checks that need no game (refusals)
#   tools/test-odin.sh <games folder> <set> [frames]    a game: e.g. ~/mame/roms radikalb 1800 (writes build/odin-pc/<set>.ppm)
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
out="$root/build/odin-pc"
ODIN_COMPILER=${ODIN_COMPILER:-clang++-18} ODIN_C_COMPILER=${ODIN_C_COMPILER:-clang-18} ODIN_OUT="$out" \
    bash "$root/tools/build-odin.sh"
include=${LIBRETRO_INCLUDE:-$root/third_party/swanstation/dep/libretro-common/include}
"${ODIN_C_COMPILER:-clang-18}" -O1 -I"$include" "$root/cores/odin/test/odin_smoke.c" "$out/libodin.a" \
    -lstdc++ -lm -pthread -o "$out/odin_smoke"
assets="$root/third_party/odin"   # odin-games.json
if [[ $# -ge 2 ]]; then
    "$out/odin_smoke" "$assets" "$1" "$2" "${3:-1800}" "$out/$2.ppm"
    exit
fi
empty=$(mktemp -d)
trap 'rm -rf "$empty"' EXIT
check() { # what the core must answer: its log line
    local set=$1 want=$2 log
    log=$("$out/odin_smoke" "$assets" "$empty" "$set" 2>&1 || true)
    grep -q -- "$want" <<<"$log" || { echo "FAIL $set: expected \"$want\", got:"; echo "$log"; exit 1; }
    echo "ok   $set: $want"
}
check nosuchgame "not in Odin's game list"
check airtrix "missing"
check atvtrack "missing"
check smashdrv "missing"
check rollext "missing"
check radikalb "missing"
check speedup "its files aren't all there"
echo "all checks passed"
