/*
 * SwanStationPS5 - a PS1 jewel case in 3D (assets/case.obj), drawn with plat_draw_mesh.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef SwanStationPS5_CASE3D_H
#define SwanStationPS5_CASE3D_H

#include "../platform/platform.h"

#include <stdbool.h>
#include <stdint.h>

/* Loads the model on first use; false when the file is missing or unreadable (callers fall back to flat covers). */
bool case3d_available(void);

/* Width / height of the case facing the camera (the square case's: a tall one is as wide, and taller). */
float case3d_aspect(void);

/* YmirStation: the case's size. 0 by the cover's shape (a tall cover gets the tall case of North American Saturn games,
 * a square one the jewel case of Japanese and European ones), 1 all square, 2 all tall. Stays until changed. */
void case3d_size_mode(int mode);

/* The case's kind: 0 the CD jewel case (and YmirStation's tall cases, case3d_size_mode), 1 the DVD case (an Amaray keep
 * case, for systems whose games came in them: every case the same, as tall as a DVD case, its cover stretched to its
 * sleeve), 2 by the cover's shape (a DVD cover, 1.3 to 1.55 times as high as wide, gets a DVD case; the others, 0's).
 * Stays until changed. */
void case3d_style(int style);

/* How much taller this cover's case is than a square one (1 square), in the current size mode. case3d_draw's `h` is
 * a square case's height: a tall case is as wide (h * case3d_aspect()) and stands h * case3d_stretch(cover) high, from
 * the same table line (cy + h / 2). */
float case3d_stretch(const PlatTexture *cover);

/* A tall case's height over a square one's (as a North American Saturn case's over a CD jewel case's): every tall case
 * is this size, its cover stretched a little to fit when the scan is another shape. case3d_max_stretch is the same. */
float case3d_tall_stretch(void);
float case3d_max_stretch(void);
/* MegaStation: a cartridge's snap case's height over a jewel case's */
float case3d_snap_stretch(void);

/* A case's depth over a jewel case's, for its stretch (case3d_stretch): a tall case is twice as thick. */
float case3d_thickness(float stretch);

/* Thickness / height: the edge showing when the case is turned (the deepest case the size mode shows). */
float case3d_depth(void);

/* The turn (radians, either way) up to which only the case's front is in view: further, its side shows. */
float case3d_max_yaw(void);
/* The tilt (radians, either way: top away or towards the camera) up to which the back is still out of view. */
float case3d_max_pitch(void);

/* The launch animation of the case drawn next (case3d_draw takes it and forgets it): `open` (0..1) swings its lid open on
 * the hinge, `spin` (radians) turns the CD on its tray; `in_tray`: the CD stays flat on the tray, without lifting or growing. */
void case3d_launch(float open, float spin, bool in_tray);
/* Forgets what was set for the next case (its launch, its disc or cartridge's scan, turning round) when no case is drawn
 * after all (StereoStation's arcade posters) */
void case3d_skip(void);
/* The next case drawn's disc or cartridge is this picture of it (another frontend's scan: a whole disc, square; a
 * cartridge or HuCard, its background clear), instead of the CD's printed ring over the cover or the generic cartridge
 * with the cover as its label; NULL (or not called): those. Taken by the next case3d_draw only. */
void case3d_disc_art(PlatTexture *scan);
/* The next case drawn's scan (case3d_disc_art) may still be on its way: no disc or cartridge comes out until it is
 * there, rather than the drawn one first. Taken by the next case3d_draw only. */
void case3d_disc_art_pending(bool pending);
/* CycleStation: the next box drawn's top end is this picture of it (another frontend's box top: a wide strip), instead
 * of plain card. Taken by the next case3d_draw only. */
void case3d_top_art(PlatTexture *top);
/* TurboStation: the case launched next holds a HuCard, which comes out (growing a little, never spinning) instead of
 * the CD; taken by the next case3d_draw only */
/* The next case drawn may turn on past its side to its back (its yaw not held at case3d_max_yaw). Taken by the next
 * case3d_draw only. */
void case3d_turn_round(void);
/* The next case drawn shows the game's own box back and spine pictures (another frontend's scans) on its back and down
 * its spine; either NULL: the case's own. Taken by the next case3d_draw only. */
void case3d_case_art(PlatTexture *back, PlatTexture *spine);
void case3d_hucard(bool on);
/* MegaStation: the next case drawn is a cartridge's black snap case (as Mega Drive / Genesis games came in), whatever
 * its cover's shape, and a cartridge comes out of it when launched: 1 a Mega Drive cartridge, 2 a 32X one; 0 (or not
 * called) the case its cover gets. Taken by the next case3d_draw only. */
void case3d_cartridge(int kind);

/* CycleStation: the next case drawn is a Super Nintendo game's cardboard box, its cover printed on the front, as high
 * as the cover's shape makes it; launched, a cartridge rises out of its top: 1 a Super Nintendo cartridge (North America,
 * Europe), 2 a Super Famicom one. Taken by the next case3d_draw only. */
void case3d_box(int kind);
/* StubStation: a box drawn among cases: the share of its size that makes it as wide as a case */
float case3d_box_fit(void);
/* CycleStation: the shelf's sizes are the boxes' (case3d_aspect, case3d_depth); case3d_box_base is a North American
 * box's height in jewel cases' (the shelf scales by it). Stays until changed. */
void case3d_boxes(bool on);
float case3d_box_base(void);

/* Whether the cover gets light (its shading and the glare over the lid's plastic); off: the picture as it is. The rest of
 * the case and the CD keep theirs. Stays until changed. */
void case3d_lighting(bool on);

/* How dark the patch of a case's contact shadow on the floor is (a case with a reflection has it): 1 as it is, less is more
 * transparent, 0 none. Stays until changed. */
void case3d_floor_shadow(float strength);

/* The next case drawn lights its cover sheet like matte paper (plain diffuse light from the light point of the plastic's
 * glare: it darkens as it turns from the light, no shine): for the picture shown for games without a cover. */
void case3d_matte(bool on);

/* One case centred on (cx, cy), `h` pixels tall. `yaw` turns it about the vertical axis (radians, positive takes its
 * right edge away from the camera), `pitch` about the horizontal one (positive takes its top away). `cover` is the front art (NULL: a plain card). `tint` shades it (rgb) and fades
 * it (alpha), like the flat covers' tint. `reflection` adds the mirror image on the floor below. */
/* The next case's place in the PS VR2 headset's 3D shelf: `pixels` further back than the shelf's middle (the
 * difference between the eyes' pictures, in canvas pixels). Taken by the next case3d_draw only; nothing without the
 * headset. Each case is drawn once for the TV and once from each eye when plat_draw_eyes says so. */
void case3d_stereo_push(float pixels);
void case3d_draw(PlatTexture *cover, float cx, float cy, float h, float yaw, float pitch, uint32_t tint,
                 bool reflection);

#endif
