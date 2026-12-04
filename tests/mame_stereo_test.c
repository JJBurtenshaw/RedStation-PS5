/*
 * StereoStation: runs MAME's libretro core (a PC build, loaded with dlopen) on an arcade game for N frames, as the app
 * would, and counts each frame's eye (retro_glasses_frame_eye: 0 left, 1 right, -1 both, -2 both side by side), the
 * frames whose picture changed between eyes, and how loud the sound was; saves a picture now and then.
 *
 * The core, for the PC: in a copy of MAME's libretro source with cores/mame/patches applied,
 *   make -f Makefile.libretro SUBTARGET=stereo NOWERROR=1 -j2 SOURCES=src/mame/sega/turbo.cpp,src/mame/namco/tceptor.cpp,src/mame/taito/taito_z.cpp,src/mame/taito/wyvernf0.cpp
 * makes stereo_libretro.so. Then:
 *   cc -O1 -I<MAME>/src/osd/libretro/libretro-internal tests/mame_stereo_test.c -ldl -o mame_test
 *   ./mame_test <core.so> <game.zip> <frames> [system dir]
 *   MAME_PRESS=coin@300,start@400,b@500        buttons pressed for 6 frames from the frame given
 *   MAME_SNAPS=N                               the last frame's picture every N frames (mame-NNNNN.ppm)
 *   MAME_ACCEL=N                               R2 held down fully from frame N on
 *   MAME_OPT=mame_media_type=rom,...           core options over their defaults (the app's: apply_stereo_options)
 *   MAME_VERBOSE=1                             the core's log too
 *   MAME_NEXT=b.zip,c.zip                      more games after it, each after the last is closed (as the app does)
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <dlfcn.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "libretro.h"

static void (*core_run)(void);
static int (*core_eye)(void);
static unsigned frame_no;
static enum retro_pixel_format fmt = RETRO_PIXEL_FORMAT_0RGB1555;
static const char *sysdir = ".";
static unsigned long long loudness;
static int counts[5]; /* -2, -1, 0, 1, none */
static unsigned last_w, last_h;
static uint32_t *last;
static size_t last_size;

/* the core's options, at their defaults (as the app gives them: src/core/host.c) */
static struct { char key[96]; char value[96]; } opts[256];
static int nopts;
static void opt_set_if(const char *k, const char *v, int overwrite)
{
    for (int i = 0; i < nopts; ++i)
        if (!strcmp(opts[i].key, k)) { if (overwrite) snprintf(opts[i].value, sizeof(opts[i].value), "%s", v); return; }
    if (nopts < 256) { snprintf(opts[nopts].key, 96, "%s", k); snprintf(opts[nopts].value, 96, "%s", v); ++nopts; }
}
#define opt_set(k, v) opt_set_if(k, v, 0)

static void log_cb(enum retro_log_level level, const char *f, ...)
{
    if (level < RETRO_LOG_WARN && !getenv("MAME_VERBOSE")) return;
    va_list a; va_start(a, f); vfprintf(stderr, f, a); va_end(a);
}

static bool env(unsigned cmd, void *data)
{
    switch (cmd)
    {
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: fmt = *(enum retro_pixel_format *)data; return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((struct retro_log_callback *)data)->log = log_cb; return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_CONTENT_DIRECTORY: *(const char **)data = sysdir; return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool *)data = true; return true;
    case RETRO_ENVIRONMENT_SET_ROTATION: fprintf(stderr, "rotation %u\n", *(const unsigned *)data); return true;
    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS: return true;
    case RETRO_ENVIRONMENT_SET_GEOMETRY:
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS: return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES:
        for (const struct retro_variable *v = data; v && v->key; ++v)
        {
            const char *semi = v->value ? strchr(v->value, ';') : NULL, *bar;
            char first[96];
            if (!semi) continue;
            for (++semi; *semi == ' '; ++semi) {}
            bar = strchr(semi, '|');
            snprintf(first, sizeof(first), "%.*s", bar ? (int)(bar - semi) : (int)strlen(semi), semi);
            opt_set(v->key, first);
        }
        return true;
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:
        for (const struct retro_core_option_v2_definition *d = ((const struct retro_core_options_v2 *)data)->definitions;
             d && d->key; ++d)
            if (d->default_value) opt_set(d->key, d->default_value);
        return true;
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION: *(unsigned *)data = 2; return true;
    case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME: return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE:
    {
        struct retro_variable *v = data;
        v->value = NULL;
        for (int i = 0; i < nopts; ++i)
            if (!strcmp(opts[i].key, v->key)) v->value = opts[i].value;
        return v->value != NULL;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool *)data = false; return true;
    default: return false;
    }
}

static uint32_t to_rgb(const void *row, unsigned x)
{
    if (fmt == RETRO_PIXEL_FORMAT_XRGB8888) return ((const uint32_t *)row)[x] & 0xffffff;
    const uint16_t p = ((const uint16_t *)row)[x];
    if (fmt == RETRO_PIXEL_FORMAT_RGB565)
        return (uint32_t)((p >> 11) * 255 / 31) << 16 | (uint32_t)((p >> 5 & 63) * 255 / 63) << 8 | (p & 31) * 255 / 31;
    return (uint32_t)((p >> 10 & 31) * 255 / 31) << 16 | (uint32_t)((p >> 5 & 31) * 255 / 31) << 8 | (p & 31) * 255 / 31;
}

static void video(const void *data, unsigned w, unsigned h, size_t pitch)
{
    if (!data) return;
    if ((size_t)w * h > last_size) { free(last); last_size = (size_t)w * h; last = malloc(last_size * 4); }
    last_w = w, last_h = h;
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x)
            last[y * w + x] = to_rgb((const uint8_t *)data + y * pitch, x);
}

static void audio(int16_t l, int16_t r) { loudness += (unsigned)abs(l) + (unsigned)abs(r); }
static size_t audio_batch(const int16_t *d, size_t n)
{
    for (size_t i = 0; i < n * 2; ++i) loudness += (unsigned)abs(d[i]);
    return n;
}
static void poll(void) {}

static int pressed(unsigned id)
{
    static const char *const NAMES[16] = {"b", "y", "coin", "start", "up", "down", "left", "right", "a", "x", "l", "r", "l2", "r2", "l3", "r3"};
    const char *list = getenv("MAME_PRESS");
    if (!list || id >= 16) return 0;
    char buf[1024];
    snprintf(buf, sizeof(buf), "%s", list);
    for (char *t = strtok(buf, ","); t; t = strtok(NULL, ","))
    {
        char *at = strchr(t, '@');
        if (!at) continue;
        *at = 0;
        const unsigned f = (unsigned)atoi(at + 1);
        if (!strcmp(t, NAMES[id]) && frame_no >= f && frame_no < f + 6) return 1;
    }
    return 0;
}

static int16_t input(unsigned port, unsigned device, unsigned index, unsigned id)
{
    const char *accel = getenv("MAME_ACCEL");
    const int acc = accel && frame_no >= (unsigned)atoi(accel);
    if (port) return 0;
    if ((device & RETRO_DEVICE_MASK) == RETRO_DEVICE_ANALOG)
        return index == RETRO_DEVICE_INDEX_ANALOG_BUTTON && id == RETRO_DEVICE_ID_JOYPAD_R2 && acc ? 0x7fff : 0;
    if ((device & RETRO_DEVICE_MASK) != RETRO_DEVICE_JOYPAD) return 0;
    if (id == RETRO_DEVICE_ID_JOYPAD_MASK)
    {
        int16_t m = 0;
        for (unsigned k = 0; k < 16; ++k) m |= (int16_t)((pressed(k) || (k == RETRO_DEVICE_ID_JOYPAD_R2 && acc)) << k);
        return m;
    }
    return (int16_t)(pressed(id) || (id == RETRO_DEVICE_ID_JOYPAD_R2 && acc));
}

static void save(unsigned n)
{
    if (!last) return;
    char name[64];
    snprintf(name, sizeof(name), "mame-%05u.ppm", n);
    FILE *f = fopen(name, "wb");
    if (!f) return;
    fprintf(f, "P6\n%u %u\n255\n", last_w, last_h);
    for (size_t k = 0; k < (size_t)last_w * last_h; ++k) { fputc(last[k] >> 16, f); fputc(last[k] >> 8 & 255, f); fputc(last[k] & 255, f); }
    fclose(f);
}

#define SYM(R, n, A) R (*n) A = (R (*) A)dlsym(lib, #n); if (!n) { fprintf(stderr, "no %s\n", #n); return 1; }
int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "usage: %s core.so game.zip frames [system dir]\n", argv[0]); return 2; }
    if (argc > 4) sysdir = argv[4];
    /* MAME_OPT=key=value,key=value: options set over the core's defaults */
    const char *mo = getenv("MAME_OPT");
    char obuf[1024];
    if (mo)
    {
        snprintf(obuf, sizeof(obuf), "%s", mo);
        for (char *t = strtok(obuf, ","); t; t = strtok(NULL, ","))
        {
            char *eq = strchr(t, '=');
            if (eq) { *eq = 0; opt_set_if(t, eq + 1, 1); }
        }
    }
    void *lib = dlopen(argv[1], RTLD_NOW);
    if (!lib) { fprintf(stderr, "%s\n", dlerror()); return 1; }
    SYM(void, retro_set_environment, (retro_environment_t))
    SYM(void, retro_set_video_refresh, (retro_video_refresh_t))
    SYM(void, retro_set_audio_sample, (retro_audio_sample_t))
    SYM(void, retro_set_audio_sample_batch, (retro_audio_sample_batch_t))
    SYM(void, retro_set_input_poll, (retro_input_poll_t))
    SYM(void, retro_set_input_state, (retro_input_state_t))
    SYM(void, retro_init, (void))
    SYM(bool, retro_load_game, (const struct retro_game_info *))
    SYM(void, retro_get_system_av_info, (struct retro_system_av_info *))
    SYM(void, retro_run, (void))
    core_run = retro_run;
    core_eye = (int (*)(void))dlsym(lib, "retro_glasses_frame_eye");
    SYM(void, retro_unload_game, (void))
    SYM(void, retro_deinit, (void))
    const unsigned frames = (unsigned)atoi(argv[3]);
    const char *snaps = getenv("MAME_SNAPS");
    /* MAME_NEXT=b.zip,c.zip: each played after the one before is closed (retro_unload_game, retro_deinit), in the
     * same process, as the app does from one game to the next */
    char next[1024];
    snprintf(next, sizeof(next), "%s", getenv("MAME_NEXT") ? getenv("MAME_NEXT") : "");
    char *rest = next;
    for (const char *game = argv[2]; game; game = strsep(&rest, ","))
    {
        if (!*game)
            break;
        memset(counts, 0, sizeof(counts));
        loudness = 0;
        retro_set_environment(env);
        retro_init();
        retro_set_video_refresh(video); retro_set_audio_sample(audio); retro_set_audio_sample_batch(audio_batch);
        retro_set_input_poll(poll); retro_set_input_state(input);
        struct retro_game_info info = {game, NULL, 0, NULL};
        if (!retro_load_game(&info)) { fprintf(stderr, "couldn't load %s\n", game); return 1; }
        struct retro_system_av_info av;
        retro_get_system_av_info(&av);
        printf("av: %ux%u (max %ux%u), aspect %.3f, %.2f fps\n", av.geometry.base_width, av.geometry.base_height,
               av.geometry.max_width, av.geometry.max_height, av.geometry.aspect_ratio, av.timing.fps);
        for (frame_no = 0; frame_no < frames; ++frame_no)
        {
            core_run();
            const int e = core_eye ? core_eye() : 9;
            counts[e == -2 ? 0 : e == -1 ? 1 : e == 0 ? 2 : e == 1 ? 3 : 4]++;
            if (snaps && (frame_no + 1) % (unsigned)atoi(snaps) == 0) save(frame_no + 1);
        }
        printf("%s, last frame %ux%u: side by side %d, both %d, left %d, right %d, no eye %d; sound %llu\n", game,
               last_w, last_h, counts[0], counts[1], counts[2], counts[3], counts[4], loudness);
        fflush(stdout);
        if (rest || getenv("MAME_NEXT"))
        {
            retro_unload_game();
            retro_deinit();
        }
        if (!rest)
            break;
    }
    _exit(0); /* (MAME's own shutdown is slow and not what's tested) */
}
