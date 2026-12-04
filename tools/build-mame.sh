#!/usr/bin/env bash
# StereoStation - builds a subset of MAME (the arcade emulator, GPL-2.0-or-later as a whole, most of its files BSD-3-Clause:
# see its COPYING) and its libretro core for the PS5 as one static archive, packed the way tools/build-mesen.sh packs
# Mesen. The subset is the arcade's four stereoscopic games' drivers and what they use:
#   SubRoc-3D (Sega, 1982)            src/mame/sega/turbo.cpp
#   3-D Thunder Ceptor II (Namco)     src/mame/namco/tceptor.cpp
#   Continental Circus (Taito, 1987)  src/mame/taito/taito_z.cpp
#   Wyvern F-0 (Taito, 1985)          src/mame/taito/wyvernf0.cpp
# SPDX-License-Identifier: GPL-3.0-or-later
#
#   tools/build-mame.sh   -> build/mame-ps5/libmame.a
#
# Sources:
#   MAME_SOURCE  a checkout of MAME's libretro repository (default third_party/mame), e.g.
#                git clone https://github.com/libretro/mame third_party/mame
#                Built with StereoStation's changes (cores/mame/patches: each frame's eye from the games' shutter glasses
#                outputs, their 3D switches on by default, Wyvern F-0's two monitors side by side, no ptys on the PS5)
#                made to a copy. MAME's own build makes its project files (genie) and generated sources (python3) on the
#                PC, then compiles with the PS5's compiler through the two small wrappers this script writes.
#
# The archive is self-contained: every object is linked into one relocatable object, every symbol but the libretro
# API (and StereoStation's retro_glasses_frame_eye) is made local, and those are renamed ma_retro_*.
#
# MAME is large: about 1000 files, 20 minutes or more with 2 jobs. Each job can take 2 GB of memory or more; a job that
# runs out of memory leaves a cut-off object (an "invalid object" at the end): delete build/mame-ps5 and use fewer.

set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
mame=${MAME_SOURCE:-$root/third_party/mame}
out="$root/build/mame-ps5"
jobs=${MAME_JOBS:-2}
games=src/mame/sega/turbo.cpp,src/mame/namco/tceptor.cpp,src/mame/taito/taito_z.cpp,src/mame/taito/wyvernf0.cpp

[[ -f $mame/Makefile.libretro && -f $mame/src/mame/taito/wyvernf0.cpp ]] || {
    echo "MAME source missing in $mame: clone it there (git clone https://github.com/libretro/mame third_party/mame) or set MAME_SOURCE" >&2
    exit 2
}
command -v python3 >/dev/null || { echo "MAME's generated sources need python3" >&2; exit 2; }
command -v cc >/dev/null || command -v gcc >/dev/null || { echo "MAME's project generator (genie) needs a PC C compiler" >&2; exit 2; }
version=$(git -C "$mame" rev-parse --short HEAD 2>/dev/null || echo unknown)

sdk="${PS5_PAYLOAD_SDK:-$root/.deps/native/ps5-payload-sdk}"
export PS5_PAYLOAD_SDK="$sdk" USE_CCACHE=0
[[ -d $sdk ]] || bash "$root/tools/setup-native-dependencies.sh" >/dev/null
llvm=$(dirname "$(command -v llvm-ar-18 || command -v llvm-ar)")
ar="$llvm/llvm-ar-18"; [[ -x $ar ]] || ar="$llvm/llvm-ar"
objcopy="$llvm/llvm-objcopy-18"; [[ -x $objcopy ]] || objcopy="$llvm/llvm-objcopy"
nm="$llvm/llvm-nm-18"; [[ -x $nm ]] || nm="$llvm/llvm-nm"
lld=$(command -v ld.lld-18 || command -v ld.lld)

# A copy of the source with StereoStation's changes
src="$out/src"
patches=("$root"/cores/mame/patches/*.patch)
patch_sum=$(cat "${patches[@]}" | sha256sum | cut -c1-16)
if [[ ! -f $src/.copied || $(cat "$src/.copied") != "$version $patch_sum" ]]; then
    echo "==> [mame] copying $version"
    # MAME's build folder (inside its source) kept: only what the copy changed is compiled again
    # (and genie, its project maker: built again, it would have every project made again, and so every file)
    rm -rf "$out/build-kept" "$out/genie-kept"
    [[ ! -d $src/build ]] || mv "$src/build" "$out/build-kept"
    [[ ! -d $src/3rdparty/genie/bin ]] || mv "$src/3rdparty/genie/bin" "$out/genie-kept"
    rm -rf "$src"
    mkdir -p "$src"
    (cd "$mame" && tar --exclude=./.git --exclude=./build --exclude=./3rdparty/genie/bin --exclude=./3rdparty/genie/build/gmake.linux/obj --exclude='*.so' --exclude='*.o' -cf - .) | tar -xf - -C "$src"
    for p in "${patches[@]}"; do
        patch -s -N -p1 -d "$src" <"$p" || { echo "$(basename "$p") doesn't apply to this MAME ($version)" >&2; exit 1; }
    done
    [[ ! -d $out/build-kept ]] || mv "$out/build-kept" "$src/build"
    [[ ! -d $out/genie-kept ]] || mv "$out/genie-kept" "$src/3rdparty/genie/bin"
    echo "$version $patch_sum" >"$src/.copied"
fi

# MAME's compiler: the app's PS5 clang (tooling/prospero-clang18) with MAME's own flags, less what's for a PC. Its last
# step, linking a PC's shared library, isn't for the PS5: the wrapper skips it and this script links the objects itself.
bin="$out/bin"
mkdir -p "$bin"
cat >"$bin/cc" <<EOF
#!/usr/bin/env bash
export PS5_PAYLOAD_SDK="$sdk" USE_CCACHE=0
args=()
link=1
for a in "\$@"; do
    case \$a in
    -c) link=0; args+=("\$a") ;;
    -m64|-pipe|-Wno-stringop-overflow|-Wno-stringop-overread|-Wno-error=stringop-truncation|-Wno-error=maybe-uninitialized) ;;
    *) args+=("\$a") ;;
    esac
done
for a in "\$@"; do [[ \$a == --version || \$a == -dumpversion ]] && exec "\$(command -v clang-18 || command -v clang)" "\$a"; done
if (( link )); then
    # the PC shared library: not made (tools/build-mame.sh links the objects for the PS5)
    for ((i = 1; i <= \$#; i++)); do [[ \${!i} == -o ]] && { j=\$((i + 1)); : >"\${!j}"; }; done
    exit 0
fi
extra=(-march=znver2 -mtune=znver2 -ffunction-sections -fdata-sections -fPIC -w -fexceptions -frtti)
# LZMA's AES, VAES included, is chosen when it runs by what the CPU has (the PS5's has AES, not VAES)
[[ " \${args[*]} " == *AesOpt.c* ]] && extra+=(-maes -mvaes -mavx2)
exec sh "$root/tooling/prospero-clang18" "\${extra[@]}" "\${args[@]}"
EOF
chmod +x "$bin/cc"
ln -sf cc "$bin/c++"

# REGENIE empty: its projects made again only when MAME's scripts change (made again, every file is compiled again)
echo "==> [mame] building $version ($jobs jobs)"
make -C "$src" -f Makefile.libretro SUBTARGET=stereo SOURCES="$games" NOWERROR=1 REGENIE= \
    OVERRIDE_CC="$bin/cc" OVERRIDE_CXX="$bin/c++" OVERRIDE_AR="$ar" -j"$jobs" >"$out/build.log" 2>&1 ||
    { grep -E 'error:|Error [0-9]' "$out/build.log" | head -40 >&2; echo "building MAME failed: $out/build.log" >&2; exit 1; }

echo "==> [mame] isolating its symbols"
b="$src/build/libretro"
o="$b/obj/x64/libretro"
work="$out/isolate"
rm -rf "$work"
mkdir -p "$work"
libs=(mame_stereo/libmame_stereo.a libfrontend.a mame_stereo/liboptional.a libemu.a mame_stereo/libosd_retro.a
    mame_stereo/libformats.a mame_stereo/libdasm.a libutils.a libexpat.a libsoftfloat3.a libwdlfft.a libymfm.a libjpeg.a
    lib7z.a liblua.a liblualibs.a liblinenoise.a libzlib.a libzstd.a libflac.a libutf8proc.a libsqlite3.a
    mame_stereo/libocore_retro.a)
# the C library functions it needs that the PS5's lack (cores/mame/stereo_stubs.c)
sh "$root/tooling/prospero-clang18" -std=c11 -O2 -fPIC -ffunction-sections -fdata-sections -c \
    "$root/cores/mame/stereo_stubs.c" -o "$work/stereo_stubs.o"
"$lld" -r -o "$work/mame.o" "$work/stereo_stubs.o" "$o/src/mame/mame.o" "$o/src/osd/libretro/libretro-internal/libretro.o" \
    "$o/src/osd/libretro/retromain.o" "$o/generated/mame/stereo/drivlist.o" "$o/generated/version.o" \
    --start-group "${libs[@]/#/$b/bin/}" --end-group
"$nm" --defined-only --extern-only "$work/mame.o" | awk '{print $NF}' | grep -E '^retro_' | sort -u >"$work/api.txt"
grep -q '^retro_run$' "$work/api.txt" || { echo "no retro_* symbols in MAME's libretro core" >&2; exit 1; }
grep -q '^retro_glasses_frame_eye$' "$work/api.txt" || { echo "MAME's archive has no retro_glasses_frame_eye: the patches?" >&2; exit 1; }
sed 's/.*/& ma_&/' "$work/api.txt" >"$work/rename.txt"
"$objcopy" --keep-global-symbols="$work/api.txt" "$work/mame.o" "$work/mame-local.o"
"$objcopy" --redefine-syms="$work/rename.txt" "$work/mame-local.o" "$work/mame-ps5.o"
rm -f "$work/mame.o" "$work/mame-local.o" "$out/libmame.a"
"$ar" rcs "$out/libmame.a" "$work/mame-ps5.o"
rm -f "$work/mame-ps5.o"
echo "==> [mame] $(grep -c '^retro_' "$work/api.txt") libretro functions as ma_retro_*"
echo "==> [mame] $out/libmame.a"
