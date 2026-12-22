/*
 * ChihiroStation - the chihiro profile (make SYSTEM=chihiro): Sega's Chihiro arcade board, with xbased's Chihiro core
 * (cores/xbased, tools/build-xbased.sh; APP_CORE=stub for the test core). Started from StubStation's by
 * tools/new-station.py, its shelf NaomiStation's and Supermodel's: MAME's sets, their title screens as posters.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_PROFILE_H
#define STATION_PROFILE_H

#define STATION_CHIHIRO 1                               /* this system's own code: #if defined(STATION_CHIHIRO) */
#define STATION_ARCADE_SHELF 1                          /* the arcade shelf, as Supermodel's: ROM sets, title screens as posters */
#define STATION_ARCADE_SETS 1                           /* an arcade app of its own: a game's sets one game, picked from a
                                                         * menu as it starts (src/ui/coverflow.c) */
#define STATION_MAME_FOLDER 1                           /* a MAME ROMs folder read as it is: the sets on the game list, a
                                                         * GD-ROM's CHD in a folder of its set's name (src/library.c) */
#define STATION_BIOS_SETS "chihiro"                     /* the board's BIOS sets: beside the games, not games */
/* no STATION_ARCADE_ART: no site has good Chihiro title screens or gameplay pictures (ArcadeDB's came blank), so the
 * shelf takes them from the NFS shares and the console only */
#define STATION_ARCADE_PADS 1                           /* a coin on a touchpad press; Test and Service on the D-pad */
#define STATION_TEST_MENU 1                             /* Enable Test Menu in the game menu: D-pad up Test, down Service */
#define STATION_GAME_HELP 1                             /* the buttons' help as a game starts (Settings > Controls) */
#define STATION_NON_GAMES 1                             /* Settings > Library > Hide non-games (firmware and update discs) */
#define STATION_ARCADE_SYSTEMS "Sega Chihiro"           /* under the logo as it starts */
#define SwanStationPS5_NAME "ChihiroStation"            /* identifiers: network requests' User-Agent, Vulkan's app name */
#define SwanStationPS5_TITLE "ChihiroStation"           /* what is shown on screen */
#define SwanStationPS5_TITLE_ID "PPSA98662"             /* also in systems/chihiro/sce_sys/param.json */
#define SwanStationPS5_DATA_ROOT "/data/ChihiroStation" /* the data folder on the PS5 */
#define SwanStationPS5_VERSION "1.0.0" STATION_RC_SUFFIX
#define STATION_VRR 1 /* 120 Hz and VRR: the game's frames by its own clock (src/main.c, clock_wait) */
#define STATION_SYSTEM_NAME "Chihiro"                   /* the system, in the interface's texts */
#define STATION_CORE_NAME "xbased"                      /* the emulator */
#define STATION_USB_FOLDER "chihiro"                    /* games on a USB drive or extended storage: /mnt/usb0/chihiro... */
#define STATION_THEME_MAIN "Xbox"                       /* the names of the first two themes (src/ui/theme.c) */
#define STATION_THEME_LIGHT "Crystal"
#define STATION_SAVE_SUFFIX ".sav"                      /* a game's save RAM: <saves>/<game file's name>.sav */
#define STATION_NO_QUICK_RESUME 1                       /* Quick resume off at first: a state holds the board's 128 MB */

/* What kind of system it is (the shared code's switches; leave one out to get YmirStation's way) */
#define STATION_ROM_EXTENSIONS "zip;7z" /* MAME's sets: a game's zip (its PIC, the disc's key) with its CHD in a folder of
                                          * the same name beside it (hotd3.zip, hotd3/gdx-0001.chd) */
#define STATION_NAME_REGIONS 1         /* no serials: a game's region comes from its file name, "(USA)" or "(JP)" */
#define STATION_SAV_SAVES 1            /* the Saves screen lists <saves>/<game>.sav (src/ui/sav_saves.inc) */
#define STATION_NO_SAVES_SCREEN 1      /* ...but it isn't offered: xbased reports no save RAM. It keeps the board's data
                                        * itself, in <saves>/xbased-hdd */
/* no STATION_CASE_CHOICE: the games are posters (coverflow.c, draw_poster), not cases */
#define STATION_NO_CHD 1               /* the core shares no libchdr (src/ra/chd_reader.c: no .chd hashes) */
#define STATION_NO_BIOS 1              /* no BIOS to describe (src/main.c, app_describe_bios): xbased stands in for the
                                        * board's kernel and needs none */
#if !defined(STATION_XBASED)
#define STATION_TEST_CORE 1            /* APP_CORE=stub: the built-in test core (src/core/stub_core.c) in xbased's place */ 
#endif

/* Its settings rows (src/ui/) and its credits (Settings > About) */
#define STATION_SETTINGS_INC "settings_chihiro.inc"
#define STATION_CREDITS_AUTHOR "JJBurtenshaw"
#define STATION_CREDITS_EMULATOR "xbased, by crazyriddler"

/* Art: libretro-thumbnails' folder for covers, title screens and gameplay pictures, and The Bezel Project's
 * (tools/make-art-index.py --system <prefix> <thumbnails> <bezels> <bezel folder> lists them; none for the stub) */
#define STATION_ART_PREFIX "chihiro"
#define STATION_THUMBNAILS ""          /* e.g. "Sega_-_Mega_Drive_-_Genesis" */
#define STATION_BEZELS ""              /* e.g. "MegaDrive" (thebezelproject/bezelproject-MegaDrive) */
#define STATION_BEZEL_FOLDER ""        /* e.g. "MegaDrive" (retroarch/overlay/GameBezels/MegaDrive) */

/* The empty shelf's lines (src/ui/coverflow.c) */
#define STATION_SHELF_TIP "Copy your games (MAME's .zip sets, each with its CHD in a folder of its name) over FTP, or add NFS shares in Settings > System."
#define STATION_DRIVES_TIP "Also: ChihiroStation or chihiro folders in /mnt/usb0, /mnt/ext1"
#define STATION_BIOS_TIP "No BIOS needed (BIOS folder: %s/)"

#endif
