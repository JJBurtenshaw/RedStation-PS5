// MegaStation: the PS VR2 headset view in colour (src/platform/vr/vr.cpp, src/core/vr_eyes.c), checked on this PC
// with a fake headset: each eye shows its own colour picture on a 4:3 screen, and the head's angles come out for the
// Sega VR headset (turned right, tilted up) from where the screen was placed. `make test-vr`.
// SPDX-License-Identifier: GPL-3.0-or-later
#define STATION_SYSTEM_MD 1
#include <cstdarg>
#include <initializer_list>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>
static const int EW = 512, EH = 512;
#include "../third_party/hmd2/hmd2.h"
namespace hmd2 {
int eye_size() { return EW; }
int eye_height() { return EH; }
Fov field_of_view() { return {1.84f, 0.95f, 1.33f, 1.33f}; }
uint32_t pixel(uint8_t r, uint8_t g, uint8_t b) { return b | (g << 8) | (r << 16) | 0xff000000u; }
size_t pixel_offset(uint32_t x, uint32_t y, uint32_t width) {
    const uint32_t offset = ((y << 4) & 0x70u) ^ ((y << 5) & 0xf00u) ^ ((y << 9) & 0x1000u) ^
                            ((y << 8) & 0x4000u) ^ ((x << 2) & 0xcu) ^ ((x << 5) & 0x380u) ^
                            ((x << 4) & 0x400u) ^ ((x << 6) & 0x800u) ^ ((x << 9) & 0xa000u);
    const uint32_t tiles_per_row = (width + 127u) >> 7;
    const uint32_t tile = (y >> 7) * tiles_per_row + (x >> 7);
    return (static_cast<size_t>(tile) << 16) + offset;
}
size_t image_bytes() { return (size_t)((2 * EW + 127) / 128) * ((EH + 127) / 128) * 65536; }
EyeBuffer acquire() { return {}; }
bool begin_frame() { return false; }
int buffer_count() { return 3; }
bool device_status(uint32_t &) { return false; }
Error error() { return {}; }
int firmware_table() { return 0; }
bool headset_ready() { return false; }
bool init(const Config &) { return false; }
Pose predicted_pose() { return {}; }
int refresh_hz() { return 120; }
void set_logger(Logger) {}
void shutdown() {}
bool submit() { return false; }
bool wait_slot() { return false; }

}
extern "C" {
void SwanStationPS5_log(const char *f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); printf("\n"); }

uint32_t vkp_mirror_copy(uint8_t *, int *, int *, uint32_t k) { return k; }
int sceSysmoduleLoadModule(uint32_t) { return 0; }
const uint32_t STEREO_COLOURS[5] = {0xff0000, 0xffffff, 0x30ff50, 0xffa000, 0x3070ff};
}
#include <cstdarg>
#include "../src/core/vr_eyes.c"
#include "../src/platform/vr/vr.cpp"

static uint32_t W = 2 * EW;
static uint8_t *buf;
static uint32_t get(int x, int y) { uint32_t v; memcpy(&v, buf + hmd2::pixel_offset(x, y, W), 4); return v; }
static hmd2::Pose yawed(float deg, float pitch = 0) {
    hmd2::Pose p{}; p.tracked = true; p.pos[1] = 1.2f;
    float a = deg * 3.14159265f / 360, b = pitch * 3.14159265f / 360;
    float qy[4] = {0, sinf(a), 0, cosf(a)}, qx[4] = {sinf(b), 0, 0, cosf(b)};
    p.quat[0] = qy[3]*qx[0] + qy[0]*qx[3] + qy[1]*qx[2] - qy[2]*qx[1];
    p.quat[1] = qy[3]*qx[1] - qy[0]*qx[2] + qy[1]*qx[3] + qy[2]*qx[0];
    p.quat[2] = qy[3]*qx[2] + qy[0]*qx[1] - qy[1]*qx[0] + qy[2]*qx[3];
    p.quat[3] = qy[3]*qx[3] - qy[0]*qx[0] - qy[1]*qx[1] - qy[2]*qx[2];
    return p;
}
/* the eye's pixels of a colour (by its strongest channel), and their box */
static int count(int e, int channel, int &x0, int &x1, int &y0, int &y1) {
    int n = 0; x0 = y0 = 1 << 30; x1 = y1 = -1;
    for (int y = 0; y < EH; ++y) for (int x = 0; x < EW; ++x) {
        const uint32_t v = get(e * EW + x, y);
        const int c[3] = {(int)(v >> 16 & 255), (int)(v >> 8 & 255), (int)(v & 255)};
        if (c[channel] > 128 && c[(channel + 1) % 3] < 64 && c[(channel + 2) % 3] < 64) {
            ++n; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y;
        }
    }
    return n;
}
int main() {
    int fails = 0;
    buf = (uint8_t *)calloc(1, hmd2::image_bytes());
    hmd2::EyeBuffer b{}; b.pixels = buf; b.width = W; b.height = EH; b.index = 0;
    /* a 320x224 game: the left eye's frame red, then the right eye's blue (the Sega VR's alternate frames) */
    static uint32_t frame[320 * 224];
    for (uint32_t &p : frame) p = 0xff0000;
    vr_eyes_put(0, frame, 320, 224, 320 * 4);
    for (uint32_t &p : frame) p = 0x0000ff;
    vr_eyes_put(1, frame, 320, 224, 320 * 4);
    for (int e = 0; e < 2; ++e) eye_rgb[e] = (uint32_t *)malloc(4u * VR_EYES_MAX_W * VR_EYES_MAX_H);
    eye_serial = vr_eyes_copy(eye_rgb[0], eye_rgb[1], &game_w, &game_h, 0);
    printf("eyes: %dx%d, serial %u\n", game_w, game_h, eye_serial);
    if (game_w != 320 || game_h != 224 || !eye_serial) ++fails;
    build_offsets(W, EH);
    hmd2::Pose head = yawed(30);
    place(head, "test");
    build_textures(MODE_GAME);
    draw_fixed(b, head, 1, 1);
    int x0, x1, y0, y1;
    const int left_red = count(0, 0, x0, x1, y0, y1), left_blue = count(0, 2, x0, x1, y0, y1);
    const float aspect = (float)(x1 - x0 + 1) / (float)(y1 - y0 + 1); /* (the left eye's blue: none) */
    int rx0, rx1, ry0, ry1;
    const int right_blue = count(1, 2, rx0, rx1, ry0, ry1), right_red = count(1, 0, x0, x1, y0, y1);
    const float right_aspect = (float)(rx1 - rx0 + 1) / (float)(ry1 - ry0 + 1);
    printf("left eye: %d red, %d blue; right eye: %d blue, %d red; the screen %.2f:1 (4:3 is 1.33; the fov's pixels "
           "aren't square)\n", left_red, left_blue, right_blue, right_red, right_aspect);
    (void)aspect;
    if (!(left_red > 1000 && left_blue == 0 && right_blue > 1000 && right_red == 0)) ++fails;
    /* the same game both eyes (an ordinary game): a new frame for both */
    for (uint32_t &p : frame) p = 0x00ff00;
    vr_eyes_put(-1, frame, 256, 224, 320 * 4); /* (an H32 picture: 256 wide) */
    eye_serial = vr_eyes_copy(eye_rgb[0], eye_rgb[1], &game_w, &game_h, eye_serial);
    build_textures(MODE_GAME);
    draw_fixed(b, head, 1, 1);
    int g0 = count(0, 1, x0, x1, y0, y1), gx = x1 - x0, g1 = count(1, 1, x0, x1, y0, y1);
    printf("both eyes green: %d and %d pixels, %d wide (the 320 picture's width the same: 4:3 either way)\n", g0, g1, gx);
    if (!(g0 > 1000 && g1 > 1000) || abs(gx - (rx1 - rx0)) > 3) ++fails;
    /* the head's angles: from where the screen was placed (30 degrees left of the tracker's front) */
    struct { float yaw, pitch, right, up; } cases[] = {{30, 0, 0, 0}, {0, 0, 30, 0}, {60, 0, -30, 0}, {30, 20, 0, 20},
                                                       {30, -10, 0, -10}, {200, 0, -170, 0}, {-130, 0, 160, 0}};
    for (auto &c : cases) {
        head_angles(yawed(c.yaw, c.pitch));
        printf("head at %.0f, %.0f: %.1f right, %.1f up (want %.0f, %.0f)\n", c.yaw, c.pitch, (float)head_right,
               (float)head_up, c.right, c.up);
        if (fabsf(head_right - c.right) > 0.5f || fabsf(head_up - c.up) > 0.5f) ++fails;
    }
    printf("%s\n", fails ? "FAILED" : "all good");
    return fails != 0;
}
