/*
 * The PS VR2 headset view (src/platform/vr/vr.cpp): RedStation's two eyes, each on its own screen in the headset;
 * MegaStation's game on a big screen (src/core/vr_eyes.c), in 3D for Nuclear Rush and the Sega VR headset.
 * Only built where the profile defines STATION_VR; the settings behind it (Settings > PS VR2, the first start's PS VR2
 * page) are STATION_VR_UI's, which StubStation has without the code.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_VR_H
#define STATION_VR_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Where the headset is */
typedef enum
{
    VR_OFF = 0,         /* Settings > PS VR2 is off */
    VR_LOOKING = 1,     /* on, no headset found (none plugged in, or switched off): looked for again every few seconds */
    VR_ON = 2,          /* the game is in the headset */
    VR_UNSUPPORTED = 3  /* the headset is there but this firmware's VR libraries aren't known (third_party/hmd2) */
} VrState;

/* The settings, every frame (cheap): on or off, the screen's size (0 small .. 3 huge), its distance (0 near .. 2 far),
 * the LEDs' colour (STEREO_COLOURS), whether the headset shows the interface (the TV's picture, flat: the shelf, the
 * menus) instead of the game in 3D, and whether the screen moves with the head (follow) or stays fixed in the room
 * where the head faced when the headset came on (the default). The headset's thread starts the first time it's on. */
void vr_configure(bool enabled, int size, int distance, int colour, bool interface, bool follow);
/* The screen fixed again in front of the head, as it is now (Options held for a second); with follow on (the screen moving with
 * the head) there's nothing to do */
void vr_recentre(void);
VrState vr_state(void);
/* Where the head points while the game is in the headset (false: it isn't, or the head isn't tracked): degrees turned
 * right of straight ahead (-180 to 180) and tilted up (-90 to 90). Straight ahead is where the screen was placed in the
 * room, and moves with it (Options held); with the screen following the head, where the head faced at first. */
bool vr_head(float *right, float *up);
/* The PS VR2 system modules (libSceHmd2, libSceVrTracker2) loaded: first thing in main, before the storage is unlocked,
 * after which they can't be (the result is logged when the headset's thread starts). Whatever the settings say: they
 * aren't known yet then. */
void vr_preload(void);
/* The headset's session closed and its thread stopped, before the app quits */
void vr_shutdown(void);

#ifdef __cplusplus
}
#endif

#endif
