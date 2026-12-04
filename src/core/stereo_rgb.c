/*
 * StereoStation: the 3D games' two eyes, in colour (src/core/stereo_rgb.h).
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "stereo_rgb.h"

#include "vr_eyes.h"

#include <stdlib.h>
#include <string.h>

#define MAX_W 512
#define MAX_H 480

static uint32_t eyes[2][MAX_W * MAX_H];
static unsigned eye_w, eye_h;
static bool have;
static int view;
static bool vr;
static uint32_t tv[2 * MAX_W * MAX_H]; /* cross-eyed: both eyes' width */
static unsigned tv_w, tv_h;
static uint32_t frame[MAX_W * MAX_H]; /* the core's frame, as XRGB8888 */
static uint32_t past[STEREO_RGB_MAX_DELAY][MAX_W * MAX_H]; /* Pulfrich: the last frames, a ring */
static unsigned past_next, past_count;
static int delay;
static unsigned shared_from; /* the rows from here down: the left eye's the right eye's (0: none) */
static int shift;                          /* the eyes moved apart (+) or together (-), in pixels */
static uint32_t moved[2][MAX_W * MAX_H];   /* the eyes as shown, moved by shift */
static const uint32_t *shown[2];           /* eyes[] or moved[] */

/* colour by turns: the last frame's redness, which way it went last, for how many frames in a row it turned */
static long long last_red;
static int last_sign, turns;
static bool colour_on;

static inline uint32_t pixel(const uint8_t *row, unsigned x, int format)
{
    if (format == 1) /* XRGB8888 */
        return ((const uint32_t *)row)[x] & 0xffffffu;
    const uint16_t p = ((const uint16_t *)row)[x];
    if (format == 2) /* RGB565 */
        return (uint32_t)((p >> 11 & 31) * 255 / 31) << 16 | (uint32_t)((p >> 5 & 63) * 255 / 63) << 8 |
               (uint32_t)((p & 31) * 255 / 31);
    return (uint32_t)((p >> 10 & 31) * 255 / 31) << 16 | (uint32_t)((p >> 5 & 31) * 255 / 31) << 8 | /* 0RGB1555 */
           (uint32_t)((p & 31) * 255 / 31);
}

static void copy_eye(int e, const void *pixels, unsigned x0, size_t pitch, int format)
{
    for (unsigned y = 0; y < eye_h; ++y)
    {
        const uint8_t *row = (const uint8_t *)pixels + y * pitch;
        uint32_t *o = &eyes[e][y * eye_w];
        for (unsigned x = 0; x < eye_w; ++x)
            o[x] = pixel(row, x0 + x, format);
    }
}

static inline unsigned luma(uint32_t c)
{
    return ((c >> 16 & 255) * 77 + (c >> 8 & 255) * 150 + (c & 255) * 29) >> 8;
}

int stereo_rgb_colour_eye(const uint32_t *px, unsigned w, unsigned h, size_t pitch_px)
{
    /* redness: how much redder than green or blue, over the picture (every other pixel) */
    long long red = 0;
    for (unsigned y = 0; y < h; y += 2)
        for (unsigned x = 0; x < w; x += 2)
        {
            const uint32_t c = px[y * pitch_px + x];
            const int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255;
            red += r - (g > b ? g : b);
        }
    const long long change = red - last_red;
    last_red = red;
    /* a turn: a big change (8 a pixel, on average), the other way from the last */
    const long long big = (long long)(w / 2) * (h / 2) * 8;
    const int sign = change > big ? 1 : change < -big ? -1 : 0;
    /* a turn every frame: a frame without one counts against it twice (a game's colours changing every other frame,
     * as the Disk System's own start-up screen does, never adds up), and a dozen in a row at most, so the picture is
     * back in colour a few frames after the game leaves its 3D mode */
    if (sign && sign == -last_sign)
        turns = turns < 12 ? turns + 1 : turns;
    else
        turns = turns > 2 ? turns - 2 : 0;
    last_sign = sign ? sign : last_sign;
    if (!turns)
        colour_on = false;
    else if (turns >= 6)
        colour_on = true;
    if (!colour_on)
        return -1;
    /* the redder of the two: the left eye's */
    return change > 0 ? 0 : change < 0 ? 1 : (last_sign > 0 ? 0 : 1);
}

/* a colour-by-turns frame's eye: its brightness, in grey (the brightest of its red, green and blue: the lens lets that
 * through) */
static void grey_eye(int e)
{
    uint32_t *o = eyes[e];
    for (unsigned i = 0; i < eye_w * eye_h; ++i)
    {
        const uint32_t c = o[i];
        uint32_t m = c >> 16 & 255;
        if ((c >> 8 & 255) > m)
            m = c >> 8 & 255;
        if ((c & 255) > m)
            m = c & 255;
        o[i] = m << 16 | m << 8 | m;
    }
}

void stereo_rgb_set_delay(int frames)
{
    frames = frames < 0 ? 0 : frames > STEREO_RGB_MAX_DELAY ? STEREO_RGB_MAX_DELAY : frames;
    if (frames != delay)
        past_count = 0;
    delay = frames;
}

/* the eyes as shown: each moved sideways by half the shift (the left eye left, the right eye right, for +), the edge
 * uncovered black */
static void place_eyes(void)
{
    const int a = shift / 2, b = shift - a; /* the left eye's move (to the left), the right eye's (to the right) */
    const int dx[2] = {-a, b};
    for (int e = 0; e < 2; ++e)
    {
        if (!dx[e])
        {
            shown[e] = eyes[e];
            continue;
        }
        for (unsigned y = 0; y < eye_h; ++y)
        {
            const uint32_t *src = &eyes[e][y * eye_w];
            uint32_t *o = &moved[e][y * eye_w];
            for (unsigned x = 0; x < eye_w; ++x)
            {
                const int from = (int)x - dx[e];
                o[x] = from >= 0 && from < (int)eye_w ? src[from] : 0;
            }
        }
        shown[e] = moved[e];
    }
}

void stereo_rgb_set_shared_rows(unsigned from_row)
{
    shared_from = from_row;
}

bool stereo_rgb_set_shift(int pixels)
{
    pixels = pixels < -STEREO_RGB_MAX_SHIFT ? -STEREO_RGB_MAX_SHIFT
             : pixels > STEREO_RGB_MAX_SHIFT ? STEREO_RGB_MAX_SHIFT : pixels;
    if (pixels == shift)
        return false;
    shift = pixels;
    return true;
}

/* the TV's picture from the eyes, in the view chosen */
static void compose(void)
{
    const uint32_t *l = shown[0], *r = shown[1];
    const unsigned w = eye_w, h = eye_h;
    switch (view)
    {
    case 1: /* red/cyan: the left eye's red, the right eye's green and blue (colour anaglyph) */
        tv_w = w, tv_h = h;
        for (unsigned i = 0; i < w * h; ++i)
            tv[i] = (l[i] & 0xff0000u) | (r[i] & 0x00ffffu);
        break;
    case 2: /* red/blue: each eye's brightness, through its own lens */
        tv_w = w, tv_h = h;
        for (unsigned i = 0; i < w * h; ++i)
            tv[i] = luma(l[i]) << 16 | luma(r[i]);
        break;
    case 3: /* 3D TV: both side by side, each squeezed into half the width (the TV stretches them again) */
        tv_w = w, tv_h = h;
        for (unsigned y = 0; y < h; ++y)
            for (unsigned e = 0; e < 2; ++e)
            {
                const uint32_t *src = &shown[e][y * w];
                uint32_t *o = &tv[y * w + e * (w / 2)];
                for (unsigned x = 0; x < w / 2; ++x)
                {
                    const uint32_t a = src[2 * x], b = src[2 * x + 1];
                    o[x] = (((a & 0xfefefeu) >> 1) + ((b & 0xfefefeu) >> 1));
                }
            }
        break;
    case 4: /* cross-eyed: the right eye's on the left, the left's on the right, full width */
        tv_w = 2 * w, tv_h = h;
        for (unsigned y = 0; y < h; ++y)
        {
            memcpy(&tv[y * 2 * w], &r[y * w], w * 4u);
            memcpy(&tv[y * 2 * w + w], &l[y * w], w * 4u);
        }
        break;
    default: /* 2D: the left eye's */
        tv_w = w, tv_h = h;
        memcpy(tv, l, (size_t)w * h * 4u);
        break;
    }
}

const uint32_t *stereo_rgb_frame(const void *pixels, unsigned width, unsigned height, size_t pitch, int format, int eye,
                                 unsigned *out_w, unsigned *out_h, size_t *out_pitch)
{
    if (!pixels)
        return NULL;
    const unsigned w = eye == STEREO_RGB_BOTH_SIDE_BY_SIDE ? width / 2 : width;
    if (!w || w > MAX_W || !height || height > MAX_H)
        return NULL;
    const bool resized = w != eye_w || height != eye_h || !have;
    eye_w = w, eye_h = height;
    if (eye == STEREO_RGB_BOTH_SIDE_BY_SIDE)
    {
        copy_eye(0, pixels, 0, pitch, format);
        copy_eye(1, pixels, w, pitch, format);
    }
    else if (eye < 0 || resized)
    {
        /* both eyes': unless its colour (or Pulfrich) says otherwise */
        const bool first = resized;
        for (unsigned y = 0; y < height; ++y)
        {
            const uint8_t *row = (const uint8_t *)pixels + y * pitch;
            for (unsigned x = 0; x < w; ++x)
                frame[y * w + x] = pixel(row, x, format);
        }
        const size_t bytes = (size_t)w * height * 4u;
        const int by_colour = eye < 0 ? stereo_rgb_colour_eye(frame, w, height, w) : -1;
        if (first)
            past_count = 0;
        if (by_colour >= 0 && !first)
        {
            memcpy(eyes[by_colour], frame, bytes);
            grey_eye(by_colour);
            eye = by_colour;
        }
        else if (delay > 0)
        {
            /* Pulfrich: the left eye now, the right eye the frame of delay frames ago (now, until there is one) */
            memcpy(eyes[0], frame, bytes);
            memcpy(eyes[1], past_count >= (unsigned)delay
                                ? past[(past_next + STEREO_RGB_MAX_DELAY - (unsigned)delay) % STEREO_RGB_MAX_DELAY]
                                : frame,
                   bytes);
            memcpy(past[past_next], frame, bytes);
            past_next = (past_next + 1) % STEREO_RGB_MAX_DELAY;
            past_count += past_count < STEREO_RGB_MAX_DELAY;
            eye = -1;
        }
        else
        {
            memcpy(eyes[0], frame, bytes);
            memcpy(eyes[1], frame, bytes);
            eye = -1;
        }
    }
    else
        copy_eye(eye, pixels, 0, pitch, format);
    if (shared_from && shared_from < height && eye >= 0)
        memcpy(&eyes[0][shared_from * w], &eyes[1][shared_from * w], (size_t)w * (height - shared_from) * 4u);
    have = true;
    place_eyes();
    if (vr)
    {
        vr_eyes_put(0, shown[0], w, height, w * 4u);
        vr_eyes_put(1, shown[1], w, height, w * 4u);
    }
    /* in 2D, a frame for the right eye alone changes nothing the TV shows (the left eye's picture stays: no flicker) */
    if (view == 0 && eye == 1 && !resized)
        return NULL;
    compose();
    *out_w = tv_w, *out_h = tv_h, *out_pitch = tv_w * 4u;
    return tv;
}

bool stereo_rgb_set_view(int v)
{
    v = v < 0 || v > 4 ? 0 : v;
    if (v == view)
        return false;
    view = v;
    return true;
}

int stereo_rgb_view(void)
{
    return view;
}

const uint32_t *stereo_rgb_picture(unsigned *out_w, unsigned *out_h, size_t *out_pitch)
{
    if (!have)
        return NULL;
    place_eyes();
    if (vr)
    {
        vr_eyes_put(0, shown[0], eye_w, eye_h, eye_w * 4u);
        vr_eyes_put(1, shown[1], eye_w, eye_h, eye_w * 4u);
    }
    compose();
    *out_w = tv_w, *out_h = tv_h, *out_pitch = tv_w * 4u;
    return tv;
}

void stereo_rgb_vr(bool on)
{
    if (vr && !on)
        vr_eyes_clear();
    vr = on;
}
