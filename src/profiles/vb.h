/*
 * RedStation - the vb profile (make SYSTEM=vb): the Virtual Boy with Beetle VB, its two eyes shown in 3D
 * (src/core/stereo.c: on the TV as Settings > Display > 3D view says, and in a PS VR2 headset: docs/REDSTATION-VR.md).
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_PROFILE_H
#define STATION_PROFILE_H

#define STATION_VB 1                               /* this system's own code: #if defined(STATION_VB) */
#define SwanStationPS5_NAME "RedStation"            /* identifiers: network requests' User-Agent, Vulkan's app name */
#define SwanStationPS5_TITLE "RedStation"           /* what is shown on screen */
#define SwanStationPS5_TITLE_ID "PPSA98647"          /* also in systems/vb/sce_sys/param.json */
#define SwanStationPS5_DATA_ROOT "/data/RedStation" /* the data folder on the PS5 */
#define SwanStationPS5_VERSION "1.2.0" STATION_RC_SUFFIX
#define STATION_SYSTEM_NAME "Virtual Boy"           /* the system, in the interface's texts */
#define STATION_CORE_NAME "Beetle VB"                /* the emulator */
#define STATION_USB_FOLDER "vb"                    /* games on a USB drive or extended storage: /mnt/usb0/vb... */
#define STATION_THEME_MAIN "Virtual Boy"             /* the default theme (src/ui/theme.c) */
#define STATION_THEME_LIGHT "Booklet"
#define STATION_SAVE_SUFFIX ".sav"                   /* a game's save RAM: <saves>/<game file's name>.sav */

/* What kind of system it is (the shared code's switches; leave one out to get YmirStation's way) */
#define STATION_ROM_EXTENSIONS "vb;vboy" /* Virtual Boy cartridges (No-Intro names them .vb) */
#define STATION_NAME_REGIONS 1         /* no serials: a game's region comes from its file name, "(USA)" or "(JP)" */
#define STATION_SAV_SAVES 1            /* the Saves screen lists <saves>/<game>.sav (src/ui/sav_saves.inc) */
#define STATION_JEWEL_ONLY 1           /* no tall cases (their pictures left out) */
#define STATION_BOXES 1                /* every game in its cardboard box, a Virtual Boy one (src/ui/case3d.c, case3d_box) */
/* #define STATION_DVD_ONLY 1 */       /* every game in a DVD case (an Amaray keep case: PS2, GameCube, Wii...) */
#define STATION_NO_CHD 1               /* the core shares no libchdr (src/ra/chd_reader.c: no .chd hashes) */
#define STATION_NO_BIOS 1              /* no BIOS to describe (src/main.c, app_describe_bios) */
#define STATION_VR 1                   /* the PS VR2 headset view (src/platform/vr/vr.cpp, third_party/hmd2) */
#define STATION_VR_UI 1                /* and its settings: Settings > PS VR2, the first start's PS VR2 page */
#define STATION_SPLASH 1               /* its wordmark as the app opens, as the arcade apps' (src/ui/coverflow.c) */
#define STATION_SPLASH_LINE "Nintendo Virtual Boy" /* under it (systems= in systems/vb/station.txt: the launch screen's) */
#define STATION_VRR 1                  /* 120 Hz and VRR: the game's frames by its own clock (src/main.c, clock_wait); the
                                        * Virtual Boy's 50.27 Hz is far from 60, so VRR matters here */

/* Its settings rows (src/ui/) and its credits (Settings > About) */
#define STATION_SETTINGS_INC "settings_vb.inc"
#define STATION_CREDITS_AUTHOR "JJBurtenshaw"
#define STATION_CREDITS_EMULATOR "Beetle VB (Mednafen) by Mednafen Team"

/* Art: libretro-thumbnails' folder for covers, title screens and gameplay pictures, and The Bezel Project's
 * (tools/make-art-index.py --system <prefix> <thumbnails> <bezels> <bezel folder> lists them) */
#define STATION_ART_PREFIX "vb"
#define STATION_THUMBNAILS "Nintendo_-_Virtual_Boy"
#define STATION_BEZELS "Virtualboy"    /* thebezelproject/bezelproject-Virtualboy */
#define STATION_BEZEL_FOLDER "Virtualboy" /* retroarch/overlay/GameBezels/Virtualboy */

/* The empty shelf's lines (src/ui/coverflow.c) */
#define STATION_SHELF_TIP "Copy your games (.vb cartridges) over FTP, or add NFS shares in Settings > System."
#define STATION_DRIVES_TIP "Also: RedStation or vb folders in /mnt/usb0, /mnt/ext1"
#define STATION_BIOS_TIP "No BIOS needed (BIOS folder: %s/)"

#endif
