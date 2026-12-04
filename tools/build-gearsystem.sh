#!/usr/bin/env bash
# StereoStation - builds Gearsystem (the Master System / Game Gear / SG-1000 emulator by Ignacio Sanchez, GPL-3.0) and its own
# libretro core for the PS5 as one static archive, packed the way tools/build-ymir.sh packs Ymir.
# SPDX-License-Identifier: GPL-3.0-or-later
#
#   tools/build-gearsystem.sh   -> build/gearsystem-ps5/libgearsystem.a
#
# Sources:
#   GEARSYSTEM_SOURCE  a checkout of Gearsystem (default third_party/gearsystem), e.g.
#                      git clone https://github.com/drhelius/Gearsystem third_party/gearsystem
#                      Its libretro core (platforms/libretro) is built as its Makefile.common lists it, unchanged: its
#                      own SegaScope 3-D glasses support gives each eye's picture, side by side.
#
# The archive is self-contained: every object is linked into one relocatable object, every symbol but the libretro
# API is made local, and those are renamed sm_retro_*. Gearsystem's own miniz and the rest so stay out of the
# frontend's way (StereoStation also links Mesen, its NES emulator).
#
# GEARSYSTEM_COMPILER: a host clang instead of the PS5 one, to try the build and the packing on a PC.

set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
gg=${GEARSYSTEM_SOURCE:-$root/third_party/gearsystem}
out="$root/build/gearsystem-ps5"
[[ -z ${GEARSYSTEM_COMPILER:-} ]] || out="$root/build/gearsystem-host" # a PC build kept apart from the PS5 one
jobs=${BUILD_JOBS:-$(nproc 2>/dev/null || echo 4)}

[[ -f $gg/platforms/libretro/Makefile.common && -f $gg/src/GearsystemCore.cpp ]] || {
    echo "Gearsystem source missing in $gg: clone it there (git clone https://github.com/drhelius/Gearsystem third_party/gearsystem) or set GEARSYSTEM_SOURCE" >&2
    exit 2
}
core_dir="$gg/platforms/libretro"
deps_dir="$gg/platforms/shared/dependencies"
source_dir="$gg/src"

# The sources, as platforms/libretro/Makefile.common lists them ($(CORE_DIR), $(SOURCE_DIR), $(DEPS_DIR))
mapfile -t sources < <(sed -n 's/\\$//; s/^[A-Z_]*[ :]*=[ ]*//; s/^[ \t]*//; s/[ \t]*$//; /\.c\(pp\)\?$/p' "$core_dir/Makefile.common" |
    sed "s#\$(CORE_DIR)#$core_dir#; s#\$(SOURCE_DIR)#$source_dir#; s#\$(DEPS_DIR)#$deps_dir#" | awk 'NF')
(( ${#sources[@]} > 20 )) || { echo "couldn't read the source list from $core_dir/Makefile.common" >&2; exit 1; }
for s in "${sources[@]}"; do
    [[ -f $s ]] || { echo "Gearsystem's Makefile.common lists $s, which isn't there" >&2; exit 1; }
done

if [[ -z ${GEARSYSTEM_COMPILER:-} ]]; then
    sdk="${PS5_PAYLOAD_SDK:-$root/.deps/native/ps5-payload-sdk}"
    [[ -d $sdk ]] || bash "$root/tools/setup-native-dependencies.sh" >/dev/null
    export PS5_PAYLOAD_SDK=$sdk USE_CCACHE=0
    cc=(sh "$root/tooling/prospero-clang18")
else
    cc=("$GEARSYSTEM_COMPILER")
fi
llvm=$(dirname "$(command -v llvm-ar-18 || command -v llvm-ar)")
ar="$llvm/llvm-ar-18"; [[ -x $ar ]] || ar="$llvm/llvm-ar"
objcopy="$llvm/llvm-objcopy-18"; [[ -x $objcopy ]] || objcopy="$llvm/llvm-objcopy"
nm="$llvm/llvm-nm-18"; [[ -x $nm ]] || nm="$llvm/llvm-nm"
lld=$(command -v ld.lld-18 || command -v ld.lld)

# Gearsystem's libretro Makefile's flags (no disassembler or VGM recorder, no exceptions or RTTI), for the PS5's CPU.
version=$(git -C "$gg" describe --tags --always 2>/dev/null || echo unknown)
# the PS5's CPU (not on a PC: it may lack some of its instructions)
cpu=(-march=znver2 -mtune=znver2)
[[ -z ${GEARSYSTEM_COMPILER:-} ]] || cpu=()
common=("${cpu[@]}" -O3 -DNDEBUG -fPIC -ffunction-sections -fdata-sections
    -DGS_DISABLE_DISASSEMBLER -DGS_DISABLE_VGMRECORDER -D__LIBRETRO__
    "-DEMULATOR_BUILD=\"$version\""
    -I"$core_dir" -I"$source_dir" -I"$deps_dir/miniz" -I"$deps_dir/json")

mkdir -p "$out/obj"
stamp="$version $(printf '%s ' "${common[@]}" "${cc[@]}" | sha256sum | cut -c1-16)"
if [[ ! -f $out/obj/.stamp || $(cat "$out/obj/.stamp") != "$stamp" ]]; then
    rm -rf "$out/obj"
    mkdir -p "$out/obj"
    echo "$stamp" >"$out/obj/.stamp"
fi

echo "==> [gearsystem] building $version (${#sources[@]} files, $jobs jobs)"
compile() {
    local src=$1 obj=$2
    if [[ $src == *.cpp ]]; then
        "${cc[@]}" "${common[@]}" -std=c++11 -fno-exceptions -fno-rtti -c "$src" -o "$obj"
    else
        # the dependencies are built quietly, as Gearsystem's Makefile builds them (-w)
        "${cc[@]}" "${common[@]}" -std=gnu99 -w -c "$src" -o "$obj"
    fi
}
objects=()
pids=()
for src in "${sources[@]}"; do
    rel=${src#"$gg/"}
    obj="$out/obj/${rel//\//_}.o"
    objects+=("$obj")
    if [[ ! -f $obj || $src -nt $obj ]]; then
        compile "$src" "$obj" &
        pids+=($!)
        if (( ${#pids[@]} >= jobs )); then
            wait "${pids[0]}" || { echo "compiling Gearsystem failed" >&2; exit 1; }
            pids=("${pids[@]:1}")
        fi
    fi
done
for pid in "${pids[@]}"; do
    wait "$pid" || { echo "compiling Gearsystem failed" >&2; exit 1; }
done

echo "==> [gearsystem] isolating its symbols"
work="$out/isolate"
rm -rf "$work"
mkdir -p "$work"
"$lld" -r -o "$work/gearsystem.o" "${objects[@]}"
# The libretro API
"$nm" --defined-only --extern-only "$work/gearsystem.o" | awk '{print $NF}' | grep -E '^retro_' | sort -u >"$work/api.txt"
grep -q '^retro_run$' "$work/api.txt" || { echo "no retro_* symbols in Gearsystem's libretro core" >&2; exit 1; }
sed 's/.*/& sm_&/' "$work/api.txt" >"$work/rename.txt"
"$objcopy" --keep-global-symbols="$work/api.txt" "$work/gearsystem.o" "$work/gearsystem-local.o"
"$objcopy" --redefine-syms="$work/rename.txt" "$work/gearsystem-local.o" "$work/gearsystem-ps5.o"
rm -f "$out/libgearsystem.a"
"$ar" rcs "$out/libgearsystem.a" "$work/gearsystem-ps5.o"
echo "==> [gearsystem] $(grep -c '^retro_' "$work/api.txt") libretro functions as sm_retro_*"
echo "==> [gearsystem] $out/libgearsystem.a"
