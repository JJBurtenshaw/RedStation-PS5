#!/usr/bin/env bash
# StereoStation - builds Mesen (the NES / Famicom emulator by Sour, GPL-3.0) and its own libretro core for the PS5 as
# one static archive, packed the way tools/build-gearsystem.sh packs Gearsystem.
# SPDX-License-Identifier: GPL-3.0-or-later
#
#   tools/build-mesen.sh   -> build/mesen-ps5/libmesen.a
#
# Sources:
#   MESEN_SOURCE  a checkout of Mesen (default third_party/mesen), e.g.
#                 git clone https://github.com/SourMesen/Mesen third_party/mesen
#                 Its libretro core (Libretro/) is built as Libretro/Makefile.common lists it, with StereoStation's
#                 changes (cores/mesen/patches: the Famicom 3D System's shutter, each frame's eye) made to a copy.
#
# The archive is self-contained: every object is linked into one relocatable object, every symbol but the libretro
# API (and StereoStation's retro_glasses_frame_eye) is made local, and those are renamed ns_retro_*.
#
# MESEN_COMPILER: a host clang++ instead of the PS5 one, to try the build and the packing on a PC.

set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
me=${MESEN_SOURCE:-$root/third_party/mesen}
out="$root/build/mesen-ps5"
[[ -z ${MESEN_COMPILER:-} ]] || out="$root/build/mesen-host" # a PC build kept apart from the PS5 one
jobs=${BUILD_JOBS:-$(nproc 2>/dev/null || echo 4)}

[[ -f $me/Libretro/Makefile.common && -f $me/Core/Console.cpp ]] || {
    echo "Mesen source missing in $me: clone it there (git clone https://github.com/SourMesen/Mesen third_party/mesen) or set MESEN_SOURCE" >&2
    exit 2
}
version=$(git -C "$me" describe --tags --always 2>/dev/null || echo unknown)

# A copy of the source with StereoStation's changes (only the files they change are copied again when they change)
src="$out/src"
patches=()
[[ -d $root/cores/mesen/patches ]] && patches=("$root"/cores/mesen/patches/*.patch)
patch_sum=$(cat "${patches[@]}" /dev/null | sha256sum | cut -c1-16)
if [[ ! -f $src/.copied || $(cat "$src/.copied") != "$version $patch_sum" ]]; then
    rm -rf "$src"
    mkdir -p "$src"
    (cd "$me" && tar --exclude=.git --exclude='*.o' --exclude='*.a' -cf - Core Libretro SevenZip Utilities Lua) | tar -xf - -C "$src"
    for p in "${patches[@]}"; do
        patch -s -p1 -d "$src" <"$p" || { echo "$(basename "$p") doesn't apply to this Mesen ($version)" >&2; exit 1; }
    done
    echo "$version $patch_sum" >"$src/.copied"
fi

lr="$src/Libretro"
mapfile -t sources < <(sed -n 's/\\$//; s/^[A-Z_]*[ :]*=[ ]*//; s/^[ \t]*//; s/[ \t]*$//; /\.c\(pp\)\?$/p' "$lr/Makefile.common" |
    sed "s#\$(LIBRETRO_DIR)#$lr#; s#\$(SEVENZIP_DIR)#$src/SevenZip#; s#\$(CORE_DIR)#$src/Core#; s#\$(UTIL_DIR)#$src/Utilities#; s#\$(LUA_DIR)#$src/Lua#" | awk 'NF')
(( ${#sources[@]} > 100 )) || { echo "couldn't read the source list from $lr/Makefile.common" >&2; exit 1; }
for s in "${sources[@]}"; do
    [[ -f $s ]] || { echo "Mesen's Makefile.common lists $s, which isn't there" >&2; exit 1; }
done

if [[ -z ${MESEN_COMPILER:-} ]]; then
    sdk="${PS5_PAYLOAD_SDK:-$root/.deps/native/ps5-payload-sdk}"
    [[ -d $sdk ]] || bash "$root/tools/setup-native-dependencies.sh" >/dev/null
    export PS5_PAYLOAD_SDK=$sdk USE_CCACHE=0
    cc=(sh "$root/tooling/prospero-clang18")
else
    cc=("$MESEN_COMPILER")
fi
llvm=$(dirname "$(command -v llvm-ar-18 || command -v llvm-ar)")
ar="$llvm/llvm-ar-18"; [[ -x $ar ]] || ar="$llvm/llvm-ar"
objcopy="$llvm/llvm-objcopy-18"; [[ -x $objcopy ]] || objcopy="$llvm/llvm-objcopy"
nm="$llvm/llvm-nm-18"; [[ -x $nm ]] || nm="$llvm/llvm-nm"
lld=$(command -v ld.lld-18 || command -v ld.lld)

# Its libretro Makefile's flags (-DLIBRETRO, C++14; Mesen uses exceptions and RTTI, which the PS5's clang turns off by
# default, as bsnes does: tools/build-bsnes.sh), for the PS5's CPU.
# the PS5's CPU (not on a PC: it may lack some of its instructions)
cpu=(-march=znver2 -mtune=znver2)
[[ -z ${MESEN_COMPILER:-} ]] || cpu=()
common=("${cpu[@]}" -O3 -DNDEBUG -DLIBRETRO -fPIC -ffunction-sections -fdata-sections -w)
mkdir -p "$out/obj"
stamp="$version $patch_sum $(printf '%s ' "${common[@]}" "${cc[@]}" | sha256sum | cut -c1-16)"
if [[ ! -f $out/obj/.stamp || $(cat "$out/obj/.stamp") != "$stamp" ]]; then
    rm -rf "$out/obj"
    mkdir -p "$out/obj"
    echo "$stamp" >"$out/obj/.stamp"
fi

echo "==> [mesen] building $version (${#sources[@]} files, $jobs jobs)"
compile() {
    local s=$1 obj=$2
    if [[ $s == *.cpp ]]; then
        "${cc[@]}" -x c++ "${common[@]}" -std=c++14 -fexceptions -frtti -c "$s" -o "$obj"
    else
        "${cc[@]}" -x c "${common[@]}" -std=gnu99 -c "$s" -o "$obj"
    fi
}
objects=()
pids=()
for s in "${sources[@]}"; do
    rel=${s#"$src/"}
    obj="$out/obj/${rel//\//_}.o"
    objects+=("$obj")
    if [[ ! -f $obj || $s -nt $obj ]]; then
        compile "$s" "$obj" &
        pids+=($!)
        if (( ${#pids[@]} >= jobs )); then
            wait "${pids[0]}" || { echo "compiling Mesen failed" >&2; exit 1; }
            pids=("${pids[@]:1}")
        fi
    fi
done
for pid in "${pids[@]}"; do
    wait "$pid" || { echo "compiling Mesen failed" >&2; exit 1; }
done

echo "==> [mesen] isolating its symbols"
work="$out/isolate"
rm -rf "$work"
mkdir -p "$work"
"$lld" -r -o "$work/mesen.o" "${objects[@]}"
"$nm" --defined-only --extern-only "$work/mesen.o" | awk '{print $NF}' | grep -E '^retro_' | sort -u >"$work/api.txt"
grep -q '^retro_run$' "$work/api.txt" || { echo "no retro_* symbols in Mesen's libretro core" >&2; exit 1; }
grep -q '^retro_glasses_frame_eye$' "$work/api.txt" || { echo "Mesen's archive has no retro_glasses_frame_eye: the patches?" >&2; exit 1; }
sed 's/.*/& ns_&/' "$work/api.txt" >"$work/rename.txt"
"$objcopy" --keep-global-symbols="$work/api.txt" "$work/mesen.o" "$work/mesen-local.o"
"$objcopy" --redefine-syms="$work/rename.txt" "$work/mesen-local.o" "$work/mesen-ps5.o"
rm -f "$out/libmesen.a"
"$ar" rcs "$out/libmesen.a" "$work/mesen-ps5.o"
echo "==> [mesen] $(grep -c '^retro_' "$work/api.txt") libretro functions as ns_retro_*"
echo "==> [mesen] $out/libmesen.a"
