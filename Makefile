# SwanStationPS5 - Linux/WSL build entry points (based on ps5-native-app-boilerplate).
# Copyright (C) 2026 BlackBearReloaded
# SPDX-License-Identifier: GPL-3.0-or-later

SHELL := /bin/bash
.DEFAULT_GOAL := app

-include .env

# Station: which system's app to build (its profile is src/profiles/<SYSTEM>.h): stub, StubStation with the test core
# (the default: its README and case art are the repository's own, at the top), saturn (YmirStation, Ymir),
# pce (TurboStation, Geargrafx), md (MegaStation, BlastEm) or snes (CycleStation, bsnes), each in systems/<SYSTEM>/
# with its own title ID, data folder, sce_sys art, README and case art (over the top-level assets).
# The top-level sce_sys is the repository's own app's (StubStation's here; each app's repository gets its own there,
# tools/station/release-one.sh), for what reads a repository for its app: homebrew stores. The builds don't use it.
SYSTEM ?= stub
ifeq ($(SYSTEM),saturn)
STATION_DEFINITIONS :=
APP_PARAM ?= systems/saturn/sce_sys/param.json
APP_SCE_SYS ?= systems/saturn/sce_sys
APP_ASSETS_OVERLAY ?= systems/saturn/assets
APP_THIRD_PARTY ?= systems/saturn/THIRD-PARTY.txt
else ifeq ($(SYSTEM),pce)
STATION_DEFINITIONS := STATION_SYSTEM_PCE=1
APP_CORE ?= geargrafx
APP_PARAM ?= systems/pce/sce_sys/param.json
APP_SCE_SYS ?= systems/pce/sce_sys
else ifeq ($(SYSTEM),stub)
# StubStation: the built-in test core (src/core/stub_core.c), no emulator to build
STATION_DEFINITIONS := STATION_SYSTEM_STUB=1
APP_CORE ?= stub
APP_PARAM ?= systems/stub/sce_sys/param.json
APP_SCE_SYS ?= systems/stub/sce_sys
APP_ASSETS_OVERLAY ?=
else ifeq ($(SYSTEM),md)
# MegaStation: BlastEm, the Mega Drive / Genesis and Sega CD emulator
STATION_DEFINITIONS := STATION_SYSTEM_MD=1
APP_CORE ?= blastem
APP_PARAM ?= systems/md/sce_sys/param.json
APP_SCE_SYS ?= systems/md/sce_sys
else ifeq ($(SYSTEM),snes)
# CycleStation: bsnes, the cycle-accurate Super Nintendo emulator
STATION_DEFINITIONS := STATION_SYSTEM_SNES=1
APP_CORE ?= bsnes
APP_PARAM ?= systems/snes/sce_sys/param.json
APP_SCE_SYS ?= systems/snes/sce_sys
else ifeq ($(SYSTEM),vb)
# RedStation: the Virtual Boy, Beetle VB (tools/build-beetle-vb.sh), its eyes in 3D (src/core/stereo.c)
STATION_DEFINITIONS := STATION_SYSTEM_VB=1
APP_CORE ?= beetle-vb
APP_PARAM ?= systems/vb/sce_sys/param.json
APP_SCE_SYS ?= systems/vb/sce_sys
else ifeq ($(SYSTEM),stereo)
# StereoStation: the 3D games of the Master System (Gearsystem), the NES and Famicom (Mesen) and the arcade (MAME), in 3D
# (src/core/stereo_rgb.c)
STATION_DEFINITIONS := STATION_SYSTEM_STEREO=1
APP_CORE ?= stereo
APP_PARAM ?= systems/stereo/sce_sys/param.json
APP_SCE_SYS ?= systems/stereo/sce_sys
else ifeq ($(SYSTEM),naomi)
# NaomiStation: Sega's Naomi, Naomi 2 and Atomiswave arcade boards, Flycast (tools/build-flycast.sh), drawing through Vulkan
STATION_DEFINITIONS := STATION_SYSTEM_NAOMI=1
APP_CORE ?= flycast
APP_PARAM ?= systems/naomi/sce_sys/param.json
APP_SCE_SYS ?= systems/naomi/sce_sys
else ifeq ($(SYSTEM),odin)
# OdinStation: Odin (the Gaelco 3D board for now), through cores/odin/odin_libretro.cpp; APP_CORE=stub for the test core
STATION_DEFINITIONS := STATION_SYSTEM_ODIN=1
APP_CORE ?= odin
APP_PARAM ?= systems/odin/sce_sys/param.json
APP_SCE_SYS ?= systems/odin/sce_sys
else ifeq ($(SYSTEM),chihiro)
# ChihiroStation: Sega Chihiro, xbased's core (tools/build-xbased.sh, cores/xbased), drawing through Vulkan;
# APP_CORE=stub for the test core
STATION_DEFINITIONS := STATION_SYSTEM_CHIHIRO=1
APP_CORE ?= xbased
APP_PARAM ?= systems/chihiro/sce_sys/param.json
APP_SCE_SYS ?= systems/chihiro/sce_sys
# NEW-STATION: a new system's block goes here (tools/new-station.py writes it)
else
$(error SYSTEM must be saturn, pce, md, snes, vb, stereo, naomi, odin, chihiro or stub (or a system tools/new-station.py added))
endif
export SYSTEM
# RC=N: a release candidate, its version X.Y.Z-rcN (src/SwanStationPS5.h), its zip <App>-PS5-vX.Y.Z-rcN.zip
ifneq ($(RC),)
ifeq ($(shell echo '$(RC)' | grep -xE '[1-9][0-9]*'),)
$(error RC must be a number from 1: RC=1 builds X.Y.Z-rc1)
endif
STATION_DEFINITIONS += STATION_RC=$(RC)
endif
export RC
# BETA=N: a beta, the same way: X.Y.Z-betaN, its zip <App>-PS5-vX.Y.Z-betaN.zip (not with RC)
ifneq ($(BETA),)
ifneq ($(RC),)
$(error RC and BETA together: one or the other)
endif
ifeq ($(shell echo '$(BETA)' | grep -xE '[1-9][0-9]*'),)
$(error BETA must be a number from 1: BETA=1 builds X.Y.Z-beta1)
endif
STATION_DEFINITIONS += STATION_BETA=$(BETA)
endif
export BETA
# DEV=N: a development build, the same way: X.Y.Z-devN, its zip <App>-PS5-vX.Y.Z-devN.zip (not with RC or BETA)
ifneq ($(DEV),)
ifneq ($(RC)$(BETA),)
$(error DEV with RC or BETA: one of them)
endif
ifeq ($(shell echo '$(DEV)' | grep -xE '[1-9][0-9]*'),)
$(error DEV must be a number from 1: DEV=1 builds X.Y.Z-dev1)
endif
STATION_DEFINITIONS += STATION_DEV=$(DEV)
endif
export DEV

# v2: Vulkan through the linked RADV driver (APP_VULKAN=0 builds without it).
APP_VULKAN ?= 1
ifeq ($(APP_VULKAN),1)
APP_DEFINITIONS ?= SwanStationPS5_HAVE_CURL=1 SwanStationPS5_VULKAN=1 $(STATION_DEFINITIONS)
SwanStationPS5_VULKAN_INCLUDE := .deps/native/radv-release/include
else
APP_DEFINITIONS ?= SwanStationPS5_HAVE_CURL=1 $(STATION_DEFINITIONS)
endif
# RetroAchievements: rcheevos (MIT), built by tools/build-rcheevos.sh.
SwanStationPS5_RCHEEVOS := build/rcheevos-ps5/librcheevos.a
# Games on NFS servers: libnfs (LGPL-2.1-or-later), built by tools/build-libnfs.sh.
SwanStationPS5_LIBNFS := build/libnfs-ps5/libnfs.a
# YmirStation: the emulator. ymir (Ymir, the Sega Saturn emulator: tools/build-ymir.sh) is the only one built and linked;
# swanstation builds SwanStationPS5 as it was. src/SwanStationPS5.h picks the same core (SwanStationPS5_CORE_YMIR).
# geargrafx (SYSTEM=pce): Geargrafx, the PC Engine emulator, built by tools/build-geargrafx.sh.
# blastem (SYSTEM=md): BlastEm, the Mega Drive / Genesis and Sega CD emulator, built by tools/build-blastem.sh.
# bsnes (SYSTEM=snes): bsnes, the Super Nintendo emulator, built by tools/build-bsnes.sh.
# beetle-vb (SYSTEM=vb): Beetle VB, Mednafen's Virtual Boy emulator, built by tools/build-beetle-vb.sh.
APP_CORE ?= ymir
ifeq ($(APP_CORE),geargrafx)
# libchdr's headers are Geargrafx's own, copied by tools/build-geargrafx.sh (src/ra/chd_reader.c calls its gg_chd_*)
SwanStationPS5_CHDR_INCLUDE := build/geargrafx-ps5/include
SwanStationPS5_GEARGRAFX := build/geargrafx-ps5/libgeargrafx.a
# as the Saturn's: the PS1 data the app doesn't use, and the Saturn's picture lists
APP_ASSETS_EXCLUDE ?= sbi_files cheats-index.txt chtdb-index.txt chtdb-patches-index.txt bezels-index.txt \
	boxarts-index.txt snaps-index.txt titles-index.txt game-kinds.txt game-tips.txt qr-github.png \
	saturn-bezels-index.txt saturn-boxarts-index.txt saturn-snaps-index.txt saturn-titles-index.txt \
	md-bezels-index.txt md-boxarts-index.txt md-snaps-index.txt md-titles-index.txt \
	mdcd-bezels-index.txt mdcd-boxarts-index.txt mdcd-snaps-index.txt mdcd-titles-index.txt \
	32x-bezels-index.txt 32x-boxarts-index.txt 32x-snaps-index.txt 32x-titles-index.txt \
	snes-bezels-index.txt snes-boxarts-index.txt snes-snaps-index.txt snes-titles-index.txt \
	fonts/IBMPlexSans-400.ttf fonts/IBMPlexSans-600.ttf fonts/Fraunces-600.ttf fonts/WorkSans-400.ttf \
	fonts/FiraSans-400.ttf fonts/FiraSans-600.ttf \
	fonts/Roboto-400.ttf fonts/Roboto-600.ttf case_lidback_tall.png case_spine.png \
	case_dvd_spine.png case_cart_md.png case_cart_32x.png case_cart_snes.png case_cart_sfc.png
# TurboStation's case art and its HuCard (tools/make-ymirstation-case-textures.py --system pce) and its theme fonts
# (tools/make-turbostation-fonts.py), over the shared assets; YmirStation's theme fonts left out above
APP_ASSETS_OVERLAY ?= systems/pce/assets
GEARGRAFX_SOURCE ?= third_party/geargrafx
APP_CORE_LICENSES ?= $(GEARGRAFX_SOURCE)/LICENSE:LICENSE-Geargrafx.txt
APP_THIRD_PARTY ?= systems/pce/THIRD-PARTY.txt
else ifeq ($(APP_CORE),stub)
# the tall case's pictures, left out of a system whose profile keeps every game in a jewel case (STATION_JEWEL_ONLY)
ifeq ($(shell grep -q '^.define STATION_JEWEL_ONLY' src/profiles/$(SYSTEM).h 2>/dev/null && echo yes),yes)
STATION_TALL_ART_EXCLUDE := case_lidback_tall.png case_spine.png
endif
# StubStation: the built-in test core, no emulator archive and no libchdr (src/ra/chd_reader.c does without); the PS1's,
# the Saturn's and the PC Engine's data left out, as are YmirStation's and TurboStation's theme fonts
APP_ASSETS_EXCLUDE ?= sbi_files cheats-index.txt chtdb-index.txt chtdb-patches-index.txt bezels-index.txt \
	boxarts-index.txt snaps-index.txt titles-index.txt game-kinds.txt game-tips.txt qr-github.png \
	saturn-bezels-index.txt saturn-boxarts-index.txt saturn-snaps-index.txt saturn-titles-index.txt \
	pce-bezels-index.txt pce-boxarts-index.txt pce-snaps-index.txt pce-titles-index.txt \
	pcecd-bezels-index.txt pcecd-boxarts-index.txt pcecd-snaps-index.txt pcecd-titles-index.txt \
	sgx-bezels-index.txt sgx-boxarts-index.txt sgx-snaps-index.txt sgx-titles-index.txt \
	md-bezels-index.txt md-boxarts-index.txt md-snaps-index.txt md-titles-index.txt \
	mdcd-bezels-index.txt mdcd-boxarts-index.txt mdcd-snaps-index.txt mdcd-titles-index.txt \
	32x-bezels-index.txt 32x-boxarts-index.txt 32x-snaps-index.txt 32x-titles-index.txt \
	snes-bezels-index.txt snes-boxarts-index.txt snes-snaps-index.txt snes-titles-index.txt \
	fonts/IBMPlexSans-400.ttf fonts/IBMPlexSans-600.ttf fonts/Fraunces-600.ttf fonts/WorkSans-400.ttf \
	$(STATION_TALL_ART_EXCLUDE)
# its case art and no-cover picture (tools/make-station-art.py, tools/make-ymirstation-case-textures.py --system), over
# the shared assets. A new system (tools/new-station.py) builds this way, with its own folder, until its emulator is in.
APP_ASSETS_OVERLAY ?= systems/$(SYSTEM)/assets
APP_THIRD_PARTY ?= systems/$(SYSTEM)/THIRD-PARTY.txt
APP_CORE_LICENSES ?= LICENSE:LICENSE-$(SYSTEM).txt
else ifeq ($(APP_CORE),xbased)
# ChihiroStation: xbased's archive (tools/build-xbased.sh: xbased, its Vulkan renderer and its libchdr inside, the
# libretro core cores/xbased/xbased_libretro.c); no libchdr of the app's; the other systems' data left out
SwanStationPS5_XBASED := build/xbased-ps5/libxbased.a
STATION_DEFINITIONS += STATION_XBASED=1
APP_ASSETS_EXCLUDE ?= sbi_files cheats-index.txt chtdb-index.txt chtdb-patches-index.txt bezels-index.txt \
	boxarts-index.txt snaps-index.txt titles-index.txt game-kinds.txt game-tips.txt qr-github.png \
	saturn-bezels-index.txt saturn-boxarts-index.txt saturn-snaps-index.txt saturn-titles-index.txt \
	pce-bezels-index.txt pce-boxarts-index.txt pce-snaps-index.txt pce-titles-index.txt \
	pcecd-bezels-index.txt pcecd-boxarts-index.txt pcecd-snaps-index.txt pcecd-titles-index.txt \
	sgx-bezels-index.txt sgx-boxarts-index.txt sgx-snaps-index.txt sgx-titles-index.txt \
	md-bezels-index.txt md-boxarts-index.txt md-snaps-index.txt md-titles-index.txt \
	mdcd-bezels-index.txt mdcd-boxarts-index.txt mdcd-snaps-index.txt mdcd-titles-index.txt \
	32x-bezels-index.txt 32x-boxarts-index.txt 32x-snaps-index.txt 32x-titles-index.txt \
	snes-bezels-index.txt snes-boxarts-index.txt snes-snaps-index.txt snes-titles-index.txt \
	fonts/IBMPlexSans-400.ttf fonts/IBMPlexSans-600.ttf fonts/Fraunces-600.ttf fonts/WorkSans-400.ttf
APP_ASSETS_OVERLAY ?= systems/chihiro/assets
APP_THIRD_PARTY ?= systems/chihiro/THIRD-PARTY.txt
# xbased's licence, the GPL's text it points to, the licences of the parts it takes from other projects
# (its licenses/), our patch to it (the source of what differs from its release) and where the source is
APP_CORE_LICENSES ?= build/xbased-ps5/src/LICENSE:LICENSE-xbased.txt build/xbased-ps5/src/COPYING:COPYING-GPL-3.0.txt \
	build/xbased-ps5/src/licenses/GPL-2.0.txt:xbased-GPL-2.0.txt \
	build/xbased-ps5/src/licenses/LGPL-2.1.txt:xbased-LGPL-2.1.txt \
	build/xbased-ps5/src/licenses/adpcm-xq.license.txt:xbased-adpcm-xq.license.txt \
	build/xbased-ps5/src/licenses/libchdr.license.txt:xbased-libchdr.license.txt \
	build/xbased-ps5/src/licenses/zlib.license.txt:xbased-zlib.license.txt \
	build/xbased-ps5/src/licenses/zstd.license.txt:xbased-zstd.license.txt \
	build/xbased-ps5/src/licenses/LZMA-SDK.license.txt:xbased-LZMA-SDK.license.txt \
	build/xbased-ps5/src/licenses/xxHash.license.txt:xbased-xxHash.license.txt \
	build/xbased-ps5/src/licenses/Zydis.license.txt:xbased-Zydis.license.txt \
	build/xbased-ps5/src/licenses/Zycore.license.txt:xbased-Zycore.license.txt \
	build/xbased-ps5/src/licenses/volk.license.txt:xbased-volk.license.txt \
	build/xbased-ps5/src/licenses/glslang.license.txt:xbased-glslang.license.txt \
	build/xbased-ps5/src/licenses/SPIRV-Reflect.license.txt:xbased-SPIRV-Reflect.license.txt \
	build/xbased-ps5/src/licenses/nv2a_vsh_cpu.license.txt:xbased-nv2a_vsh_cpu.license.txt \
	build/xbased-ps5/src/licenses/amd-fsr1.license.txt:xbased-amd-fsr1.license.txt \
	cores/xbased/patches/0001-ps5-host.patch:xbased-ps5-host.patch systems/chihiro/SOURCE.txt:SOURCE.txt
else ifeq ($(APP_CORE),odin)
# OdinStation: Odin's archive (tools/build-odin.sh) and, as StubStation's, no libchdr; the other systems' data left out.
# Odin's game list (odin-games.json) is copied into systems/odin/assets by tools/build-odin.sh and goes with the art.
SwanStationPS5_ODIN := build/odin-ps5/libodin.a
APP_ASSETS_EXCLUDE ?= sbi_files cheats-index.txt chtdb-index.txt chtdb-patches-index.txt bezels-index.txt \
	boxarts-index.txt snaps-index.txt titles-index.txt game-kinds.txt game-tips.txt qr-github.png \
	saturn-bezels-index.txt saturn-boxarts-index.txt saturn-snaps-index.txt saturn-titles-index.txt \
	pce-bezels-index.txt pce-boxarts-index.txt pce-snaps-index.txt pce-titles-index.txt \
	pcecd-bezels-index.txt pcecd-boxarts-index.txt pcecd-snaps-index.txt pcecd-titles-index.txt \
	sgx-bezels-index.txt sgx-boxarts-index.txt sgx-snaps-index.txt sgx-titles-index.txt \
	md-bezels-index.txt md-boxarts-index.txt md-snaps-index.txt md-titles-index.txt \
	mdcd-bezels-index.txt mdcd-boxarts-index.txt mdcd-snaps-index.txt mdcd-titles-index.txt \
	32x-bezels-index.txt 32x-boxarts-index.txt 32x-snaps-index.txt 32x-titles-index.txt \
	snes-bezels-index.txt snes-boxarts-index.txt snes-snaps-index.txt snes-titles-index.txt \
	fonts/IBMPlexSans-400.ttf fonts/IBMPlexSans-600.ttf fonts/Fraunces-600.ttf fonts/WorkSans-400.ttf
APP_ASSETS_OVERLAY ?= systems/odin/assets
APP_THIRD_PARTY ?= systems/odin/THIRD-PARTY.txt
ODIN_SOURCE ?= third_party/odin
APP_CORE_LICENSES ?= $(ODIN_SOURCE)/LICENSE:LICENSE-Odin.txt
else ifeq ($(APP_CORE),blastem)
# MegaStation: BlastEm's libretro core and its libchdr (headers copied by tools/build-blastem.sh, for src/ra/chd_reader.c's
# md_chd_*); the PS1's, the Saturn's and the PC Engine's data left out, as are the other apps' theme fonts
SwanStationPS5_CHDR_INCLUDE := build/blastem-ps5/include
SwanStationPS5_BLASTEM := build/blastem-ps5/libblastem.a
APP_ASSETS_EXCLUDE ?= sbi_files cheats-index.txt chtdb-index.txt chtdb-patches-index.txt bezels-index.txt \
	boxarts-index.txt snaps-index.txt titles-index.txt game-kinds.txt game-tips.txt qr-github.png \
	saturn-bezels-index.txt saturn-boxarts-index.txt saturn-snaps-index.txt saturn-titles-index.txt \
	pce-bezels-index.txt pce-boxarts-index.txt pce-snaps-index.txt pce-titles-index.txt \
	pcecd-bezels-index.txt pcecd-boxarts-index.txt pcecd-snaps-index.txt pcecd-titles-index.txt \
	sgx-bezels-index.txt sgx-boxarts-index.txt sgx-snaps-index.txt sgx-titles-index.txt \
	snes-bezels-index.txt snes-boxarts-index.txt snes-snaps-index.txt snes-titles-index.txt \
	fonts/IBMPlexSans-400.ttf fonts/IBMPlexSans-600.ttf fonts/Fraunces-600.ttf fonts/WorkSans-400.ttf \
	case_cart_snes.png case_cart_sfc.png
# its case art (tall and jewel) and no-cover picture, over the shared assets
APP_ASSETS_OVERLAY ?= systems/md/assets
BLASTEM_SOURCE ?= third_party/blastem
APP_CORE_LICENSES ?= $(BLASTEM_SOURCE)/COPYING:LICENSE-BlastEm.txt
APP_THIRD_PARTY ?= systems/md/THIRD-PARTY.txt
else ifeq ($(APP_CORE),bsnes)
# CycleStation: bsnes's libretro core (tools/build-bsnes.sh), no libchdr (src/ra/chd_reader.c does without); the other
# systems' data and theme fonts left out, and the tall case's pictures (every game is in a box)
SwanStationPS5_BSNES := build/bsnes-ps5/libbsnes.a
APP_ASSETS_EXCLUDE ?= sbi_files cheats-index.txt chtdb-index.txt chtdb-patches-index.txt bezels-index.txt \
	boxarts-index.txt snaps-index.txt titles-index.txt game-kinds.txt game-tips.txt qr-github.png \
	saturn-bezels-index.txt saturn-boxarts-index.txt saturn-snaps-index.txt saturn-titles-index.txt \
	pce-bezels-index.txt pce-boxarts-index.txt pce-snaps-index.txt pce-titles-index.txt \
	pcecd-bezels-index.txt pcecd-boxarts-index.txt pcecd-snaps-index.txt pcecd-titles-index.txt \
	sgx-bezels-index.txt sgx-boxarts-index.txt sgx-snaps-index.txt sgx-titles-index.txt \
	md-bezels-index.txt md-boxarts-index.txt md-snaps-index.txt md-titles-index.txt \
	mdcd-bezels-index.txt mdcd-boxarts-index.txt mdcd-snaps-index.txt mdcd-titles-index.txt \
	32x-bezels-index.txt 32x-boxarts-index.txt 32x-snaps-index.txt 32x-titles-index.txt \
	fonts/IBMPlexSans-400.ttf fonts/IBMPlexSans-600.ttf fonts/Fraunces-600.ttf fonts/WorkSans-400.ttf \
	case_lidback_tall.png case_spine.png case_cart_md.png case_cart_32x.png
APP_ASSETS_OVERLAY ?= systems/snes/assets
BSNES_SOURCE ?= third_party/bsnes
APP_CORE_LICENSES ?= $(BSNES_SOURCE)/LICENSE.txt:LICENSE-bsnes.txt $(BSNES_SOURCE)/GPLv3.txt:LICENSE-bsnes-GPLv3.txt
APP_THIRD_PARTY ?= systems/snes/THIRD-PARTY.txt
else ifeq ($(APP_CORE),beetle-vb)
# RedStation: Beetle VB's libretro core (tools/build-beetle-vb.sh), no libchdr (src/ra/chd_reader.c does without); the
# other systems' data and theme fonts left out, and the tall case's and the other systems' cartridges' pictures
SwanStationPS5_BEETLE_VB := build/beetle-vb-ps5/libbeetlevb.a
APP_ASSETS_EXCLUDE ?= sbi_files cheats-index.txt chtdb-index.txt chtdb-patches-index.txt bezels-index.txt \
	boxarts-index.txt snaps-index.txt titles-index.txt game-kinds.txt game-tips.txt qr-github.png \
	saturn-bezels-index.txt saturn-boxarts-index.txt saturn-snaps-index.txt saturn-titles-index.txt \
	pce-bezels-index.txt pce-boxarts-index.txt pce-snaps-index.txt pce-titles-index.txt \
	pcecd-bezels-index.txt pcecd-boxarts-index.txt pcecd-snaps-index.txt pcecd-titles-index.txt \
	sgx-bezels-index.txt sgx-boxarts-index.txt sgx-snaps-index.txt sgx-titles-index.txt \
	md-bezels-index.txt md-boxarts-index.txt md-snaps-index.txt md-titles-index.txt \
	mdcd-bezels-index.txt mdcd-boxarts-index.txt mdcd-snaps-index.txt mdcd-titles-index.txt \
	32x-bezels-index.txt 32x-boxarts-index.txt 32x-snaps-index.txt 32x-titles-index.txt \
	snes-bezels-index.txt snes-boxarts-index.txt snes-snaps-index.txt snes-titles-index.txt \
	fonts/IBMPlexSans-400.ttf fonts/IBMPlexSans-600.ttf fonts/Fraunces-600.ttf fonts/WorkSans-400.ttf \
	case_lidback_tall.png case_spine.png case_dvd_spine.png case_cart_md.png case_cart_32x.png case_cart_snes.png \
	case_cart_sfc.png
APP_ASSETS_OVERLAY ?= systems/vb/assets
BEETLE_VB_SOURCE ?= third_party/beetle-vb
APP_CORE_LICENSES ?= $(BEETLE_VB_SOURCE)/COPYING:LICENSE-Beetle-VB.txt
APP_THIRD_PARTY ?= systems/vb/THIRD-PARTY.txt
else ifeq ($(APP_CORE),stereo)
# StereoStation: Gearsystem's and Mesen's libretro cores (tools/build-gearsystem.sh, tools/build-mesen.sh), no libchdr
# (src/ra/chd_reader.c does without); the other systems' data and theme fonts left out, and the other systems'
# cartridges' pictures
SwanStationPS5_STEREO := build/gearsystem-ps5/libgearsystem.a build/mesen-ps5/libmesen.a build/mame-ps5/libmame.a
APP_ASSETS_EXCLUDE ?= sbi_files cheats-index.txt chtdb-index.txt chtdb-patches-index.txt bezels-index.txt \
	boxarts-index.txt snaps-index.txt titles-index.txt game-kinds.txt game-tips.txt qr-github.png \
	saturn-bezels-index.txt saturn-boxarts-index.txt saturn-snaps-index.txt saturn-titles-index.txt \
	pce-bezels-index.txt pce-boxarts-index.txt pce-snaps-index.txt pce-titles-index.txt \
	pcecd-bezels-index.txt pcecd-boxarts-index.txt pcecd-snaps-index.txt pcecd-titles-index.txt \
	sgx-bezels-index.txt sgx-boxarts-index.txt sgx-snaps-index.txt sgx-titles-index.txt \
	md-bezels-index.txt md-boxarts-index.txt md-snaps-index.txt md-titles-index.txt \
	mdcd-bezels-index.txt mdcd-boxarts-index.txt mdcd-snaps-index.txt mdcd-titles-index.txt \
	32x-bezels-index.txt 32x-boxarts-index.txt 32x-snaps-index.txt 32x-titles-index.txt \
	snes-bezels-index.txt snes-boxarts-index.txt snes-snaps-index.txt snes-titles-index.txt \
	fonts/IBMPlexSans-400.ttf fonts/IBMPlexSans-600.ttf fonts/Fraunces-600.ttf fonts/WorkSans-400.ttf \
	case_cart_md.png case_cart_32x.png case_cart_snes.png case_cart_sfc.png
APP_ASSETS_OVERLAY ?= systems/stereo/assets
GEARSYSTEM_SOURCE ?= third_party/gearsystem
MESEN_SOURCE ?= third_party/mesen
MAME_SOURCE ?= third_party/mame
APP_CORE_LICENSES ?= $(GEARSYSTEM_SOURCE)/LICENSE:LICENSE-Gearsystem.txt $(MESEN_SOURCE)/LICENSE:LICENSE-Mesen.txt \
	$(MAME_SOURCE)/COPYING:LICENSE-MAME.txt
APP_THIRD_PARTY ?= systems/stereo/THIRD-PARTY.txt
else ifeq ($(APP_CORE),flycast)
# NaomiStation: Flycast's libretro core (tools/build-flycast.sh), its own libchdr kept inside (src/ra/chd_reader.c does
# without); the other systems' data left out (its themes use IBM Plex Sans, Fraunces and Work Sans: kept)
SwanStationPS5_FLYCAST := build/flycast-ps5/libflycast.a
APP_ASSETS_EXCLUDE ?= sbi_files cheats-index.txt chtdb-index.txt chtdb-patches-index.txt bezels-index.txt \
	boxarts-index.txt snaps-index.txt titles-index.txt game-kinds.txt game-tips.txt qr-github.png \
	saturn-bezels-index.txt saturn-boxarts-index.txt saturn-snaps-index.txt saturn-titles-index.txt \
	pce-bezels-index.txt pce-boxarts-index.txt pce-snaps-index.txt pce-titles-index.txt \
	pcecd-bezels-index.txt pcecd-boxarts-index.txt pcecd-snaps-index.txt pcecd-titles-index.txt \
	sgx-bezels-index.txt sgx-boxarts-index.txt sgx-snaps-index.txt sgx-titles-index.txt \
	md-bezels-index.txt md-boxarts-index.txt md-snaps-index.txt md-titles-index.txt \
	mdcd-bezels-index.txt mdcd-boxarts-index.txt mdcd-snaps-index.txt mdcd-titles-index.txt \
	32x-bezels-index.txt 32x-boxarts-index.txt 32x-snaps-index.txt 32x-titles-index.txt \
	snes-bezels-index.txt snes-boxarts-index.txt snes-snaps-index.txt snes-titles-index.txt \
	case_cart_md.png case_cart_32x.png case_cart_snes.png case_cart_sfc.png
APP_ASSETS_OVERLAY ?= systems/naomi/assets
FLYCAST_SOURCE ?= third_party/flycast
APP_CORE_LICENSES ?= $(FLYCAST_SOURCE)/LICENSE:LICENSE-Flycast.txt
APP_THIRD_PARTY ?= systems/naomi/THIRD-PARTY.txt
else ifeq ($(APP_CORE),ymir)
# libretro.h still comes from SwanStation's source (headers only); libchdr's headers are Ymir's own, copied by
# tools/build-ymir.sh, so src/ra/chd_reader.c reads its structures as the libchdr it calls lays them out.
SwanStationPS5_CHDR_INCLUDE := build/ymir-ps5/include
SwanStationPS5_YMIR := build/ymir-ps5/libymir.a
# PS1 data the Saturn app doesn't use, left out of its folder: LibCrypt patches, PS1 cheat lists, the PS1 artwork lists
# (the Saturn's are saturn-*-index.txt), PS1 game kinds and tips, SwanStationPS5's theme fonts (YmirStation's themes have
# their own). The app does without each of them.
APP_ASSETS_EXCLUDE ?= sbi_files cheats-index.txt chtdb-index.txt chtdb-patches-index.txt bezels-index.txt \
	boxarts-index.txt snaps-index.txt titles-index.txt game-kinds.txt game-tips.txt qr-github.png \
	pce-bezels-index.txt pce-boxarts-index.txt pce-snaps-index.txt pce-titles-index.txt \
	pcecd-bezels-index.txt pcecd-boxarts-index.txt pcecd-snaps-index.txt pcecd-titles-index.txt \
	sgx-bezels-index.txt sgx-boxarts-index.txt sgx-snaps-index.txt sgx-titles-index.txt \
	md-bezels-index.txt md-boxarts-index.txt md-snaps-index.txt md-titles-index.txt \
	mdcd-bezels-index.txt mdcd-boxarts-index.txt mdcd-snaps-index.txt mdcd-titles-index.txt \
	32x-bezels-index.txt 32x-boxarts-index.txt 32x-snaps-index.txt 32x-titles-index.txt \
	snes-bezels-index.txt snes-boxarts-index.txt snes-snaps-index.txt snes-titles-index.txt \
	fonts/IBMPlexSans-400.ttf fonts/IBMPlexSans-600.ttf fonts/Fraunces-600.ttf fonts/WorkSans-400.ttf \
	case_dvd_spine.png case_cart_md.png case_cart_32x.png case_cart_snes.png case_cart_sfc.png
# The licences of what is built in: Ymir (GPL-3.0) instead of SwanStation, which isn't
YMIR_SOURCE ?= third_party/ymir
APP_CORE_LICENSES ?= $(YMIR_SOURCE)/LICENSE:LICENSE-Ymir.txt
else
SwanStationPS5_CHDR_INCLUDE := third_party/swanstation/dep/libchdr/include
endif
# Every Station app's param.json asks for VRR (attribute3 524352: the PS5 then offers 60 Hz modes the TV follows). A
# second package with another attribute3 (APP_COMPAT_ATTRIBUTE3, tools/build.sh: dist/120hz/) is built only when set: 64
# alone only takes VRR away, and the flag that gives a fixed 120 Hz is not known yet.
APP_INCLUDE_PATHS ?= third_party/swanstation/dep/libretro-common/include third_party/stb examples/update-check third_party/rcheevos/include $(SwanStationPS5_CHDR_INCLUDE) third_party/libnfs/include third_party/libnfs/mount $(SwanStationPS5_VULKAN_INCLUDE)
ifeq ($(APP_VULKAN),1)
ifeq ($(APP_CORE),swanstation)
# SwanStation (Vulkan renderer), built by tools/build-swanstation.sh
SwanStationPS5_SWANSTATION := build/swanstation-ps5/libswanstation.a
endif
# Frame generation (AMD FSR 3's frame interpolation, from PS5SX2), built by tools/build-framegen.sh
SwanStationPS5_FRAMEGEN := build/framegen-ps5/libframegen.a
endif
APP_STATIC_ARCHIVES ?= $(SwanStationPS5_LIBNFS) $(SwanStationPS5_RCHEEVOS) $(SwanStationPS5_YMIR) $(SwanStationPS5_GEARGRAFX) $(SwanStationPS5_ODIN) $(SwanStationPS5_BLASTEM) $(SwanStationPS5_BSNES) $(SwanStationPS5_BEETLE_VB) $(SwanStationPS5_STEREO) $(SwanStationPS5_FLYCAST) $(SwanStationPS5_XBASED) $(SwanStationPS5_SWANSTATION) $(SwanStationPS5_FRAMEGEN)
APP_RUNTIME_MODULES ?=
# fcntl: console_curl. The allocator family: ps5_heap.c (the C heap is too small). The file family: src/nfs/nfs.cpp
# (a game on an /nfs share is read through libnfs by the scan and by the core alike).
APP_WRAP_SYMBOLS ?= fcntl malloc free calloc realloc reallocf memalign posix_memalign aligned_alloc malloc_usable_size \
	fopen fclose fread fseek fseeko ftell ftello rewind feof ferror fileno fgetc getc fgets fflush setvbuf flockfile \
	funlockfile open close read pread lseek fstat stat lstat access realpath opendir readdir closedir
APP_SOURCE_DIR ?=
APP_PARAM ?=
APP_SCE_SYS ?=
APP_ASSETS ?= assets
APP_ROOT_FILES ?=
# Lapy elevation: needed to list /data/SwanStationPS5 under ShadowMountPlus.
APP_LAPY_HELPER ?= 1
PACBREW_PACKAGES ?= sdl2 libcurl
PACBREW_INCLUDE_PATHS ?=
PACBREW_STATIC_ARCHIVES ?=
PS5_HOST ?=
FTP_PORT ?= 2121
DEPLOY_FORMAT ?= folder
PS5_FTP_USER ?= anonymous
PS5_FTP_PASSWORD ?= codex
DEPLOY_DRY_RUN ?= 0
TITLE_ID ?=
APP_NAME ?=
APP_CATEGORY ?= game
CONTENT_SUFFIX ?=
HOST_CC ?= clang
HOST_CXX ?= clang++
HOST_CC ?= clang
HOST_TEST_CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
	-ffunction-sections -fdata-sections
HOST_TEST_CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror \
	-ffunction-sections -fdata-sections
HOST_TEST_LDFLAGS ?= -Wl,--gc-sections
HOST_SDL_CFLAGS ?= $(shell pkg-config --cflags sdl2)
HOST_SDL_LIBS ?= $(shell pkg-config --libs sdl2)
GTEST_ARGS ?=
BUILD_JOBS ?= $(shell nproc 2>/dev/null || echo 2)
USE_CCACHE ?= 1
export BUILD_JOBS USE_CCACHE
export HOST_CC HOST_CXX HOST_TEST_CFLAGS HOST_TEST_CXXFLAGS HOST_TEST_LDFLAGS
export APP_VULKAN APP_DEFINITIONS APP_INCLUDE_PATHS APP_STATIC_ARCHIVES APP_RUNTIME_MODULES APP_WRAP_SYMBOLS
# StereoStation's picture lists (tools/make-art-index.py --stereo), left out of the other apps
ifneq ($(APP_CORE),stereo)
APP_ASSETS_EXCLUDE += $(foreach p,sms nes fds fbneo,$(foreach k,boxarts snaps titles,$(p)-$(k)-index.txt))
endif
export APP_COMPAT_ATTRIBUTE3 APP_SOURCE_DIR APP_PARAM APP_SCE_SYS APP_ASSETS APP_ASSETS_OVERLAY APP_THIRD_PARTY APP_ROOT_FILES APP_ASSETS_EXCLUDE APP_CORE_LICENSES
export APP_LAPY_HELPER
export PACBREW_PACKAGES PACBREW_INCLUDE_PATHS PACBREW_STATIC_ARCHIVES
export PS5_HOST FTP_PORT DEPLOY_FORMAT PS5_FTP_USER PS5_FTP_PASSWORD DEPLOY_DRY_RUN
export TITLE_ID APP_NAME APP_CATEGORY CONTENT_SUFFIX

RUNTIME := runtime/libc.prx
RUNTIME_INPUTS := tools/rebuild-libc.sh tools/build-host-tools.sh tools/ninja-build.sh \
	$(wildcard tooling/native/*.cpp tooling/native/*.hpp) \
	$(wildcard tooling/native/runtime/*.txt)
HOST_UNIT_TEST := build/tests/demo_renderer_tests

.PHONY: all app build init doctor test test-deps test-unit test-integration libc deps pacbrew pacbrew-list assets-check format format-check tidy lint check ffpkg ffpfsc packages sandbox-elevation-ffpfsc update-check-example test-update-check self-update-helper self-update-example test-self-update deploy undeploy clean distclean help

all: app
build: app

init:
	@printf '%s\n' '==> [init] Configuring the application identity in sce_sys/param.json'
	@bash tools/init-project.sh sce_sys/param.json

doctor:
	@printf '%s\n' '==> [doctor] Checking the Linux/WSL host without changing it'
	@bash tools/doctor.sh

test: test-saturn-db test-unit test-integration test-elevation test-update-check test-self-update test-black-frames test-radv-sync test-stats test-state-save test-stereo test-vr

.PHONY: test-black-frames
# CycleStation: test cartridges checked on real consoles, run through CycleStation's bsnes on this PC
# (tools/test-snes-accuracy.py; SNES_TEST_ROMS: the folder holding them)
.PHONY: test-snes-accuracy
test-snes-accuracy:
	@python3 tools/test-snes-accuracy.py --roms "$(SNES_TEST_ROMS)"

# RedStation: the Virtual Boy's two eyes and the TV's views made from them (src/core/stereo.c).
.PHONY: test-vr
# RedStation's headset screen fixed in the room, with a fake headset (tests/test_vr_fixed.cpp)
test-vr:
	@mkdir -p build/tests
	@$(HOST_CXX) -std=c++17 -O1 -pthread -Isrc tests/test_vr_fixed.cpp -o build/tests/test_vr_fixed
	@build/tests/test_vr_fixed | tail -1
	@$(HOST_CXX) -std=c++17 -O1 -pthread -Isrc tests/test_vr_md.cpp -o build/tests/test_vr_md
	@build/tests/test_vr_md | tail -1

.PHONY: test-stereo
test-stereo:
	@mkdir -p build/tests
	@$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -Isrc tests/test_stereo.c src/core/stereo.c -o build/tests/test_stereo
	@build/tests/test_stereo

test-black-frames:
	@mkdir -p build/tests
	@$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -Isrc tests/test_black_frames.c -o build/tests/test_black_frames
	@build/tests/test_black_frames

.PHONY: test-saturn-db
# YmirStation: src/saturn_db.c (Redump's Saturn list, titles, regions, picture names) on the PC.
test-saturn-db:
	@mkdir -p build/tests
	@$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -Isrc tests/test_saturn_db.c src/saturn_db.c -o build/tests/test_saturn_db
	@cd build/tests && ./test_saturn_db

.PHONY: test-radv-sync
test-radv-sync:
	@mkdir -p build/tests
	@$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -D_POSIX_C_SOURCE=200809L \
		-DSwanStationPS5_VULKAN -DSwanStationPS5_RADV_SYNC_TEST \
		tests/test_radv_sync.c src/platform/vk/radv_sync.c -pthread -o build/tests/test_radv_sync
	@build/tests/test_radv_sync

.PHONY: test-state-save
test-state-save:
	@mkdir -p build/tests
	@$(HOST_CC) $(HOST_TEST_CFLAGS) $(HOST_SDL_CFLAGS) -D_POSIX_C_SOURCE=200809L -Isrc \
		-Dfopen=state_test_fopen -Dmake_dirs=state_test_make_dirs -DSDL_CreateThread=state_test_create_thread \
		-c src/state_save.c -o build/tests/state_save.o
	@$(HOST_CC) $(HOST_TEST_CFLAGS) $(HOST_SDL_CFLAGS) -D_POSIX_C_SOURCE=200809L -Isrc \
		tests/test_state_save.c src/util.c build/tests/state_save.o $(HOST_SDL_LIBS) -pthread -o build/tests/test_state_save
	@build/tests/test_state_save

.PHONY: test-stats
test-stats:
	@mkdir -p build/tests
	@$(HOST_CC) $(HOST_TEST_CFLAGS) $(HOST_SDL_CFLAGS) -D_POSIX_C_SOURCE=200809L -Isrc \
		-Dfopen=stats_test_fopen -c src/stats.c -o build/tests/stats.o
	@$(HOST_CC) $(HOST_TEST_CFLAGS) $(HOST_SDL_CFLAGS) -D_POSIX_C_SOURCE=200809L -Isrc \
		tests/test_stats.c src/util.c build/tests/stats.o $(HOST_SDL_LIBS) -pthread -o build/tests/test_stats
	@build/tests/test_stats

.PHONY: test-elevation
test-elevation:
	@bash tools/setup-native-dependencies.sh >/dev/null
	@mkdir -p build/tests
	@$(HOST_CXX) $(HOST_TEST_CXXFLAGS) -idirafter .deps/native/ps5-payload-sdk/target/include \
		tests/test_elevation.cpp $(HOST_TEST_LDFLAGS) -o build/tests/test_elevation
	@build/tests/test_elevation
	@printf '%s\n' 'Resident/one-shot Lapy client, exchange, and proof checks passed.'

test-update-check:
	@mkdir -p build/tests
	@$(HOST_CXX) $(HOST_TEST_CXXFLAGS) -g -fsanitize=address,undefined -fno-sanitize-recover=all \
		tests/test_update_check.cpp $(HOST_TEST_LDFLAGS) -o build/tests/test_update_check
	@build/tests/test_update_check
	@printf '%s\n' 'Update-check version, parsing and decision checks passed.'
test-self-update:
	@mkdir -p build/tests/self-update
	@for name in miniz miniz_tinfl miniz_tdef miniz_zip; do \
		$(HOST_CC) -std=c11 -O2 -w -g -fsanitize=address,undefined \
			-c third_party/miniz/$$name.c -o build/tests/self-update/$$name.o || exit 1; \
	done
	@$(HOST_CXX) $(HOST_TEST_CXXFLAGS) -g -fsanitize=address,undefined -fno-sanitize-recover=all \
		-Ithird_party -Iexamples/self-update -Iexamples/update-check \
		tests/test_self_update.cpp examples/self-update-helper/updater.cpp \
		examples/self-update-helper/archive.cpp examples/self-update-helper/files.cpp \
		build/tests/self-update/*.o -pthread $(HOST_TEST_LDFLAGS) -o build/tests/test_self_update
	@build/tests/test_self_update
	@printf '%s\n' 'Self-update check, download, staging, apply and refusal checks passed.'

test-deps:
	@printf '%s\n' '==> [test-deps] Fetching the pinned host-only GoogleTest source'
	@bash tools/setup-test-dependencies.sh >/dev/null

test-unit:
	@bash tools/build-tests.sh
	@printf '%s\n' '==> [test-unit] Running host-native GoogleTest application tests'
	@$(HOST_UNIT_TEST) $(GTEST_ARGS)

test-integration:
	@printf '%s\n' '==> [test-integration] Running host tooling integration tests'
	@python3 -m unittest discover -s tests -p 'test_*.py' -v

deps: test-deps
	@printf '%s\n' '==> [deps] Fetching declared native dependencies'
	@bash tools/setup-native-dependencies.sh
	@bash tools/setup-pacbrew-dependencies.sh --environment

pacbrew:
	@printf '%s\n' '==> [pacbrew] Fetching the pinned prebuilt ports sysroot'
	@bash tools/setup-pacbrew-dependencies.sh --all

pacbrew-list:
	@printf '%s\n' '==> [pacbrew] Listing available pkg-config modules'
	@bash tools/setup-pacbrew-dependencies.sh --list

assets-check:
	@printf '%s\n' '==> [assets] Validating icon, backgrounds, and selection audio'
	@bash tools/validate-assets.sh

libc:
	@printf '%s\n' '==> [libc] Rebuilding and verifying the clean-room runtime'
	@bash tools/rebuild-libc.sh

$(RUNTIME): $(RUNTIME_INPUTS)
	@printf '%s\n' '==> [libc] Generating the missing or outdated runtime'
	@bash tools/rebuild-libc.sh

app: $(RUNTIME) radv core
	@printf '%s\n' '==> [app] Compiling, linking, signing, and assembling the app folder'
	@bash tools/build.sh Folder

ffpkg: $(RUNTIME) radv core
	@printf '%s\n' '==> [ffpkg] Building the app folder and UFS2 image'
	@bash tools/build.sh Ffpkg

ffpfsc: $(RUNTIME) radv core
	@printf '%s\n' '==> [ffpfsc] Building the app folder and compressed image'
	@bash tools/build.sh Ffpfsc

packages: $(RUNTIME)
	@printf '%s\n' '==> [packages] Building the app folder and both package formats'
	@bash tools/build.sh All

sandbox-elevation-ffpfsc: $(RUNTIME)
	@printf '%s\n' '==> [sandbox-elevation] Building the embedded upstream-Lapy proof image'
	@APP_SOURCE_DIR=examples/sandbox-elevation/src \
		APP_PARAM=examples/sandbox-elevation/sce_sys/param.json \
		APP_SCE_SYS=sce_sys APP_ASSETS= APP_LAPY_HELPER=1 \
		bash tools/build.sh Ffpfsc

update-check-example: $(RUNTIME)
	@printf '%s\n' '==> [update-check] Building the catalog update-check example title'
	@APP_SOURCE_DIR=examples/update-check \
		APP_PARAM=examples/update-check/sce_sys/param.json \
		APP_SCE_SYS=sce_sys APP_ASSETS=examples/update-check/assets \
		PACBREW_PACKAGES="libcurl $(PACBREW_PACKAGES)" \
		APP_WRAP_SYMBOLS="fcntl $(APP_WRAP_SYMBOLS)" \
		bash tools/build.sh Folder

SELF_UPDATE_HELPER := build/self-update/self-updater.elf

self-update-helper:
	@printf '%s\n' '==> [self-update] Building the helper for the payload loader'
	@bash tools/setup-native-dependencies.sh >/dev/null
	@$(MAKE) --no-print-directory -s -C examples/self-update-helper \
		PS5_PAYLOAD_SDK="$(CURDIR)/.deps/native/ps5-payload-sdk" \
		OUTPUT="$(CURDIR)/$(SELF_UPDATE_HELPER)"
	@python3 tools/validate-loader-elf.py "$(SELF_UPDATE_HELPER)"

self-update-example: $(RUNTIME) self-update-helper
	@printf '%s\n' '==> [self-update] Building the self-update example title'
	@APP_SOURCE_DIR=examples/self-update \
		APP_PARAM=examples/self-update/sce_sys/param.json \
		APP_SCE_SYS=sce_sys APP_ASSETS=examples/self-update/assets \
		APP_INCLUDE_PATHS="examples/update-check $(APP_INCLUDE_PATHS)" \
		PACBREW_PACKAGES="libcurl $(PACBREW_PACKAGES)" \
		APP_WRAP_SYMBOLS="fcntl $(APP_WRAP_SYMBOLS)" \
		APP_ROOT_FILES="$(SELF_UPDATE_HELPER) $(APP_ROOT_FILES)" \
		bash tools/build.sh Folder

# The version into sce_sys/param.json (as make release does), the disc daemon payload (seconds; a mistake in it shows
# before the app's long build), then the app.
deploy: sync-version disc-daemon
	@printf '%s\n' '==> [deploy] Building and publishing the selected app output over FTP'
	@bash tools/deploy.sh

# The Windows (PC) version: builds it with MSYS2 (tools/build-pc.ps1, in C:\ss5pc) and packs dist/SwanStationPS5forWindows.zip.
# From WSL; it does not touch the PS5 build.
.PHONY: releasepc
releasepc:
	@printf '%s\n' '==> [releasepc] Building the PC version and packing its zip'
	@powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$$(wslpath -w tools/release-pc.ps1)"
	@cd dist && rm -f SwanStationPS5forWindows.zip && python3 -m zipfile -c SwanStationPS5forWindows.zip SwanStationPS5forWindows
	@printf 'Folder ZIP: %s\n' "$(CURDIR)/dist/SwanStationPS5forWindows.zip"

undeploy:
	@printf '%s\n' '==> [undeploy] Removing staged development files for this title over FTP'
	@bash tools/deploy.sh undeploy

format:
	@printf '%s\n' '==> [format] Formatting C and C++ sources'
	@bash tools/run_clang_format.sh

format-check:
	@printf '%s\n' '==> [format] Checking C and C++ formatting'
	@bash tools/run_clang_format.sh --check

tidy:
	@printf '%s\n' '==> [tidy] Running Clang static analysis'
	@bash tools/run_clang_tidy.sh

lint:
	@printf '%s\n' '==> [lint] Running source, metadata, and shell checks'
	@bash tools/lint.sh

check: lint test app

clean:
	@printf '%s\n' '==> [clean] Removing generated build outputs'
	@rm -rf -- build dist
	@rm -f -- $(RUNTIME)

distclean: clean
	@printf '%s\n' '==> [distclean] Removing downloaded dependency caches'
	@rm -rf -- .deps

.PHONY: sync-version
sync-version:
	@python3 tools/make_release.py --sync-version

.PHONY: disc-daemon
# The disc daemon payload (payload/discd.c): dist/<App>-DiscDaemon.elf for this SYSTEM's app, sent once to the console's
# ELF loader.
disc-daemon:
	@SYSTEM="$(SYSTEM)" STATION_DEFINITIONS="$(STATION_DEFINITIONS)" bash tools/build-disc-daemon.sh

.PHONY: core
# The core is rebuilt by its own Makefile; this only forwards to it.
.PHONY: radv
# v2: the RADV driver build and the SDK platform layer (tools/fetch-radv.sh).
radv:
ifeq ($(APP_VULKAN),1)
	@bash tools/fetch-radv.sh
endif

core:
	@bash tools/build-libnfs.sh
	@bash tools/build-rcheevos.sh ps5
ifeq ($(APP_CORE),ymir)
	@bash tools/build-ymir.sh
endif
ifeq ($(APP_CORE),geargrafx)
	@bash tools/build-geargrafx.sh
endif
ifeq ($(APP_CORE),odin)
	@bash tools/build-odin.sh
endif
ifeq ($(APP_CORE),xbased)
	@bash tools/build-xbased.sh
endif
ifeq ($(APP_CORE),blastem)
	@bash tools/build-blastem.sh
endif
ifeq ($(APP_CORE),bsnes)
	@bash tools/build-bsnes.sh
endif
ifeq ($(APP_CORE),beetle-vb)
	@bash tools/build-beetle-vb.sh
endif
ifeq ($(APP_CORE),flycast)
	@bash tools/build-flycast.sh
endif
ifeq ($(APP_CORE),stereo)
	@bash tools/build-gearsystem.sh
	@bash tools/build-mesen.sh
	@bash tools/build-mame.sh
endif
ifeq ($(APP_VULKAN),1)
ifeq ($(APP_CORE),swanstation)
	@bash tools/build-swanstation.sh
endif
	@bash tools/build-framegen.sh
endif

help:
	@printf '%s\n' \
	  'SwanStationPS5:' \
	  'make                 Build the PS5 app folder dist/PPSA98510 (core + frontend)' \
	  'make deploy PS5_HOST=<ip>  Build and upload to /data/homebrew over FTP' \
	  '' \
	  'Boilerplate:' \
	  'make                 Generate libc.prx and build the app folder' \
	  'make init TITLE_ID=PPSA12345 APP_NAME="My App"  Configure app identity' \
	  'make doctor          Check required and optional Linux/WSL tools' \
	  'make test            Run all host unit and integration tests' \
	  'make test-deps       Fetch verified host-only GoogleTest source' \
	  'make test-unit       Run host-native GoogleTest application tests' \
	  'make test-integration  Run host tooling integration tests' \
	  'make deps            Fetch native dependencies into .deps/' \
	  'make pacbrew         Fetch the pinned PacBrew ports sysroot' \
	  'make pacbrew-list    List PacBrew pkg-config module names' \
	  'make assets-check    Validate the current presentation assets' \
	  'make libc            Force a deterministic runtime/libc.prx rebuild' \
	  'make format          Apply the shared Clang formatting policy' \
	  'make format-check    Check formatting without modifying files' \
	  'make tidy            Run the shared Clang static-analysis policy' \
	  'make lint            Run format, tidy, metadata, and shell checks' \
	  'make check           Run lint and build the skeleton app' \
	  'make ffpkg           Build the folder and UFS2 .ffpkg image' \
	  'make ffpfsc          Build the folder and compressed .ffpfsc image' \
	  'make packages        Build folder, .ffpkg, and .ffpfsc outputs' \
	  'make sandbox-elevation-ffpfsc  Build the official-Lapy client proof image' \
	  'make update-check-example  Build the catalog update-check example title' \
	  'make test-update-check     Run the update-check host tests' \
	  'make self-update-example   Build the self-update example title and its helper' \
	  'make test-self-update      Run the self-update host tests' \
	  'make deploy PS5_HOST=<address>  Build and FTP-deploy the app folder' \
	  'make undeploy PS5_HOST=<address>  Remove this title from /data/homebrew' \
	  'Build variables:     APP_DEFINITIONS, APP_INCLUDE_PATHS, APP_STATIC_ARCHIVES, APP_RUNTIME_MODULES, APP_WRAP_SYMBOLS, APP_LAPY_HELPER' \
	  'PacBrew variables:   PACBREW_PACKAGES, PACBREW_INCLUDE_PATHS, PACBREW_STATIC_ARCHIVES' \
	  'Deploy variables:    FTP_PORT=2121, DEPLOY_FORMAT=folder|ffpfsc|ffpkg, DEPLOY_DRY_RUN=0|1' \
	  'Local defaults:      Copy .env.example to the ignored .env file' \
	  'Build speed:         BUILD_JOBS defaults to all CPUs; USE_CCACHE=0 disables ccache' \
	  'make clean           Remove build/, dist/, and generated libc.prx' \
	  'make distclean       Also remove the ignored .deps/ cache'
