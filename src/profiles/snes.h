/*
 * CycleStation - the snes profile (make SYSTEM=snes): the Super Nintendo / Super Famicom with bsnes, cycle-accurate
 * (src/core/host.c, apply_snes_options).
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_PROFILE_H
#define STATION_PROFILE_H

#define STATION_SNES 1                               /* this system's own code: #if defined(STATION_SNES) */
#define SwanStationPS5_NAME "CycleStation"            /* identifiers: network requests' User-Agent, Vulkan's app name */
#define SwanStationPS5_TITLE "CycleStation"           /* what is shown on screen */
#define SwanStationPS5_TITLE_ID "PPSA98646"          /* also in systems/snes/sce_sys/param.json */
#define SwanStationPS5_DATA_ROOT "/data/CycleStation" /* the data folder on the PS5 */
#define SwanStationPS5_VERSION "1.1.0" STATION_RC_SUFFIX
#define STATION_SYSTEM_NAME "Super Nintendo"          /* the system, in the interface's texts */
#define STATION_CORE_NAME "bsnes"                    /* the emulator */
#define STATION_USB_FOLDER "snes"                    /* games on a USB drive or extended storage: /mnt/usb0/snes... */
#define STATION_THEME_MAIN "Super Nintendo"              /* the default theme (src/ui/theme.c) */
#define STATION_THEME_LIGHT "Super Famicom"
#define STATION_SAVE_SUFFIX ".sav"                   /* a game's save RAM: <saves>/<game file's name>.sav */

/* What kind of system it is (the shared code's switches; leave one out to get YmirStation's way) */
#define STATION_ROM_EXTENSIONS "sfc;smc" /* Super Nintendo / Super Famicom cartridges (No-Intro names them .sfc) */
#define STATION_NAME_REGIONS 1         /* no serials: a game's region comes from its file name, "(USA)" or "(JP)" */
#define STATION_SAV_SAVES 1            /* the Saves screen lists <saves>/<game>.sav (src/ui/sav_saves.inc) */
/* #define STATION_DVD_ONLY 1 */       /* every game in a DVD case (an Amaray keep case: PS2, GameCube, Wii...) */
#define STATION_JEWEL_ONLY 1           /* no tall cases (their pictures left out) */
#define STATION_BOXES 1                /* every game in its cardboard box (src/ui/case3d.c, case3d_box) */
#define STATION_NO_CHD 1               /* the core shares no libchdr (src/ra/chd_reader.c: no .chd hashes) */
#define STATION_VRR 1                  /* 120 Hz and VRR: the game's frames by its own clock (src/main.c, clock_wait) */
#define STATION_EMU_THREAD 1           /* heavy games run on a thread of their own (src/core/host.c, Settings > System) */

/* Its settings rows (src/ui/) and its credits (Settings > About) */
#define STATION_SETTINGS_INC "settings_snes.inc"
#define STATION_CREDITS_AUTHOR "JJBurtenshaw"
#define STATION_CREDITS_EMULATOR "bsnes by Near and its contributors"

/* Art: libretro-thumbnails' folder for covers, title screens and gameplay pictures, and The Bezel Project's
 * (tools/make-art-index.py --system <prefix> <thumbnails> <bezels> <bezel folder> lists them) */
#define STATION_ART_PREFIX "snes"
#define STATION_THUMBNAILS "Nintendo_-_Super_Nintendo_Entertainment_System"
#define STATION_BEZELS "SNES"          /* thebezelproject/bezelproject-SNES */
#define STATION_BEZEL_FOLDER "SNES"    /* retroarch/overlay/GameBezels/SNES */

/* The empty shelf's lines (src/ui/coverflow.c) */
#define STATION_SHELF_TIP "Copy your games (.sfc and .smc cartridges) over FTP, or add NFS shares in Settings > System."
#define STATION_DRIVES_TIP "Also: CycleStation or snes folders in /mnt/usb0, /mnt/ext1"
#define STATION_BIOS_TIP "No BIOS needed; DSP, Cx4 and ST chip firmware goes in %s/"

#endif
