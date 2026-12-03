/*
 * YmirStation - the Saturn's profile: Ymir, the Sega Saturn emulator (src/SwanStationPS5.h includes it unless
 * another system is built). tools/build.sh and tools/make_release.py read the name and the version from here.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_PROFILE_H
#define STATION_PROFILE_H

#define STATION_SATURN 1
#define SwanStationPS5_NAME "YmirStation"           /* identifiers: the User-Agent of network requests, the Vulkan application name */
#define SwanStationPS5_TITLE "YmirStation"          /* what is shown on screen */
#define SwanStationPS5_TITLE_ID "PPSA98642"
#define SwanStationPS5_DATA_ROOT "/data/YmirStation" /* the data folder on the PS5 */
#define SwanStationPS5_VERSION "1.1.0" STATION_RC_SUFFIX
#define STATION_VRR 1 /* 120 Hz and VRR: the game's frames by its own clock (src/main.c, clock_wait) */
#define STATION_SYSTEM_NAME "Saturn"                /* the system, in the interface's texts */
#define STATION_CORE_NAME "Ymir"                    /* the emulator */
#define STATION_USB_FOLDER "saturn"                 /* games on a USB drive or extended storage: /mnt/usb0/saturn... */
#define STATION_THEME_MAIN "Saturn"                /* the names of the first two themes (src/ui/theme.c) */
#define STATION_THEME_LIGHT "Saturn Grey"
#define SwanStationPS5_CORE_YMIR 1 /* the emulator is Ymir (src/core/host.c), not SwanStation: the Saturn's parts */

#endif
