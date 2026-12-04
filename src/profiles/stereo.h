/*
 * StereoStation - the stereo profile (make SYSTEM=stereo): the 3D games of the Master System (the SegaScope 3-D
 * Glasses: Gearsystem) and the NES and Famicom (the Famicom 3D System: Mesen), each eye its own picture, on the TV in
 * 3D or in a PS VR2 headset; and every other game of the two, in 2D.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_PROFILE_H
#define STATION_PROFILE_H

#define STATION_STEREO 1                               /* this system's own code: #if defined(STATION_STEREO) */
#define SwanStationPS5_NAME "StereoStation"            /* identifiers: network requests' User-Agent, Vulkan's app name */
#define SwanStationPS5_TITLE "StereoStation"           /* what is shown on screen */
#define SwanStationPS5_TITLE_ID "PPSA98648"          /* also in systems/stereo/sce_sys/param.json */
#define SwanStationPS5_DATA_ROOT "/data/StereoStation" /* the data folder on the PS5 */
#define SwanStationPS5_VERSION "0.1.0" STATION_RC_SUFFIX
#define STATION_VRR 1 /* 120 Hz and VRR: the game's frames by its own clock (src/main.c, clock_wait) */
#define STATION_SYSTEM_NAME "Master System, NES and arcade" /* the systems, in the interface's texts */
#define STATION_CORE_NAME "Gearsystem, Mesen and MAME" /* the emulators */
#define STATION_USB_FOLDER "stereo"                    /* games on a USB drive or extended storage: /mnt/usb0/stereo... */
#define STATION_THEME_MAIN "Stereo"                  /* the default theme (src/ui/theme.c) */
#define STATION_THEME_LIGHT "Anaglyph"
#define STATION_SAVE_SUFFIX ".sav"                   /* a game's save RAM: <saves>/<game file's name>.sav */

/* What kind of system it is (the shared code's switches; leave one out to get YmirStation's way) */
#define STATION_ROM_EXTENSIONS "sms;bin;nes;fds;unf" /* files that are games by themselves, as cartridges (';'
                                          * between several): the Master System's (Gearsystem; .bin too, as some
                                          * sets name them), the NES's and the Famicom Disk System's (Mesen) */
#define STATION_NAME_REGIONS 1         /* no serials: a game's region comes from its file name, "(USA)" or "(JP)" */
#define STATION_SAV_SAVES 1            /* the Saves screen lists <saves>/<game>.sav (src/ui/sav_saves.inc) */
#define STATION_NO_SAVES_SCREEN 1      /* ...but it isn't offered: no 3D game keeps a battery-backed save RAM. 3D Hot Rally's
                                        * records, written to its disk, are kept by Mesen as <saves>/<game>.ips */
/* no jewel or DVD cases: a Master System game in its snap case, an NES or Famicom game in its cardboard box, a Disk
 * System game in its case (src/ui/coverflow.c, stereo_case_kind) */
#define STATION_NO_CHD 1               /* the core shares no libchdr (src/ra/chd_reader.c: no .chd hashes) */
#define STATION_NO_BIOS 1              /* no BIOS to describe (src/main.c, app_describe_bios) */
#define STATION_VR 1                   /* PS VR2 (src/platform/vr/vr.cpp, third_party/hmd2): each eye its own picture */
#define STATION_VR_UI 1                /* and its settings: Settings > PS VR2, and the first start's PS VR2 page */

/* Its settings rows (src/ui/) and its credits (Settings > About) */
#define STATION_SETTINGS_INC "settings_stereo.inc"
#define STATION_CREDITS_AUTHOR "JJBurtenshaw"
#define STATION_CREDITS_EMULATOR "Gearsystem, Mesen and MAME"

/* Art: libretro-thumbnails' folder for covers, title screens and gameplay pictures, and The Bezel Project's
 * (tools/make-art-index.py --system <prefix> <thumbnails> <bezels> <bezel folder> lists them; none for the stub) */
#define STATION_ART_PREFIX "stereo"
#define STATION_THUMBNAILS ""          /* e.g. "Sega_-_Mega_Drive_-_Genesis" */
#define STATION_BEZELS ""              /* e.g. "MegaDrive" (thebezelproject/bezelproject-MegaDrive) */
#define STATION_BEZEL_FOLDER ""        /* e.g. "MegaDrive" (retroarch/overlay/GameBezels/MegaDrive) */

/* The empty shelf's lines (src/ui/coverflow.c) */
#define STATION_SHELF_TIP "Copy your games (.sms, .bin, .nes or .fds files, or zipped, and the arcade games' MAME zips) over FTP, or add NFS shares in Settings > System."
#define STATION_DRIVES_TIP "Also: StereoStation or stereo folders in /mnt/usb0, /mnt/ext1"
#define STATION_BIOS_TIP "Famicom Disk System games need its BIOS, disksys.rom, in %s/"

#endif
