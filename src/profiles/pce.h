/*
 * TurboStation - the PC Engine's profile: Geargrafx, the PC Engine / TurboGrafx-16 emulator, with the CD-ROM²
 * (Super, Arcade) and the SuperGrafx (make SYSTEM=pce). tools/build.sh and tools/make_release.py read the name and
 * the version from here.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_PROFILE_H
#define STATION_PROFILE_H

#define STATION_PCE 1
#define SwanStationPS5_NAME "TurboStation"
#define SwanStationPS5_TITLE "TurboStation"
#define SwanStationPS5_TITLE_ID "PPSA98643"
#define SwanStationPS5_DATA_ROOT "/data/TurboStation"
#define SwanStationPS5_VERSION "1.1.0" STATION_RC_SUFFIX
#define STATION_VRR 1 /* 120 Hz and VRR: the game's frames by its own clock (src/main.c, clock_wait) */
#define STATION_SYSTEM_NAME "PC Engine"
#define STATION_CORE_NAME "Geargrafx"
#define STATION_USB_FOLDER "pce"
#define STATION_THEME_MAIN "TurboGrafx" /* the default theme (src/ui/theme.c) */
#define STATION_THEME_LIGHT "PC Engine"
#define STATION_SAVE_SUFFIX ".sav" /* a game's backup RAM: <saves>/<game file's name>.sav */

/* What kind of system it is (profiles/stub.h explains each) */
#define STATION_ROM_EXTENSIONS "pce;sgx" /* HuCards and SuperGrafx cards */
#define STATION_NAME_REGIONS 1
#define STATION_SAV_SAVES 1
#define STATION_JEWEL_ONLY 1

#endif
