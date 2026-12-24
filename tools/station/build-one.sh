#!/usr/bin/env bash
# Builds one Station app from this checkout, as it is: the emulator core's source is cloned beside it (at the commit the
# app is tested on) when it isn't there yet, and the app is built into dist/. tools/station/build.sh builds them all.
#
#   SYSTEM=pce tools/station/build-one.sh
#
# Settings (environment variables, all optional):
#   SYSTEM       stub (StubStation, the default), saturn (YmirStation), pce (TurboStation), md (MegaStation), snes (CycleStation),
#                vb (RedStation), stereo (StereoStation), naomi (NaomiStation), chihiro (ChihiroStation: the test core
#                until xbased's is in, docs/CHIHIRO.md)
#   YMIR_SOURCE  YmirStation: a checkout of Ymir, cloned there if missing                 (default: ~/Ymir)
#   YMIR_COMMIT  the Ymir commit to build (default: the one the app is tested on); "current": as checked out
#   SATURN_BIOS  a folder holding your Saturn BIOS, with SATURN_GAME a disc image: also build and run the PC test of the
#   SATURN_GAME  core against them first
#   GEARGRAFX_SOURCE  TurboStation: a checkout of Geargrafx, cloned there if missing        (default: ~/Geargrafx)
#   GEARGRAFX_COMMIT  the Geargrafx release to build (default: the one the app is tested on); "current": as checked out
#   BLASTEM_SOURCE    MegaStation: a checkout of libretro's BlastEm, cloned there if missing (default: ~/BlastEm)
#   BLASTEM_COMMIT    the BlastEm commit to build (default: the one the app is tested on); "current": as checked out
#   MD_GAME           MegaStation: a game (with MD_BIOS, the folder of your Sega CD BIOS, for a disc) to run in the PC
#   MD_BIOS           test of the core first
#   BSNES_SOURCE      CycleStation: a checkout of bsnes, cloned there if missing             (default: ~/bsnes)
#   BSNES_COMMIT      the bsnes commit to build (default: the one the app is tested on); "current": as checked out
#   SNES_GAME         CycleStation: a game to run in the PC test of the core first (it says how fast it runs)
#   BEETLE_VB_SOURCE  RedStation: a checkout of Beetle VB, cloned there if missing           (default: ~/beetle-vb)
#   BEETLE_VB_COMMIT  the Beetle VB commit to build (default: the one the app is tested on); "current": as checked out
#   VB_GAME           RedStation: a game to run in the PC test of the core first (it checks both eyes come out)
#   GEARSYSTEM_SOURCE StereoStation: a checkout of Gearsystem, cloned there if missing         (default: ~/Gearsystem)
#   MESEN_SOURCE      StereoStation: a checkout of Mesen, cloned there if missing              (default: ~/Mesen)
#   GEARSYSTEM_COMMIT, MESEN_COMMIT  the commits to build (default: the ones the app is tested on); "current": as they are
#   MAME_SOURCE       StereoStation: a checkout of MAME (libretro's), cloned there if missing  (default: ~/MAME)
#   MAME_COMMIT       the MAME commit to build (default: the one its patches are made for); "current": as checked out
#   FLYCAST_SOURCE    NaomiStation: a checkout of Flycast, cloned there if missing           (default: ~/flycast)
#   FLYCAST_COMMIT    the Flycast commit to build (default: the one tools/flycast-ps5.patch is made for); "current": as is
#   NAOMI_GAME        NaomiStation: a MAME set (with NAOMI_BIOS, the folder of naomi.zip, naomi2.zip, awbios.zip) to run
#   NAOMI_BIOS        in the PC test of the core first
#   RC                a release candidate: RC=1 builds version X.Y.Z-rc1 (the profile's version, its suffix added),
#                     zipped as <App>-PS5-vX.Y.Z-rc1.zip. Put it on the console with tools/station/upload.sh; it is never
#                     published. The in-app updater offers it X.Y.Z once that is released.
#   BETA              a beta, the same way: BETA=1 builds X.Y.Z-beta1 (not with RC)
#   DEV               a development build, the same way: DEV=1 builds X.Y.Z-dev1 (not with RC or BETA)
#
# Needs (Ubuntu 24.04): sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv
#                       tar unzip wget curl cmake
set -euo pipefail

YS_DIR=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
YMIR_SOURCE=${YMIR_SOURCE:-$HOME/Ymir}
# The Ymir commit YmirStation is built and tested on: the build checks it out in YMIR_SOURCE (a newer mainline commit
# can break games, as fd3e4398 did). YMIR_COMMIT=current builds whatever is checked out there.
YMIR_COMMIT=${YMIR_COMMIT:-54e7e6ab}
SYSTEM=${SYSTEM:-stub}
GEARGRAFX_SOURCE=${GEARGRAFX_SOURCE:-$HOME/Geargrafx}
GEARGRAFX_COMMIT=${GEARGRAFX_COMMIT:-1.8.9}
BLASTEM_SOURCE=${BLASTEM_SOURCE:-$HOME/BlastEm}
BLASTEM_COMMIT=${BLASTEM_COMMIT:-1935a966} # libretro/blastem: BlastEm 1.0.1-pre with the Sega CD's backup RAM
BSNES_SOURCE=${BSNES_SOURCE:-$HOME/bsnes}
BSNES_COMMIT=${BSNES_COMMIT:-d217a2c6a} # bsnes-emu/bsnes as the app is tested on (v115 and later fixes)
BEETLE_VB_SOURCE=${BEETLE_VB_SOURCE:-$HOME/beetle-vb}
BEETLE_VB_COMMIT=${BEETLE_VB_COMMIT:-d5ae54c} # libretro/beetle-vb-libretro, v1.31.0 with its VR view (left out)
# the PC tests' games, from where this was started (the build runs in YS_DIR)
[[ -z ${SNES_GAME:-} ]] || SNES_GAME=$(realpath -- "$SNES_GAME")
[[ -z ${MD_GAME:-} ]] || MD_GAME=$(realpath -- "$MD_GAME")
[[ -z ${VB_GAME:-} ]] || VB_GAME=$(realpath -- "$VB_GAME")
GEARSYSTEM_SOURCE=${GEARSYSTEM_SOURCE:-$HOME/Gearsystem}
GEARSYSTEM_COMMIT=${GEARSYSTEM_COMMIT:-103beac} # drhelius/Gearsystem, with its SegaScope 3-D Glasses support
MESEN_SOURCE=${MESEN_SOURCE:-$HOME/Mesen}
MESEN_COMMIT=${MESEN_COMMIT:-e118095} # SourMesen/Mesen, its last (0.9.9 and after)
MAME_SOURCE=${MAME_SOURCE:-$HOME/MAME}
MAME_COMMIT=${MAME_COMMIT:-cbcc82810e126c0fdb6fbae4ecef66bf71ff3dde} # libretro/mame, MAME 0.289: its patches' commit
FLYCAST_SOURCE=${FLYCAST_SOURCE:-$HOME/flycast}
FLYCAST_COMMIT=${FLYCAST_COMMIT:-3ca60892cc2d852cec41a49f9398ec0cf22ed15b} # flyinghead/flycast: tools/flycast-ps5.patch's
[[ -z ${NAOMI_GAME:-} ]] || NAOMI_GAME=$(realpath -- "$NAOMI_GAME")
[[ -z ${NAOMI_BIOS:-} ]] || NAOMI_BIOS=$(realpath -- "$NAOMI_BIOS")
case $SYSTEM in
saturn) APP_NAME=YmirStation TITLE_ID=PPSA98642 ;;
pce) APP_NAME=TurboStation TITLE_ID=PPSA98643 ;;
*)
    # MegaStation, CycleStation, StubStation or a system tools/new-station.py added: its name and title ID come from its
    # profile
    [[ $SYSTEM =~ ^[a-z][a-z0-9]{1,15}$ ]] || { echo "SYSTEM must be saturn, pce, stub or another system's name" >&2; exit 2; }
    APP_NAME="" TITLE_ID="" ;;
esac

step() { printf '\n\033[1m==> %s\033[0m\n' "$*"; }
die() { printf '\n\033[31mERROR:\033[0m %s\n' "$*" >&2; exit 1; }
# what can't be fetched from where it lives (gone, or unreachable): the project's own copy, kept on GitHub by
# tools/station/backup-deps.sh (only the part asked for: cores, submodules)
own_copy() {
    echo "can't be fetched from where it lives: the project's own copy ($*)"
    YMIR_SOURCE=$YMIR_SOURCE GEARGRAFX_SOURCE=$GEARGRAFX_SOURCE BLASTEM_SOURCE=$BLASTEM_SOURCE BSNES_SOURCE=$BSNES_SOURCE \
        bash "$YS_DIR/tools/station/restore-deps.sh" "$@"
}

# ---------------------------------------------------------------------------------------------------------------------
step "Checking tools"
missing=()
for tool in git make ninja cmake clang-18 ld.lld-18 llvm-ar-18 llvm-objcopy-18 llvm-nm-18 python3 wget curl unzip pkg-config; do
    command -v "$tool" >/dev/null || missing+=("$tool")
done
((${#missing[@]} == 0)) || die "missing: ${missing[*]}
  sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake"
echo ok

if [[ $SYSTEM == pce ]]; then
step "Geargrafx source ($GEARGRAFX_SOURCE)"
[[ -d $GEARGRAFX_SOURCE/.git ]] || git clone https://github.com/drhelius/Geargrafx.git "$GEARGRAFX_SOURCE" ||
    { own_copy cores && [[ -d $GEARGRAFX_SOURCE/.git ]]; } || die "couldn't get Geargrafx's source"
if [[ $GEARGRAFX_COMMIT != current ]]; then
    git -C "$GEARGRAFX_SOURCE" cat-file -e "$GEARGRAFX_COMMIT^{commit}" 2>/dev/null ||
        git -C "$GEARGRAFX_SOURCE" fetch --quiet --tags origin || die "couldn't fetch Geargrafx to find $GEARGRAFX_COMMIT"
    if [[ $(git -C "$GEARGRAFX_SOURCE" rev-parse HEAD) != $(git -C "$GEARGRAFX_SOURCE" rev-parse "$GEARGRAFX_COMMIT^{commit}") ]]; then
        git -C "$GEARGRAFX_SOURCE" diff --quiet || die "$GEARGRAFX_SOURCE has changes of its own: commit or stash them, or build with GEARGRAFX_COMMIT=current"
        echo "checking out Geargrafx $GEARGRAFX_COMMIT, the release the app is tested on (GEARGRAFX_COMMIT=current to keep yours)"
        git -C "$GEARGRAFX_SOURCE" -c advice.detachedHead=false checkout --quiet --detach "$GEARGRAFX_COMMIT"
    fi
fi
echo "using $(git -C "$GEARGRAFX_SOURCE" log -1 --format='%h %s')"
elif [[ $SYSTEM == md ]]; then
step "BlastEm source ($BLASTEM_SOURCE)"
[[ -d $BLASTEM_SOURCE/.git ]] || git clone https://github.com/libretro/blastem.git "$BLASTEM_SOURCE" ||
    { own_copy cores && [[ -d $BLASTEM_SOURCE/.git ]]; } || die "couldn't get BlastEm's source"
if [[ $BLASTEM_COMMIT != current ]]; then
    git -C "$BLASTEM_SOURCE" cat-file -e "$BLASTEM_COMMIT^{commit}" 2>/dev/null ||
        git -C "$BLASTEM_SOURCE" fetch --quiet origin || die "couldn't fetch BlastEm to find $BLASTEM_COMMIT"
    if [[ $(git -C "$BLASTEM_SOURCE" rev-parse HEAD) != $(git -C "$BLASTEM_SOURCE" rev-parse "$BLASTEM_COMMIT^{commit}") ]]; then
        git -C "$BLASTEM_SOURCE" diff --quiet || die "$BLASTEM_SOURCE has changes of its own: commit or stash them, or build with BLASTEM_COMMIT=current"
        echo "checking out BlastEm $BLASTEM_COMMIT, the commit the app is tested on (BLASTEM_COMMIT=current to keep yours)"
        git -C "$BLASTEM_SOURCE" -c advice.detachedHead=false checkout --quiet --detach "$BLASTEM_COMMIT"
    fi
fi
echo "using $(git -C "$BLASTEM_SOURCE" log -1 --format='%h %s')"
elif [[ $SYSTEM == snes ]]; then
step "bsnes source ($BSNES_SOURCE)"
[[ -d $BSNES_SOURCE/.git ]] || git clone https://github.com/bsnes-emu/bsnes.git "$BSNES_SOURCE" ||
    { own_copy cores && [[ -d $BSNES_SOURCE/.git ]]; } || die "couldn't get bsnes's source"
if [[ $BSNES_COMMIT != current ]]; then
    git -C "$BSNES_SOURCE" cat-file -e "$BSNES_COMMIT^{commit}" 2>/dev/null ||
        git -C "$BSNES_SOURCE" fetch --quiet origin || die "couldn't fetch bsnes to find $BSNES_COMMIT"
    if [[ $(git -C "$BSNES_SOURCE" rev-parse HEAD) != $(git -C "$BSNES_SOURCE" rev-parse "$BSNES_COMMIT^{commit}") ]]; then
        git -C "$BSNES_SOURCE" diff --quiet || die "$BSNES_SOURCE has changes of its own: commit or stash them, or build with BSNES_COMMIT=current"
        echo "checking out bsnes $BSNES_COMMIT, the commit the app is tested on (BSNES_COMMIT=current to keep yours)"
        git -C "$BSNES_SOURCE" -c advice.detachedHead=false checkout --quiet --detach "$BSNES_COMMIT"
    fi
fi
echo "using $(git -C "$BSNES_SOURCE" log -1 --format='%h %s')"
elif [[ $SYSTEM == vb ]]; then
step "Beetle VB source ($BEETLE_VB_SOURCE)"
[[ -d $BEETLE_VB_SOURCE/.git ]] || git clone https://github.com/libretro/beetle-vb-libretro.git "$BEETLE_VB_SOURCE" ||
    { own_copy cores && [[ -d $BEETLE_VB_SOURCE/.git ]]; } || die "couldn't get Beetle VB's source"
if [[ $BEETLE_VB_COMMIT != current ]]; then
    git -C "$BEETLE_VB_SOURCE" cat-file -e "$BEETLE_VB_COMMIT^{commit}" 2>/dev/null ||
        git -C "$BEETLE_VB_SOURCE" fetch --quiet origin || die "couldn't fetch Beetle VB to find $BEETLE_VB_COMMIT"
    if [[ $(git -C "$BEETLE_VB_SOURCE" rev-parse HEAD) != $(git -C "$BEETLE_VB_SOURCE" rev-parse "$BEETLE_VB_COMMIT^{commit}") ]]; then
        git -C "$BEETLE_VB_SOURCE" diff --quiet || die "$BEETLE_VB_SOURCE has changes of its own: commit or stash them, or build with BEETLE_VB_COMMIT=current"
        echo "checking out Beetle VB $BEETLE_VB_COMMIT, the commit the app is tested on (BEETLE_VB_COMMIT=current to keep yours)"
        git -C "$BEETLE_VB_SOURCE" -c advice.detachedHead=false checkout --quiet --detach "$BEETLE_VB_COMMIT"
    fi
fi
echo "using $(git -C "$BEETLE_VB_SOURCE" log -1 --format='%h %s')"
elif [[ $SYSTEM == stereo ]]; then
# a checkout at the commit the app is tested on: clone it if missing, then check it out (unless "current")
checkout() {
    local name=$1 dir=$2 url=$3 commit=$4
    step "$name source ($dir)"
    [[ -d $dir/.git ]] || git clone "$url" "$dir" || { own_copy cores && [[ -d $dir/.git ]]; } || die "couldn't get $name's source"
    if [[ $commit != current ]]; then
        git -C "$dir" cat-file -e "$commit^{commit}" 2>/dev/null || git -C "$dir" fetch --quiet origin ||
            die "couldn't fetch $name to find $commit"
        if [[ $(git -C "$dir" rev-parse HEAD) != $(git -C "$dir" rev-parse "$commit^{commit}") ]]; then
            git -C "$dir" diff --quiet || die "$dir has changes of its own: commit or stash them, or build with ${name^^}_COMMIT=current"
            echo "checking out $name $commit, the commit the app is tested on"
            git -C "$dir" -c advice.detachedHead=false checkout --quiet --detach "$commit"
        fi
    fi
    echo "using $(git -C "$dir" log -1 --format='%h %s')"
}
checkout Gearsystem "$GEARSYSTEM_SOURCE" https://github.com/drhelius/Gearsystem.git "$GEARSYSTEM_COMMIT"
checkout Mesen "$MESEN_SOURCE" https://github.com/SourMesen/Mesen.git "$MESEN_COMMIT"
# (MAME's history is large: its files fetched only as they're checked out)
[[ -d $MAME_SOURCE/.git ]] || git clone --filter=blob:none https://github.com/libretro/mame.git "$MAME_SOURCE" ||
    die "couldn't get MAME's source"
checkout MAME "$MAME_SOURCE" https://github.com/libretro/mame.git "$MAME_COMMIT"
elif [[ $SYSTEM == naomi ]]; then
step "Flycast source ($FLYCAST_SOURCE)"
[[ -d $FLYCAST_SOURCE/.git ]] || git clone https://github.com/flyinghead/flycast.git "$FLYCAST_SOURCE" ||
    die "couldn't get Flycast's source"
if [[ $FLYCAST_COMMIT != current ]]; then
    git -C "$FLYCAST_SOURCE" cat-file -e "$FLYCAST_COMMIT^{commit}" 2>/dev/null ||
        git -C "$FLYCAST_SOURCE" fetch --quiet origin || die "couldn't fetch Flycast to find $FLYCAST_COMMIT"
    if [[ $(git -C "$FLYCAST_SOURCE" rev-parse HEAD) != $(git -C "$FLYCAST_SOURCE" rev-parse "$FLYCAST_COMMIT^{commit}") ]]; then
        git -C "$FLYCAST_SOURCE" diff --quiet || die "$FLYCAST_SOURCE has changes of its own: commit or stash them, or build with FLYCAST_COMMIT=current"
        echo "checking out Flycast $FLYCAST_COMMIT, the commit tools/flycast-ps5.patch is made for (FLYCAST_COMMIT=current to keep yours)"
        git -C "$FLYCAST_SOURCE" -c advice.detachedHead=false checkout --quiet --detach "$FLYCAST_COMMIT"
    fi
fi
# the libraries its libretro core is built with (not SDL, breakpad, the Android and Apple ones)
git -C "$FLYCAST_SOURCE" submodule update --init --depth 1 core/deps/libchdr core/deps/glslang core/deps/xbyak \
    core/deps/Vulkan-Headers core/deps/VulkanMemoryAllocator core/deps/asio core/deps/tinygettext core/deps/rcheevos \
    core/deps/luabridge core/deps/libjuice core/deps/websocketpp core/deps/DreamPicoPort-API
git -C "$FLYCAST_SOURCE/core/deps/tinygettext" submodule update --init --depth 1
echo "using $(git -C "$FLYCAST_SOURCE" log -1 --format='%h %s')"
elif [[ $SYSTEM == saturn ]]; then
step "Ymir source ($YMIR_SOURCE)"
[[ -d $YMIR_SOURCE/.git ]] || git clone https://github.com/ymir-emu/Ymir.git "$YMIR_SOURCE" ||
    { own_copy cores && [[ -d $YMIR_SOURCE/.git ]]; } || die "couldn't get Ymir's source"
[[ -f $YMIR_SOURCE/libs/ymir-core/CMakeLists.txt ]] || die "$YMIR_SOURCE isn't a checkout of Ymir (or set YMIR_SOURCE)"
if [[ $YMIR_COMMIT != current ]]; then
    if ! git -C "$YMIR_SOURCE" cat-file -e "$YMIR_COMMIT^{commit}" 2>/dev/null; then
        git -C "$YMIR_SOURCE" fetch --quiet origin || die "couldn't fetch Ymir to find commit $YMIR_COMMIT"
    fi
    if [[ $(git -C "$YMIR_SOURCE" rev-parse HEAD) != $(git -C "$YMIR_SOURCE" rev-parse "$YMIR_COMMIT^{commit}") ]]; then
        git -C "$YMIR_SOURCE" diff --quiet && git -C "$YMIR_SOURCE" diff --cached --quiet ||
            die "$YMIR_SOURCE has changes of its own: commit or stash them, or build with YMIR_COMMIT=current"
        echo "checking out Ymir $YMIR_COMMIT, the commit the app is tested on (YMIR_COMMIT=current to keep yours)"
        git -C "$YMIR_SOURCE" -c advice.detachedHead=false checkout --quiet --detach "$YMIR_COMMIT"
    fi
fi
# the libraries Ymir's core is built with (lz4 only where the checkout has it)
subs=(vendor/fmt vendor/mio vendor/concurrentqueue vendor/xxHash vendor/libchdr vendor/stb)
grep -q 'path = vendor/lz4' "$YMIR_SOURCE/.gitmodules" 2>/dev/null && subs+=(vendor/lz4)
git -C "$YMIR_SOURCE" submodule update --init --recursive --jobs 4 "${subs[@]}"
echo "using $(git -C "$YMIR_SOURCE" log -1 --format='%h %s')"
fi

# ---------------------------------------------------------------------------------------------------------------------
step "$([[ -n $APP_NAME ]] && echo "$APP_NAME" || echo "The app")'s source ($YS_DIR)"
cd "$YS_DIR"
echo "at $(git log -1 --format='%h %s') ($(git branch --show-current || true))"
[[ -z $(git status --porcelain --untracked-files=no --ignore-submodules) ]] ||
    echo "note: uncommitted changes are built too ($(git status --short --untracked-files=no --ignore-submodules | head -n 3 | tr '\n' ' '))"

if [[ -z $APP_NAME ]]; then
    profile=src/profiles/$SYSTEM.h
    [[ -f $profile ]] || die "no $profile: check SYSTEM (saturn, pce, md, snes, vb, stereo, stub)"
    APP_NAME=$(sed -n 's/^#define SwanStationPS5_TITLE "\([A-Za-z0-9]*\)".*/\1/p' "$profile")
    TITLE_ID=$(sed -n 's/^#define SwanStationPS5_TITLE_ID "\(PPSA[0-9]*\)".*/\1/p' "$profile")
    [[ -n $APP_NAME && -n $TITLE_ID ]] || die "no name or title ID in $profile"
    echo "$APP_NAME ($TITLE_ID), from $profile"
fi

step "SwanStationPS5's submodules"
{ git submodule update --init --recursive third_party/rcheevos && git submodule update --init third_party/swanstation; } ||
    { own_copy submodules && git submodule update --init third_party/rcheevos third_party/swanstation; } ||
    die "couldn't get the submodules"

# ---------------------------------------------------------------------------------------------------------------------
# The lists of Saturn box art, title screens, gameplay pictures and bezels the app matches games against (once; delete
# assets/saturn-*-index.txt to refresh them). Covers named exactly like a disc's Redump name come without them.
# GitHub answers 60 requests an hour without a token, fewer than building every app asks for: gh's token when signed in
if [[ -z ${GITHUB_TOKEN:-} ]] && command -v gh >/dev/null 2>&1; then
    GITHUB_TOKEN=$(gh auth token 2>/dev/null || true)
    export GITHUB_TOKEN
fi
if [[ $SYSTEM == pce ]]; then
    step "PC Engine picture lists"
    if [[ -s assets/pce-boxarts-index.txt && -s assets/pcecd-boxarts-index.txt && -s assets/sgx-boxarts-index.txt ]]; then
        echo "already there"
    else
        python3 tools/make-art-index.py --pce ||
            echo "warning: the lists couldn't be written; covers still come by exact name (run again later to add them)"
    fi
elif [[ $SYSTEM == md ]] && grep -q -- '--md' tools/make-art-index.py 2>/dev/null; then
    step "MegaStation picture lists (Mega Drive, Sega CD, 32X)"
    if [[ -s assets/md-boxarts-index.txt && -s assets/32x-boxarts-index.txt && -s assets/mdcd-boxarts-index.txt ]]; then
        echo "already there"
    else
        python3 tools/make-art-index.py --md ||
            echo "warning: the lists couldn't be written; covers still come by exact name (run again later to add them)"
    fi
elif [[ $SYSTEM == stereo ]] && grep -q -- '--stereo' tools/make-art-index.py 2>/dev/null; then
    step "StereoStation picture lists (Master System, NES, Disk System, arcade)"
    if [[ -s assets/sms-boxarts-index.txt && -s assets/nes-boxarts-index.txt && -s assets/fds-boxarts-index.txt &&
          -s assets/fbneo-boxarts-index.txt ]]; then
        echo "already there"
    else
        python3 tools/make-art-index.py --stereo ||
            echo "warning: the lists couldn't be written; covers still come by exact name (run again later to add them)"
    fi
elif [[ $SYSTEM == saturn ]] && grep -q -- '--saturn' tools/make-art-index.py 2>/dev/null; then
    step "Saturn picture lists"
    if [[ -s assets/saturn-boxarts-index.txt ]]; then
        echo "already there"
    else
        python3 tools/make-art-index.py --saturn ||
            echo "warning: the lists couldn't be written; covers still come by exact name (run again later to add them)"
    fi
else
    # another system: the folders its profile names (none for StubStation)
    art() { sed -n "s/^#define $1 \"\([^\"]*\)\".*/\1/p" "src/profiles/$SYSTEM.h"; }
    prefix=$(art STATION_ART_PREFIX) thumbs=$(art STATION_THUMBNAILS)
    if [[ -n $prefix && -n $thumbs ]]; then
        step "$APP_NAME picture lists"
        if [[ -s assets/$prefix-boxarts-index.txt ]]; then
            echo "already there"
        else
            python3 tools/make-art-index.py --system "$prefix" "$thumbs" $(art STATION_BEZELS) $(art STATION_BEZEL_FOLDER) ||
                echo "warning: the lists couldn't be written; covers still come by exact name (run again later to add them)"
        fi
    fi
fi

# How many players each game takes, for the shelf's "Players: X" pill (once; delete assets/*-players-index.txt to
# refresh them). A system without such lists (the Saturn, the arcade boards) shows no pill.
case $SYSTEM in
snes | vb | pce | md | stereo)
    step "$APP_NAME player counts"
    first=$SYSTEM
    [[ $SYSTEM == stereo ]] && first=nes
    if [[ -s assets/$first-players-index.txt ]]; then
        echo "already there"
    else
        python3 tools/make-players-index.py "$SYSTEM" ||
            echo "warning: the lists couldn't be written; the shelf shows no Players pill (run again later to add them)"
    fi
    ;;
esac

# ---------------------------------------------------------------------------------------------------------------------
if [[ $SYSTEM == saturn && -n ${SATURN_BIOS:-} && -n ${SATURN_GAME:-} ]]; then
    step "PC test of the Ymir core: $SATURN_GAME"
    export YMIR_SOURCE
    bash tools/build-ymir.sh >/dev/null 2>&1 || true # downloads cereal into third_party/cereal (and checks the core builds)
    cmake -S cores/ymir/test -B build/ymir-test -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_C_COMPILER=clang-18 -DCMAKE_CXX_COMPILER=clang++-18 \
        -DYMIR_SOURCE="$YMIR_SOURCE" -DLIBRETRO_INCLUDE="$PWD/third_party/swanstation/dep/libretro-common/include" \
        -DCEREAL_INCLUDE="$PWD/third_party/cereal/include" >/dev/null
    cmake --build build/ymir-test
    build/ymir-test/ymir-core-test "$SATURN_BIOS" "$SATURN_GAME" 600 build/ymir-test/last-frame.ppm ||
        die "the PC test failed (its output says why)"
fi

if [[ $SYSTEM == md && -n ${MD_GAME:-} ]]; then
    step "PC test of the BlastEm core: $MD_GAME"
    BLASTEM_SOURCE="$BLASTEM_SOURCE" MD_BIOS="${MD_BIOS:-}" bash tools/test-blastem.sh "$MD_GAME" ||
        die "the PC test failed (its output says why)"
fi

if [[ $SYSTEM == naomi && -n ${NAOMI_GAME:-} && -n ${NAOMI_BIOS:-} ]]; then
    step "PC test of the Flycast core: $NAOMI_GAME"
    FLYCAST_SOURCE="$FLYCAST_SOURCE" bash tools/test-flycast.sh "$NAOMI_GAME" "$NAOMI_BIOS" ||
        die "the PC test failed (its output says why)"
fi

if [[ $SYSTEM == snes ]]; then
    step "PC test of the bsnes core${SNES_GAME:+: $SNES_GAME}"
    BSNES_SOURCE="$BSNES_SOURCE" bash tools/test-bsnes.sh "${SNES_GAME:-}" ||
        die "the PC test failed (its output says why)"
fi

if [[ $SYSTEM == vb && -n ${VB_GAME:-} ]]; then
    step "PC test of the Beetle VB core: $VB_GAME"
    BEETLE_VB_SOURCE="$BEETLE_VB_SOURCE" bash tools/test-beetle-vb.sh "$VB_GAME" ||
        die "the PC test failed (its output says why)"
fi

step "Building $APP_NAME"
export YMIR_SOURCE GEARGRAFX_SOURCE BLASTEM_SOURCE BSNES_SOURCE BEETLE_VB_SOURCE GEARSYSTEM_SOURCE MESEN_SOURCE SYSTEM
export MAME_SOURCE FLYCAST_SOURCE
make

zip=dist/$TITLE_ID.zip
[[ -f $zip ]] || die "the build finished but there is no $zip"
step "Done"
echo "App folder: $YS_DIR/dist/$TITLE_ID"
echo "Package:    $YS_DIR/$zip"
# this build's release zip only (earlier versions' stay in dist/ until deleted)
profile=src/profiles/$SYSTEM.h
version=$(sed -n 's/^#define SwanStationPS5_VERSION "\([A-Za-z0-9._-]*\)".*/\1/p' "$profile" 2>/dev/null | head -n 1)
    [[ -z $version || -z ${RC:-} ]] || version+="-rc$RC" # a release candidate (RC=N)
    [[ -z $version || -z ${BETA:-} ]] || version+="-beta$BETA" # a beta (BETA=N)
    [[ -z $version || -z ${DEV:-} ]] || version+="-dev$DEV" # a development build (DEV=N)
release=dist/$APP_NAME-PS5-v$version.zip
if [[ -n $version && -f $release ]]; then echo "Release:    $YS_DIR/$release (attach this one to a GitHub release)"; fi
