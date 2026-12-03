/*
 * MegaStation - the Mega Drive / Genesis and Sega CD / Mega-CD profile (make SYSTEM=md): BlastEm, built by
 * tools/build-blastem.sh. tools/build.sh and tools/make_release.py read the name and the version from here.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_PROFILE_H
#define STATION_PROFILE_H

#define STATION_MD 1                               /* this system's own code: #if defined(STATION_MD) */
#define SwanStationPS5_NAME "MegaStation"            /* identifiers: network requests' User-Agent, Vulkan's app name */
#define SwanStationPS5_TITLE "MegaStation"           /* what is shown on screen */
#define SwanStationPS5_TITLE_ID "PPSA98645"          /* also in systems/md/sce_sys/param.json */
#define SwanStationPS5_DATA_ROOT "/data/MegaStation" /* the data folder on the PS5 */
#define SwanStationPS5_VERSION "1.1.1" STATION_RC_SUFFIX
#define STATION_VRR 1 /* 120 Hz and VRR: the game's frames by its own clock (src/main.c, clock_wait) */
#define STATION_SYSTEM_NAME "Mega Drive"             /* the system, in the interface's texts */
#define STATION_CORE_NAME "BlastEm"                  /* the emulator */
#define STATION_USB_FOLDER "md"                      /* games on a USB drive or extended storage: /mnt/usb0/md... */
#define STATION_THEME_MAIN "Genesis"                     /* the default theme (src/ui/theme.c) */
#define STATION_THEME_LIGHT "Mega Drive"
#define STATION_SAVE_SUFFIX ".sav"                   /* a game's save RAM: <saves>/<game file's name>.sav */

/* What kind of system it is (the shared code's switches; leave one out to get YmirStation's way) */
#define STATION_ROM_EXTENSIONS "md;gen;smd;32x" /* cartridges; a lone .bin is a game too (a cartridge or a disc's track:
                                             * library_media_of_path reads which) */
#define STATION_NAME_REGIONS 1         /* no serials: a game's region comes from its file name, "(USA)" or "(JP)" */
#define STATION_SAV_SAVES 1            /* the Saves screen lists <saves>/<game>.sav (src/ui/sav_saves.inc) */
/* #define STATION_JEWEL_ONLY 1 */     /* left out: a tall cover (North American and European cartridge boxes) gets a
                                        * tall case, a square one (Japan, the Sega CD) a jewel case, as YmirStation's */
/* #define STATION_DVD_ONLY 1 */       /* every game in a DVD case (an Amaray keep case: PS2, GameCube, Wii...) */
#define STATION_VR 1                   /* PS VR2 (src/platform/vr/vr.cpp, third_party/hmd2): the game on a big screen in
                                        * the headset, in 3D for Nuclear Rush and the Sega VR headset (BlastEm, port 2) */
#define STATION_VR_UI 1                /* and its settings: Settings > PS VR2 */
#define STATION_VR_NO_SETUP_PAGE 1     /* (not in the first start's setup: few will have it) */

/* Its settings rows (src/ui/) and its credits (Settings > About) */
#define STATION_SETTINGS_INC "settings_md.inc"
#define STATION_CREDITS_AUTHOR "JJBurtenshaw"
#define STATION_CREDITS_EMULATOR "BlastEm by Michael Pavone"

/* Art: libretro-thumbnails' folder for covers, title screens and gameplay pictures, and The Bezel Project's
 * (tools/make-art-index.py --system <prefix> <thumbnails> <bezels> <bezel folder> lists them; none for the stub) */
#define STATION_ART_PREFIX "md"
#define STATION_THUMBNAILS "Sega_-_Mega_Drive_-_Genesis"
#define STATION_BEZELS "MegaDrive"     /* thebezelproject/bezelproject-MegaDrive */
#define STATION_BEZEL_FOLDER "MegaDrive" /* retroarch/overlay/GameBezels/MegaDrive */

/* The empty shelf's lines (src/ui/coverflow.c) */
#define STATION_SHELF_TIP "Copy your games (cartridges: .md, .bin, .gen, .32x; Sega CD discs: .chd, .cue) over FTP, or add NFS shares in Settings > System."
#define STATION_DRIVES_TIP "Also: MegaStation or md folders in /mnt/usb0, /mnt/ext1"
#define STATION_BIOS_TIP "Sega CD and 32X games need their BIOS (any names): %s/"

#endif
