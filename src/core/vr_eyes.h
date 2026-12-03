/*
 * The game's picture for each eye of a PS VR2 headset, in full colour (src/core/vr_eyes.c): what a system other than
 * the Virtual Boy shows in it (RedStation's eyes are src/core/stereo.c's).
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * MegaStation: a game on a big screen in the headset, both eyes the same picture; and Nuclear Rush, written for the
 * Sega VR headset, each eye its own (BlastEm says which eye each frame is for: cores/blastem/patches/0014).
 * The emulation puts frames in (vr_eyes_put); the headset's thread copies them out (vr_eyes_copy).
 */
#ifndef STATION_VR_EYES_H
#define STATION_VR_EYES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VR_EYES_MAX_W 1024
#define VR_EYES_MAX_H 1024

/* A frame of the game, XRGB8888: for one eye (0 left, 1 right), or both (-1) */
void vr_eyes_put(int eye, const void *pixels, unsigned width, unsigned height, size_t pitch);
/* The eyes copied out (each VR_EYES_MAX_W x VR_EYES_MAX_H words at most, rows packed: *width words a row) when they've
 * changed since `known`; their serial back (0: none yet). Both are the same size: a frame of a new size starts both. */
uint32_t vr_eyes_copy(uint32_t *left, uint32_t *right, int *width, int *height, uint32_t known);
/* None any more (the game closed): the headset shows the screen dimly lit again */
void vr_eyes_clear(void);

#endif
