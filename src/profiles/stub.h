/*
 * StubStation - the starter profile (make SYSTEM=stub): the Station interface with a built-in test core instead of an
 * emulator (src/core/stub_core.c), so the whole app runs on a PS5 (shelf, starting a game, game menu, save states,
 * saves, settings) before a real emulator is plugged in. tools/new-station.py copies it for a new system; the guide is
 * docs/STATION.md. tools/build.sh and tools/make_release.py read the name and the version from here.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_PROFILE_H
#define STATION_PROFILE_H

#define STATION_STUB 1                               /* this system's own code: #if defined(STATION_STUB) */
#define SwanStationPS5_NAME "StubStation"            /* identifiers: network requests' User-Agent, Vulkan's app name */
#define SwanStationPS5_TITLE "StubStation"           /* what is shown on screen */
#define SwanStationPS5_TITLE_ID "PPSA98644"          /* also in sce_sys/param.json */
#define SwanStationPS5_DATA_ROOT "/data/StubStation" /* the data folder on the PS5 */
#define SwanStationPS5_VERSION "1.1.0" STATION_RC_SUFFIX
#define STATION_VRR 1 /* 120 Hz and VRR: the game's frames by its own clock (src/main.c, clock_wait) */
#define STATION_SYSTEM_NAME "Stub"                   /* the system, in the interface's texts */
#define STATION_CORE_NAME "Stub test core"           /* the emulator */
#define STATION_USB_FOLDER "stub"                    /* games on a USB drive or extended storage: /mnt/usb0/stub... */
#define STATION_THEME_MAIN "Station"                 /* the names of the first two themes (src/ui/theme.c) */
#define STATION_THEME_LIGHT "Station Grey"
#define STATION_SAVE_SUFFIX ".sav"                   /* a game's save RAM: <saves>/<game file's name>.sav */

/* What kind of system it is (the shared code's switches; leave one out to get YmirStation's way) */
#define STATION_ROM_EXTENSIONS "stub"  /* files that are games by themselves, as cartridges (';' between several) */
#define STATION_NAME_REGIONS 1         /* no serials: a game's region comes from its file name, "(USA)" or "(JP)" */
#define STATION_SAV_SAVES 1            /* the Saves screen lists <saves>/<game>.sav (src/ui/sav_saves.inc) */
/* #define STATION_JEWEL_ONLY 1 */     /* every game in a CD jewel case, its cover stretched to fill it; without it (as
                                        * here), tall cases too (Settings > Library > Case size, as YmirStation's) */
/* #define STATION_DVD_ONLY 1 */       /* every game in a DVD case (an Amaray keep case: PS2, GameCube, Wii...) */
#define STATION_CASE_CHOICE 1          /* Settings > Library > Case style: jewel, DVD or by cover, to try them all */
#define STATION_NO_CHD 1               /* the core shares no libchdr (src/ra/chd_reader.c: no .chd hashes) */
#define STATION_NO_BIOS 1              /* no BIOS to describe (src/main.c, app_describe_bios) */
#define STATION_VR_UI 1                /* the PS VR2 settings (Settings > PS VR2, the first start's PS VR2 page), without
                                        * the headset code (STATION_VR: RedStation's): kept for when a system has it */
#define STATION_TEST_CORE 1            /* the built-in test core (src/core/stub_core.c) is the emulator: remove it when
                                        * the real one is in src/core/host.c */

/* Its settings rows (src/ui/) and its credits (Settings > About) */
#define STATION_SETTINGS_INC "settings_stub.inc"
#define STATION_CREDITS_AUTHOR "JJBurtenshaw"
#define STATION_CREDITS_EMULATOR "the built-in test core"

/* Art: libretro-thumbnails' folder for covers, title screens and gameplay pictures, and The Bezel Project's
 * (tools/make-art-index.py --system <prefix> <thumbnails> <bezels> <bezel folder> lists them; none for the stub) */
#define STATION_ART_PREFIX "stub"
#define STATION_THUMBNAILS ""          /* e.g. "Sega_-_Mega_Drive_-_Genesis" */
#define STATION_BEZELS ""              /* e.g. "MegaDrive" (thebezelproject/bezelproject-MegaDrive) */
#define STATION_BEZEL_FOLDER ""        /* e.g. "MegaDrive" (retroarch/overlay/GameBezels/MegaDrive) */

/* The empty shelf's lines (src/ui/coverflow.c) */
#define STATION_SHELF_TIP "Copy your games (.stub files) over FTP, or add NFS shares in Settings > System."
#define STATION_DRIVES_TIP "Also: StubStation or stub folders in /mnt/usb0, /mnt/ext1"
#define STATION_BIOS_TIP "No BIOS needed (BIOS folder: %s/)"

#endif
