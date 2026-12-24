#!/usr/bin/env bash
# NaomiStation - builds Flycast (the Sega Naomi / Naomi 2 / Atomiswave and Dreamcast emulator, GPL-2.0-or-later) and
# its libretro core as one static archive, packed the way tools/build-geargrafx.sh packs Geargrafx.
# SPDX-License-Identifier: GPL-3.0-or-later
#
#   tools/build-flycast.sh   -> build/flycast-<target>/libflycast.a  (target: ps5, or pc with FLYCAST_COMPILER)
#
# Sources:
#   FLYCAST_SOURCE  a checkout of Flycast with the submodules its libretro core uses (default third_party/flycast):
#                   git clone https://github.com/flyinghead/flycast third_party/flycast
#                   git -C third_party/flycast submodule update --init --depth 1 core/deps/libchdr \
#                       core/deps/Vulkan-Headers core/deps/VulkanMemoryAllocator core/deps/glslang core/deps/xbyak \
#                       core/deps/rcheevos core/deps/asio core/deps/luabridge core/deps/libjuice core/deps/tinygettext
#                   git -C third_party/flycast/core/deps/tinygettext submodule update --init --depth 1
#                   Built by Flycast's own CMake (LIBRETRO=ON), Vulkan its only renderer: no OpenGL, no Lua, no
#                   crash reporter, no OpenMP, no audio backends (the frontend plays the sound).
#
# The archive is self-contained: Flycast's objects and the static libraries CMake links into its core (glslang,
# libchdr, zlib, zstd, lzma, libzip...) are linked into one relocatable object, every symbol but the libretro API is
# made local, and the API is renamed fc_retro_*. Flycast's own copies of those libraries so stay out of the app's way.
#
# FLYCAST_COMPILER: a host clang instead of the PS5's, to try the build and the packing on a PC (tools/test-flycast.sh);
# the archive is then build/flycast-pc/libflycast.a.

set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
fc=${FLYCAST_SOURCE:-$root/third_party/flycast}
jobs=${BUILD_JOBS:-$(nproc 2>/dev/null || echo 4)}

[[ -f $fc/shell/libretro/libretro.cpp && -f $fc/core/hw/naomi/naomi_cart.cpp ]] || {
    echo "Flycast source missing in $fc: clone it there (see the top of this script) or set FLYCAST_SOURCE" >&2
    exit 2
}
for dep in libchdr/CMakeLists.txt glslang/CMakeLists.txt Vulkan-Headers/include VulkanMemoryAllocator/include \
    xbyak/xbyak tinygettext/external/tinycmmc; do
    [[ -e $fc/core/deps/$dep ]] || {
        echo "Flycast's submodule core/deps/${dep%%/*} is missing or incomplete: see the top of this script" >&2
        exit 2
    }
done

[[ -n ${FLYCAST_COMPILER:-} ]] && target=pc || target=ps5
out="$root/build/flycast-$target"
if [[ $target == ps5 ]]; then
    sdk="${PS5_PAYLOAD_SDK:-$root/.deps/native/ps5-payload-sdk}"
    [[ -d $sdk ]] || bash "$root/tools/setup-native-dependencies.sh" >/dev/null
    # the platform layer (ps5platform/exec.h for the recompilers' code, context.h for the fault handler)
    [[ -f $sdk/target/include/ps5platform/exec.h ]] || bash "$root/tools/fetch-radv.sh" >/dev/null
    export PS5_PAYLOAD_SDK=$sdk USE_CCACHE=0
fi
cmake_dir="$out/cmake"
llvm=$(dirname "$(command -v llvm-ar-18 || command -v llvm-ar)")
ar="$llvm/llvm-ar-18"; [[ -x $ar ]] || ar="$llvm/llvm-ar"
objcopy="$llvm/llvm-objcopy-18"; [[ -x $objcopy ]] || objcopy="$llvm/llvm-objcopy"
nm="$llvm/llvm-nm-18"; [[ -x $nm ]] || nm="$llvm/llvm-nm"
lld=$(command -v ld.lld-18 || command -v ld.lld)
version=$(git -C "$fc" describe --tags --always 2>/dev/null || echo unknown)

# A copy of the source with NaomiStation's changes (tools/flycast-ps5.patch: the recompilers' code in direct memory,
# the console's own memory and fault handling), made again when the checkout's commit or the patch changes. The PC
# build compiles the same copy, so the patch is tried there too (its changes are all for __PROSPERO__).
patch_file="$root/tools/flycast-ps5.patch"
src="$root/build/flycast-src"
src_stamp="$version $(git -C "$fc" status --porcelain 2>/dev/null | sha256sum | cut -c1-8) $(sha256sum <"$patch_file" | cut -c1-16)"
if [[ ! -f $src/.naomistation-stamp || $(cat "$src/.naomistation-stamp") != "$src_stamp" ]]; then
    echo "==> [flycast] copying $version and applying tools/flycast-ps5.patch"
    rm -rf "$src"
    mkdir -p "$src"
    # git's data and the dependencies the libretro core doesn't build are left out of the copy
    tar -C "$fc" --exclude=.git --exclude=./core/deps/SDL --exclude=./core/deps/breakpad \
        --exclude=./core/deps/googletest --exclude=./core/deps/oboe --exclude=./core/deps/gamesdk \
        --exclude=./core/deps/Spout --exclude=./core/deps/Syphon --exclude=./core/deps/libadrenotools \
        --exclude=./tests -cf - . | tar -C "$src" -xf -
    # a repository of its own, with a commit (tinygettext's CMake reads the checkout's head), so git applies the
    # patch here and not to a repository around the build folder
    (cd "$src" && git init -q && git add -A && git -c user.name=NaomiStation -c user.email=build@localhost \
        commit -qm "Flycast $version" && git apply --whitespace=nowarn "$patch_file") || {
        echo "tools/flycast-ps5.patch doesn't apply to Flycast $version: the patch needs updating for it" >&2
        exit 1
    }
    echo "$src_stamp" >"$src/.naomistation-stamp"
fi

# The compiler, as single commands CMake can call: on the PS5, the frontend's (tooling/prospero-clang18), which turns
# exceptions and RTTI off by default; Flycast uses both.
mkdir -p "$out/bin"
for name in cc c++; do
    if [[ $target == pc ]]; then
        compiler=$FLYCAST_COMPILER
        [[ $name == c++ ]] && compiler=${FLYCAST_CXX_COMPILER:-${FLYCAST_COMPILER/clang/clang++}}
        printf '#!/bin/sh\nexec "%s" "$@"\n' "$compiler" >"$out/bin/$name"
    else
        printf '#!/bin/sh\nexec sh "%s" "$@"\n' "$root/tooling/prospero-clang18" >"$out/bin/$name"
    fi
    chmod +x "$out/bin/$name"
done

# The PS5's CPU (Zen 2); on a PC, the PC's own
[[ $target == ps5 ]] && cpu="-march=znver2 -mtune=znver2" || cpu=""
# On the PS5, CMake can't link a test program (CMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY), so every "does this
# function exist" check passes: libzip's are answered here, for the functions the console's libc lacks (Windows' and
# C11's _s functions, and those ps5platform/libc.h lists). PS5=ON leaves miniupnpc out (tools/flycast-ps5.patch).
ps5_options=()
if [[ $target == ps5 ]]; then
    ps5_options=(-DPS5=ON -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY)
    for f in _CLOSE _DUP _FDOPEN _FILENO _SETMODE _STRDUP _STRTOI64 _STRTOUI64 _UNLINK _SNPRINTF_S _SNWPRINTF_S \
        _STRICMP ARC4RANDOM CLONEFILE EXPLICIT_BZERO EXPLICIT_MEMSET GETPROGNAME MEMCPY_S SETMODE SNPRINTF_S \
        STRERROR_S STRERRORLEN_S STRICMP STRNCPY_S FTS_OPEN LOCALTIME_R LOCALTIME_S; do
        ps5_options+=(-DHAVE_$f=0)
    done
fi
options=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER="$out/bin/cc" -DCMAKE_CXX_COMPILER="$out/bin/c++"
    -DCMAKE_AR="$ar"
    -DLIBRETRO=ON -DUSE_VULKAN=ON -DUSE_OPENGL=OFF -DUSE_GLES=OFF -DUSE_GLES2=OFF
    -DUSE_LUA=OFF -DUSE_BREAKPAD=OFF -DUSE_OPENMP=OFF -DUSE_DISCORD=OFF
    -DUSE_ALSA=OFF -DUSE_PULSEAUDIO=OFF -DUSE_LIBAO=OFF -DUSE_OSS=OFF
    -DUSE_HOST_GLSLANG=OFF -DUSE_HOST_LIBZIP=OFF -DUSE_HOST_LIBCHDR=OFF -DWITH_SYSTEM_ZSTD=OFF
    -DCMAKE_C_FLAGS="-DZSTD_TRACE=0 -ffunction-sections -fdata-sections $cpu"
    -DCMAKE_CXX_FLAGS="-DZSTD_TRACE=0 -DLIBRETRO_ROTATE_IN_CORE -ffunction-sections -fdata-sections -fexceptions -frtti $cpu"
    "${ps5_options[@]}")

# Configured again when the options or the source's version change
stamp="$version $(printf '%s ' "${options[@]}" | sha256sum | cut -c1-16)"
if [[ ! -f $out/.stamp || $(cat "$out/.stamp") != "$stamp" || ! -f $cmake_dir/build.ninja ]]; then
    rm -rf "$cmake_dir"
    mkdir -p "$cmake_dir"
    echo "==> [flycast] configuring $version for $target"
    cmake -S "$src" -B "$cmake_dir" "${options[@]}" >"$out/configure.log" 2>&1 || {
        tail -30 "$out/configure.log" >&2
        echo "configuring Flycast failed: $out/configure.log" >&2
        exit 1
    }
    echo "$stamp" >"$out/.stamp"
fi

echo "==> [flycast] building $version ($jobs jobs)"
# Everything the core's link needs, without the link itself (the PS5 makes no shared libraries): the build files made
# again first if the source's CMake files changed (a new patch), so the list is the new one
ninja -C "$cmake_dir" build.ninja >"$out/regenerate.log" 2>&1 || { tail -20 "$out/regenerate.log" >&2; exit 1; }
mapfile -t link < <(ninja -C "$cmake_dir" -t commands flycast_libretro.so | tail -1 | tr ' ' '\n')
objects=() archives=()
for word in "${link[@]}"; do
    case $word in
    *.o) objects+=("$cmake_dir/$word") ;;
    /*.a) ;; # the system's own (librt): the app links its libc
    *.a) [[ " ${archives[*]} " == *" $cmake_dir/$word "* ]] || archives+=("$cmake_dir/$word") ;;
    esac
done
(( ${#objects[@]} > 100 )) || { echo "couldn't read Flycast's objects from its link command" >&2; exit 1; }
ninja -C "$cmake_dir" -j "$jobs" "${objects[@]#"$cmake_dir/"}" "${archives[@]#"$cmake_dir/"}" >"$out/build.log" 2>&1 || {
    grep -E 'error|Error' "$out/build.log" | head -30 >&2
    echo "compiling Flycast failed: $out/build.log" >&2
    exit 1
}

echo "==> [flycast] isolating its symbols (${#objects[@]} objects, ${#archives[@]} libraries)"
work="$out/isolate"
rm -rf "$work"
mkdir -p "$work"
"$lld" -r -o "$work/flycast.o" "${objects[@]}" --start-group "${archives[@]}" --end-group
# The libretro API only: Flycast's other retro_* (retro_get_system_directory...) and libretro-common's are its own
api_names='set_environment|set_video_refresh|set_audio_sample|set_audio_sample_batch|set_input_poll|set_input_state'
api_names+='|init|deinit|api_version|get_system_info|get_system_av_info|set_controller_port_device|reset|run'
api_names+='|serialize_size|serialize|unserialize|cheat_reset|cheat_set|load_game|load_game_special|unload_game'
api_names+='|get_region|get_memory_data|get_memory_size'
"$nm" --defined-only --extern-only "$work/flycast.o" | awk '{print $NF}' | grep -E "^retro_($api_names)\$" |
    sort -u >"$work/api.txt"
grep -q '^retro_run$' "$work/api.txt" || { echo "no retro_* symbols in Flycast's libretro core" >&2; exit 1; }
sed 's/.*/& fc_&/' "$work/api.txt" >"$work/rename.txt"
# and NaomiStation's own: how far a game's load is (tools/flycast-ps5.patch), for the loading bar
cp "$work/api.txt" "$work/keep.txt"
echo flycast_load_progress >>"$work/keep.txt"
"$objcopy" --keep-global-symbols="$work/keep.txt" "$work/flycast.o" "$work/flycast-local.o"
"$objcopy" --redefine-syms="$work/rename.txt" "$work/flycast-local.o" "$work/flycast-$target.o"
rm -f "$out/libflycast.a"
"$ar" rcs "$out/libflycast.a" "$work/flycast-$target.o"
# What the archive still needs from the app (libc, libm, libstdc++, Vulkan's loader...): listed for the PS5's link
"$nm" --undefined-only "$work/flycast-$target.o" | awk '{print $NF}' | sort -u >"$out/imports.txt"
echo "==> [flycast] $(wc -l <"$work/api.txt") libretro functions as fc_retro_*, $(wc -l <"$out/imports.txt") imports"
echo "==> [flycast] $out/libflycast.a"
