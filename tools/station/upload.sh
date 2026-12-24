#!/usr/bin/env bash
# Uploads every Station app to the PS5 over FTP after tools/station/build.sh, each sending only the files that changed
# (tools/station/upload-one.sh); it stops at the first app that fails.
#
#   tools/station/upload.sh                 # StubStation, YmirStation, TurboStation, MegaStation, CycleStation
#   tools/station/upload.sh md snes         # only the systems named (saturn, pce, md, snes, stub)
#   tools/station/upload.sh --all           # every file of every app; --dry: list what would be sent
#
# The settings of upload-one.sh apply (PS5_HOST, PS5_PORT, PS5_USER, PS5_PASS).
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
systems=() flags=()
for arg in "$@"; do
    case $arg in
    --*) flags+=("$arg") ;;
    *) systems+=("$arg") ;;
    esac
done
[[ ${#systems[@]} -gt 0 ]] || systems=(stub saturn pce md snes vb naomi)
for s in "${systems[@]}"; do
    printf '\033[1m%s\033[0m: ' "$s"
    SYSTEM=$s "$here/upload-one.sh" "${flags[@]}"
done
