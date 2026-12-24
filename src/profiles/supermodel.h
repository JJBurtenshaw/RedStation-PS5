/*
 * Supermodel's shelf - StubStation's interface built into Supermodel's PS5 app (tools/build-embedded.sh), opened from
 * its main menu ("Launch SS"). It is StubStation's profile with STATION_EMBEDDED: no app of its own, no core (a game
 * picked on the shelf is handed back to Supermodel, which runs it: src/embed.h), the screen being Supermodel's.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_PROFILE_H
#define STATION_PROFILE_H

#define STATION_STUB 1                               /* StubStation's code paths (its settings and switches) */
#define STATION_EMBEDDED 1                           /* inside another app: src/embed.h */
#define STATION_SUPERMODEL 1
#define STATION_ARCADE_SHELF 1                             /* the arcade shelf: ROM sets, title screens as posters (src/arcade.h) */
#define STATION_ARCADE_SYSTEMS "Sega Model 1, Model 2, Model 3 and System 32" /* under the logo as it starts */
#define SwanStationPS5_NAME "SupermodelShelf"        /* identifiers: network requests' User-Agent, Vulkan's app name */
#define SwanStationPS5_TITLE "Supermodel"            /* what is shown on screen */
#define SwanStationPS5_TITLE_ID "PPSA99033"          /* Supermodel VK's (ps5/vulkan/packages.txt) */
#define SwanStationPS5_DATA_ROOT "/data/supermodel" /* Supermodel's own data folder (its shots in screenshots, its log in log) */
#define STATION_SCREENSHOTS "screenshots"          /* Supermodel's screenshots folder, shared (every folder lowercase) */
/* the host's version as its build passes it (tools/build-embedded.sh writes STATION_HOST_VERSION into host_version.h),
 * so the shelf always shows the app's own; the number here only for a build without it */
#if __has_include("host_version.h")
#include "host_version.h"
#endif
#if defined(STATION_HOST_VERSION)
#define SwanStationPS5_VERSION STATION_HOST_VERSION
#else
#define SwanStationPS5_VERSION "1.2.0" STATION_RC_SUFFIX
#endif
#define STATION_VRR 1 /* 120 Hz and VRR: the game's frames by its own clock (src/main.c, clock_wait) */
#define STATION_SYSTEM_NAME "Model 3"                   /* the system, in the interface's texts */
#define STATION_CORE_NAME "Supermodel"           /* the emulator */
#define STATION_USB_FOLDER "supermodel"                    /* games on a USB drive or extended storage: /mnt/usb0/stub... */
#define STATION_THEME_MAIN "Station"                 /* the names of the first two themes (src/ui/theme.c) */
#define STATION_THEME_LIGHT "Station Grey"
#define STATION_SAVE_SUFFIX ".sav"                   /* a game's save RAM: <saves>/<game file's name>.sav */

/* What kind of system it is (the shared code's switches; leave one out to get YmirStation's way) */
#define STATION_ROM_EXTENSIONS "zip"  /* files that are games by themselves, as cartridges (';' between several) */
#define STATION_NAME_REGIONS 1         /* no serials: a game's region comes from its file name, "(USA)" or "(JP)" */
#define STATION_SAV_SAVES 1            /* the Saves screen lists <saves>/<game>.sav (src/ui/sav_saves.inc) */
/* #define STATION_JEWEL_ONLY 1 */     /* every game in a CD jewel case, its cover stretched to fill it; without it (as
                                        * here), tall cases too (Settings > Library > Case size, as YmirStation's) */
/* #define STATION_DVD_ONLY 1 */       /* every game in a DVD case (an Amaray keep case: PS2, GameCube, Wii...) */
/* no STATION_CASE_CHOICE: the games are posters (coverflow.c, draw_poster), not cases */
#define STATION_NO_CHD 1               /* the core shares no libchdr (src/ra/chd_reader.c: no .chd hashes) */
#define STATION_NO_BIOS 1              /* no BIOS to describe (src/main.c, app_describe_bios) */
#define STATION_TEST_CORE 1            /* the built-in test core (src/core/stub_core.c) is the emulator: remove it when
                                        * the real one is in src/core/host.c */

/* Its settings rows (src/ui/) and its credits (Settings > About) */
#define STATION_SETTINGS_INC "settings_supermodel.inc"
#define STATION_CREDITS_AUTHOR "JJBurtenshaw"
#define STATION_CREDITS_EMULATOR "Supermodel"

/* Art: libretro-thumbnails' folder for covers, title screens and gameplay pictures, and The Bezel Project's
 * (tools/make-art-index.py --system <prefix> <thumbnails> <bezels> <bezel folder> lists them; none for the stub) */
#define STATION_ART_PREFIX "stub"
#define STATION_THUMBNAILS ""          /* e.g. "Sega_-_Mega_Drive_-_Genesis" */
#define STATION_BEZELS ""              /* e.g. "MegaDrive" (thebezelproject/bezelproject-MegaDrive) */
#define STATION_BEZEL_FOLDER ""        /* e.g. "MegaDrive" (retroarch/overlay/GameBezels/MegaDrive) */

/* The empty shelf's lines (src/ui/coverflow.c) */
#define STATION_SHELF_TIP "Copy your ROM sets (.zip files) to Supermodel's ROMs folder over FTP."
#define STATION_DRIVES_TIP "They are the same games as Supermodel's game list."
#define STATION_BIOS_TIP "No BIOS needed (BIOS folder: %s/)"

#endif
