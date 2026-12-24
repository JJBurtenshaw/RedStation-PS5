/*
 * SwanStationPS5 v2 - the screen through Vulkan (RADV, VK_KHR_display on VideoOut).
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef SwanStationPS5_VK_PRESENT_H
#define SwanStationPS5_VK_PRESENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Takes over the TV through Vulkan. The interface keeps drawing on the CPU
 * into a canvas_w x canvas_h RGBA canvas, which is uploaded every frame. */
#if defined(SwanStationPS5_DESKTOP)
struct SDL_Window;
void vkp_desktop_window(struct SDL_Window *window); /* PC: before vkp_open, a window made with SDL_WINDOW_VULKAN */
#endif
bool vkp_open(int canvas_w, int canvas_h, char *error, size_t size);
/* Call before emulation; false means skip the frame. */
bool vkp_begin_frame(void);
/* Composite the RGBA canvas over the game and queue FIFO presentation. */
void vkp_present(const uint32_t *pixels, size_t pitch_bytes);
void vkp_close(void);
/* "1920x1080 @ 59.94 Hz" once open */
const char *vkp_describe(void);
/* A core renders through Vulkan and has handed over a picture. */
bool vkp_game_image_ready(void);
/* Compile the selected display shaders and upload static textures before gameplay. */
void vkp_prepare_game(int shader, bool fsr);
/* Draw that picture in this rectangle of the canvas, under it, this frame. */
/* crop: share of the picture's height hidden at the top and at the bottom */
/* shader: the values of Settings > Display > Shader, 99 supersampling (averaged down); tex_*: the picture's size; lines: the PS1's */
/* The game picture's colours (1, 1, 0: unchanged) and sharpening (0 none .. 1). */
void vkp_set_colour(float brightness, float saturation, float warmth, float sharpen);
/* The final scale of the game picture: nearest (sharp pixels) instead of bilinear. Needs no shader. */
void vkp_set_game_nearest(bool nearest);
void vkp_set_framegen(int generated, double core_hz, double speed, bool nominal); /* Settings > Display > Frame interpolation;
                                                                                the core's rate, the emulation's speed (%), and whether it is normal */
void vkp_set_fsr(bool on);            /* Settings > Display > FSR 1 */
double vkp_display_hz(void);         /* the screen's refresh rate (0 when unknown) */
int vkp_screen_height(void);         /* the TV mode's height in pixels (0 when unknown) */
int vkp_framegen_times(void);         /* the frames shown for each of the game's while frames are being generated (2 to 4), else 0 */
double vkp_framegen_hz(void);         /* the display's rate while frames are being generated, else 0 */
void vkp_frame_repeated(void);        /* the core's last frame repeats the picture of the one before */
void vkp_want_high_refresh(bool on);  /* before vkp_open: the 120 Hz mode */
bool vkp_set_mode(int width, int height, char *error, size_t size); /* the TV's mode, at once (with the GPU interface); the screen's objects are made again */
void vkp_want_size(int width, int height); /* before vkp_open: the screen's mode (the canvas's size when the TV has none like it) */
void vkp_show_game(float x, float y, float w, float h, float crop, int shader, int tex_w, int tex_h, int lines);

/* The interface drawn by the GPU instead of the CPU canvas (vk_ui.inc). Coordinates are canvas pixels. */
typedef struct
{
    float x, y, u, v;
    uint32_t argb; /* tint, multiplied with the texture */
} VkpUiVertex;
bool vkp_ui_open(char *error, size_t size); /* after vkp_open; false: keep the canvas */
bool vkp_ui_active(void);
int vkp_ui_texture_create(const uint8_t *rgba, int w, int h, bool smooth, bool mips, bool copy); /* -1: failed; copy: else rgba must outlive it */
void vkp_ui_texture_free(int id);
void vkp_ui_texture_update(int id, const uint8_t *rgba);
/* The software renderer's picture, a texture made above, as this frame's game image (vkp_show_game then draws it
 * with the picture's shader, as it draws a core's Vulkan image); -1: none. False when it can't be. */
bool vkp_ui_game_texture(int id);
void vkp_ui_blend(bool on);                 /* the next draws are blended (default) or copied, ignoring the texture's alpha */
void vkp_ui_game_here(void);                /* the game's picture goes here in the list: the border drawn so far is under it */
void vkp_ui_begin(uint32_t clear_argb);     /* a new frame's list; the colour the screen is cleared to under it and the game (alpha 0: black) */
void vkp_ui_clip(int x, int y, int w, int h); /* w <= 0: none */
void vkp_ui_draw(int id, const VkpUiVertex *v, int count); /* triangles; id < 0: no texture (the tint alone) */
/* who sees the next draws (RedStation's 3D shelf in the PS VR2 headset): everyone, the TV alone, or one eye */
enum
{
    UI_VIEW_ALL,
    UI_VIEW_TV,
    UI_VIEW_LEFT,
    UI_VIEW_RIGHT
};
void vkp_ui_view(int view);
bool vkp_ui_stereo(void); /* whether this frame's interface is also drawn from each eye for the headset */
void vkp_present_ui(void);                  /* the frame: the game, then the list */
/* The screen's finished picture for the PS VR2 headset (vk_mirror.inc): made every other frame while wanted; copied
 * out from any thread when it isn't `known` (the serial of the copy the caller has; 0: none yet): RGBA, *w x *h, the
 * left eye's picture in its left half and the right eye's in its right half (the same picture twice, except when the
 * interface is drawn from each eye: vkp_mirror_stereo). */
void vkp_mirror_want(bool on);
void vkp_mirror_stereo(bool on); /* the interface's 3D parts drawn from each eye, when nothing else is on the screen */
uint32_t vkp_mirror_copy(uint8_t *rgba, int *w, int *h, uint32_t known);
/* when the presents really reached the screen (VK_KHR_present_wait): over the last 2 s, the median and the shortest
 * time between two, how many, and the window's number (counting up); false while it has none */
bool vkp_present_stats(double *median_ms, double *min_ms, int *count, unsigned *window);

#endif
