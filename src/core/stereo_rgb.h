/*
 * StereoStation: the 3D games' two eyes, in colour (src/core/stereo_rgb.c): what the TV shows of them (Settings >
 * Display > 3D view: 2D, anaglyph glasses, a 3D TV's side by side, cross-eyed) and what goes to a PS VR2 headset
 * (src/core/vr_eyes.c). RedStation's Virtual Boy eyes are src/core/stereo.c's.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The eyes come two ways: Gearsystem's frames hold both, side by side (the SegaScope 3-D Glasses: its own support, kept
 * on "Side by Side (Full)"); Mesen's are one eye each, the eye it says (the Famicom 3D System), or both eyes (-1).
 *
 * Two more, found here in Mesen's "both eyes" frames:
 *  - colour by turns: the American 3-D WorldRunner and Rad Racer, in their 3D mode, show a red frame (the red lens, the
 *    left eye), then a green and blue one (the right), and the glasses and the screen's glow do the rest. Seen here by
 *    the frames' redness going up and down by turns, frame after frame; each then is its eye's, in grey (its brightness:
 *    the lens's colour gone), and back to both eyes in colour when the game leaves its 3D mode.
 *  - the Pulfrich effect (Orb-3D: one lens dark, so that eye sees a little later, and what moves sideways stands out
 *    or sinks in): stereo_rgb_set_delay gives the right eye the picture of a few frames before.
 */
#ifndef STATION_STEREO_RGB_H
#define STATION_STEREO_RGB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define STEREO_RGB_BOTH_SIDE_BY_SIDE (-2) /* a frame holding the left eye's picture, then the right's */

/* A frame of the game, in the core's pixel format (libretro's: 0 0RGB1555, 1 XRGB8888, 2 RGB565): for one eye (0 left,
 * 1 right), both (-1, a game not in 3D), or both side by side (STEREO_RGB_BOTH_SIDE_BY_SIDE). What the TV shows back
 * (XRGB8888), or NULL (nothing new: the right eye's frame in 2D). */
const uint32_t *stereo_rgb_frame(const void *pixels, unsigned width, unsigned height, size_t pitch, int format, int eye,
                                 unsigned *out_w, unsigned *out_h, size_t *out_pitch);
/* The TV's view (Settings.vb_view: 0 2D, 1 red/cyan, 2 red/blue, 3 3D TV, 4 cross-eyed): true when it changed */
bool stereo_rgb_set_view(int view);
/* The TV's view now (stereo_rgb_set_view's) */
int stereo_rgb_view(void);
/* What the TV shows now, made again from the eyes (a new view, paused or not); NULL before a frame */
const uint32_t *stereo_rgb_picture(unsigned *out_w, unsigned *out_h, size_t *out_pitch);
/* Pulfrich: the right eye this many frames behind the left (0: off; at most STEREO_RGB_MAX_DELAY) */
#define STEREO_RGB_MAX_DELAY 4
void stereo_rgb_set_delay(int frames);
/* A game that draws its status bar in the right eye's frames only (3D Hot Rally): from this row down, the left eye
 * gets the right eye's picture (0: none) */
void stereo_rgb_set_shared_rows(unsigned from_row);
/* The eyes' pictures moved apart (+: what is in the picture further away) or together (-: nearer), in pixels, half
 * each: to line up a game's layers (Settings > Display > Eye alignment). True when it changed */
#define STEREO_RGB_MAX_SHIFT 24
bool stereo_rgb_set_shift(int pixels);
/* The eye of a "both eyes" frame by its colour (above): -1 none (not colour by turns), 0 left, 1 right. Updates the
 * frame-to-frame state: once a frame. */
int stereo_rgb_colour_eye(const uint32_t *pixels, unsigned width, unsigned height, size_t pitch_pixels);
/* The eyes to a PS VR2 headset (src/core/vr_eyes.c) too, while it's on */
void stereo_rgb_vr(bool on);

#endif
