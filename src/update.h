/*
 * SwanStationPS5 - updates from the project's GitHub releases.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef SwanStationPS5_UPDATE_H
#define SwanStationPS5_UPDATE_H

#include "SwanStationPS5.h"

enum UpdateState
{
    UPDATE_IDLE,
    UPDATE_CHECKING,
    UPDATE_NONE,      /* this is the newest version */
    UPDATE_AVAILABLE, /* update_version() is newer */
    UPDATE_INSTALLING,
    UPDATE_INSTALLED, /* restart SwanStationPS5 to use it */
    UPDATE_FAILED,    /* update_message() says why */
};

/* Where updates come from: a Station app's own repository (JJBurtenshaw/MegaStation-PS5...), whose releases carry
 * <App>-PS5-vX.Y.Z.zip with the app's title ID folder inside, as tools/station/release-one.sh publishes them */
#if defined(SwanStationPS5_STATION)
#define UPDATE_REPO "JJBurtenshaw/" SwanStationPS5_TITLE "-PS5"
#else
#define UPDATE_REPO "darkxex/SwanStationPS5"
#endif

void update_check(void);   /* in the background */
void update_install(void); /* in the background; needs UPDATE_AVAILABLE */
int update_state(void);
const char *update_version(void);
const char *update_message(void);

#endif
