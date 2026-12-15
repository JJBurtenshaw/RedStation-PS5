#!/usr/bin/env bash
# Station app - builds the disc daemon payload: dist/<App>-DiscDaemon.elf (StubStation-DiscDaemon.elf...), for the
# app make builds (SYSTEM=..., whose STATION_SYSTEM_* the Makefile passes in STATION_DEFINITIONS): it starts that app's
# title ID and uses its data folder. Send it once to the console's ELF loader (port 9021) and leave it running; see
# payload/discd.c.
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
sdk="${PS5_PAYLOAD_SDK:-$root/.deps/native/ps5-payload-sdk}"
[[ -x $sdk/bin/prospero-clang ]] || bash "$root/tools/setup-native-dependencies.sh" >/dev/null
system="${SYSTEM:-stub}"
name=$(sed -n 's/^#define SwanStationPS5_NAME "\([^"]*\)".*/\1/p' "$root/src/profiles/$system.h")
[[ -n $name ]] || { echo "no SwanStationPS5_NAME in src/profiles/$system.h" >&2; exit 1; }
defines=()
for d in ${STATION_DEFINITIONS:-}; do defines+=("-D$d"); done
out="$root/dist"
mkdir -p "$out"
rm -f "$out"/*-DiscDaemon.elf
"$sdk/bin/prospero-clang" -std=gnu11 -O2 -Wall -Wextra -DSwanStationPS5_PAYLOAD=1 ${defines[@]+"${defines[@]}"} \
    -I"$root/payload/shim" -I"$root/src" \
    -o "$out/$name-DiscDaemon.elf" \
    "$root/payload/discd.c" "$root/payload/stubs.c" \
    "$root/src/discimport.c" "$root/src/cdscsi.c" "$root/src/disc.c" "$root/src/util.c" \
    -L"$sdk/target/lib" 2>&1
ls -l "$out/$name-DiscDaemon.elf"
