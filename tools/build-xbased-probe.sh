#!/usr/bin/env bash
# xbased-probe (cores/xbased/probe/xbased_probe.c): what xbased's guest memory needs of the PS5, a payload for the
# console's ELF loader (port 9021): dist/xbased-probe.elf. docs/CHIHIRO.md, step 1.
#   bash tools/build-xbased-probe.sh && nc -q 1 <PS5 IP> 9021 < dist/xbased-probe.elf
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
sdk="${PS5_PAYLOAD_SDK:-$root/.deps/native/ps5-payload-sdk}"
[[ -x $sdk/bin/prospero-clang ]] || bash "$root/tools/setup-native-dependencies.sh" >/dev/null
[[ -f $sdk/target/lib/libps5platform.a ]] || bash "$root/tools/fetch-radv.sh" # (the SDK's platform layer comes with it)
mkdir -p "$root/dist"
"$sdk/bin/prospero-clang" -std=gnu11 -O2 -Wall -Wextra -o "$root/dist/xbased-probe.elf" \
    "$root/cores/xbased/probe/xbased_probe.c" -L"$sdk/target/lib" -lps5platform
ls -l "$root/dist/xbased-probe.elf"
