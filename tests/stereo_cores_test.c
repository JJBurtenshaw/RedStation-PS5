/*
 * StereoStation: its two emulators on this PC, with tools/make-stereo-test-roms.py's cartridges or real games:
 * Gearsystem (sm_retro_*: the Master System, its SegaScope 3-D Glasses giving both eyes side by side) and Mesen
 * (ns_retro_*: the NES, the Famicom 3D System's eye for each frame). tools/test-stereo-cores.sh builds and runs it.
 *
 *   stereo-cores-test <game> <frames> [check]     check: the test cartridge's colours (red left, blue right)
 *   STEREO_SNAPS=N  each eye's picture every N frames (left-NNNNN.ppm, right-NNNNN.ppm)
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "libretro.h"
#include "../src/core/stereo_rgb.c" /* the colour-by-turns eyes (American 3-D WorldRunner, Rad Racer) */
void vr_eyes_put(int e, const void *p, unsigned w, unsigned h, size_t pitch) { (void)e; (void)p; (void)w; (void)h; (void)pitch; }
void vr_eyes_clear(void) {}
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CORE(p) \
    void p##retro_set_environment(retro_environment_t); void p##retro_set_video_refresh(retro_video_refresh_t); \
    void p##retro_set_audio_sample(retro_audio_sample_t); void p##retro_set_audio_sample_batch(retro_audio_sample_batch_t); \
    void p##retro_set_input_poll(retro_input_poll_t); void p##retro_set_input_state(retro_input_state_t); \
    void p##retro_init(void); bool p##retro_load_game(const struct retro_game_info *); void p##retro_run(void); \
    void p##retro_get_system_av_info(struct retro_system_av_info *); \
    void *p##retro_get_memory_data(unsigned); size_t p##retro_get_memory_size(unsigned);
CORE(sm_)
CORE(ns_)
int ns_retro_glasses_frame_eye(void);
void sm_retro_set_controller_port_device(unsigned, unsigned);
/* STEREO_GUN=X,Y: the Light Phaser in port 1, aimed at X,Y (-1..1 across one eye's picture), fired by STEREO_PRESS's
 * "fire@N" (as src/core/host.c: the aim halved over Gearsystem's side-by-side frame) */
static bool frame_sbs;

static enum retro_pixel_format fmt = RETRO_PIXEL_FORMAT_0RGB1555;
static uint32_t *eye[2];
static unsigned eye_w, eye_h;
static int frame_no;
static int colour_frames[2]; /* frames of each eye by their colour */
static int frame_eye = -2; /* the last frame's: -1 both, 0 left, 1 right (-2: none) */
static bool nes;

static void log_cb(enum retro_log_level level, const char *f, ...)
{
    if (level < RETRO_LOG_WARN) return;
    va_list a; va_start(a, f); vfprintf(stderr, f, a); va_end(a);
}

static bool env(unsigned cmd, void *data)
{
    switch (cmd) {
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: fmt = *(enum retro_pixel_format *)data; return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((struct retro_log_callback *)data)->log = log_cb; return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char **)data = "."; return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        struct retro_variable *v = data;
        v->value = !strcmp(v->key, "gearsystem_glasses") ? (getenv("STEREO_GLASSES") ? getenv("STEREO_GLASSES") : "Side by Side (Full)")
                   : !strcmp(v->key, "mesen_fdsautoinsertdisk") ? "enabled"
                   : !strcmp(v->key, "mesen_fdsfastforwardload") ? (getenv("STEREO_FAST_FDS") ? "enabled" : "disabled")
                   : !strcmp(v->key, "gearsystem_hide_left_bar") ? "Auto"
                   : !strcmp(v->key, "gearsystem_lightgun_input") ? "Light Gun"
                   : !strcmp(v->key, "gearsystem_lightgun_crosshair") ? "Enabled"
                   : !strcmp(v->key, "gearsystem_lightgun_color") ? "Red" : NULL;
        return v->value != NULL;
    }
    case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool *)data = true; return true;
    default: return false;
    }
}

static uint32_t to_rgb(const void *px, unsigned i)
{
    if (fmt == RETRO_PIXEL_FORMAT_XRGB8888) return ((const uint32_t *)px)[i] & 0xffffff;
    const uint16_t p = ((const uint16_t *)px)[i];
    return ((p >> 11 & 31) * 255 / 31) << 16 | ((p >> 5 & 63) * 255 / 63) << 8 | (p & 31) * 255 / 31;
}

/* a frame: the Master System's both eyes side by side; the NES's one, for the eye Mesen says (or both) */
static void video(const void *data, unsigned w, unsigned h, size_t pitch)
{
    if (!data) return;
    const unsigned ew = nes ? w : w / 2;
    frame_sbs = !nes && w > h * 3 / 2;
    frame_eye = nes ? ns_retro_glasses_frame_eye() : -1;
    if (nes && frame_eye < 0)
    {
        /* not the Famicom 3D System: maybe colour by turns (src/core/stereo_rgb.c) */
        static uint32_t rgb[512 * 480];
        for (unsigned y = 0; y < h && y < 480; ++y)
            for (unsigned x = 0; x < w && x < 512; ++x)
                rgb[y * w + x] = to_rgb((const uint8_t *)data + y * pitch, x);
        const int by_colour = stereo_rgb_colour_eye(rgb, w, h, w);
        if (by_colour >= 0) ++colour_frames[by_colour];
        if (by_colour >= 0 && getenv("STEREO_TRACE")) printf("  frame %d: colour by turns, eye %d\n", frame_no + 1, by_colour);
    }
    const bool resized = ew != eye_w || h != eye_h;
    eye_w = ew, eye_h = h;
    for (int e = 0; e < 2; ++e) {
        if (resized) eye[e] = realloc(eye[e], (size_t)ew * h * 4);
        if (nes && frame_eye >= 0 && e != frame_eye && !resized) continue; /* the other eye's picture kept */
        for (unsigned y = 0; y < h; ++y)
            for (unsigned x = 0; x < ew; ++x)
                eye[e][y * ew + x] = to_rgb((const uint8_t *)data + y * pitch, (nes ? 0 : e * ew) + x);
    }
}
static void audio(int16_t l, int16_t r) { (void)l; (void)r; }
static size_t audio_batch(const int16_t *d, size_t n) { (void)d; return n; }
static void poll(void) {}
/* STEREO_PRESS: buttons to press, each for 6 frames, "start@120,a@300,select@400" (b, a, select, start, up, down,
 * left, right): to get a game to its 3D */

static int16_t input(unsigned p, unsigned d, unsigned i, unsigned id)
{
    (void)i;
    static const char *const names[] = {"b", "", "select", "start", "up", "down", "left", "right", "a"};
    const char *list = getenv("STEREO_PRESS");
    const char *gun = getenv("STEREO_GUN");
    if (gun && !p && (d & RETRO_DEVICE_MASK) == RETRO_DEVICE_LIGHTGUN) {
        float gx = 0, gy = 0;
        sscanf(gun, "%f,%f", &gx, &gy);
        if (id == RETRO_DEVICE_ID_LIGHTGUN_SCREEN_X) { int x = (int)(gx * 32767); return (int16_t)(frame_sbs ? (x - 0x7fff) / 2 : x); }
        if (id == RETRO_DEVICE_ID_LIGHTGUN_SCREEN_Y) return (int16_t)(gy * 32767);
        if (id == RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) {
            for (const char *c = list; c && *c; c = strchr(c, ',') ? strchr(c, ',') + 1 : NULL)
                if (!strncmp(c, "fire@", 5) && frame_no >= atoi(c + 5) && frame_no < atoi(c + 5) + 6) return 1;
        }
        return 0;
    }
    if (p || d != RETRO_DEVICE_JOYPAD || !list || id > 8 || !*names[id]) return 0;
    for (const char *c = list; c && *c; c = strchr(c, ',') ? strchr(c, ',') + 1 : NULL) {
        const size_t n = strlen(names[id]);
        const char *at = strchr(c, '@');
        if (at && (size_t)(at - c) == n && !strncmp(c, names[id], n)) {
            const int when = atoi(at + 1);
            if (frame_no >= when && frame_no < when + 6) return 1;
        }
    }
    return 0;
}

static void snap(const char *name, int e)
{
    FILE *f = fopen(name, "wb");
    if (!f || !eye[e]) { if (f) fclose(f); return; }
    fprintf(f, "P6\n%u %u\n255\n", eye_w, eye_h);
    for (unsigned i = 0; i < eye_w * eye_h; ++i) { fputc(eye[e][i] >> 16, f); fputc(eye[e][i] >> 8 & 255, f); fputc(eye[e][i] & 255, f); }
    fclose(f);
    printf("  %s\n", name);
}

int main(int argc, char **argv)
{
    if (argc < 3) { fprintf(stderr, "usage: %s <game> <frames> [check]\n", argv[0]); return 2; }
    const char *path = argv[1];
    const char *dot = strrchr(path, '.');
    nes = dot && (!strcasecmp(dot, ".nes") || !strcasecmp(dot, ".fds") || !strcasecmp(dot, ".unf"));
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return 2; }
    fseek(f, 0, SEEK_END); long size = ftell(f); fseek(f, 0, SEEK_SET);
    void *rom = malloc(size); fread(rom, 1, size, f); fclose(f);
    struct retro_game_info info = {path, rom, (size_t)size, NULL};
#define START(p) p##retro_set_environment(env); p##retro_init(); p##retro_set_video_refresh(video); \
    p##retro_set_audio_sample(audio); p##retro_set_audio_sample_batch(audio_batch); p##retro_set_input_poll(poll); \
    p##retro_set_input_state(input); if (!p##retro_load_game(&info)) { fprintf(stderr, "the core refused %s\n", path); return 1; }
    if (nes) { START(ns_) } else { START(sm_) }
    if (!nes && getenv("STEREO_GUN")) sm_retro_set_controller_port_device(0, RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, 0));
    const int frames = atoi(argv[2]);
    const bool check = argc > 3;
    const char *snaps_s = getenv("STEREO_SNAPS");
    const int snaps = snaps_s ? atoi(snaps_s) : 0;
    int counts[3] = {0}, wrong = 0, differ = 0;
    for (int i = 0; i < frames; ++i) {
        frame_no = i;
        /* STEREO_POKE=F:ADDR=V,...: from frame F on, the console's RAM at ADDR (hex) kept at V (hex) */
        for (const char *q = getenv("STEREO_POKE"); q && *q; q = strchr(q, ',') ? strchr(q, ',') + 1 : NULL) {
            /* (F:ADDR=V?IF=W: only while the RAM at IF is W (W 100: isn't 0); else V's opposite, 0) */
            unsigned from = 0, addr = 0, value = 0, cond = 0, want = 0;
            const int got = sscanf(q, "%u:%x=%x?%x=%x", &from, &addr, &value, &cond, &want);
            if (got >= 3 && (unsigned)i >= from) {
                uint8_t *ram = nes ? ns_retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM) : sm_retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM);
                if (ram) ram[addr] = got == 5 && (want > 0xff ? !ram[cond] : ram[cond] != want) ? 0 : (uint8_t)value;
            }
        }
        if (nes) ns_retro_run(); else sm_retro_run();
        if (frame_eye >= -1) ++counts[frame_eye + 1];
        if (eye[0] && eye[1] && i > 4) {
            const uint32_t l = eye[0][(eye_h / 2) * eye_w + eye_w / 2], r = eye[1][(eye_h / 2) * eye_w + eye_w / 2];
            if (memcmp(eye[0], eye[1], (size_t)eye_w * eye_h * 4)) ++differ; (void)l; (void)r;
            /* the cartridge's colours: the left eye red (its red the strongest), the right blue */
            if (check && !((l >> 16 & 255) > (l & 255) + 40 && (r & 255) > (r >> 16 & 255) + 40)) {
                if (wrong++ < 6) printf("  frame %d: left #%06x, right #%06x\n", i + 1, l, r);
            }
        }
        /* STEREO_RAM=F,...: the console's RAM after frame F, to ram-F.bin (to find a game's 3D switch) */
        for (const char *q = getenv("STEREO_RAM"); q && *q; q = strchr(q, ',') ? strchr(q, ',') + 1 : NULL)
            if (atoi(q) == i + 1) {
                void *ram = nes ? ns_retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM) : sm_retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM);
                const size_t n = nes ? ns_retro_get_memory_size(RETRO_MEMORY_SYSTEM_RAM) : sm_retro_get_memory_size(RETRO_MEMORY_SYSTEM_RAM);
                char name[32];
                snprintf(name, sizeof(name), "ram-%05d.bin", i + 1);
                FILE *r = fopen(name, "wb");
                if (r && ram) fwrite(ram, 1, n, r);
                if (r) fclose(r);
            }
        if (snaps > 0 && (i + 1) % snaps == 0) {
            char name[32];
            snprintf(name, sizeof(name), "left-%05d.ppm", i + 1); snap(name, 0);
            snprintf(name, sizeof(name), "right-%05d.ppm", i + 1); snap(name, 1);
        }
    }
    printf("%s, %ux%u each eye: %d frames for both eyes, %d left, %d right; the eyes differed in %d\n",
           nes ? "Mesen" : "Gearsystem", eye_w, eye_h, counts[0], counts[1], counts[2], differ);
    if (nes) printf("colour by turns: %d frames left, %d right\n", colour_frames[0], colour_frames[1]);
    if (check) printf("%s: %d frames with the wrong colours\n", wrong ? "FAIL" : "PASS", wrong);
    return check && wrong ? 1 : 0;
}
