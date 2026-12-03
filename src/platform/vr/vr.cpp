/*
 * The PS VR2 headset view (src/platform/vr/vr.h; the plan: docs/REDSTATION-VR.md). RedStation: the Virtual Boy's two
 * eyes, each on its own screen in the headset, as the Virtual Boy's visor showed them. MegaStation: the game on a big
 * screen, both eyes the same picture, or each its own for Nuclear Rush and the Sega VR headset (src/core/vr_eyes.c).
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The headset side is Photo Splat VR's hmd2 library (third_party/hmd2): it loads the PS5's VR modules, opens the
 * headset's VideoOut port (bus 32) with three eye buffers in CPU-written direct memory, and submits each frame
 * through the PS5's reprojection (60 frames a second, each shown twice at the headset's 120 Hz). The TV keeps the
 * app's own picture (its Vulkan output on the main port), so the interface and the TV's 3D view go on as before.
 *
 * Everything runs on a thread of its own, never the emulation's or the interface's:
 *   - while Settings > PS VR2 is off, nothing (no VR module is even loaded);
 *   - on, and no session: hmd2::init, and when that fails (no headset, or one switched off), a cheap probe every few
 *     seconds (hmd2::headset_ready) until one is there;
 *   - in a session: each frame, the eyes as the game last drew them (src/core/stereo.c, stereo_copy_eyes) are drawn
 *     on a screen in front of each eye, coloured as the LEDs; the headset switched off ends the session (the TV goes
 *     on as ever) and the probe starts again.
 *
 * The screen: fixed in the room (Settings > PS VR2 > Screen, the default; drawn from where the eyes are each frame:
 * "the screen fixed in the room", below), or following the head (it stays in front of the eyes wherever the head
 * turns, as in the Virtual Boy), the frame submitted with the pose it was predicted for, so reprojection holds it there. Its width is an angle
 * (Settings > PS VR2 > Screen size), its distance (Distance) where the two eyes' screens converge: each eye's
 * picture sits half the eyes' distance apart (63 mm) at that distance, so the Virtual Boy's own parallax is depth
 * around it. Placed by the headset's own field of view (hmd2::field_of_view: the tangents out, in, up and down).
 *
 * The eye buffers are tiled (64 KiB R_X tiles): each screen pixel's byte offset is worked out once, when the size or
 * the distance changes (a table), and a buffer is drawn again only when the game has drawn a new frame since (or the
 * colour changed). With the Virtual Boy's 50 frames a second, about a million pixel writes a frame at most.
 */
#include "vr.h"

extern "C"
{
#include "../../SwanStationPS5.h"
#include "../../core/stereo.h"
#include "../../core/vr_eyes.h"
#include "../vk/vk_present.h"
}

#if defined(STATION_VR)

#include "../../../third_party/hmd2/hmd2.h"

#include <atomic>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

extern "C" int sceSysmoduleLoadModule(uint32_t id);

namespace
{
int preload_rc[2] = {1, 1}; /* vr_preload's sceSysmoduleLoadModule results (1: not tried) */

constexpr float kHalfIpd = 0.0315f;                                /* half of 63 mm, the eyes' usual distance */
constexpr float kSizeDegrees[4] = {36.0f, 48.0f, 60.0f, 72.0f};     /* Screen size: small, medium, large, huge */
constexpr float kDistanceMetres[3] = {1.0f, 2.0f, 4.0f};            /* Distance: near, middle, far */
constexpr uint64_t kProbeUs = 4000000;                              /* a headset looked for again every 4 s */
constexpr uint64_t kStatusUs = 2000000;                             /* the session's headset checked every 2 s */
constexpr uint32_t kEyeSize = 2048; /* each eye's buffer, square (the panel is about 2000 a side): the Virtual Boy's 384
                                     * columns take about 700 at Medium, so none is lost and the scaling stays even */
constexpr int kMirrorMax = 2 * 960 * 540; /* the interface's pictures, the eyes' side by side (vk_mirror.inc) */

std::atomic<bool> want_on{false}, want_ui{false}, want_follow{false}, stop_thread{false};
std::atomic<unsigned> recentre_asked{0}; /* vr_recentre's count */
std::atomic<int> want_size{1}, want_distance{1}, want_colour{0}, state{VR_OFF};
pthread_t thread;
bool thread_started;

uint64_t now_us()
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)ts.tv_nsec / 1000u;
}

void hmd2_log(const char *line)
{
    SwanStationPS5_log("vr: %s", line);
}

/* What the screen shows: the game, each eye its own picture (the Virtual Boy's 12:7), or the interface, the TV's
 * picture flat, the same for both eyes (16:9) */
enum Mode
{
    MODE_GAME = 0,
    MODE_UI = 1
};

/* One axis of the scaling: for each pixel of the screen, the two source pixels it lies between and how far towards
 * the second (0..256). "Sharp bilinear": magnified, each source pixel stays a flat square and only the line between two
 * is blended (over one screen pixel), so every column and row comes out the same width; shrunk, plain bilinear. */
struct Taps
{
    uint16_t *i0 = nullptr, *i1 = nullptr, *w = nullptr;
    void free_all()
    {
        free(i0), free(i1), free(w);
        i0 = i1 = w = nullptr;
    }
    bool build(int dst, int src)
    {
        free_all();
        i0 = (uint16_t *)malloc(sizeof(uint16_t) * dst);
        i1 = (uint16_t *)malloc(sizeof(uint16_t) * dst);
        w = (uint16_t *)malloc(sizeof(uint16_t) * dst);
        if (!i0 || !i1 || !w)
            return false;
        const float scale = (float)dst / (float)src;
        for (int x = 0; x < dst; ++x)
        {
            const float c = ((float)x + 0.5f) / scale - 0.5f;
            int a = (int)floorf(c);
            float f = c - (float)a;
            if (scale > 1.0f)
                f = fminf(fmaxf((f - 0.5f) * scale + 0.5f, 0.0f), 1.0f);
            if (a < 0)
                a = 0, f = 0.0f;
            if (a >= src - 1)
                a = src - 1, f = 0.0f;
            i0[x] = (uint16_t)a;
            i1[x] = (uint16_t)(a + 1 < src ? a + 1 : a);
            w[x] = (uint16_t)lroundf(f * 256.0f);
        }
        return true;
    }
};

/* the screen in the eye buffer: both eyes' the same size, each at its own place; each pixel's byte offset there */
struct Screen
{
    int x0 = 0, y0 = 0;
    uint32_t *offset = nullptr;
};

Screen screens[2];
int screen_w, screen_h;
Taps taps_x, taps_y;
int geometry_size = -1, geometry_distance = -1, geometry_mode = -1;
unsigned geometry_version;
uint32_t *scratch[2]; /* the screen's pixels, ready to copy: each eye's */

/* per eye buffer: what was last drawn into it */
struct Drawn
{
    unsigned version = ~0u;
    uint32_t serial = ~0u;
};
Drawn drawn[4];

#if defined(STATION_VB)
/* the Virtual Boy's eyes: each pixel's brightness, shown in the LEDs' colour (lut) */
uint8_t eye_left[STEREO_EYE_W * STEREO_EYE_H], eye_right[STEREO_EYE_W * STEREO_EYE_H];
constexpr float kGameAspect = (float)STEREO_EYE_W / (float)STEREO_EYE_H; /* square pixels: 12:7 */
#else
/* the game's picture for each eye, in colour (src/core/vr_eyes.c), as large as it comes */
uint32_t *eye_rgb[2];
constexpr float kGameAspect = 4.0f / 3.0f; /* a TV's picture, whatever its pixels */
#endif
int game_w = STEREO_EYE_W, game_h = STEREO_EYE_H; /* the game's picture now */
float texture_aspect = kGameAspect;                /* the screen's width to its height */

/* a screen with nothing on it yet, dimly lit so it's seen where it is: the LEDs' red, or grey */
inline uint32_t idle_pixel()
{
#if defined(STATION_VB)
    return hmd2::pixel(28, 0, 0);
#else
    return hmd2::pixel(18, 18, 18);
#endif
}
uint8_t *mirror; /* the interface's picture, RGBA */
int mirror_w, mirror_h;
uint32_t eye_serial, mirror_serial; /* 0: none (the game's eyes, the interface's picture) */
uint32_t content_serial = 1;           /* what scratch holds: changes with either, the colour or the mode */
bool render_due = true;                /* scratch to be drawn again (new content, or a new geometry) */
int texture_mode = -1;                 /* the mode the content was last fetched for */
#if defined(STATION_VB)
uint32_t lut[256]; /* the LEDs' colour for each brightness */
int lut_colour = -1;
#endif

void free_geometry()
{
    for (int e = 0; e < 2; ++e)
    {
        free(screens[e].offset);
        screens[e].offset = nullptr;
        free(scratch[e]);
        scratch[e] = nullptr;
    }
    taps_x.free_all();
    taps_y.free_all();
    screen_w = screen_h = 0;
}

bool build_geometry(int mode, int size, int distance, uint32_t buffer_width)
{
    free_geometry();
    const int eye_w = hmd2::eye_size(), eye_h = hmd2::eye_height();
    hmd2::Fov fov = hmd2::field_of_view();
    if (!(fov.out > 0.1f && fov.in > 0.1f && fov.top > 0.1f && fov.bottom > 0.1f))
        fov = {1.2f, 1.2f, 1.2f, 1.2f}; /* (a headset that gave none: a plain 100 degrees) */
    const float aspect = mode == MODE_UI ? 16.0f / 9.0f : kGameAspect;
    const float half_w = tanf(kSizeDegrees[size & 3] * 3.14159265f / 360.0f);
    const float half_h = half_w / aspect;
    const float centre = kHalfIpd / kDistanceMetres[distance % 3];
    /* the same size for both eyes (their tangents' spans can differ a little: the narrower's) */
    const float px_x = fminf(eye_w / (fov.out + fov.in), eye_w / (fov.in + fov.out));
    screen_w = (int)lroundf(2.0f * half_w * px_x);
    screen_h = (int)lroundf(2.0f * half_h * eye_h / (fov.top + fov.bottom));
    if (screen_w > eye_w)
        screen_w = eye_w;
    if (screen_h > eye_h)
        screen_h = eye_h;
    if (screen_w < 16 || screen_h < 16)
        return false;
    for (int e = 0; e < 2; ++e)
    {
        Screen &s = screens[e];
        /* the left eye's left is its outer side, the right eye's its inner; the screen's middle to the nose's side by
         * half the eyes' distance at the chosen distance */
        const float left = e == 0 ? fov.out : fov.in, right = e == 0 ? fov.in : fov.out;
        const float c = e == 0 ? centre : -centre;
        int x0 = (int)lroundf((c + left) / (left + right) * eye_w) - screen_w / 2;
        int y0 = (int)lroundf(fov.top / (fov.top + fov.bottom) * eye_h) - screen_h / 2;
        x0 = x0 < 0 ? 0 : x0 + screen_w > eye_w ? eye_w - screen_w : x0;
        y0 = y0 < 0 ? 0 : y0 + screen_h > eye_h ? eye_h - screen_h : y0;
        s.x0 = x0, s.y0 = y0;
        s.offset = (uint32_t *)malloc(sizeof(uint32_t) * (size_t)screen_w * screen_h);
        scratch[e] = (uint32_t *)malloc(sizeof(uint32_t) * (size_t)screen_w * screen_h);
        if (!s.offset || !scratch[e])
            return false;
        for (int y = 0; y < screen_h; ++y)
            for (int x = 0; x < screen_w; ++x)
                s.offset[(size_t)y * screen_w + x] =
                    (uint32_t)hmd2::pixel_offset((uint32_t)(e * eye_w + x0 + x), (uint32_t)(y0 + y), buffer_width);
    }
    SwanStationPS5_log("vr: %s screen %d degrees wide at %.0f m: %dx%d, the left eye's at (%d, %d), the right's at "
                       "(%d, %d), in %dx%d (fov out %.2f in %.2f up %.2f down %.2f)",
                       mode == MODE_UI ? "interface" : "game", (int)kSizeDegrees[size & 3],
                       kDistanceMetres[distance % 3], screen_w, screen_h, screens[0].x0, screens[0].y0, screens[1].x0,
                       screens[1].y0, eye_w, eye_h, fov.out, fov.in, fov.top, fov.bottom);
    geometry_mode = mode;
    geometry_size = size;
    geometry_distance = distance;
    ++geometry_version;
    return true;
}

#if defined(STATION_VB)
void build_lut(int colour)
{
    const uint32_t c = STEREO_COLOURS[colour >= 0 && colour < STEREO_COLOUR_COUNT ? colour : 0];
    const uint32_t r = (c >> 16) & 0xff, g = (c >> 8) & 0xff, b = c & 0xff;
    for (uint32_t i = 0; i < 256; ++i)
        lut[i] = hmd2::pixel((uint8_t)((r * i + 127) / 255), (uint8_t)((g * i + 127) / 255), (uint8_t)((b * i + 127) / 255));
    lut_colour = colour;
}
#endif

/* the game's eyes into the scratch pictures: each scaled (sharp bilinear), in the LEDs' colour (RedStation) or its own;
 * no game: the screen dimly lit, so it's seen where it is */
void render_game()
{
    if (!taps_x.build(screen_w, game_w) || !taps_y.build(screen_h, game_h))
        return;
    for (int e = 0; e < 2; ++e)
    {
        uint32_t *out = scratch[e];
        if (!eye_serial)
        {
            const uint32_t idle = idle_pixel();
            for (size_t i = 0; i < (size_t)screen_w * screen_h; ++i)
                out[i] = idle;
            continue;
        }
#if defined(STATION_VB)
        const uint8_t *eye = e == 0 ? eye_left : eye_right;
        for (int y = 0; y < screen_h; ++y)
        {
            const uint8_t *r0 = &eye[(size_t)taps_y.i0[y] * STEREO_EYE_W], *r1 = &eye[(size_t)taps_y.i1[y] * STEREO_EYE_W];
            const uint32_t wy = taps_y.w[y];
            uint32_t *o = &out[(size_t)y * screen_w];
            for (int x = 0; x < screen_w; ++x)
            {
                const uint32_t a = taps_x.i0[x], b = taps_x.i1[x], wx = taps_x.w[x];
                const uint32_t top = r0[a] * (256 - wx) + r0[b] * wx, bottom = r1[a] * (256 - wx) + r1[b] * wx;
                o[x] = lut[(top * (256 - wy) + bottom * wy + 32768) >> 16];
            }
        }
#else
        const uint32_t *eye = eye_rgb[e];
        for (int y = 0; y < screen_h; ++y)
        {
            const uint32_t *r0 = &eye[(size_t)taps_y.i0[y] * game_w], *r1 = &eye[(size_t)taps_y.i1[y] * game_w];
            const uint32_t wy = taps_y.w[y];
            uint32_t *o = &out[(size_t)y * screen_w];
            for (int x = 0; x < screen_w; ++x)
            {
                const uint32_t a = taps_x.i0[x], b = taps_x.i1[x], wx = taps_x.w[x];
                uint8_t rgb[3];
                for (int c = 0; c < 3; ++c)
                {
                    const int shift = 16 - 8 * c; /* XRGB8888: red, green, blue */
                    const uint32_t top = ((r0[a] >> shift) & 255) * (256 - wx) + ((r0[b] >> shift) & 255) * wx,
                                   bottom = ((r1[a] >> shift) & 255) * (256 - wx) + ((r1[b] >> shift) & 255) * wx;
                    rgb[c] = (uint8_t)((top * (256 - wy) + bottom * wy + 32768) >> 16);
                }
                o[x] = hmd2::pixel(rgb[0], rgb[1], rgb[2]);
            }
        }
#endif
    }
}

/* the interface's pictures into the scratch pictures, scaled bilinear: the mirror's left half for the left eye, its
 * right half for the right (the same picture, or the 3D shelf's eyes) */
void render_ui()
{
    const int half = mirror_w / 2;
    if (!mirror_serial || half <= 0 || !mirror_h)
    {
        const uint32_t idle = idle_pixel();
        for (int e = 0; e < 2; ++e)
            for (size_t i = 0; i < (size_t)screen_w * screen_h; ++i)
                scratch[e][i] = idle;
        return;
    }
    if (!taps_x.build(screen_w, half) || !taps_y.build(screen_h, mirror_h))
        return;
    for (int e = 0; e < 2; ++e)
    for (int y = 0; y < screen_h; ++y)
    {
        const uint8_t *r0 = &mirror[(size_t)taps_y.i0[y] * mirror_w * 4 + (size_t)e * half * 4],
                      *r1 = &mirror[(size_t)taps_y.i1[y] * mirror_w * 4 + (size_t)e * half * 4];
        const uint32_t wy = taps_y.w[y];
        uint32_t *o = &scratch[e][(size_t)y * screen_w];
        for (int x = 0; x < screen_w; ++x)
        {
            const uint32_t a = taps_x.i0[x] * 4u, b = taps_x.i1[x] * 4u, wx = taps_x.w[x];
            uint8_t rgb[3];
            for (int c = 0; c < 3; ++c)
            {
                const uint32_t top = r0[a + c] * (256 - wx) + r0[b + c] * wx, bottom = r1[a + c] * (256 - wx) + r1[b + c] * wx;
                rgb[c] = (uint8_t)((top * (256 - wy) + bottom * wy + 32768) >> 16);
            }
            o[x] = hmd2::pixel(rgb[0], rgb[1], rgb[2]);
        }
    }
}

void draw(const hmd2::EyeBuffer &buffer)
{
    const int at = buffer.index >= 0 && buffer.index < 4 ? buffer.index : 0;
    Drawn &d = drawn[at];
    if (d.version != geometry_version)
    {
        /* a new geometry: the whole buffer black first (every pixel's value the same, so a plain fill is right in the
         * tiled layout) */
        const uint32_t black = hmd2::pixel(0, 0, 0);
        uint32_t *words = (uint32_t *)buffer.pixels;
        const size_t n = hmd2::image_bytes() / 4;
        for (size_t i = 0; i < n; ++i)
            words[i] = black;
        d.version = geometry_version;
        d.serial = ~0u;
    }
    if (d.serial == content_serial)
        return;
    for (int e = 0; e < 2; ++e)
    {
        const uint32_t *src = scratch[e], *off = screens[e].offset;
        const size_t n = (size_t)screen_w * screen_h;
        for (size_t i = 0; i < n; ++i)
            *(uint32_t *)(buffer.pixels + off[i]) = src[i];
    }
    d.serial = content_serial;
}

/* ---------------------------------------------------------------- the screen fixed in the room
 * The screen is a flat rectangle in the room, upright, facing where the head faced when it was placed, at the chosen
 * distance in front of where the head was. Each frame both eyes are drawn as they see it from where they are now (the
 * pose hmd2 predicted for the frame, the one the frame is submitted with), so reprojection only has the last few
 * milliseconds to correct and never has to show anything from outside the picture. Each eye still gets its own
 * picture of the game on the screen, so the depth is the game's, as in Follows your head.
 *
 * Hmd2's poses: metres, +y up, forward along -z, the head's rotation in tracker space (x, y, z, w). The tracker starts
 * in a frame of its own and re-anchors a second or two later (Photo Splat VR's logs: 90-98 degrees in a single sample,
 * the head not having moved), so the screen is placed only once the pose has held still for half a second, and placed
 * again in front of the head when a sample jumps faster than a head can turn. Until then the screen follows the head. */
constexpr uint64_t kPlaceStableUs = 500000;
constexpr float kPlaceJumpDegrees = 10.0f, kPlaceJumpMetres = 0.04f;
constexpr float kReanchorDegrees = 25.0f, kReanchorDegreesPerSecond = 1200.0f;

struct Placement
{
    bool placed = false, have_prev = false, steady = false, now_asked = false;
    float pos[3] = {0, 0, 0}, yaw = 0.0f; /* the head's position and heading when placed */
    hmd2::Pose prev;
    uint64_t prev_us = 0, steady_since = 0;
};
Placement placement;
unsigned recentre_seen;

void rotation(const float q[4], float m[9]) /* row-major: tracker = m * head */
{
    float x = q[0], y = q[1], z = q[2], w = q[3];
    const float n = sqrtf(x * x + y * y + z * z + w * w);
    if (n > 1e-6f)
        x /= n, y /= n, z /= n, w /= n;
    m[0] = 1 - 2 * (y * y + z * z), m[1] = 2 * (x * y - z * w), m[2] = 2 * (x * z + y * w);
    m[3] = 2 * (x * y + z * w), m[4] = 1 - 2 * (x * x + z * z), m[5] = 2 * (y * z - x * w);
    m[6] = 2 * (x * z - y * w), m[7] = 2 * (y * z + x * w), m[8] = 1 - 2 * (x * x + y * y);
}

float pose_degrees(const hmd2::Pose &a, const hmd2::Pose &b)
{
    float d = fabsf(a.quat[0] * b.quat[0] + a.quat[1] * b.quat[1] + a.quat[2] * b.quat[2] + a.quat[3] * b.quat[3]);
    d = d > 1.0f ? 1.0f : d;
    return 2.0f * acosf(d) * 57.29578f;
}

/* Where the head points, for a game that tracks it (MegaStation: the Sega VR headset): turned right of and tilted up
 * from straight ahead, in degrees. Straight ahead is where the screen was placed (or, with the screen following the
 * head, where the head faced when tracking began or Options was last held). */
float ref_heading;
bool have_ref;
std::atomic<float> head_right{0.0f}, head_up{0.0f};
std::atomic<bool> head_known{false};

float heading(const float m[9]) /* the forward direction (-z) flattened: a turn of t about +y gives t (to the left) */
{
    return atan2f(m[2], m[8]);
}

void head_angles(const hmd2::Pose &head)
{
    if (!head.tracked || !have_ref)
    {
        head_known = false;
        return;
    }
    float m[9];
    rotation(head.quat, m);
    float turned = (heading(m) - ref_heading) * 57.29578f; /* to the left */
    while (turned > 180.0f)
        turned -= 360.0f;
    while (turned <= -180.0f)
        turned += 360.0f;
    const float up = -m[5]; /* the forward direction's height */
    head_right = -turned;
    head_up = asinf(up > 1.0f ? 1.0f : up < -1.0f ? -1.0f : up) * 57.29578f;
    head_known = true;
}

void place(const hmd2::Pose &head, const char *why)
{
    float m[9];
    rotation(head.quat, m);
    /* the heading: the forward direction (-z) flattened; a turn of t about +y sends -z to (-sin t, 0, -cos t) */
    placement.yaw = heading(m);
    ref_heading = placement.yaw, have_ref = true; /* straight ahead for a game that tracks the head */
    memcpy(placement.pos, head.pos, sizeof placement.pos);
    placement.placed = true;
    SwanStationPS5_log("vr: the screen placed in the room (%s): in front of (%.2f, %.2f, %.2f), facing %.0f degrees", why,
                       head.pos[0], head.pos[1], head.pos[2], placement.yaw * 57.29578f);
}

/* every frame, the predicted pose: places the screen when it's due; true when it's placed */
bool track(const hmd2::Pose &head, uint64_t now)
{
    Placement &p = placement;
    const unsigned asked = recentre_asked;
    if (asked != recentre_seen)
        recentre_seen = asked, p.now_asked = true;
    if (want_follow)
        p.placed = false; /* placed again, once the pose is steady, when fixed is chosen */
    if (!head.tracked)
    {
        p.have_prev = false, p.steady = false;
        return p.placed && !want_follow;
    }
    if (p.have_prev)
    {
        const float degrees = pose_degrees(p.prev, head);
        const float dx = head.pos[0] - p.prev.pos[0], dy = head.pos[1] - p.prev.pos[1], dz = head.pos[2] - p.prev.pos[2];
        const float metres = sqrtf(dx * dx + dy * dy + dz * dz);
        const float seconds = (float)(now - p.prev_us) * 1e-6f;
        if (want_follow && degrees >= kReanchorDegrees && seconds > 0.0f && degrees / seconds >= kReanchorDegreesPerSecond)
            have_ref = false; /* the tracker re-anchored: straight ahead is where the head faces now */
        if (p.placed && degrees >= kReanchorDegrees && seconds > 0.0f && degrees / seconds >= kReanchorDegreesPerSecond)
        {
            SwanStationPS5_log("vr: the tracker re-anchored (%.0f degrees in %.0f ms): the screen goes in front again",
                               degrees, seconds * 1000.0f);
            p.placed = false, p.steady = false;
        }
        if (degrees > kPlaceJumpDegrees || metres > kPlaceJumpMetres)
            p.steady = false;
    }
    if (!p.steady)
        p.steady = true, p.steady_since = now;
    p.prev = head, p.have_prev = true, p.prev_us = now;
    if (want_follow)
    {
        /* straight ahead for a game that tracks the head: where it faced first, or when Options was held */
        if (p.now_asked || !have_ref)
        {
            float m[9];
            rotation(head.quat, m);
            ref_heading = heading(m), have_ref = true;
        }
        p.now_asked = false;
        return false;
    }
    if (p.now_asked)
    {
        p.now_asked = false;
        place(head, "Options held");
    }
    else if (!p.placed && now - p.steady_since >= kPlaceStableUs)
        place(head, "the pose steady");
    return p.placed;
}

/* the tiled buffer's byte offsets (the layout of ps5-vulkan's CPU renderer, src/demo_renderer.cpp, by mpereiraesaa,
 * GPL-3.0-or-later, as hmd2 uses it), split so a pixel's is rows[y] + cols[x] + (row_bits[y] ^ col_bits[x]) */
uint32_t *col_tile, *col_bits, *row_tile, *row_bits;
uint32_t tiles_width;

bool build_offsets(uint32_t width, uint32_t height)
{
    if (col_tile && tiles_width == width)
        return true;
    free(col_tile), free(col_bits), free(row_tile), free(row_bits);
    col_tile = (uint32_t *)malloc(4u * width), col_bits = (uint32_t *)malloc(4u * width);
    row_tile = (uint32_t *)malloc(4u * height), row_bits = (uint32_t *)malloc(4u * height);
    if (!col_tile || !col_bits || !row_tile || !row_bits)
    {
        free(col_tile), free(col_bits), free(row_tile), free(row_bits);
        col_tile = col_bits = row_tile = row_bits = nullptr;
        return false;
    }
    /* hmd2::pixel_offset: (tile << 16) + the XOR of x's and y's bits inside the tile; tile = (y >> 7) * per_row + (x >> 7) */
    const uint32_t per_row = (width + 127u) >> 7;
    for (uint32_t x = 0; x < width; ++x)
    {
        col_tile[x] = (x >> 7) << 16;
        col_bits[x] = (uint32_t)hmd2::pixel_offset(x & 127u, 0, width);
    }
    for (uint32_t y = 0; y < height; ++y)
    {
        row_tile[y] = ((y >> 7) * per_row) << 16;
        row_bits[y] = (uint32_t)hmd2::pixel_offset(0, y & 127u, width);
    }
    tiles_width = width;
    return true;
}

/* the pictures to draw from, in the buffer's pixel format, with a black border a texel wide (so the screen's edges are
 * smoothed like the lines between its pixels): the game's two eyes, or the interface (both eyes the first) */
uint32_t *texture[2];
int texture_w, texture_h; /* without the border */
bool texture_due = true;

bool build_textures(int mode)
{
    /* the interface: each eye's half of the mirror */
    const int w = mode == MODE_UI ? mirror_w / 2 : game_w, h = mode == MODE_UI ? mirror_h : game_h;
    const bool have = mode == MODE_UI ? (mirror_serial && w > 0 && mirror_h > 0) : eye_serial != 0;
    const int tw = (have ? w : 16) + 2, th = (have ? h : 9) + 2;
    for (int e = 0; e < 2; ++e)
    {
        free(texture[e]);
        texture[e] = (uint32_t *)malloc(sizeof(uint32_t) * (size_t)tw * th);
        if (!texture[e])
            return false;
        const uint32_t black = hmd2::pixel(0, 0, 0), idle = idle_pixel();
        uint32_t *t = texture[e];
        for (int i = 0; i < tw * th; ++i)
            t[i] = black;
        for (int y = 0; y < th - 2; ++y)
        {
            uint32_t *o = &t[(size_t)(y + 1) * tw + 1];
            if (!have)
                for (int x = 0; x < tw - 2; ++x)
                    o[x] = idle;
            else if (mode == MODE_UI)
            {
                const uint8_t *r = &mirror[(size_t)y * mirror_w * 4 + (size_t)e * w * 4];
                for (int x = 0; x < w; ++x)
                    o[x] = hmd2::pixel(r[x * 4], r[x * 4 + 1], r[x * 4 + 2]);
            }
            else
            {
#if defined(STATION_VB)
                const uint8_t *r = &(e == 0 ? eye_left : eye_right)[(size_t)y * STEREO_EYE_W];
                for (int x = 0; x < w; ++x)
                    o[x] = lut[r[x]];
#else
                const uint32_t *r = &eye_rgb[e][(size_t)y * game_w];
                for (int x = 0; x < w; ++x)
                    o[x] = hmd2::pixel((uint8_t)(r[x] >> 16), (uint8_t)(r[x] >> 8), (uint8_t)r[x]);
#endif
            }
        }
    }
    /* the screen's shape: the interface's picture's, or the game's (the Virtual Boy's 12:7, or a TV's 4:3 whatever the
     * picture's pixels); a missing picture is that shape, dim */
    texture_aspect = mode == MODE_UI ? (have ? (float)w / (float)h : 16.0f / 9.0f) : kGameAspect;
    texture_w = have ? w : (mode == MODE_UI ? 16 : 12);
    texture_h = have ? h : (mode == MODE_UI ? 9 : 7);
    if (!have)
        texture_w = tw - 2, texture_h = th - 2; /* (the texels are only ever the one colour) */
    return true;
}

inline uint32_t mix(uint32_t p, uint32_t q, uint32_t w) /* w 0..256 towards q, channel by channel */
{
    const uint32_t rb = (((p & 0xff00ffu) * (256u - w) + (q & 0xff00ffu) * w) >> 8) & 0xff00ffu;
    const uint32_t g = (((p >> 8) & 0xff00ffu) * (256u - w) + ((q >> 8) & 0xff00ffu) * w) & 0xff00ff00u;
    return rb | g;
}

/* per eye buffer, per eye: the box last drawn (to blacken where the screen was); clean: everything else is black */
struct Box
{
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
Box fixed_box[4][2];
bool fixed_clean[4];
uint64_t fixed_us, fixed_worst_us;
int fixed_frames;

/* A second thread for the right eye, so both are drawn at once */
struct Helper
{
    pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    pthread_cond_t wake = PTHREAD_COND_INITIALIZER, finished = PTHREAD_COND_INITIALIZER;
    void (*fn)(void *) = nullptr;
    void *arg = nullptr;
    unsigned asked = 0, done = 0;
    bool started = false, failed = false, busy = false;
    pthread_t thread;
} helper;

void *helper_main(void *)
{
    pthread_mutex_lock(&helper.lock);
    for (;;)
    {
        while (helper.done == helper.asked)
            pthread_cond_wait(&helper.wake, &helper.lock);
        void (*fn)(void *) = helper.fn;
        void *arg = helper.arg;
        pthread_mutex_unlock(&helper.lock);
        fn(arg);
        pthread_mutex_lock(&helper.lock);
        helper.done = helper.asked;
        pthread_cond_signal(&helper.finished);
    }
    return nullptr;
}

bool helper_run(void (*fn)(void *), void *arg)
{
    if (!helper.started && !helper.failed)
    {
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setstacksize(&attr, 256 * 1024);
        helper.started = pthread_create(&helper.thread, &attr, helper_main, nullptr) == 0;
        helper.failed = !helper.started;
        pthread_attr_destroy(&attr);
        SwanStationPS5_log("vr: %s", helper.started ? "the second drawing thread started" : "no second drawing thread: one eye after the other");
    }
    if (!helper.started)
        return false;
    pthread_mutex_lock(&helper.lock);
    helper.fn = fn, helper.arg = arg;
    ++helper.asked;
    helper.busy = true;
    pthread_cond_signal(&helper.wake);
    pthread_mutex_unlock(&helper.lock);
    return true;
}

void helper_wait()
{
    if (!helper.busy)
        return;
    pthread_mutex_lock(&helper.lock);
    while (helper.done != helper.asked)
        pthread_cond_wait(&helper.finished, &helper.lock);
    helper.busy = false;
    pthread_mutex_unlock(&helper.lock);
}

void draw_fixed(const hmd2::EyeBuffer &buffer, const hmd2::Pose &head, int size, int distance)
{
    const int at = buffer.index >= 0 && buffer.index < 4 ? buffer.index : 0;
    const int eye_w = hmd2::eye_size(), eye_h = hmd2::eye_height();
    const uint64_t began = now_us();
    if (!fixed_clean[at])
    {
        const uint32_t black = hmd2::pixel(0, 0, 0);
        uint32_t *words = (uint32_t *)buffer.pixels;
        const size_t n = hmd2::image_bytes() / 4;
        for (size_t i = 0; i < n; ++i)
            words[i] = black;
        fixed_box[at][0] = fixed_box[at][1] = Box();
        fixed_clean[at] = true;
    }
    drawn[at].version = ~0u; /* Follows your head clears this buffer again before it draws in it */
    hmd2::Fov fov = hmd2::field_of_view();
    if (!(fov.out > 0.1f && fov.in > 0.1f && fov.top > 0.1f && fov.bottom > 0.1f))
        fov = {1.2f, 1.2f, 1.2f, 1.2f};

    /* the screen: centre, half sizes (metres) and axes; its heading's rotation is about +y */
    const float d = kDistanceMetres[distance % 3];
    const float hw = d * tanf(kSizeDegrees[size & 3] * 3.14159265f / 360.0f);
    const float hh = hw / texture_aspect;
    const float cy = cosf(placement.yaw), sy = sinf(placement.yaw);
    const float a[9] = {cy, 0, sy, 0, 1, 0, -sy, 0, cy}; /* the screen's rotation, row-major */
    const float centre[3] = {placement.pos[0] - sy * d, placement.pos[1], placement.pos[2] - cy * d};
    float r[9];
    rotation(head.quat, r);
    /* m = a^T r: the head's axes in the screen's frame */
    float m[9];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            m[i * 3 + j] = a[0 * 3 + i] * r[0 * 3 + j] + a[1 * 3 + i] * r[1 * 3 + j] + a[2 * 3 + i] * r[2 * 3 + j];
    const uint32_t black = hmd2::pixel(0, 0, 0);
    const int tw = texture_w + 2;

    auto eye_pass = [&](int e) {
        /* the eye: half the eyes' distance to the head's left or right, in the screen's frame (the screen's middle at 0,
         * its face towards +z) */
        const float side = e == 0 ? -kHalfIpd : kHalfIpd;
        float world[3], eye[3];
        for (int i = 0; i < 3; ++i)
            world[i] = head.pos[i] + r[i * 3 + 0] * side - centre[i];
        for (int i = 0; i < 3; ++i)
            eye[i] = a[0 * 3 + i] * world[0] + a[1 * 3 + i] * world[1] + a[2 * 3 + i] * world[2];
        const float left = e == 0 ? fov.out : fov.in, right = e == 0 ? fov.in : fov.out;
        const float kx = (left + right) / (float)eye_w, ky = (fov.top + fov.bottom) / (float)eye_h;

        /* where the screen's corners fall in this eye (a texel's border more), the box drawn this frame */
        Box box;
        bool whole = false, any = eye[2] > 0.01f; /* (from behind the screen, nothing) */
        float bx0 = 1e9f, by0 = 1e9f, bx1 = -1e9f, by1 = -1e9f;
        for (int c = 0; c < 4 && any; ++c)
        {
            const float u = (c & 1 ? 1.0f : -1.0f) * hw * (1.0f + 2.0f / texture_w);
            const float v = (c & 2 ? 1.0f : -1.0f) * hh * (1.0f + 2.0f / texture_h);
            const float rel[3] = {u - eye[0], v - eye[1], -eye[2]}; /* screen frame */
            float h[3];                                            /* head frame: m^T rel */
            for (int i = 0; i < 3; ++i)
                h[i] = m[0 * 3 + i] * rel[0] + m[1 * 3 + i] * rel[1] + m[2 * 3 + i] * rel[2];
            if (h[2] > -0.02f)
            {
                whole = true; /* a corner beside or behind the eye: the whole eye looked at */
                break;
            }
            const float px = (h[0] / -h[2] + left) / kx, py = (fov.top - h[1] / -h[2]) / ky;
            bx0 = fminf(bx0, px), bx1 = fmaxf(bx1, px), by0 = fminf(by0, py), by1 = fmaxf(by1, py);
        }
        if (any)
        {
            if (whole)
                box = {0, 0, eye_w, eye_h};
            else
            {
                box.x0 = (int)floorf(bx0) - 2, box.x1 = (int)ceilf(bx1) + 2;
                box.y0 = (int)floorf(by0) - 2, box.y1 = (int)ceilf(by1) + 2;
                box.x0 = box.x0 < 0 ? 0 : box.x0 > eye_w ? eye_w : box.x0;
                box.x1 = box.x1 < 0 ? 0 : box.x1 > eye_w ? eye_w : box.x1;
                box.y0 = box.y0 < 0 ? 0 : box.y0 > eye_h ? eye_h : box.y0;
                box.y1 = box.y1 < 0 ? 0 : box.y1 > eye_h ? eye_h : box.y1;
            }
        }
        const Box old = fixed_box[at][e];
        const bool has_new = box.x1 > box.x0 && box.y1 > box.y0, has_old = old.x1 > old.x0 && old.y1 > old.y0;
        Box all = has_new ? box : old;
        if (has_new && has_old)
            all = {box.x0 < old.x0 ? box.x0 : old.x0, box.y0 < old.y0 ? box.y0 : old.y0,
                   box.x1 > old.x1 ? box.x1 : old.x1, box.y1 > old.y1 ? box.y1 : old.y1};
        fixed_box[at][e] = has_new ? box : Box();
        if (!has_new && !has_old)
            return;

        /* each pixel's ray, in the screen's frame: dir = c0 + tx * c1 + ty * c2 (the head's -z, x and y) */
        const float c1[3] = {m[0], m[3], m[6]}, c2[3] = {m[1], m[4], m[7]}, c0[3] = {-m[2], -m[5], -m[8]};
        const uint32_t *tex = texture[e];
        /* screen pixels to a texel, for the sharpness (seen head-on from here) */
        const float dist = sqrtf(eye[0] * eye[0] + eye[1] * eye[1] + eye[2] * eye[2]);
        const float sharp = (2.0f * hw / dist) / kx / (float)texture_w;
        const float to_u = 0.5f * texture_w / hw, to_v = 0.5f * texture_h / hh;
        /* the sharp-bilinear weight for each 1/256 of a texel (the same for the whole frame) */
        uint16_t weight[256];
        for (int i = 0; i < 256; ++i)
        {
            float f = ((float)i + 0.5f) / 256.0f;
            if (sharp > 1.0f)
                f = fminf(fmaxf((f - 0.5f) * sharp + 0.5f, 0.0f), 1.0f);
            weight[i] = (uint16_t)(f * 256.0f + 0.5f);
        }
        const float sx = kx * c1[0], sy2 = kx * c1[1], sz = kx * c1[2];
        const uint32_t max_a = (uint32_t)texture_w, max_b = (uint32_t)texture_h;
        for (int y = all.y0; y < all.y1; ++y)
        {
            const uint32_t rt = row_tile[y], rb = row_bits[y];
            uint32_t *const out = (uint32_t *)buffer.pixels;
#define PUT(x, v)                                                                                                     \
    do                                                                                                                \
    {                                                                                                                 \
        const uint32_t gx_ = (uint32_t)(e * eye_w + (x));                                                             \
        out[(rt + col_tile[gx_] + (rb ^ col_bits[gx_])) >> 2] = (v);                                                  \
    } while (0)
            const bool row_in = has_new && y >= box.y0 && y < box.y1;
            const int in0 = row_in ? box.x0 : all.x1, in1 = row_in ? box.x1 : all.x1;
            for (int x = all.x0; x < in0; ++x)
                PUT(x, black);
            /* the ray at a column of this row, met with the screen: the texel position (16.16, the border's +1) */
            const float ty = fov.top - ((float)y + 0.5f) * ky;
            const float rx = c0[0] + ty * c2[0] - left * c1[0], ry = c0[1] + ty * c2[1] - left * c1[1],
                        rz = c0[2] + ty * c2[2] - left * c1[2];
            auto at = [&](int x, int32_t &u, int32_t &v) {
                const float k = (float)x + 0.5f;
                const float dz = rz + k * sz;
                if (!(dz < -1e-6f))
                    return false;
                const float t = -eye[2] / dz;
                const float fu = (eye[0] + t * (rx + k * sx)) * to_u + 0.5f * texture_w + 0.5f;
                const float fv = (hh - (eye[1] + t * (ry + k * sy2))) * to_v + 0.5f;
                if (!(fabsf(fu) < 30000.0f && fabsf(fv) < 30000.0f))
                    return false;
                u = (int32_t)lrintf(fu * 65536.0f), v = (int32_t)lrintf(fv * 65536.0f);
                return true;
            };
            /* exact every 16 pixels, straight steps between (the perspective's curve over 16 pixels is far below a
             * texel's 1/256) */
            for (int x = in0; x < in1;)
            {
                const int end = x + 16 < in1 ? x + 16 : in1, n = end - x;
                int32_t u0, v0, u1, v1;
                const bool ok0 = at(x, u0, v0), ok1 = at(end, u1, v1);
                if (!ok0 || !ok1)
                {
                    for (int i = x; i < end; ++i) /* (the screen's plane edge-on or behind here: pixel by pixel) */
                    {
                        int32_t u, v;
                        uint32_t value = black;
                        if (at(i, u, v))
                        {
                            const uint32_t ia = (uint32_t)(u >> 16), ib = (uint32_t)(v >> 16);
                            if (u >= 0 && v >= 0 && ia <= max_a && ib <= max_b)
                            {
                                const uint32_t *p = &tex[(size_t)ib * tw + ia];
                                const uint32_t wa = weight[(u >> 8) & 255], wb = weight[(v >> 8) & 255];
                                value = mix(mix(p[0], p[1], wa), mix(p[tw], p[tw + 1], wa), wb) | 0xff000000u;
                            }
                        }
                        PUT(i, value);
                    }
                    x = end;
                    continue;
                }
                const int32_t du = (u1 - u0) / (end - x), dv = (v1 - v0) / (end - x);
                int32_t u = u0, v = v0;
                for (int i = 0; i < n; ++i, u += du, v += dv)
                {
                    uint32_t value = black;
                    const uint32_t ia = (uint32_t)(u >> 16), ib = (uint32_t)(v >> 16);
                    if (u >= 0 && v >= 0 && ia <= max_a && ib <= max_b)
                    {
                        const uint32_t *p = &tex[(size_t)ib * tw + ia];
                        const uint32_t wa = weight[(u >> 8) & 255], wb = weight[(v >> 8) & 255];
                        value = mix(mix(p[0], p[1], wa), mix(p[tw], p[tw + 1], wa), wb) | 0xff000000u;
                    }
                    PUT(x + i, value);
                }
                x = end;
            }
            for (int x = in1; x < all.x1; ++x)
                PUT(x, black);
#undef PUT
        }
    };
    /* the right eye on the helper thread while this one draws the left */
    struct Call
    {
        static void run(void *f) { (*(decltype(eye_pass) *)f)(1); }
    };
    if (!helper_run(Call::run, &eye_pass))
        eye_pass(1);
    eye_pass(0);
    helper_wait();
    const uint64_t took = now_us() - began;
    fixed_us += took;
    fixed_worst_us = took > fixed_worst_us ? took : fixed_worst_us;
    if (++fixed_frames == 600)
    {
        SwanStationPS5_log("vr: the screen in the room drawn in %.1f ms a frame (the slowest %.1f ms)",
                           fixed_us / 600.0 / 1000.0, fixed_worst_us / 1000.0);
        fixed_frames = 0, fixed_us = fixed_worst_us = 0;
    }
}

void end_session(VrState next)
{
    hmd2::shutdown();
    head_known = false, have_ref = false;
    free_geometry();
    for (Drawn &d : drawn)
        d = Drawn();
    geometry_size = geometry_distance = geometry_mode = -1;
    placement = Placement(); /* the next session's screen placed once its pose is steady */
    for (int i = 0; i < 4; ++i)
        fixed_clean[i] = false, fixed_box[i][0] = fixed_box[i][1] = Box();
    texture_due = true;
    state = next;
    SwanStationPS5_log("vr: session ended (%s)", next == VR_OFF ? "turned off" : "headset gone");
}

void *run(void *)
{
    hmd2::set_logger(hmd2_log);
    SwanStationPS5_log("vr: system modules loaded at start: libSceHmd2 0x%08x, libSceVrTracker2 0x%08x", (unsigned)preload_rc[0],
                       (unsigned)preload_rc[1]);
    bool session = false, probed = false, unsupported = false;
    uint64_t next_probe = 0, next_status = 0;
    int failures = 0;
    while (!stop_thread)
    {
        if (!want_on)
        {
            if (session)
                end_session(VR_OFF);
            session = false;
            probed = unsupported = false;
            state = VR_OFF;
            usleep(200000);
            continue;
        }
        if (!session)
        {
            const uint64_t now = now_us();
            if (unsupported || now < next_probe)
            {
                usleep(200000);
                continue;
            }
            next_probe = now + kProbeUs;
            if (probed && !hmd2::headset_ready())
                continue; /* still none: the cheap probe, no session opened */
            probed = true;
            hmd2::Config config;
            config.eye_size = kEyeSize;
            if (!hmd2::init(config))
            {
                const hmd2::Error error = hmd2::error();
                unsupported = error.missing_table_library != nullptr;
                SwanStationPS5_log("vr: no headset session (%s, rc 0x%08x)%s", error.step ? error.step : "?",
                                   (unsigned)error.rc, unsupported ? ": this firmware's VR libraries aren't known" : "");
                hmd2::shutdown();
                state = unsupported ? VR_UNSUPPORTED : VR_LOOKING;
                continue;
            }
            session = true;
            failures = 0;
            next_status = now_us() + kStatusUs;
            state = VR_ON;
            SwanStationPS5_log("vr: session open: eye %dx%d, %d buffers, %d Hz, firmware table %d", hmd2::eye_size(),
                               hmd2::eye_height(), hmd2::buffer_count(), hmd2::refresh_hz(), hmd2::firmware_table());
            continue;
        }

        /* a frame */
        if (!hmd2::wait_slot() || !hmd2::begin_frame())
        {
            if (++failures > 120)
            {
                end_session(VR_LOOKING);
                session = false;
            }
            continue;
        }
        failures = 0;
        hmd2::EyeBuffer buffer = hmd2::acquire();
        const hmd2::Pose head = hmd2::predicted_pose();
        const bool fixed = track(head, now_us());
        head_angles(head);
        const int mode = want_ui ? MODE_UI : MODE_GAME;
        const int size = want_size, distance = want_distance, colour = want_colour;
        if (buffer.pixels)
        {
            /* what's to be shown: the game's eyes or the interface's picture, when new */
            bool changed = false;
            if (mode == MODE_GAME)
            {
                const uint32_t was = eye_serial;
#if defined(STATION_VB)
                if (colour != lut_colour)
                    build_lut(colour), changed = true;
                eye_serial = stereo_copy_eyes(eye_left, eye_right, eye_serial);
#else
                (void)colour;
                for (int e = 0; e < 2; ++e)
                    if (!eye_rgb[e])
                        eye_rgb[e] = (uint32_t *)malloc(sizeof(uint32_t) * VR_EYES_MAX_W * VR_EYES_MAX_H);
                const int was_w = game_w, was_h = game_h;
                if (eye_rgb[0] && eye_rgb[1])
                    eye_serial = vr_eyes_copy(eye_rgb[0], eye_rgb[1], &game_w, &game_h, eye_serial);
                if (game_w != was_w || game_h != was_h)
                    geometry_mode = -1; /* (the follow-your-head screen's scaling worked out again) */
#endif
                changed |= eye_serial != was;
            }
            else
            {
                if (!mirror)
                    mirror = (uint8_t *)malloc((size_t)kMirrorMax * 4);
                const uint32_t was = mirror_serial;
                if (mirror)
                    mirror_serial = vkp_mirror_copy(mirror, &mirror_w, &mirror_h, mirror_serial);
                if (mirror_w * mirror_h > kMirrorMax)
                    mirror_serial = 0;
                changed = mirror_serial != was;
            }
            if (mode != texture_mode)
                changed = true, texture_mode = mode;
            if (changed)
                render_due = true, texture_due = true;

            if (fixed && build_offsets(buffer.width, (uint32_t)hmd2::eye_height()))
            {
                if (texture_due && build_textures(mode))
                    texture_due = false;
                if (!texture_due)
                    draw_fixed(buffer, head, size, distance);
            }
            else
            {
                /* following the head: the screen at one place in the buffer, drawn again only when it changed */
                fixed_clean[buffer.index >= 0 && buffer.index < 4 ? buffer.index : 0] = false;
                if (mode != geometry_mode || size != geometry_size || distance != geometry_distance)
                {
                    if (build_geometry(mode, size, distance, buffer.width))
                        render_due = true;
                    else
                    {
                        free_geometry();
                        geometry_mode = -1;
                        buffer.pixels = nullptr; /* (out of memory: the frame goes as it was) */
                    }
                }
                if (buffer.pixels)
                {
                    if (render_due)
                    {
                        if (mode == MODE_GAME)
                            render_game();
                        else
                            render_ui();
                        if (++content_serial == ~0u)
                            content_serial = 2;
                    }
                    render_due = false;
                    draw(buffer);
                }
            }
        }
        hmd2::submit();

        const uint64_t now = now_us();
        if (now >= next_status)
        {
            next_status = now + kStatusUs;
            uint32_t status = 0;
            if (hmd2::device_status(status) && !hmd2::headset_on(status))
            {
                end_session(VR_LOOKING);
                session = false;
                next_probe = now + kProbeUs;
            }
        }
    }
    if (session)
        end_session(VR_OFF);
    return nullptr;
}

} // namespace

extern "C" void vr_recentre(void)
{
    ++recentre_asked;
}

extern "C" void vr_configure(bool enabled, int size, int distance, int colour, bool interface, bool follow)
{
    want_ui = interface;
    want_follow = follow;
    want_size = size < 0 ? 0 : size > 3 ? 3 : size;
    want_distance = distance < 0 ? 0 : distance > 2 ? 2 : distance;
    want_colour = colour;
    want_on = enabled;
    if (enabled && !thread_started)
    {
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setstacksize(&attr, 512 * 1024);
        thread_started = pthread_create(&thread, &attr, run, nullptr) == 0;
        pthread_attr_destroy(&attr);
        SwanStationPS5_log("vr: %s", thread_started ? "headset thread started" : "the headset thread couldn't start");
    }
}

extern "C" void vr_preload(void)
{
    preload_rc[0] = sceSysmoduleLoadModule(0x12a); /* libSceHmd2 (hmd2.cpp, kSysmoduleHmd2) */
    preload_rc[1] = sceSysmoduleLoadModule(0x12b); /* libSceVrTracker2 */
}

extern "C" bool vr_head(float *right, float *up)
{
    if (state.load() != VR_ON || !head_known)
        return false;
    *right = head_right;
    *up = head_up;
    return true;
}

extern "C" VrState vr_state(void)
{
    return (VrState)state.load();
}

extern "C" void vr_shutdown(void)
{
    if (!thread_started)
        return;
    want_on = false;
    stop_thread = true;
    pthread_join(thread, nullptr);
    thread_started = false;
}

#endif /* STATION_VR */
