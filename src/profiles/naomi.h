/*
 * NaomiStation - the naomi profile (make SYSTEM=naomi): Sega's Naomi, Naomi 2 and Atomiswave arcade boards, with
 * Flycast (tools/build-flycast.sh), started from StubStation's by tools/new-station.py.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_PROFILE_H
#define STATION_PROFILE_H

#define STATION_NAOMI 1                               /* this system's own code: #if defined(STATION_NAOMI) */
#define STATION_ARCADE_SHELF 1                              /* the arcade shelf, as Supermodel's: ROM sets, title screens as posters */
#define STATION_ARCADE_SETS 1                               /* an arcade app of its own: a game's sets one game, picked from a
                                                             * menu as it starts (src/ui/coverflow.c) */
#define STATION_MAME_FOLDER 1                               /* a MAME ROMs folder read as it is: the sets on the game list, a
                                                             * GD-ROM's CHD in a folder of its set's name (src/library.c) */
#define STATION_BIOS_SETS "naomi", "naomi2", "naomigd", "awbios", "hod2bios", "f355bios", "f355dlx", "airlbios", \
                          "naomi2gd", "triforce"            /* the boards' BIOS sets: beside the games, not games */
#define STATION_GAME_HELP 1                                 /* the buttons' help as a game starts (Settings > Controls) */
#define STATION_ARCADE_ART 1                                /* title screens and gameplay pictures downloaded (arcade_art_url) */
#define STATION_ARCADE_PADS 1                               /* a coin on a touchpad press, Test and Service on the D-pad */
#define STATION_TEST_MENU 1                                 /* Enable Test Menu in the game menu: D-pad up Test, down Service */
#define STATION_NON_GAMES 1                                 /* Settings > Library > Hide non-games */
#define STATION_NO_QUICK_RESUME 1                           /* Quick resume off at first: a state is 40 to 80 MB */
#define STATION_ARCADE_SYSTEMS "Sega Naomi, Naomi 2 and Sammy Atomiswave" /* under the logo as it starts */
#define SwanStationPS5_NAME "NaomiStation"            /* identifiers: network requests' User-Agent, Vulkan's app name */
#define SwanStationPS5_TITLE "NaomiStation"           /* what is shown on screen */
#define SwanStationPS5_TITLE_ID "PPSA98661"          /* also in systems/naomi/sce_sys/param.json */
#define SwanStationPS5_DATA_ROOT "/data/NaomiStation" /* the data folder on the PS5 */
#define SwanStationPS5_VERSION "0.1.0" STATION_RC_SUFFIX
#define STATION_VRR 1 /* 120 Hz and VRR: the game's frames by its own clock (src/main.c, clock_wait) */
#define STATION_SYSTEM_NAME "Naomi"                   /* the system, in the interface's texts */
#define STATION_CORE_NAME "Flycast"                  /* the emulator */
#define STATION_USB_FOLDER "naomi"                    /* games on a USB drive or extended storage: /mnt/usb0/naomi... */
#define STATION_THEME_MAIN "Station"                 /* the names of the first two themes (src/ui/theme.c) */
#define STATION_THEME_LIGHT "Station Grey"
#define STATION_SAVE_SUFFIX ".sav"                   /* a game's save RAM: <saves>/<game file's name>.sav */

/* What kind of system it is (the shared code's switches; leave one out to get YmirStation's way) */
#define STATION_ROM_EXTENSIONS "zip;7z" /* MAME's sets: a cartridge game's zip, a GD-ROM game's zip (its PIC) with its CHD
                                          * in a folder of the same name beside it (ikaruga.zip, ikaruga/gdl-0010.chd) */
#define STATION_NAME_REGIONS 1         /* no serials: a game's region comes from its file name, "(USA)" or "(JP)" */
#define STATION_SAV_SAVES 1            /* the Saves screen lists <saves>/<game>.sav (src/ui/sav_saves.inc) */
#define STATION_NO_SAVES_SCREEN 1      /* ...but it isn't offered: Flycast reports no save RAM. It keeps a game's NVRAM,
                                        * EEPROM and card reader data itself, in <saves>/ */
/* #define STATION_JEWEL_ONLY 1 */     /* every game in a CD jewel case, its cover stretched to fill it; without it (as
                                        * here), tall cases too (Settings > Library > Case size, as YmirStation's) */
/* #define STATION_DVD_ONLY 1 */       /* every game in a DVD case (an Amaray keep case: PS2, GameCube, Wii...) */
/* no STATION_CASE_CHOICE: the games are posters (coverflow.c, draw_poster), not cases */
#define STATION_NO_CHD 1               /* the core shares no libchdr (src/ra/chd_reader.c: no .chd hashes) */
#define STATION_NO_BIOS 1              /* no BIOS to describe (src/main.c, app_describe_bios): naomi.zip, naomi2.zip and
                                        * awbios.zip go in the BIOS folder (Flycast finds them there, tools/flycast-ps5.patch) */
/* #define STATION_VR_UI 1 */          /* no PS VR2 settings (Settings > PS VR2, the first start's PS VR2 page):
                                        * NaomiStation has no headset code */

/* Its settings rows (src/ui/) and its credits (Settings > About) */
#define STATION_SETTINGS_INC "settings_naomi.inc"
#define STATION_CREDITS_AUTHOR "JJBurtenshaw"
#define STATION_CREDITS_EMULATOR "Flycast, by flyinghead and its contributors"

/* Art: libretro-thumbnails' folder for covers, title screens and gameplay pictures, and The Bezel Project's
 * (tools/make-art-index.py --system <prefix> <thumbnails> <bezels> <bezel folder> lists them; none for the stub) */
#define STATION_ART_PREFIX "naomi"
#define STATION_THUMBNAILS ""          /* e.g. "Sega_-_Mega_Drive_-_Genesis" */
#define STATION_BEZELS ""              /* e.g. "MegaDrive" (thebezelproject/bezelproject-MegaDrive) */
#define STATION_BEZEL_FOLDER ""        /* e.g. "MegaDrive" (retroarch/overlay/GameBezels/MegaDrive) */

/* The empty shelf's lines (src/ui/coverflow.c) */
#define STATION_SHELF_TIP "Copy your games (MAME's .zip sets, a GD-ROM's CHD in a folder of its name) over FTP, or add NFS shares in Settings > System."
#define STATION_DRIVES_TIP "Also: NaomiStation or naomi folders in /mnt/usb0, /mnt/ext1"
#define STATION_BIOS_TIP "naomi.zip, naomi2.zip and awbios.zip go in %s/"

#endif
