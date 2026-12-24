#!/usr/bin/env bash
# ChihiroStation - builds xbased's core (the Sega Chihiro and original Xbox emulator by crazyriddler, GPL-3.0) and
# ChihiroStation's libretro core for it (cores/xbased/xbased_libretro.cpp) for the PS5 as one static archive, packed
# the way tools/build-odin.sh packs Odin. docs/CHIHIRO.md, step 2.
# SPDX-License-Identifier: GPL-3.0-or-later
#
#   tools/build-xbased.sh   -> build/xbased-ps5/libxbased.a
#
# Sources:
#   XBASED_SOURCE  a checkout of xbased (default ~/xbased; cloned at XBASED_COMMIT when missing)
#   XBASED_DEPS    its third-party sources (default: XBASED_SOURCE/../xbased-deps; fetched at xbased's pinned commits,
#                  only those the core needs: Zydis, xxHash, volk, glslang, SPIRV-Reflect, Vulkan-Headers,
#                  nv2a_vsh_cpu, libchdr)
#   XBASED_ONLY    "compile": compile every file and report the ones that fail (porting), no archive
#
# What goes in: xbased's native core (native/core, cpu, kernel, arcade, dev, state, hle) without its desktop program
# (native/app), its network (libslirp), USB passthrough and disc drives (libusb, GDOX); its Vulkan renderer
# (hw/xbox/hle) without SDL; cores/xbased/compat (what the PS5 lacks of Linux) and the patches in cores/xbased/patches.

set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
XBASED_COMMIT=${XBASED_COMMIT:-2d7bb3e} # crazyriddler/xbased as cores/xbased/patches are made for
xb=${XBASED_SOURCE:-$HOME/xbased}
deps=${XBASED_DEPS:-$(dirname "$xb")/xbased-deps}
out=${XBASED_OUT:-$root/build/xbased-ps5}
jobs=${BUILD_JOBS:-$(nproc 2>/dev/null || echo 4)}

# ---------------------------------------------------------------- sources
if [[ ! -d $xb/.git ]]; then
    git clone https://github.com/crazyriddler/xbased.git "$xb"
fi
if [[ $XBASED_COMMIT != current && $(git -C "$xb" rev-parse HEAD) != $(git -C "$xb" rev-parse "$XBASED_COMMIT^{commit}" 2>/dev/null) ]]; then
    git -C "$xb" fetch --quiet origin || true
    git -C "$xb" -c advice.detachedHead=false checkout --quiet --detach "$XBASED_COMMIT"
fi
fetch() { # name url commit
    local dir="$deps/$1"
    [[ -d $dir/.git && $(git -C "$dir" rev-parse HEAD) == "$3" ]] && return 0
    rm -rf "$dir"
    mkdir -p "$dir"
    git -C "$dir" init -q
    git -C "$dir" remote add origin "$2"
    git -C "$dir" fetch -q --depth 1 origin "$3"
    git -C "$dir" checkout -q FETCH_HEAD
}
# (the commits are xbased's own, tools/fetch_deps.sh)
fetch zydis https://github.com/zyantific/zydis.git a2278f1d254e492f6a6b39f6cb5d1f5d515659dc
fetch zydis/dependencies/zycore https://github.com/zyantific/zycore-c.git 0b2432ced0884fd152b471d97ecf0258ff4d859f
fetch xxhash https://github.com/Cyan4973/xxHash.git e626a72bc2321cd320e953a0ccf1584cad60f363
fetch volk https://github.com/zeux/volk.git 0b17a763ba5643e32da1b2152f8140461b3b7345
fetch glslang https://github.com/KhronosGroup/glslang.git b5782e52ee2f7b3e40bb9c80d15b47016e008bc9
fetch spirv_reflect https://github.com/KhronosGroup/SPIRV-Reflect.git ef913b3ab3da1becca3cf46b15a10667c67bebe5
fetch Vulkan-Headers https://github.com/KhronosGroup/Vulkan-Headers.git 9a0f3099c8a9607a7c0f3127d8abfdc19a93e8c5
fetch root/subprojects/nv2a_vsh_cpu https://github.com/xemu-project/nv2a_vsh_cpu.git 1115255708c10c4841b65dcd2223262e7a316598
fetch libchdr https://github.com/rtissera/libchdr.git 47d794151b2b64f6aba60304e6480f4f5a2bc24b

n="$xb/native"
hle="$xb/hw/xbox/hle"
vsh="$deps/root/subprojects/nv2a_vsh_cpu/src"
gl="$deps/glslang"
mapfile -t sources < <(
    # the core (native/CMakeLists.txt's xbased_native, Linux's platform files, no network or drives)
    for f in core/vm.c core/fault_win.c core/jmp_x64.c cpu/cpu_x86.cpp cpu/x64emu.cpp compat/linux/seh.c \
        compat/linux/linux.c core/log.c core/xdvdfs.c core/xbe_load.c core/mods.c core/options.c core/props.c \
        core/cheats.c core/xcheat.c core/memscan.c core/core.c core/mmio.c core/irq.c core/jit_mem.c dev/nv2a.c \
        dev/ports.c dev/usb.c dev/usb_hub.c dev/xid.c dev/xmu.c dev/ohci.c dev/aci.c \
        kernel/kernel.c kernel/pool.c kernel/ob.c kernel/ps.c kernel/ke.c kernel/mm.c kernel/paging.c kernel/ex.c \
        kernel/rtl.c kernel/seh.c kernel/fixups.c kernel/x86mmio.c kernel/timer.c kernel/intr.c kernel/apc.c \
        kernel/io.c kernel/xc.c kernel/xc_crypto.c kernel/save_mac.c kernel/kstate.c state/state.c \
        state/vm_state.c state/save.c state/cache.c core/cci_image.c core/chd_image.c core/fold_image.c \
        core/nbd_image.c core/ram_image.c; do echo "$n/$f"; done
    find "$n/arcade" -name '*.c' | sort
    echo "$xb/hw/xbox/hle/core/xbe.c"
    # the sound (cmake/hle.cmake's xbased_apu; its SDL output replaced by the libretro core's)
    for f in apu.c state.c dsp/debug.c dsp/dsp.c dsp/dsp_cpu.c dsp/dsp_dma.c dsp/dsp_rec.cpp dsp/gp_ep.c \
        vp/resample.c vp/vp.c; do echo "$n/dev/apu/$f"; done
    # the renderer (cmake/hle.cmake's xbased_hle), without its SDL window and its slang presets
    for f in hle.c hitch.c core/title.c core/probe.c core/xbe_guest.c front/arena.c front/fe.c front/ring.c \
        mem/barrier.c mem/guestmem.c mem/pageuse.c pb/kelvin.c pb/pbdraw.c pb/pbmode.c pb/pbres.c pb/pbstate.c \
        pb/pusher.c pb/vimm.c pb/kvfmt.c shader/ff_gen.c shader/ffhw.c shader/glsl_compile.c shader/psh.c \
        shader/uber.c shader/vsh.c tex/xdk_res.c tex/xg_swizzle.c util/thread.c vk/back.c vk/display.c \
        vk/swapchain.c vk/batch.c vk/compat.c vk/draw.c vk/drvcrash.c vk/gpl.c vk/quirks.c vk/retire.c \
        vk/gamma.c vk/guest_ram.c vk/pcache.c vk/pipeasync.c vk/surf.c vk/timeline.c vk/vkdev.c vk/zread.c; do
        echo "$hle/$f"
    done
    for f in nv2a_vsh_disassembler.c nv2a_vsh_cpu.c nv2a_vsh_emulator.c nv2a_vsh_emulator_execution_state.c; do
        echo "$vsh/$f"
    done
    for f in hle/glue.c hle/host_native.c hle/dirty.c compat/glib/glib.c; do echo "$n/$f"; done
    # its libraries
    find "$deps/zydis/src" -maxdepth 1 -name '*.c' | sort
    find "$deps/zydis/dependencies/zycore/src" -name '*.c' | sort
    echo "$deps/volk/volk.c"
    echo "$deps/spirv_reflect/spirv_reflect.c"
    echo "$deps/libchdr/unity.c"
    echo "$deps/libchdr/src/libchdr_codec_avhuff.c"
    for f in GenericCodeGen/CodeGen.cpp GenericCodeGen/Link.cpp ResourceLimits/ResourceLimits.cpp \
        ResourceLimits/resource_limits_c.cpp CInterface/glslang_c_interface.cpp OSDependent/Unix/ossource.cpp; do
        echo "$gl/glslang/$f"
    done
    find "$gl/glslang/MachineIndependent" -name '*.cpp' | sort
    find "$gl/SPIRV" -maxdepth 1 -name '*.cpp' | sort
    find "$gl/SPIRV/CInterface" -name '*.cpp' | sort
)
for s in "${sources[@]}"; do
    [[ -f $s ]] || { echo "missing source $s" >&2; exit 1; }
done

# ChihiroStation's changes to xbased's own files (cores/xbased/patches/*.patch, paths from the top of xbased's tree):
# xbased is copied to $out/src and patched there (whole, so that a patched file's own includes are patched too), and
# built from there. The copy is made again only when the patches or xbased's commit change.
src_tree="$out/src"
tree_stamp="$(git -C "$xb" rev-parse HEAD) $( (cat "$root"/cores/xbased/patches/*.patch 2>/dev/null || true) | sha256sum | cut -c1-16)"
if [[ ! -f $src_tree/.stamp || $(cat "$src_tree/.stamp") != "$tree_stamp" ]]; then
    rm -rf "$src_tree"
    mkdir -p "$src_tree"
    git -C "$xb" archive --format=tar HEAD | tar -xf - -C "$src_tree" # (the commit, whatever the checkout holds)
    for p in "$root"/cores/xbased/patches/*.patch; do
        [[ -f $p ]] || continue
        patch -s -p1 -d "$src_tree" <"$p" || { echo "patch $p does not apply to $xb" >&2; exit 1; }
    done
    echo "$tree_stamp" >"$src_tree/.stamp"
fi
for i in "${!sources[@]}"; do
    [[ ${sources[$i]} == "$xb"/* ]] && sources[$i]="$src_tree/${sources[$i]#"$xb/"}"
done
# ChihiroStation's own files for xbased: what the PS5 lacks of Linux
for f in "$root"/cores/xbased/compat/*.c; do [[ -f $f ]] && sources+=("$f"); done
sources+=("$root/cores/xbased/xbased_libretro.c") # the libretro core (src/core/host.c drives it)
xb_src=$xb
xb=$src_tree
n="$xb/native"

# glslang's build_info.h, as its CMake writes it
mkdir -p "$out/include/glslang"
ver=$(sed -n 's/^## \([0-9]*\)\.\([0-9]*\)\.\([0-9]*\).*/\1 \2 \3/p' "$gl/CHANGES.md" | head -1)
read -r gmaj gmin gpat <<<"${ver:-15 0 0}"
sed -e "s/@major@/$gmaj/; s/@minor@/$gmin/; s/@patch@/$gpat/; s/@flavor@//" "$gl/build_info.h.tmpl" \
    >"$out/include/glslang/build_info.h"

# ---------------------------------------------------------------- compiling
sdk="${PS5_PAYLOAD_SDK:-$root/.deps/native/ps5-payload-sdk}"
[[ -d $sdk ]] || bash "$root/tools/setup-native-dependencies.sh" >/dev/null
export PS5_PAYLOAD_SDK=$sdk USE_CCACHE=${USE_CCACHE:-0}
cc=(sh "$root/tooling/prospero-clang18")
libretro_include=${LIBRETRO_INCLUDE:-$root/third_party/swanstation/dep/libretro-common/include}
compat="$root/cores/xbased/compat"
# xbased's flags (cmake/linux.cmake), for the PS5's CPU (Zen 2); the Linux code paths, with cores/xbased/compat's
# header ahead of every file for what FreeBSD names otherwise
common=(-O2 -DNDEBUG -fPIC -ffunction-sections -fdata-sections -fno-delete-null-pointer-checks -march=znver2
    -mtune=znver2 -D_GNU_SOURCE -DHLE_HOST_TEST -DNC_HAVE_CHD -DXBASED_PS5 -DVK_NO_PROTOTYPES
    -DZYDIS_STATIC_BUILD -DZYCORE_STATIC_BUILD -DENABLE_SPIRV -DMINIZ_NO_STDIO
    -include "$compat/xbased_ps5_compat.h" -I"$compat"
    -I"$xb" -I"$n/compat/linux/include" -I"$n/compat/glib" -I"$out/include" -I"$deps/xxhash"
    -I"$deps/root" -I"$gl" -I"$deps/volk" -I"$deps/Vulkan-Headers/include" -I"$deps/spirv_reflect"
    -I"$deps/zydis/include" -I"$deps/zydis/src" -I"$deps/zydis/dependencies/zycore/include" -I"$deps/libchdr/include"
    -I"$deps/libchdr/deps/lzma-26.02/include" -I"$deps/libchdr/deps/miniz-3.1.2" -I"$deps/libchdr/deps/zstd-1.5.7"
    -I"$libretro_include" -I"$root/.deps/native/zlib/root/usr/include" -I"$sdk/target/include")
# XBASED_DIAG=1: a build to investigate a title (xbased's stutter monitor, statistics and traces in the log); never a
# release
common+=(-DXBASED_DIAG="${XBASED_DIAG:-0}")
version=$(git -C "$xb_src" rev-parse --short HEAD)
mkdir -p "$out/obj"
stamp="$version $( (printf '%s ' "${common[@]}"; cat "$compat"/* "$root"/cores/xbased/patches/*.patch 2>/dev/null || true) | sha256sum | cut -c1-16)"
if [[ ! -f $out/obj/.stamp || $(cat "$out/obj/.stamp") != "$stamp" ]]; then
    rm -rf "$out/obj"
    mkdir -p "$out/obj"
    echo "$stamp" >"$out/obj/.stamp"
fi

compile() { # src obj
    local src=$1 obj=$2 lang=()
    case $src in
    *.cpp) lang=(-x c++ -std=c++20) ;;
    *) lang=(-std=gnu11) ;;
    esac
    local warn=(-w)
    [[ $src == "$xb"/* ]] && warn=(-Wall -Wno-unused-parameter -Wno-sign-compare)
    "${cc[@]}" "${lang[@]}" "${common[@]}" "${warn[@]}" -c "$src" -o "$obj" 2>"$obj.log"
}
echo "==> [xbased] building $version (${#sources[@]} files, $jobs jobs)"
objects=()
pids=()
srcs=()
failed=()
reap() { # index into pids
    if ! wait "${pids[$1]}"; then failed+=("${srcs[$1]}"); fi
}
for src in "${sources[@]}"; do
    rel=${src#"$xb/"}
    rel=${rel#"$deps/"}
    rel=${rel#"$out/"}
    rel=${rel#"$root/"}
    obj="$out/obj/${rel//\//_}.o"
    objects+=("$obj")
    if [[ ! -f $obj || $src -nt $obj ]]; then
        compile "$src" "$obj" &
        pids+=($!)
        srcs+=("$src")
        if ((${#pids[@]} >= jobs)); then
            reap 0
            pids=("${pids[@]:1}")
            srcs=("${srcs[@]:1}")
        fi
    fi
done
for i in "${!pids[@]}"; do reap "$i"; done
if ((${#failed[@]})); then
    echo "==> [xbased] ${#failed[@]} files failed:" >&2
    for f in "${failed[@]}"; do
        rel=${f#"$xb/"}
        rel=${rel#"$deps/"}
        rel=${rel#"$out/"}
        log="$out/obj/${rel//\//_}.o.log"
        echo "--- $rel" >&2
        grep -m3 'error' "$log" >&2 || head -3 "$log" >&2
    done
    exit 1
fi
[[ ${XBASED_ONLY:-} == compile ]] && { echo "==> [xbased] every file compiles"; exit 0; }

echo "==> [xbased] isolating its symbols"
llvm=$(dirname "$(command -v llvm-ar-18 || command -v llvm-ar)")
ar="$llvm/llvm-ar-18"; [[ -x $ar ]] || ar="$llvm/llvm-ar"
objcopy="$llvm/llvm-objcopy-18"; [[ -x $objcopy ]] || objcopy="$llvm/llvm-objcopy"
nm="$llvm/llvm-nm-18"; [[ -x $nm ]] || nm="$llvm/llvm-nm"
lld=$(command -v ld.lld-18 || command -v ld.lld)
work="$out/isolate"
rm -rf "$work"
mkdir -p "$work"
"$lld" -r -o "$work/xbased.o" "${objects[@]}"
"$nm" --defined-only --extern-only "$work/xbased.o" | awk '{print $NF}' | grep -E '^retro_' | sort -u >"$work/api.txt"
grep -q '^retro_run$' "$work/api.txt" || { echo "no retro_* symbols in xbased's core" >&2; exit 1; }
sed 's/.*/& xbased_&/' "$work/api.txt" >"$work/rename.txt"
"$objcopy" --keep-global-symbols="$work/api.txt" "$work/xbased.o" "$work/xbased-local.o"
"$objcopy" --redefine-syms="$work/rename.txt" "$work/xbased-local.o" "$work/xbased-ps5.o"
rm -f "$out/libxbased.a"
"$ar" rcs "$out/libxbased.a" "$work/xbased-ps5.o"
ls -l "$out/libxbased.a"
