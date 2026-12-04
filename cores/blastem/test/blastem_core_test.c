/*
 * MegaStation - a PC test of the BlastEm archive tools/build-blastem.sh makes (tools/test-blastem.sh builds and runs
 * it): a game loaded through md_retro_* by its path (BlastEm reads its files itself), frames run, the picture's middle
 * pixel and the time taken reported, a save state written and read back.
 *
 *   blastem-core-test <game> [frames] [system folder] [expect 0xRRGGBB] [last-frame.ppm]
 *
 * MD_SNAP_EVERY=N   writes frame-NNNNN.ppm every N frames (what a Sega CD disc gets to, picture by picture)
 * MD_SYSTEM=32xcd   BlastEm's system type (blastem_system_type), as MegaStation sets it for a 32X CD disc
 * MD_SWAP=F:D       opens the tray at frame F, puts in disc D (from 0, of the game's .m3u), closes it 60 frames later
 * MD_RESET=F,...   presses the console's Reset (retro_reset, as the game menu's Reset) before frame F
 * MD_SEGAVR=Y:P     the Sega VR headset in port 2 (blastem_io_2 segavr), the head at yaw Y and pitch P degrees: each
 *                   frame's eye (md_retro_segavr_frame_eye) counted, and its backdrop checked against it when the
 *                   game is tools/make-segavr-test-rom.py's (red: left, blue: right); MD_SEGAVR_SNAPS=N writes the
 *                   last left and right frames every N frames (left-NNNNN.ppm, right-NNNNN.ppm)
 * MD_PRESS=F:B,...  holds button B (a RETRO_DEVICE_ID_JOYPAD_* number: 3 Start, 8 A, 0 B, 9 C... as BlastEm maps them)
 *                   for 10 frames from frame F, e.g. MD_PRESS=900:3,1500:3
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "libretro.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
void md_retro_set_environment(retro_environment_t); void md_retro_set_video_refresh(retro_video_refresh_t);
void md_retro_set_audio_sample(retro_audio_sample_t); void md_retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void md_retro_set_input_poll(retro_input_poll_t); void md_retro_set_input_state(retro_input_state_t);
void md_retro_init(void); void md_retro_deinit(void); bool md_retro_load_game(const struct retro_game_info *);
void md_retro_unload_game(void); void md_retro_get_system_av_info(struct retro_system_av_info *);
void md_retro_get_system_info(struct retro_system_info *);
void md_retro_set_controller_port_device(unsigned, unsigned); void md_retro_run(void); void md_retro_reset(void);
size_t md_retro_serialize_size(void); bool md_retro_serialize(void *, size_t); bool md_retro_unserialize(const void *, size_t);
void *md_retro_get_memory_data(unsigned); size_t md_retro_get_memory_size(unsigned);
int md_retro_segavr_frame_eye(void); void md_retro_segavr_set_head(float, float); bool md_retro_segavr_waiting(void);
static unsigned fw, fh, frames, fmt = RETRO_PIXEL_FORMAT_0RGB1555; static size_t samples; static const char *sysdir = ".";
static uint32_t *last; static size_t last_pitch;
static struct retro_disk_control_ext_callback disk; static bool has_disk;
static void lg(enum retro_log_level l, const char *f, ...) { va_list a; va_start(a, f); printf("  core[%d]: ", l); vprintf(f, a); va_end(a); }
static bool env(unsigned cmd, void *data) {
    switch (cmd) {
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((struct retro_log_callback *)data)->log = lg; return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char **)data = sysdir; return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: fmt = *(unsigned *)data; printf("  pixel format %u\n", fmt); return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        struct retro_variable *v = data;
        v->value = !strcmp(v->key, "blastem_system_type") ? getenv("MD_SYSTEM")
                 : !strcmp(v->key, "blastem_io_2") && getenv("MD_SEGAVR") ? "segavr" : NULL;
        return v->value != NULL; }
    case RETRO_ENVIRONMENT_GET_DISK_CONTROL_INTERFACE_VERSION: *(unsigned *)data = 1; return true;
    case RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE: disk = *(struct retro_disk_control_ext_callback *)data; has_disk = true; return true;
    case RETRO_ENVIRONMENT_SET_MESSAGE: printf("  message: %s\n", ((struct retro_message *)data)->msg); return true;
    default: return false; }
}
static void video(const void *d, unsigned w, unsigned h, size_t p) {
    if (d) {
        fw = w; fh = h; last_pitch = p;
        last = realloc(last, p * h);
        memcpy(last, d, p * h);
    }
    ++frames;
}
static void sample(int16_t l, int16_t r) { (void)l; (void)r; ++samples; }
static size_t batch(const int16_t *d, size_t n) { (void)d; samples += n; return n; }
static void poll(void) {}
static int press_at[32], press_id[32], presses; static unsigned run_frame;
static int16_t state(unsigned port, unsigned dev, unsigned idx, unsigned id) {
    (void)dev; (void)idx;
    if (port != 0) return 0;
    for (int i = 0; i < presses; ++i)
        if ((unsigned)press_id[i] == id && run_frame >= (unsigned)press_at[i] && run_frame < (unsigned)press_at[i] + 10) return 1;
    return 0;
}
static void write_ppm(const char *name);
static uint32_t *eye_frame[2]; static size_t eye_pitch; static unsigned eye_w, eye_h;
static uint32_t pixel(unsigned x, unsigned y) { return last[y * (last_pitch / 4) + x] & 0xffffff; }
static void write_ppm(const char *name) {
    if (!last || fmt != RETRO_PIXEL_FORMAT_XRGB8888) return;
    FILE *p = fopen(name, "wb");
    if (!p) return;
    fprintf(p, "P6\n%u %u\n255\n", fw, fh);
    for (unsigned y = 0; y < fh; ++y)
        for (unsigned x = 0; x < fw; ++x) { uint32_t c = pixel(x, y); fputc(c >> 16, p); fputc(c >> 8, p); fputc(c, p); }
    fclose(p);
}
int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "red.md";
    const int count = argc > 2 ? atoi(argv[2]) : 300;
    if (argc > 3 && argv[3][0]) sysdir = argv[3];
    const long expect = argc > 4 && argv[4][0] ? strtol(argv[4], NULL, 16) : -1;
    struct retro_system_info si; md_retro_get_system_info(&si);
    printf("core %s %s, need_fullpath %d\n", si.library_name, si.library_version, si.need_fullpath);
    md_retro_set_environment(env); md_retro_set_video_refresh(video); md_retro_set_audio_sample(sample);
    md_retro_set_audio_sample_batch(batch); md_retro_set_input_poll(poll); md_retro_set_input_state(state);
    md_retro_init();
    struct retro_game_info gi = {path, NULL, 0, NULL};
    if (!md_retro_load_game(&gi)) { printf("FAIL: load\n"); return 1; }
    md_retro_set_controller_port_device(0, RETRO_DEVICE_JOYPAD);
    if (has_disk) printf("discs: %u, disc %u in\n", disk.get_num_images(), disk.get_image_index() + 1);
    const char *swap_s = getenv("MD_SWAP");
    const int swap_at = swap_s ? atoi(swap_s) : -1, swap_to = swap_s && strchr(swap_s, ':') ? atoi(strchr(swap_s, ':') + 1) : 0;
    struct retro_system_av_info av; md_retro_get_system_av_info(&av);
    printf("av: %ux%u (max %ux%u) %.3f fps %.0f Hz\n", av.geometry.base_width, av.geometry.base_height,
           av.geometry.max_width, av.geometry.max_height, av.timing.fps, av.timing.sample_rate);
    struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0);
    const char *every_s = getenv("MD_SNAP_EVERY"), *press_s = getenv("MD_PRESS");
    const int every = every_s ? atoi(every_s) : 0;
    for (const char *q = press_s; q && *q && presses < 32;) {
        press_at[presses] = atoi(q);
        const char *colon = strchr(q, ':');
        if (!colon) break;
        press_id[presses++] = atoi(colon + 1);
        q = strchr(colon, ',');
        q = q ? q + 1 : NULL;
    }
    const char *reset_s = getenv("MD_RESET");
    const char *vr_s = getenv("MD_SEGAVR"), *vr_snaps_s = getenv("MD_SEGAVR_SNAPS");
    const float vr_yaw = vr_s ? (float)atof(vr_s) : 0, vr_pitch = vr_s && strchr(vr_s, ':') ? (float)atof(strchr(vr_s, ':') + 1) : 0;
    const int vr_snaps = vr_snaps_s ? atoi(vr_snaps_s) : 0;
    unsigned vr_frames[3] = {0}, vr_wrong = 0, vr_switches = 0, vr_first = 0; int vr_last = -2;
    unsigned vr_waits = 0, vr_wait_from = 0, vr_wait_to = 0; /* frames the game waited on the headset after a reset */
    for (int i = 0; i < count; ++i) {
        run_frame = (unsigned)i;
        for (const char *q = reset_s; q && *q; q = strchr(q, ',') ? strchr(q, ',') + 1 : NULL)
            if (atoi(q) == i) {
                md_retro_reset();
                printf("  frame %d: reset\n", i);
            }
        if (has_disk && i == swap_at) {
            const bool open = disk.set_eject_state(true), put = disk.set_image_index((unsigned)swap_to);
            printf("  frame %d: tray %s, disc %d %s\n", i, open ? "open" : "FAIL", swap_to + 1, put ? "in" : "FAIL");
        }
        if (has_disk && swap_at >= 0 && i == swap_at + 60)
            printf("  frame %d: tray %s\n", i, disk.set_eject_state(false) ? "closed" : "FAIL");
        if (vr_s) md_retro_segavr_set_head(vr_yaw, vr_pitch);
        md_retro_run();
        if (vr_s) {
            const int eye = md_retro_segavr_frame_eye();
            if (md_retro_segavr_waiting()) { if (!vr_waits++) vr_wait_from = (unsigned)i + 1; vr_wait_to = (unsigned)i + 1; }
            ++vr_frames[eye + 1];
            if (eye >= 0 && !vr_first) vr_first = (unsigned)i + 1;
            if (eye != vr_last && vr_last >= 0 && eye >= 0) ++vr_switches;
            vr_last = eye;
            if (eye >= 0 && last && fmt == RETRO_PIXEL_FORMAT_XRGB8888) {
                const uint32_t c = pixel(fw / 2, fh / 2);
                if (getenv("MD_SEGAVR_TRACE")) printf("  frame %d: eye %d #%06x\n", i + 1, eye, (unsigned)c);
                /* (from frame 3: the first frame comes before the cartridge sets a backdrop) */
                if (expect == 0x5EAF && i >= 2 && c != (eye ? 0x0000ffu : 0xff0000u)) {
                    if (vr_wrong++ < 8) printf("  frame %d: the %s eye's, but #%06x\n", i + 1, eye ? "right" : "left", (unsigned)c);
                }
                eye_frame[eye] = realloc(eye_frame[eye], last_pitch * fh);
                memcpy(eye_frame[eye], last, last_pitch * fh);
                eye_pitch = last_pitch; eye_w = fw; eye_h = fh;
            }
            if (vr_snaps > 0 && (i + 1) % vr_snaps == 0)
                for (int e = 0; e < 2; ++e) {
                    if (!eye_frame[e]) continue;
                    char name[32];
                    snprintf(name, sizeof(name), "%s-%05d.ppm", e ? "right" : "left", i + 1);
                    FILE *p = fopen(name, "wb");
                    if (!p) continue;
                    fprintf(p, "P6\n%u %u\n255\n", eye_w, eye_h);
                    for (unsigned y = 0; y < eye_h; ++y)
                        for (unsigned x = 0; x < eye_w; ++x) {
                            const uint32_t c = eye_frame[e][y * (eye_pitch / 4) + x];
                            fputc(c >> 16 & 255, p); fputc(c >> 8 & 255, p); fputc(c & 255, p);
                        }
                    fclose(p);
                    printf("  %s\n", name);
                }
        }
        if (every > 0 && (i + 1) % every == 0) {
            char name[32];
            snprintf(name, sizeof(name), "frame-%05d.ppm", i + 1);
            write_ppm(name);
            printf("  %s (middle #%06x)\n", name, last ? (unsigned)pixel(fw / 2, fh / 2) : 0u);
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    const double secs = (double)(t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9;
    printf("frames %u in %.2f s (%.0f fps, %.0f%% of real time), last %ux%u, audio %zu (%.0f per frame)\n", frames, secs,
           count / secs, 100.0 * count / av.timing.fps / secs, fw, fh, samples, samples / (double)count);
    bool vr_pass = true;
    if (vr_s) {
        printf("Sega VR: from frame %u, %u left, %u right, %u without the headset; the eye changed %u times\n", vr_first,
               vr_frames[1], vr_frames[2], vr_frames[0], vr_switches);
        if (vr_waits)
            printf("Sega VR: the game waited on it after its reset for %u frames (%u to %u)\n", vr_waits, vr_wait_from, vr_wait_to);
        vr_pass = vr_frames[1] && vr_frames[2];
        if (expect == 0x5EAF) {
            /* the test cartridge's RAM: the handshake's answers, the ID, the last read */
            const uint8_t *ram = md_retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM);
            uint8_t b[0x20];
            for (int a = 0; a < 0x20; ++a) b[a] = ram ? ram[a ^ 1] : 0; /* BlastEm keeps the 68000's words host-endian */
            const int yaw = (b[0x10] >> 1 & 1) << 8 | b[0x11] << 4 | b[0x12];
            int pitch = (b[0x10] & 1) << 8 | b[0x13] << 4 | b[0x14];
            if (pitch & 0x100) pitch -= 0x200;
            printf("Sega VR: idle $%02X, reset $%02X, idle $%02X, ID $%X $%X; read: %s eye, yaw %d, pitch %d\n", b[0], b[1],
                   b[2], b[3], b[4], b[0x10] & 8 ? "left" : b[0x10] & 4 ? "right" : "no", yaw, pitch);
            const float vp = vr_pitch < -30 ? -30 : vr_pitch > 30 ? 30 : vr_pitch; /* the tracker's range */
            vr_pass = vr_pass && !vr_wrong && b[0] == 0x70 && b[1] == 0x40 && b[2] == 0x70 && b[3] == 8 && b[4] == 0 &&
                      yaw == ((int)(vr_yaw + 0.5f) % 360 + 360) % 360 && pitch == (int)(vp < 0 ? vp - 0.5f : vp + 0.5f) &&
                      vr_switches > 0 && vr_frames[0] < 8;
            printf("Sega VR: %u frames with the wrong eye's backdrop\n", vr_wrong);
        }
    }
    const uint32_t middle = last && fmt == RETRO_PIXEL_FORMAT_XRGB8888 ? pixel(fw / 2, fh / 2) : 0;
    printf("middle pixel #%06x\n", (unsigned)middle);
    if (argc > 5 && last) {
        write_ppm(argv[5]);
        printf("last frame: %s\n", argv[5]);
    }
    size_t ss = md_retro_serialize_size(); void *st = malloc(ss);
    bool ok = ss && md_retro_serialize(st, ss) && md_retro_unserialize(st, ss);
    printf("state %zu bytes: %s\n", ss, ok ? "saved and restored" : "FAIL");
    for (int i = 0; i < 10; ++i) md_retro_run();
    printf("save RAM %zu bytes\n", md_retro_get_memory_size(RETRO_MEMORY_SAVE_RAM));
    md_retro_unload_game(); md_retro_deinit();
    bool pass = frames >= (unsigned)count && fw >= 256 && fh >= 192 && samples > (size_t)count * 600 && ok &&
                (expect < 0 || expect == 0x5EAF || middle == (uint32_t)expect) && vr_pass;
    printf("%s\n", pass ? "PASS" : "FAIL");
    return pass ? 0 : 1;
}
