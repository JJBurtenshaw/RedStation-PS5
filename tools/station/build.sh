#!/usr/bin/env bash
# Builds every Station app from this checkout, one after another, and lists their release zips at the end.
#
#   tools/station/build.sh              # StubStation, YmirStation, TurboStation, MegaStation, CycleStation, RedStation,
#                                         NaomiStation
#   tools/station/build.sh md snes      # only the systems named (stub, saturn, pce, md, snes, vb, naomi; stereo, not yet in the
#                                         default list)
#   RC=1 tools/station/build.sh md      # a release candidate: MegaStation X.Y.Z-rc1, to try on the console
#   BETA=1 tools/station/build.sh md    # a beta the same way: MegaStation X.Y.Z-beta1
#
# The settings of tools/station/build-one.sh apply (YMIR_SOURCE, BLASTEM_SOURCE and the rest).
# Then tools/station/release.sh publishes them on GitHub, and tools/station/backup-deps.sh keeps a copy of everything the
# build fetched from elsewhere (tools/station/restore-deps.sh puts it back, if one of those places is ever gone).
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(git -C "$here" rev-parse --show-toplevel)
systems=("$@")
[[ ${#systems[@]} -gt 0 ]] || systems=(stub saturn pce md snes vb naomi)
zips=()
for s in "${systems[@]}"; do
    printf '\n\033[1m######## %s ########\033[0m\n' "$s"
    SYSTEM=$s "$here/build-one.sh"
    profile=$root/src/profiles/$s.h
    app=$(sed -n 's/^#define SwanStationPS5_TITLE "\([A-Za-z0-9]*\)".*/\1/p' "$profile" | head -n 1)
    version=$(sed -n 's/^#define SwanStationPS5_VERSION "\([A-Za-z0-9._-]*\)".*/\1/p' "$profile" | head -n 1)
    [[ -z $version || -z ${RC:-} ]] || version+="-rc$RC" # a release candidate (RC=N)
    [[ -z $version || -z ${BETA:-} ]] || version+="-beta$BETA" # a beta (BETA=N)
    [[ -z $version || -z ${DEV:-} ]] || version+="-dev$DEV" # a development build (DEV=N)
    zips+=("$root/dist/$app-PS5-v$version.zip")
done
printf '\n\033[1mRelease zips:\033[0m\n'
ls -1 "${zips[@]}"
