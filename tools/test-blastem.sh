#!/usr/bin/env bash
# MegaStation - the PC test of the BlastEm core: builds the archive with the host's clang (as the PS5 build packs it,
# symbols renamed md_retro_*), then runs a game through it.
# SPDX-License-Identifier: GPL-3.0-or-later
#
#   tools/test-blastem.sh                          a generated cartridge that paints the screen red, checked
#   tools/test-blastem.sh game.md [frames]         a cartridge of yours
#   MD_BIOS=~/bios tools/test-blastem.sh game.chd  a Sega CD disc, with the folder holding bios_CD_U.bin (_E, _J)
#   tools/test-blastem.sh segavr                   the Sega VR headset: a generated cartridge that reads it as Nuclear
#                                                  Rush's driver does, each frame's eye checked
#   MD_SEGAVR=30:-10 tools/test-blastem.sh game.md the Sega VR headset in port 2, the head at yaw 30, pitch -10
#                                                  (MD_SEGAVR_SNAPS=300: the left and right eyes' frames every 300)
#   MD_SNAP_EVERY=300 MD_PRESS=900:3,1300:3 ...    a picture every 300 frames (frame-NNNNN.ppm, in build/blastem-test),
#                                                  Start held at frames 900 and 1300 (the BIOS's "Press START")
#
# It prints how fast the emulation ran on this PC: BlastEm's interpreters, as on the PS5, not its x86 recompilers.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
be=${BLASTEM_SOURCE:-$root/third_party/blastem}
out="$root/build/blastem-test"
mkdir -p "$out"
BLASTEM_COMPILER=${CC:-clang-18} bash "$root/tools/build-blastem.sh"
game=${1:-}
expect=""
if [[ $game == segavr ]]; then
    game="$out/segavr.md"
    expect=5EAF
    export MD_SEGAVR=${MD_SEGAVR:-123:-10}
    python3 "$root/tools/make-segavr-test-rom.py" "$game"
elif [[ -z $game ]]; then
    game="$out/red.md"
    expect=ff0000
    # A cartridge: the vectors, the header BlastEm reads, then at $200: the display on (register 1), the backdrop
    # colour 0 (register 7), colour 0 red in CRAM, and a loop.
    python3 - "$game" <<'PY'
import struct, sys
rom = bytearray(0x20000)
rom[0:8] = struct.pack(">II", 0x00FFFE00, 0x200)
rom[0x100:0x110] = b"SEGA MEGA DRIVE "
rom[0x120:0x130] = b"MEGASTATION TEST"
rom[0x1A0:0x1A8] = struct.pack(">II", 0, len(rom) - 1)
rom[0x1F0:0x1F3] = b"JUE"
code = bytes.fromhex(
    "33FC814400C00004"    # move.w #$8144,$C00004  display on
    "33FC870000C00004"    # move.w #$8700,$C00004  backdrop: palette 0, colour 0
    "23FCC000000000C00004"  # move.l #$C0000000,$C00004  CRAM write, address 0
    "33FC000E00C00000"    # move.w #$000E,$C00000  red
    "60FE")               # bra.s *
rom[0x200:0x200 + len(code)] = code
open(sys.argv[1], "wb").write(rom)
PY
fi
"${CC:-clang-18}" -O1 -I"$be" "$root/cores/blastem/test/blastem_core_test.c" "$root/build/blastem-host/libblastem.a" \
    -lm -lpthread -o "$out/blastem-core-test"
cd "$out" && ./blastem-core-test "$game" "${2:-600}" "${MD_BIOS:-}" "$expect" "$out/last-frame.ppm"
