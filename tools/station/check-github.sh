#!/usr/bin/env bash
# Checks every Station app's repository on GitHub after tools/station/release.sh, the way a homebrew store sees it:
# public or private, the latest release, its zip, and the top-level sce_sys/param.json and icon (the app's own, not
# another app's). Reads only; changes nothing.
#
#   tools/station/check-github.sh              # StubStation, YmirStation, TurboStation, MegaStation, CycleStation
#   tools/station/check-github.sh md snes      # only the systems named
#
# Each line ends OK, or with what is wrong; the exit status is 1 when anything is.
# Needs: gh, signed in (gh auth login).
set -euo pipefail

YS_DIR=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
systems=("$@")
[[ ${#systems[@]} -gt 0 ]] || systems=(stub saturn pce md snes vb naomi)
command -v gh >/dev/null || { echo "gh is missing: sudo apt install gh, then gh auth login" >&2; exit 1; }
SRC=$(git -C "$YS_DIR" branch --show-current)

bad=0
for s in "${systems[@]}"; do
    profile=$(git -C "$YS_DIR" show "$SRC:src/profiles/$s.h" 2>/dev/null) || { echo "$s: no src/profiles/$s.h"; bad=1; continue; }
    field() { sed -n "s/^#define $1 \"\\([A-Za-z0-9._-]*\\)\".*/\\1/p" <<<"$profile" | head -n 1; }
    app=$(field SwanStationPS5_TITLE) version=$(field SwanStationPS5_VERSION) title_id=$(field SwanStationPS5_TITLE_ID)
    repo=JJBurtenshaw/$app-PS5
    problems=()

    visibility=$(gh api "repos/$repo" --jq .visibility 2>/dev/null) || { printf '%-13s no repository %s\n' "$app" "$repo"; bad=1; continue; }
    latest=$(gh api "repos/$repo/releases/latest" --jq .tag_name 2>/dev/null || echo none)
    [[ $latest == "v$version" ]] || problems+=("latest release $latest, not v$version")
    zip=$(gh api "repos/$repo/releases/latest" --jq "[.assets[].name] | map(select(. == \"$app-PS5-v$version.zip\")) | length" 2>/dev/null || echo 0)
    [[ $zip == 1 ]] || problems+=("no $app-PS5-v$version.zip on the latest release")
    param=$(gh api "repos/$repo/contents/sce_sys/param.json" --jq .content 2>/dev/null | base64 -d 2>/dev/null |
        python3 -c 'import json,sys; d=json.load(sys.stdin); print(d["titleId"], d["localizedParameters"]["en-US"]["titleName"])' 2>/dev/null || echo "?")
    [[ $param == "$title_id $app" ]] || problems+=("top-level sce_sys/param.json is \"$param\", not \"$title_id $app\"")
    folder=systems/$s/sce_sys/icon0.png
    top=$(gh api "repos/$repo/contents/sce_sys/icon0.png" --jq .sha 2>/dev/null || echo none)
    own=$(gh api "repos/$repo/contents/$folder" --jq .sha 2>/dev/null || echo other)
    [[ $top == "$own" ]] || problems+=("top-level icon isn't $folder")

    if ((${#problems[@]} == 0)); then
        printf '%-13s %-8s %-8s %s  OK\n' "$app" "$visibility" "$latest" "$title_id"
    else
        printf '%-13s %-8s %-8s %s  %s\n' "$app" "$visibility" "$latest" "$title_id" "$(IFS=';'; echo "${problems[*]}")"
        bad=1
    fi
done
exit $bad
