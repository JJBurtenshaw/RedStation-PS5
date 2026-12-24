#!/usr/bin/env bash
# The Station's interface for another PS5 app (STATION_EMBEDDED, src/embed.h): Supermodel's shelf, opened from its
# main menu. Builds src/ as SYSTEM=supermodel (src/profiles/supermodel.h) into one relocatable object that the host
# links: build/embedded/station.o, with libnfs, rcheevos and libcurl inside it and every symbol local but
# station_embedded_run, station_embedded_copy and station_embedded_menu, so nothing of the Station's meets the host's own (its zlib, its stb, its libc wrappers). The
# Station's file wrappers (src/nfs/nfs.cpp: games on NFS shares) are applied inside the object; the allocator is the
# host's. Also build/embedded/assets, the interface's files, for the host's assets/station.
#
# Usage: tools/build-embedded.sh   (after the deps make SYSTEM=stub needs: tools/build-libnfs.sh,
#                                   tools/build-rcheevos.sh ps5, the PacBrew sdl2 and libcurl ports)
# The host provides the embed_* functions (src/embed.h) and ps5_memstream_fclose / ps5_memstream_fflush (the SDK
# platform layer's fclose and fflush: plain fclose and fflush in a host linked with its --wrap=fclose/fflush).
# SPDX-License-Identifier: GPL-3.0-or-later
set -Eeuo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
sdk=$root/.deps/native/ps5-payload-sdk
clang=$(command -v "${PS5_CLANG:-clang-18}")
out=$root/build/embedded
obj=$out/obj
mkdir -p "$obj" "$out/gen"
[[ -f $root/build/libnfs-ps5/libnfs.a ]] || bash "$root/tools/build-libnfs.sh"
[[ -f $root/build/rcheevos-ps5/librcheevos.a ]] || bash "$root/tools/build-rcheevos.sh" ps5

resolution=$(bash "$root/tools/setup-pacbrew-dependencies.sh" --resolve sdl2 libcurl)
mapfile -d '' -t pacbrew_cflags < <(python3 -c \
    'import json,sys; [print(v, end="\0") for v in json.loads(sys.argv[1])["cflags"]]' "$resolution")
pacbrew_lib=$(python3 -c 'import json,sys; print(json.loads(sys.argv[1])["root"])' "$resolution")/user/homebrew/lib

# Not here: the Station's own screen (vk_present.c and its probe: vk_present_embedded.c draws on the host's), its heap
# (the host's allocator serves both), and RADV's sync fix (the host links it with RADV).
exclude='^src/platform/vk/(vk_present|vk_present_desktop|vk_probe|radv_sync)\.c$|^src/platform/(ps5_heap|ps5_dlmalloc)\.c$'
mapfile -t sources < <(cd "$root" && find src -type f \( -name '*.c' -o -name '*.cpp' \) | sort | grep -Ev "$exclude")

patch_subject=$(git -C "$root" log -1 --format=%s 2>/dev/null | tr -cd 'A-Za-z0-9 .,:;()/+_-' | cut -c1-120)
printf '#define BUILD_PATCH "%s (embedded)"\n' "${patch_subject:-unknown patch}" > "$out/gen/build_patch.h"

defines=(-DSwanStationPS5_HAVE_CURL=1 -DSwanStationPS5_VULKAN=1 -DSTATION_SYSTEM_SUPERMODEL=1)
# a test build's number, shown in About > Version as the standalone apps show theirs: RC=19 (X.Y.Z-rc19), BETA=N, DEV=N
for kind in RC BETA DEV; do
    value=${!kind:-}
    [[ -z $value ]] && continue
    [[ $value =~ ^[1-9][0-9]*$ ]] || { echo "$kind must be a number from 1" >&2; exit 2; }
    defines+=("-DSTATION_$kind=$value")
done
# the host's own version, whole ("1.2.0-rc2"), as its build names its zip: About > Version and the shelf's header
# show it, so they can't fall behind the app's (Supermodel's ps5/vulkan/build-vk.sh passes it); written every build
if [[ -n ${STATION_HOST_VERSION:-} ]]; then
    [[ $STATION_HOST_VERSION =~ ^[0-9]+\.[0-9]+\.[0-9]+(-[A-Za-z0-9.]+)?$ ]] ||
        { echo "STATION_HOST_VERSION isn't X.Y.Z or X.Y.Z-suffix: $STATION_HOST_VERSION" >&2; exit 2; }
    printf '#define STATION_HOST_VERSION "%s"\n' "$STATION_HOST_VERSION" > "$out/gen/host_version.h.new"
else
    printf '/* no host version given: the profile'"'"'s own */\n' > "$out/gen/host_version.h.new"
fi
# replaced only when it changes, so that the files including it aren't all compiled again each time
if cmp -s "$out/gen/host_version.h.new" "$out/gen/host_version.h"; then
    rm -f "$out/gen/host_version.h.new"
else
    mv -f "$out/gen/host_version.h.new" "$out/gen/host_version.h"
fi
includes=()
for include in third_party/swanstation/dep/libretro-common/include third_party/stb examples/update-check \
        third_party/rcheevos/include third_party/swanstation/dep/libchdr/include third_party/libnfs/include \
        third_party/libnfs/mount .deps/native/radv-release/include; do
    includes+=("-I$root/$include")
done

# the compile, as a ninja file
{
    echo "rule cc"
    echo "  command = env PS5_PAYLOAD_SDK=$sdk PS5_CLANG=$clang sh $root/tooling/prospero-clang18 \$flags -MD -MF \$out.d -c \$in -o \$out"
    echo "  depfile = \$out.d"
    echo "  deps = gcc"
    echo "  description = CC \$in"
    objects=()
    for source in "${sources[@]}"; do
        if [[ $source == *.c ]]; then flags="-std=c11"; else flags="-std=c++20 -fno-exceptions -fno-rtti"; fi
        flags+=" -O2 -Wall -Wextra -ffunction-sections -fdata-sections ${defines[*]} ${includes[*]} ${pacbrew_cflags[*]} -I$out/gen"
        echo "build $obj/$source.o: cc $root/$source"
        echo "  flags = $flags"
        objects+=("$obj/$source.o")
    done
    echo "default ${objects[*]}"
} > "$out/build.ninja"
(cd "$out" && ninja -f build.ninja)
mapfile -t objects < <(for source in "${sources[@]}"; do echo "$obj/$source.o"; done)

# One object: the Station's file wrappers applied inside it (what tools/build.sh links with, but the allocator's),
# libnfs, rcheevos and libcurl (with OpenSSL) pulled in as far as the Station uses them.
wraps=()
for symbol in fcntl fopen fclose fread fseek fseeko ftell ftello rewind feof ferror fileno fgetc getc fgets fflush \
        setvbuf flockfile funlockfile open close read pread lseek fstat stat lstat access realpath opendir readdir \
        closedir; do
    wraps+=("--wrap=$symbol")
done
lld=$(command -v ld.lld-18 || command -v ld.lld) # LLVM's own: the SDK's prospero-lld merges COMDAT groups into .text
"$lld" -r "${wraps[@]}" -o "$out/station-all.o" "${objects[@]}" \
    "$root/build/libnfs-ps5/libnfs.a" "$root/build/rcheevos-ps5/librcheevos.a" \
    --start-group "$pacbrew_lib/libcurl.a" "$pacbrew_lib/libssl.a" "$pacbrew_lib/libcrypto.a" \
    "$pacbrew_lib/libpsl.a" "$pacbrew_lib/libzstd.a" --end-group
llvm_objcopy=$(command -v llvm-objcopy-18 || command -v llvm-objcopy)
llvm_nm=$(command -v llvm-nm-18 || command -v llvm-nm)
# a __real_ call whose function nothing else in the object names stays __real_: the function itself
renames=()
while read -r symbol; do
    renames+=(--redefine-sym "$symbol=${symbol#__real_}")
done < <("$llvm_nm" -u "$out/station-all.o" | awk '$2 ~ /^__real_/ {print $2}')
# common symbols (OpenSSL's OPENSSL_ia32cap_P) stay global: a local one would be absolute, which lld can't relocate
keep=(--keep-global-symbol=station_embedded_run --keep-global-symbol=station_embedded_copy --keep-global-symbol=station_embedded_menu --keep-global-symbol=station_embedded_look
    --keep-global-symbol=station_embedded_unlock)
while read -r symbol; do
    keep+=("--keep-global-symbol=$symbol")
done < <("$llvm_nm" "$out/station-all.o" | awk '$2 == "C" {print $3}')
"$llvm_objcopy" "${renames[@]}" "${keep[@]}" "$out/station-all.o" "$out/station.o"
rm -f "$out/station-all.o"

# What it needs from the host: libc, SDL2, zlib, the SDK's modules, and embed_* (the log lists them)
"$llvm_nm" -u "$out/station.o" | awk '{print $2}' | sort -u > "$out/undefined.txt"
echo "station.o needs $(wc -l < "$out/undefined.txt") symbols from the host ($out/undefined.txt)"

# The interface's files, as make SYSTEM=stub ships them, without the other systems' lists
rm -rf "$out/assets"
cp -r "$root/assets" "$out/assets"
(cd "$out/assets" && rm -rf sbi_files cheats-index.txt chtdb-index.txt chtdb-patches-index.txt game-kinds.txt \
    game-tips.txt qr-github.png ./*-index.txt fonts/IBMPlexSans-400.ttf fonts/IBMPlexSans-600.ttf \
    fonts/Fraunces-600.ttf fonts/WorkSans-400.ttf)
echo "Built $out/station.o ($(du -m "$out/station.o" | cut -f1) MB) and $out/assets ($(du -sm "$out/assets" | cut -f1) MB)"
