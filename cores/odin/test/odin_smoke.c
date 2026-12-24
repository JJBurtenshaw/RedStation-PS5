/*
 * OdinStation - a PC check of the Odin core (tools/test-odin.sh): loads a set the way the Station host does, runs it
 * for some frames and writes the last one to a PPM. Without a set, it checks that the core refuses what it can't run.
 *
 *   odin_smoke <games folder> <set> [frames] [out.ppm]
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libretro.h"

void odin_retro_set_environment(retro_environment_t);
void odin_retro_set_video_refresh(retro_video_refresh_t);
void odin_retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void odin_retro_set_input_poll(retro_input_poll_t);
void odin_retro_set_input_state(retro_input_state_t);
void odin_retro_init(void);
void odin_retro_deinit(void);
bool odin_retro_load_game(const struct retro_game_info *);
void odin_retro_unload_game(void);
void odin_retro_get_system_av_info(struct retro_system_av_info *);
void odin_retro_run(void);
size_t odin_retro_serialize_size(void);

static const char *assets_dir, *system_dir;
static const uint32_t *last_frame;
static unsigned last_w, last_h, frames_seen;
static size_t samples;
static uint32_t frame_copy[1024 * 1024];
static int presses; /* frames of Start/Select pressed, to drop a coin and start */

static void logf(enum retro_log_level level, const char *fmt, ...)
{
    va_list ap;
    (void)level;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
}

static bool environment(unsigned cmd, void *data)
{
    switch (cmd) {
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        ((struct retro_log_callback *)data)->log = logf;
        return true;
    case RETRO_ENVIRONMENT_GET_CORE_ASSETS_DIRECTORY:
        *(const char **)data = assets_dir;
        return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *(const char **)data = system_dir;
        return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        return *(enum retro_pixel_format *)data == RETRO_PIXEL_FORMAT_XRGB8888;
    default:
        return false;
    }
}

static void video(const void *data, unsigned w, unsigned h, size_t pitch)
{
    frames_seen++;
    if (!data || w * h > sizeof(frame_copy) / 4)
        return;
    for (unsigned y = 0; y < h; y++)
        memcpy(frame_copy + y * w, (const uint8_t *)data + y * pitch, w * 4);
    last_frame = frame_copy;
    last_w = w;
    last_h = h;
}

static size_t audio(const int16_t *data, size_t frames)
{
    (void)data;
    samples += frames;
    return frames;
}

static void poll(void) { presses++; }

static int16_t state(unsigned port, unsigned device, unsigned index, unsigned id)
{
    (void)index;
    if (port != 0 || device != RETRO_DEVICE_JOYPAD)
        return 0;
    /* a coin at 10 s, Start at 12 s (Odin's attract runs first) */
    if (id == RETRO_DEVICE_ID_JOYPAD_SELECT)
        return presses >= 600 && presses < 610;
    if (id == RETRO_DEVICE_ID_JOYPAD_START)
        return presses >= 720 && presses < 730;
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        fprintf(stderr, "usage: %s <assets folder (odin-games.json)> <games folder> <set> [frames] [out.ppm]\n", argv[0]);
        return 2;
    }
    assets_dir = argv[1];
    system_dir = argv[2];
    const int frames = argc > 4 ? atoi(argv[4]) : 0;
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s.zip", argv[2], argv[3]);

    odin_retro_set_environment(environment);
    odin_retro_set_video_refresh(video);
    odin_retro_set_audio_sample_batch(audio);
    odin_retro_set_input_poll(poll);
    odin_retro_set_input_state(state);
    odin_retro_init();

    struct retro_game_info info = { path, NULL, 0, NULL };
    if (!odin_retro_load_game(&info)) {
        printf("load refused: %s\n", path);
        odin_retro_deinit();
        return 1;
    }
    struct retro_system_av_info av;
    odin_retro_get_system_av_info(&av);
    printf("loaded %s: %ux%u, %.3f fps, %.0f Hz\n", argv[3], av.geometry.base_width, av.geometry.base_height,
           av.timing.fps, av.timing.sample_rate);
    for (int i = 0; i < frames; i++)
        odin_retro_run();
    printf("%u frames, %zu audio frames, state %zu bytes\n", frames_seen, samples, odin_retro_serialize_size());
    if (argc > 5 && last_frame) {
        FILE *f = fopen(argv[5], "wb");
        if (f) {
            fprintf(f, "P6\n%u %u\n255\n", last_w, last_h);
            for (unsigned i = 0; i < last_w * last_h; i++) {
                const uint8_t rgb[3] = { last_frame[i] >> 16, last_frame[i] >> 8, last_frame[i] };
                fwrite(rgb, 1, 3, f);
            }
            fclose(f);
            printf("wrote %s\n", argv[5]);
        }
    }
    odin_retro_unload_game();
    odin_retro_deinit();
    return 0;
}
