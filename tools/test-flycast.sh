#!/usr/bin/env bash
# NaomiStation - the PC test of the Flycast core: builds the archive with the host's clang (as the PS5 build packs
# it, symbols renamed fc_retro_*), then boots a Naomi game through it, rendered by Vulkan, and writes pictures of it.
# SPDX-License-Identifier: GPL-3.0-or-later
#
#   tools/test-flycast.sh <game.zip> <BIOS folder> [frames] [picture every N frames]
#
# The BIOS folder holds naomi.zip (naomi2.zip, awbios.zip for those systems), as the app's does; a GD-ROM game's
# CHD sits in a folder named as its zip, beside it (ikaruga.zip, ikaruga/gdl-0010.chd), as MAME has it.
# The pictures (frame-<n>.ppm) and the core's files go to build/flycast-test/. Needs a Vulkan driver: on a PC without
# a GPU, Mesa's lavapipe (apt install mesa-vulkan-drivers). FLYCAST_VERBOSE=1 shows the core's whole log.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
fc=${FLYCAST_SOURCE:-$root/third_party/flycast}
out="$root/build/flycast-test"
(( $# >= 2 )) || { sed -n '5,12p' "$0" | sed 's/^# \{0,1\}//' >&2; exit 2; }
game=$(realpath "$1")
bios=$(realpath "$2")
mkdir -p "$out/system"
FLYCAST_COMPILER=${CC:-clang-18} bash "$root/tools/build-flycast.sh"
# The core looks for the BIOS in <system>/dc/
rm -rf "$out/system/dc"
ln -s "$bios" "$out/system/dc"
"${CC:-clang-18}" -O1 -Wall -I"$fc/core/deps/libretro-common/include" -I"$fc/core/deps/Vulkan-Headers/include" \
    "$root/cores/flycast/test/flycast_core_test.c" "$root/build/flycast-pc/libflycast.a" \
    -lstdc++ -lm -lpthread -ldl -lrt -l:libvulkan.so.1 -o "$out/flycast-core-test"
cd "$out" && rm -f frame-*.ppm && ./flycast-core-test "$game" "$out/system" "${3:-1800}" "${4:-600}"
