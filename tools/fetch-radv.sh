#!/usr/bin/env bash
# SwanStationPS5 v2 - fetches the RADV Vulkan driver build (made by the "Build RADV"
# workflow, .github/workflows/radv.yml) and installs it for tools/build.sh:
#   .deps/native/radv-release/                 the driver archive and Vulkan headers
#   .deps/native/ps5-payload-sdk/target/...    + the SDK fork's platform layer
# Needs gh (GH_TOKEN in CI) because the repository may be private.
# SPDX-License-Identifier: GPL-3.0-or-later

set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
tag=${RADV_RELEASE_TAG:-deps-radv-7b59ef27}
native="$root/.deps/native"
sdk="$native/ps5-payload-sdk"

if [[ -f $native/radv-release/.tag && $(cat "$native/radv-release/.tag") == "$tag" &&
      -f $sdk/target/lib/libps5platform.a ]]; then
    exit 0
fi
[[ -d $sdk/target/lib ]] || bash "$root/tools/setup-native-dependencies.sh" >/dev/null

# the two archives are kept in .deps/native/radv-download/<tag>/ once downloaded (tools/station/backup-deps.sh keeps a
# copy of them in a private repository): from there, else from SwanStationPS5's release they were
# built in, else from that copy (the "deps" release of DEPS_REPO, for whoever can reach it)
work="$native/radv-download/$tag"
mkdir -p "$work"
if [[ ! -f $work/radv-release.tar.zst || ! -f $work/ps5-payload-sdk.tar.zst ]]; then
    echo "==> [vulkan] downloading $tag"
    rm -f "$work"/*.tar.zst
    own=${DEPS_REPO:-JJBurtenshaw/Station-deps}
    if ! gh release download "$tag" -R "${GITHUB_REPOSITORY:-darkxex/SwanStationPS5}" -p '*.tar.zst' -D "$work" 2>/dev/null; then
        rm -f "$work"/*.tar.zst
        echo "==> [vulkan] SwanStationPS5's release can't be downloaded: $own's copy"
        # gh's own message is kept, so a token that can't read the copy (a CI secret DEPS_TOKEN missing, or without
        # read access to its contents) says so instead of failing in silence
        own_err=$(mktemp)
        own_tag=$(gh release download deps -R "$own" -p radv-tag.txt -O - 2>"$own_err" || true)
        if [[ $own_tag != "$tag" ]]; then
            echo "==> [vulkan] $own's copy: ${own_tag:+tag $own_tag, not $tag; }$(head -c 400 "$own_err")" >&2
            rm -f "$own_err"
            echo "==> [vulkan] no copy of $tag to be had" >&2
            exit 1
        fi
        rm -f "$own_err"
        gh release download deps -R "$own" -p radv-release.tar.zst -p ps5-payload-sdk.tar.zst -D "$work" ||
            { echo "==> [vulkan] no copy of $tag to be had" >&2; exit 1; }
    fi
fi

rm -rf "$native/radv-release"
tar --zstd -xf "$work/radv-release.tar.zst" -C "$native"
echo "$tag" > "$native/radv-release/.tag"

# Only the platform layer is taken from the fork's SDK: the rest is the same
# v0.42 release tools/setup-native-dependencies.sh installed.
platform=$(mktemp -d)
trap 'rm -rf "$platform"' EXIT
tar --zstd -xf "$work/ps5-payload-sdk.tar.zst" -C "$platform" \
    ps5-payload-sdk/target/lib/libps5platform.a ps5-payload-sdk/target/include/ps5platform
cp "$platform/ps5-payload-sdk/target/lib/libps5platform.a" "$sdk/target/lib/"
rm -rf "$sdk/target/include/ps5platform"
cp -r "$platform/ps5-payload-sdk/target/include/ps5platform" "$sdk/target/include/"
echo "==> [vulkan] RADV and the platform layer are in $native"
