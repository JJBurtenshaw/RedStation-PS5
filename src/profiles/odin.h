/*
 * OdinStation - the odin profile (make SYSTEM=odin), started from StubStation's by tools/new-station.py: Odin, the
 * SEGA Hikaru and Gaelco arcade emulator, its Gaelco 3D board first (cores/odin/odin_libretro.cpp).
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_PROFILE_H
#define STATION_PROFILE_H

#define STATION_ODIN 1                               /* this system's own code: #if defined(STATION_ODIN) */
#define SwanStationPS5_NAME "OdinStation"            /* identifiers: network requests' User-Agent, Vulkan's app name */
#define SwanStationPS5_TITLE "OdinStation"           /* what is shown on screen */
#define SwanStationPS5_TITLE_ID "PPSA98649"          /* also in systems/odin/sce_sys/param.json */
#define SwanStationPS5_DATA_ROOT "/data/OdinStation" /* the data folder on the PS5 */
#define SwanStationPS5_VERSION "0.1.0" STATION_RC_SUFFIX
#define STATION_VRR 1 /* 120 Hz and VRR: the game's frames by its own clock (src/main.c, clock_wait) */
#define STATION_SYSTEM_NAME "Arcade"                  /* the system, in the interface's texts */
#define STATION_CORE_NAME "Odin"                     /* the emulator */
#define STATION_USB_FOLDER "odin"                    /* games on a USB drive or extended storage: /mnt/usb0/odin... */
#define STATION_THEME_MAIN "Station"                 /* the names of the first two themes (src/ui/theme.c) */
#define STATION_THEME_LIGHT "Station Grey"
#define STATION_SAVE_SUFFIX ".sav"                   /* a game's save RAM: <saves>/<game file's name>.sav */

/* What kind of system it is (the shared code's switches; leave one out to get YmirStation's way) */
#define STATION_ROM_EXTENSIONS "zip"   /* MAME sets (gaelco3d: radikalb, speedup, surfplnt, footbpow...), as Odin opens them */
#define STATION_NAME_REGIONS 1         /* no serials: a game's region comes from its file name, "(USA)" or "(JP)" */
#define STATION_SAV_SAVES 1            /* the Saves screen lists <saves>/<game>.sav (src/ui/sav_saves.inc) */
/* #define STATION_JEWEL_ONLY 1 */     /* every game in a CD jewel case, its cover stretched to fill it; without it (as
                                        * here), tall cases too (Settings > Library > Case size, as YmirStation's) */
/* #define STATION_DVD_ONLY 1 */       /* every game in a DVD case (an Amaray keep case: PS2, GameCube, Wii...) */
#define STATION_GAME_HELP 1            /* the buttons' help as a game starts (Settings > Controls), Supermodel-PS5's */
#define STATION_ARCADE_SETS 1          /* an arcade app of its own: a game's MAME sets one game, picked from a menu as it
                                        * starts, a game on an NFS share copied first (src/main.c) */
#define STATION_ARCADE_SHELF 1         /* Supermodel-PS5's shelf: each game's title screen or screenshot (Skraper's media
                                        * folders beside the sets) as a poster, one made from its name without; the
                                        * arcade themes (coverflow.c, covers.c, theme.c) */
#define STATION_NO_CHD 1               /* the core shares no libchdr (src/ra/chd_reader.c: no .chd hashes) */
#define STATION_NO_BIOS 1              /* no BIOS to describe (src/main.c, app_describe_bios) */
/* #define STATION_VR_UI 1 */          /* no PS VR2 settings (Settings > PS VR2, the first start's PS VR2 page): Odin
                                        * has no headset code */

/* Its settings rows (src/ui/) and its credits (Settings > About) */
#define STATION_SETTINGS_INC "settings_odin.inc"
#define STATION_CREDITS_AUTHOR "JJBurtenshaw"
#define STATION_CREDITS_EMULATOR "Odin by Reda Cherif-Touil"

/* Art: libretro-thumbnails' folder for covers, title screens and gameplay pictures, and The Bezel Project's
 * (tools/make-art-index.py --system <prefix> <thumbnails> <bezels> <bezel folder> lists them; none for the stub) */
#define STATION_ART_PREFIX "odin"
#define STATION_THUMBNAILS ""          /* e.g. "Sega_-_Mega_Drive_-_Genesis" */
#define STATION_BEZELS ""              /* e.g. "MegaDrive" (thebezelproject/bezelproject-MegaDrive) */
#define STATION_BEZEL_FOLDER ""        /* e.g. "MegaDrive" (retroarch/overlay/GameBezels/MegaDrive) */

/* The empty shelf's lines (src/ui/coverflow.c) */
#define STATION_SHELF_TIP "Copy your MAME sets (.zip files) over FTP, or add NFS shares in Settings > System."
#define STATION_DRIVES_TIP "Also: OdinStation or odin folders in /mnt/usb0, /mnt/ext1"
#define STATION_BIOS_TIP "No BIOS needed (BIOS folder: %s/)"

#endif
