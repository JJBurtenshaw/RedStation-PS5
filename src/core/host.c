/*
 * SwanStationPS5 - libretro host for the statically linked cores.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * SwanStation is linked into SwanStationPS5 as a static archive (libswanstation.a, its
 * retro_* renamed swanstation_retro_* by tools/build-swanstation.sh). A table of
 * functions drives the core. Only the
 * environment callbacks the cores rely on are implemented; everything else
 * answers "unsupported" as libretro allows.
 */
#include "host.h"

#include "../controls.h"
#include "../gamedb.h"
#include "../i18n.h"
#include "../ra/achievements.h"
#include "../ui/sfx.h"
#if defined(STATION_NAOMI)
#include "../arcade.h"
#endif

#include "libretro.h"
#include "../platform/platform.h"
#if defined(SwanStationPS5_VULKAN)
#include "../platform/vk/vk_present.h"
#include "../platform/vk/vk_present_hw.h" /* before libretro_vulkan.h: no prototypes */
#include "libretro_vulkan.h"
#endif
#include "../platform/ps5_crash.h"

void app_toast(const char *message);                     /* main.c: a short notice on screen */
void app_toast_for(const char *message, float seconds); /* the same, for a chosen time */

#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#if defined(STATION_PCE) || defined(STATION_MD) || defined(SwanStationPS5_CORE_YMIR) || defined(STATION_SNES)
#include <ctype.h>
#include <dirent.h>
#include <sys/stat.h>
#endif
#if defined(STATION_MD)
#include "../library.h"
#endif
#if defined(STATION_VB)
#include "stereo.h"
#endif
#if defined(STATION_MD) && defined(STATION_VR)
#include "vr_eyes.h"
#endif
#include <pthread.h> /* the emulation thread (STATION_EMU_THREAD), the memory card's writer */

#include "../../third_party/miniz/miniz.h"
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#if defined(STATION_PCE) || defined(STATION_MD) || defined(SwanStationPS5_CORE_YMIR) || defined(STATION_SNES)

/* ---------------------------------------------------------------- the BIOS folder's zips
 * A zip in the BIOS folder counts as the files in it: each is unpacked (its files of up to 4 MB, as large as a BIOS or a
 * firmware gets) into the folder's hidden .unzipped/<zip's name>/, again only when the zip changes, and those files are
 * named "<zip's name>/<file>" (host_bios_path finds them). A folder there whose zip is gone goes too. */
#define BIOS_UNZIPPED ".unzipped"
#define BIOS_ZIP_MEMBER_MAX (4u << 20)

void host_bios_path(const char *dir, const char *name, char *out, size_t size)
{
    if (!strchr(name, '/'))
    {
        path_join(out, size, dir, name);
        return;
    }
    char root[SwanStationPS5_PATH_MAX];
    path_join(root, sizeof(root), dir, BIOS_UNZIPPED);
    path_join(out, size, root, name);
}

static void bios_empty_dir(const char *dir)
{
    char path[SwanStationPS5_PATH_MAX];
    DIR *d = opendir(dir);
    for (struct dirent *e; d && (e = readdir(d));)
    {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
            continue;
        path_join(path, sizeof(path), dir, e->d_name);
        remove(path);
    }
    if (d)
        closedir(d);
}

static void bios_unzip_one(const char *zip, const char *target, const char *stamp_text)
{
    char path[SwanStationPS5_PATH_MAX];
    make_dirs(target);
    bios_empty_dir(target);
    mz_zip_archive archive;
    memset(&archive, 0, sizeof(archive));
    int unpacked = 0;
    if (mz_zip_reader_init_file(&archive, zip, 0))
    {
        const mz_uint count = mz_zip_reader_get_num_files(&archive);
        for (mz_uint i = 0; i < count; ++i)
        {
            mz_zip_archive_file_stat st;
            if (!mz_zip_reader_file_stat(&archive, i, &st) || st.m_is_directory || !st.m_uncomp_size ||
                st.m_uncomp_size > BIOS_ZIP_MEMBER_MAX)
                continue;
            /* its name without the folders inside the zip */
            const char *base = st.m_filename;
            for (const char *c = st.m_filename; *c; ++c)
                if (*c == '/' || *c == '\\')
                    base = c + 1;
            if (!base[0] || base[0] == '.' || strlen(base) > 100)
                continue;
            path_join(path, sizeof(path), target, base);
            if (access(path, F_OK) == 0) /* two of one name: the first */
                continue;
            if (mz_zip_reader_extract_to_file(&archive, i, path, 0))
                ++unpacked;
            else
                remove(path);
        }
        mz_zip_reader_end(&archive);
    }
    path_join(path, sizeof(path), target, ".stamp");
    FILE *f = fopen(path, "w");
    if (f)
    {
        fputs(stamp_text, f);
        fclose(f);
    }
    SwanStationPS5_log("bios: %s unpacked, %d file(s)", zip, unpacked);
}

/* Each zip of `dir` unpacked when it has changed since (looked at no more than every 2 s: the BIOS rows ask every frame) */
static void bios_unzip(const char *dir)
{
    static char last_dir[SwanStationPS5_PATH_MAX];
    static uint64_t last_at;
    const uint64_t now = plat_ticks_us();
    if (!strcmp(last_dir, dir) && now - last_at < 2000000u)
        return;
    str_copy(last_dir, sizeof(last_dir), dir);
    last_at = now;
    char root[SwanStationPS5_PATH_MAX], zip[SwanStationPS5_PATH_MAX], target[SwanStationPS5_PATH_MAX];
    char stamp[SwanStationPS5_PATH_MAX], want[64], had[64];
    path_join(root, sizeof(root), dir, BIOS_UNZIPPED);
    DIR *d = opendir(dir);
    for (struct dirent *e; d && (e = readdir(d));)
    {
        if (e->d_name[0] == '.' || str_icmp(path_ext(e->d_name), "zip") || strlen(e->d_name) > 100)
            continue;
        path_join(zip, sizeof(zip), dir, e->d_name);
        struct stat st;
        if (stat(zip, &st) != 0 || !S_ISREG(st.st_mode))
            continue;
        snprintf(want, sizeof(want), "%lld %lld", (long long)st.st_size, (long long)st.st_mtime);
        path_join(target, sizeof(target), root, e->d_name);
        path_join(stamp, sizeof(stamp), target, ".stamp");
        had[0] = '\0';
        FILE *f = fopen(stamp, "r");
        if (f)
        {
            if (!fgets(had, sizeof(had), f))
                had[0] = '\0';
            fclose(f);
        }
        if (strcmp(had, want))
            bios_unzip_one(zip, target, want);
    }
    if (d)
        closedir(d);
    /* the unpacked files of a zip no longer there */
    d = opendir(root);
    for (struct dirent *e; d && (e = readdir(d));)
    {
        if (e->d_name[0] == '.')
            continue;
        path_join(zip, sizeof(zip), dir, e->d_name);
        if (access(zip, F_OK) == 0)
            continue;
        path_join(target, sizeof(target), root, e->d_name);
        bios_empty_dir(target);
        rmdir(target);
    }
    if (d)
        closedir(d);
}

/* The BIOS folder's files, then its zips' (their names "<zip>/<file>"): name and path, one each call */
typedef struct
{
    const char *dir;
    DIR *top, *zips, *zip;
    char zip_name[128];
    char name[128];
    char path[SwanStationPS5_PATH_MAX];
} BiosWalk;

static void bios_walk_begin(BiosWalk *w, const char *dir)
{
    memset(w, 0, sizeof(*w));
    w->dir = dir;
    bios_unzip(dir);
    w->top = opendir(dir);
}

static bool bios_walk_next(BiosWalk *w)
{
    for (struct dirent *e; w->top && (e = readdir(w->top));)
    {
        if (e->d_name[0] == '.' || !str_icmp(path_ext(e->d_name), "zip") || strlen(e->d_name) >= sizeof(w->name))
            continue;
        str_copy(w->name, sizeof(w->name), e->d_name);
        path_join(w->path, sizeof(w->path), w->dir, e->d_name);
        return true;
    }
    if (w->top)
    {
        closedir(w->top);
        w->top = NULL;
        char root[SwanStationPS5_PATH_MAX];
        path_join(root, sizeof(root), w->dir, BIOS_UNZIPPED);
        w->zips = opendir(root);
    }
    for (;;)
    {
        for (struct dirent *e; w->zip && (e = readdir(w->zip));)
        {
            if (e->d_name[0] == '.' || strlen(w->zip_name) + 1 + strlen(e->d_name) >= sizeof(w->name))
                continue;
            snprintf(w->name, sizeof(w->name), "%s/%s", w->zip_name, e->d_name);
            host_bios_path(w->dir, w->name, w->path, sizeof(w->path));
            return true;
        }
        if (w->zip)
        {
            closedir(w->zip);
            w->zip = NULL;
        }
        struct dirent *e = w->zips ? readdir(w->zips) : NULL;
        if (!e)
        {
            if (w->zips)
                closedir(w->zips);
            w->zips = NULL;
            return false;
        }
        if (e->d_name[0] == '.' || strlen(e->d_name) >= sizeof(w->zip_name))
            continue;
        str_copy(w->zip_name, sizeof(w->zip_name), e->d_name);
        char sub[SwanStationPS5_PATH_MAX], root[SwanStationPS5_PATH_MAX];
        path_join(root, sizeof(root), w->dir, BIOS_UNZIPPED);
        path_join(sub, sizeof(sub), root, w->zip_name);
        w->zip = opendir(sub);
    }
}
#endif

#define MAX_OPTIONS 256

/* ---------------------------------------------------------------- the cores */

typedef struct
{
    const char *name;
    void (*set_environment)(retro_environment_t);
    void (*set_video_refresh)(retro_video_refresh_t);
    void (*set_audio_sample)(retro_audio_sample_t);
    void (*set_audio_sample_batch)(retro_audio_sample_batch_t);
    void (*set_input_poll)(retro_input_poll_t);
    void (*set_input_state)(retro_input_state_t);
    void (*init)(void);
    void (*deinit)(void);
    bool (*load_game)(const struct retro_game_info *);
    void (*unload_game)(void);
    void (*get_system_av_info)(struct retro_system_av_info *);
    void (*set_controller_port_device)(unsigned, unsigned);
    void (*run)(void);
    void (*reset)(void);
    size_t (*serialize_size)(void);
    bool (*serialize)(void *, size_t);
    bool (*unserialize)(const void *, size_t);
    void *(*get_memory_data)(unsigned);
    size_t (*get_memory_size)(unsigned);
    void (*cheat_reset)(void);
    void (*cheat_set)(unsigned, bool, const char *);
} CoreApi;

#define CORE_API(label, p)                                                                         \
    {                                                                                              \
        label, p##retro_set_environment, p##retro_set_video_refresh, p##retro_set_audio_sample,  \
            p##retro_set_audio_sample_batch, p##retro_set_input_poll, p##retro_set_input_state,  \
            p##retro_init, p##retro_deinit, p##retro_load_game, p##retro_unload_game,            \
            p##retro_get_system_av_info, p##retro_set_controller_port_device, p##retro_run,      \
            p##retro_reset, p##retro_serialize_size, p##retro_serialize, p##retro_unserialize,   \
            p##retro_get_memory_data, p##retro_get_memory_size, p##retro_cheat_reset,           \
            p##retro_cheat_set                                                                  \
    }

#if !defined(SwanStationPS5_VULKAN) && !defined(SwanStationPS5_DESKTOP)
#error "SwanStation renders through Vulkan: build with APP_VULKAN=1 (PS5) or SwanStationPS5_DESKTOP (PC)"
#endif

/* Vulkan is the renderer (PS5, and PC with SwanStationPS5_VULKAN). A PC build without it, or whose screen could not
 * open Vulkan, runs the core's software renderer: frames arrive through video_cb. */
#if defined(SwanStationPS5_STATION)
/* A Station app doesn't link SwanStation: an empty entry, never chosen, keeps the checks for it below as they are. */
static const CoreApi SWANSTATION = {.name = "SwanStation"};
#elif defined(SwanStationPS5_VULKAN) || defined(SwanStationPS5_DESKTOP)
void swanstation_retro_set_environment(retro_environment_t);
void swanstation_retro_set_video_refresh(retro_video_refresh_t);
void swanstation_retro_set_audio_sample(retro_audio_sample_t);
void swanstation_retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void swanstation_retro_set_input_poll(retro_input_poll_t);
void swanstation_retro_set_input_state(retro_input_state_t);
void swanstation_retro_init(void);
void swanstation_retro_deinit(void);
bool swanstation_retro_load_game(const struct retro_game_info *);
void swanstation_retro_unload_game(void);
void swanstation_retro_get_system_av_info(struct retro_system_av_info *);
void swanstation_retro_set_controller_port_device(unsigned, unsigned);
void swanstation_retro_run(void);
void swanstation_retro_reset(void);
size_t swanstation_retro_serialize_size(void);
bool swanstation_retro_serialize(void *, size_t);
bool swanstation_retro_unserialize(const void *, size_t);
void *swanstation_retro_get_memory_data(unsigned);
size_t swanstation_retro_get_memory_size(unsigned);
void swanstation_retro_cheat_reset(void);
void swanstation_retro_cheat_set(unsigned, bool, const char *);
static const CoreApi SWANSTATION = CORE_API("SwanStation", swanstation_);
#endif

#if defined(SwanStationPS5_CORE_YMIR)
/* YmirStation: Ymir, the Sega Saturn emulator (tools/build-ymir.sh, cores/ymir/ymir_libretro.cpp), renamed ymir_retro_*
 * like SwanStation. It renders in software: its frames arrive through video_cb as XRGB8888. */
void ymir_retro_set_environment(retro_environment_t);
void ymir_retro_set_video_refresh(retro_video_refresh_t);
void ymir_retro_set_audio_sample(retro_audio_sample_t);
void ymir_retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void ymir_retro_set_input_poll(retro_input_poll_t);
void ymir_retro_set_input_state(retro_input_state_t);
void ymir_retro_init(void);
void ymir_retro_deinit(void);
bool ymir_retro_load_game(const struct retro_game_info *);
void ymir_retro_unload_game(void);
void ymir_retro_get_system_av_info(struct retro_system_av_info *);
void ymir_retro_set_controller_port_device(unsigned, unsigned);
void ymir_retro_run(void);
void ymir_retro_reset(void);
size_t ymir_retro_serialize_size(void);
bool ymir_retro_serialize(void *, size_t);
bool ymir_retro_unserialize(const void *, size_t);
void *ymir_retro_get_memory_data(unsigned);
size_t ymir_retro_get_memory_size(unsigned);
void ymir_retro_cheat_reset(void);
void ymir_retro_cheat_set(unsigned, bool, const char *);
static const CoreApi YMIR = CORE_API("Ymir", ymir_);
#define APP_CORE (&YMIR)
#elif defined(STATION_PCE)
/* TurboStation: Geargrafx, the PC Engine / TurboGrafx-16 emulator (tools/build-geargrafx.sh), its libretro core
 * renamed gg_retro_*. It draws in software: frames arrive through video_cb. */
void gg_retro_set_environment(retro_environment_t);
void gg_retro_set_video_refresh(retro_video_refresh_t);
void gg_retro_set_audio_sample(retro_audio_sample_t);
void gg_retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void gg_retro_set_input_poll(retro_input_poll_t);
void gg_retro_set_input_state(retro_input_state_t);
void gg_retro_init(void);
void gg_retro_deinit(void);
bool gg_retro_load_game(const struct retro_game_info *);
void gg_retro_unload_game(void);
void gg_retro_get_system_av_info(struct retro_system_av_info *);
void gg_retro_set_controller_port_device(unsigned, unsigned);
void gg_retro_run(void);
void gg_retro_reset(void);
size_t gg_retro_serialize_size(void);
bool gg_retro_serialize(void *, size_t);
bool gg_retro_unserialize(const void *, size_t);
void *gg_retro_get_memory_data(unsigned);
size_t gg_retro_get_memory_size(unsigned);
void gg_retro_cheat_reset(void);
void gg_retro_cheat_set(unsigned, bool, const char *);
static const CoreApi GEARGRAFX = CORE_API("Geargrafx", gg_);
#define APP_CORE (&GEARGRAFX)
#elif defined(STATION_ODIN)
/* OdinStation: Odin, the SEGA Hikaru and Gaelco arcade emulator (tools/build-odin.sh), through OdinStation's own
 * libretro core for its Gaelco 3D board (cores/odin/odin_libretro.cpp), renamed odin_retro_*. The board draws its
 * picture on the CPU: frames arrive through video_cb as XRGB8888. */
void odin_retro_set_environment(retro_environment_t);
void odin_retro_set_video_refresh(retro_video_refresh_t);
void odin_retro_set_audio_sample(retro_audio_sample_t);
void odin_retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void odin_retro_set_input_poll(retro_input_poll_t);
void odin_retro_set_input_state(retro_input_state_t);
void odin_retro_init(void);
void odin_retro_deinit(void);
bool odin_retro_load_game(const struct retro_game_info *);
void odin_retro_unload_game(void);
void odin_retro_get_system_av_info(struct retro_system_av_info *);
void odin_retro_set_controller_port_device(unsigned, unsigned);
void odin_retro_run(void);
void odin_retro_reset(void);
size_t odin_retro_serialize_size(void);
bool odin_retro_serialize(void *, size_t);
bool odin_retro_unserialize(const void *, size_t);
void *odin_retro_get_memory_data(unsigned);
size_t odin_retro_get_memory_size(unsigned);
void odin_retro_cheat_reset(void);
void odin_retro_cheat_set(unsigned, bool, const char *);
static const CoreApi ODIN = CORE_API("Odin", odin_);
static char odin_core_message[256]; /* why the core refused a game (a missing file...): host_load shows it */
#define APP_CORE (&ODIN)
#elif defined(STATION_MD)
/* MegaStation: BlastEm, the Mega Drive / Genesis and Sega CD emulator (tools/build-blastem.sh), its libretro core
 * renamed md_retro_*. It draws in software (XRGB8888, through video_cb) and reads the game's files itself. */
void md_retro_set_environment(retro_environment_t);
void md_retro_set_video_refresh(retro_video_refresh_t);
void md_retro_set_audio_sample(retro_audio_sample_t);
void md_retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void md_retro_set_input_poll(retro_input_poll_t);
void md_retro_set_input_state(retro_input_state_t);
void md_retro_init(void);
void md_retro_deinit(void);
bool md_retro_load_game(const struct retro_game_info *);
void md_retro_unload_game(void);
void md_retro_get_system_av_info(struct retro_system_av_info *);
void md_retro_set_controller_port_device(unsigned, unsigned);
void md_retro_run(void);
void md_retro_reset(void);
size_t md_retro_serialize_size(void);
bool md_retro_serialize(void *, size_t);
bool md_retro_unserialize(const void *, size_t);
void *md_retro_get_memory_data(unsigned);
size_t md_retro_get_memory_size(unsigned);
/* MegaStation's own (cores/blastem/patches/0014): the Sega VR headset in port 2 */
int md_retro_segavr_frame_eye(void);
bool md_retro_segavr_waiting(void);
void md_retro_segavr_set_head(float, float);
void md_retro_cheat_reset(void);
void md_retro_cheat_set(unsigned, bool, const char *);
static const CoreApi BLASTEM = CORE_API("BlastEm", md_);
#define APP_CORE (&BLASTEM)
#elif defined(STATION_SNES)
/* CycleStation: bsnes, the Super Nintendo emulator (tools/build-bsnes.sh), its libretro core renamed sn_retro_*. It
 * draws in software (through video_cb) and runs cycle by cycle: apply_snes_options turns its shortcuts off. */
void sn_retro_set_environment(retro_environment_t);
void sn_retro_set_video_refresh(retro_video_refresh_t);
void sn_retro_set_audio_sample(retro_audio_sample_t);
void sn_retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void sn_retro_set_input_poll(retro_input_poll_t);
void sn_retro_set_input_state(retro_input_state_t);
void sn_retro_init(void);
void sn_retro_deinit(void);
bool sn_retro_load_game(const struct retro_game_info *);
void sn_retro_unload_game(void);
void sn_retro_get_system_av_info(struct retro_system_av_info *);
void sn_retro_set_controller_port_device(unsigned, unsigned);
void sn_retro_run(void);
void sn_retro_reset(void);
size_t sn_retro_serialize_size(void);
bool sn_retro_serialize(void *, size_t);
bool sn_retro_unserialize(const void *, size_t);
void *sn_retro_get_memory_data(unsigned);
size_t sn_retro_get_memory_size(unsigned);
void sn_retro_cheat_reset(void);
void sn_retro_cheat_set(unsigned, bool, const char *);
static const CoreApi BSNES = CORE_API("bsnes", sn_);
#define APP_CORE (&BSNES)
#elif defined(STATION_VB)
/* RedStation: Beetle VB, Mednafen's Virtual Boy emulator (tools/build-beetle-vb.sh), its libretro core renamed
 * vb_retro_*. It draws in software, both eyes side by side in white (apply_vb_options): src/core/stereo.c makes what's
 * shown from them (video_cb). */
void vb_retro_set_environment(retro_environment_t);
void vb_retro_set_video_refresh(retro_video_refresh_t);
void vb_retro_set_audio_sample(retro_audio_sample_t);
void vb_retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void vb_retro_set_input_poll(retro_input_poll_t);
void vb_retro_set_input_state(retro_input_state_t);
void vb_retro_init(void);
void vb_retro_deinit(void);
bool vb_retro_load_game(const struct retro_game_info *);
void vb_retro_unload_game(void);
void vb_retro_get_system_av_info(struct retro_system_av_info *);
void vb_retro_set_controller_port_device(unsigned, unsigned);
void vb_retro_run(void);
void vb_retro_reset(void);
size_t vb_retro_serialize_size(void);
bool vb_retro_serialize(void *, size_t);
bool vb_retro_unserialize(const void *, size_t);
void *vb_retro_get_memory_data(unsigned);
size_t vb_retro_get_memory_size(unsigned);
void vb_retro_cheat_reset(void);
void vb_retro_cheat_set(unsigned, bool, const char *);
static const CoreApi BEETLE_VB = CORE_API("Beetle VB", vb_);
#define APP_CORE (&BEETLE_VB)
#elif defined(STATION_STEREO)
/* StereoStation: three emulators, the game's file choosing (stereo_core_for): Gearsystem, the Master System emulator
 * (tools/build-gearsystem.sh, sm_retro_*: the SegaScope 3-D Glasses, both eyes side by side), Mesen, the NES one
 * (tools/build-mesen.sh, ns_retro_*: the Famicom 3D System, the eye of each frame: cores/mesen/patches), and MAME for
 * the arcade's four stereoscopic games (tools/build-mame.sh, ma_retro_*: the eye of each frame from their glasses'
 * shutters, or Wyvern F-0's two monitors side by side: cores/mame/patches). All draw in software, through video_cb;
 * the eyes are src/core/stereo_rgb.c's. */
void sm_retro_set_environment(retro_environment_t);
void sm_retro_set_video_refresh(retro_video_refresh_t);
void sm_retro_set_audio_sample(retro_audio_sample_t);
void sm_retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void sm_retro_set_input_poll(retro_input_poll_t);
void sm_retro_set_input_state(retro_input_state_t);
void sm_retro_init(void);
void sm_retro_deinit(void);
bool sm_retro_load_game(const struct retro_game_info *);
void sm_retro_unload_game(void);
void sm_retro_get_system_av_info(struct retro_system_av_info *);
void sm_retro_set_controller_port_device(unsigned, unsigned);
void sm_retro_run(void);
void sm_retro_reset(void);
size_t sm_retro_serialize_size(void);
bool sm_retro_serialize(void *, size_t);
bool sm_retro_unserialize(const void *, size_t);
void *sm_retro_get_memory_data(unsigned);
size_t sm_retro_get_memory_size(unsigned);
void sm_retro_cheat_reset(void);
void sm_retro_cheat_set(unsigned, bool, const char *);
static const CoreApi GEARSYSTEM = CORE_API("Gearsystem", sm_);
void ns_retro_set_environment(retro_environment_t);
void ns_retro_set_video_refresh(retro_video_refresh_t);
void ns_retro_set_audio_sample(retro_audio_sample_t);
void ns_retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void ns_retro_set_input_poll(retro_input_poll_t);
void ns_retro_set_input_state(retro_input_state_t);
void ns_retro_init(void);
void ns_retro_deinit(void);
bool ns_retro_load_game(const struct retro_game_info *);
void ns_retro_unload_game(void);
void ns_retro_get_system_av_info(struct retro_system_av_info *);
void ns_retro_set_controller_port_device(unsigned, unsigned);
void ns_retro_run(void);
void ns_retro_reset(void);
size_t ns_retro_serialize_size(void);
bool ns_retro_serialize(void *, size_t);
bool ns_retro_unserialize(const void *, size_t);
void *ns_retro_get_memory_data(unsigned);
size_t ns_retro_get_memory_size(unsigned);
void ns_retro_cheat_reset(void);
void ns_retro_cheat_set(unsigned, bool, const char *);
int ns_retro_glasses_frame_eye(void); /* StereoStation's own: the Famicom 3D System's eye for the last frame (-1 both) */
static const CoreApi MESEN = CORE_API("Mesen", ns_);
void ma_retro_set_environment(retro_environment_t);
void ma_retro_set_video_refresh(retro_video_refresh_t);
void ma_retro_set_audio_sample(retro_audio_sample_t);
void ma_retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void ma_retro_set_input_poll(retro_input_poll_t);
void ma_retro_set_input_state(retro_input_state_t);
void ma_retro_init(void);
void ma_retro_deinit(void);
bool ma_retro_load_game(const struct retro_game_info *);
void ma_retro_unload_game(void);
void ma_retro_get_system_av_info(struct retro_system_av_info *);
void ma_retro_set_controller_port_device(unsigned, unsigned);
void ma_retro_run(void);
void ma_retro_reset(void);
size_t ma_retro_serialize_size(void);
bool ma_retro_serialize(void *, size_t);
bool ma_retro_unserialize(const void *, size_t);
void *ma_retro_get_memory_data(unsigned);
size_t ma_retro_get_memory_size(unsigned);
void ma_retro_cheat_reset(void);
void ma_retro_cheat_set(unsigned, bool, const char *);
int ma_retro_glasses_frame_eye(void); /* StereoStation's own: the shutter glasses' eye for the last frame (-1 both, -2
                                       * both side by side: Wyvern F-0's two monitors) */
static const CoreApi MAME = CORE_API("MAME", ma_);
#define STEREO_MAME (core == &MAME)
#define APP_CORE (&GEARSYSTEM)
#include "stereo_rgb.h"
#include "stereo_titles.h"
static int stereo_format = RETRO_PIXEL_FORMAT_0RGB1555; /* the core's own: the frames reach the rest as XRGB8888 */
/* how far the core asks its frames turned (RETRO_ENVIRONMENT_SET_ROTATION: quarter turns anticlockwise): MAME for a
 * vertical arcade game (Wyvern F-0); turned in stereo_frame, before the eyes */
static unsigned stereo_rotation;
/* an arcade game's zip, by MAME's name for it (the zip as it is, never unpacked: MAME reads its ROMs and their
 * parent's, tceptor.zip for 3-D Thunder Ceptor II, from the zips themselves) */
static bool stereo_arcade(const char *path)
{
    return stereo_arcade_set(path) != NULL; /* (src/core/stereo_titles.h) */
}

/* the core for a game: MAME for the arcade's, Mesen for the NES's and the Famicom Disk System's files, Gearsystem for
 * the rest */
static const CoreApi *stereo_core_for(const char *path)
{
    const char *ext = path_ext(path);
    if (stereo_arcade(path))
        return &MAME;
    return !str_icmp(ext, "nes") || !str_icmp(ext, "fds") || !str_icmp(ext, "unf") || !str_icmp(ext, "unif")
               ? &MESEN
               : &GEARSYSTEM;
}
/* The 3D games that start in 2D, put in 3D as soon as they can be (Settings has no switch: StereoStation is for their
 * 3D). Found by the game's file name, as the shelf shows it; each game's RAM flag found on the PC
 * (tests/stereo_cores_test.c: STEREO_RAM before and after the game's own switch, STEREO_POKE to check it):
 *  - Rad Racer and Highway Star: Select during a race; $E0 ($FF: 3D), only while $33 isn't 0 (a race: 1 as it starts,
 *    2 while driving; 0 for the menus and the course map, which draw garbage with it set)
 *  - 3-D WorldRunner, Tobidase Daisakusen and JJ (Tobidase Daisakusen Part II): Select during play; $2A 1 (the title
 *    and the demo are unaffected)
 *  - Famicom Grand Prix II: 3D Hot Rally: Select during a race; $32 and $33 1. Its status bar (rows 184 on) is drawn
 *    in the right eye's frames only, the left eye's black there: the left eye gets the right's
 *  - Line of Fire: 1 and 2 held as the console starts (its hidden 3D mode)
 *  - Fuuun Shourin Ken: Ankoku no Maou: A held while Start is pressed on its title screen; $C6 1 (from the start: its
 *    intro, title and story screens unaffected)
 *  - Orb-3D: no switch; its glasses' tinted right lens (the Pulfrich effect): the right eye 2 frames behind */
typedef struct
{
    const char *name, *except; /* in the file's name (lower case, '_' as ' '), and not with `except` */
    int addr, value, addr2;    /* the RAM kept at `value` (and addr2 too, if not -1); addr -1: none */
    int if_addr, if_value;     /* only while the RAM at if_addr is if_value, or isn't 0 if if_value is -1 (else 0);
                                * if_addr -1: always */
    int hold_frames;           /* buttons 1 and 2 held this many frames from the start */
    int delay;                 /* Pulfrich: the right eye this many frames behind */
    int shared_from;           /* the rows from here down drawn in the right eye's frames only: the left eye gets them
                                * too (0: none) */
} StereoGame;
static const StereoGame STEREO_GAMES[] = {
    {"rad racer", " ii", 0xE0, 0xFF, -1, 0x33, -1, 0, 0, 0},
    {"highway star", NULL, 0xE0, 0xFF, -1, 0x33, -1, 0, 0, 0},
    {"worldrunner", NULL, 0x2A, 1, -1, -1, 0, 0, 0, 0},
    {"world runner", NULL, 0x2A, 1, -1, -1, 0, 0, 0, 0},
    {"tobidase daisakusen", NULL, 0x2A, 1, -1, -1, 0, 0, 0, 0}, /* (Part II, JJ, too) */
    {"hot rally", NULL, 0x32, 1, 0x33, -1, 0, 0, 0, 184}, /* its status bar, in the right eye's frames only */
    {"line of fire", NULL, -1, 0, -1, -1, 0, 90, 0, 0},
    {"ankoku no maou", NULL, 0xC6, 1, -1, -1, 0, 0, 0, 0},
    {"orb-3d", NULL, -1, 0, -1, -1, 0, 0, 2, 0},
    {"orb 3d", NULL, -1, 0, -1, -1, 0, 0, 2, 0},
};
static const StereoGame *stereo_game; /* the game running's, or NULL */
static bool stereo_sbs;               /* Gearsystem's last frame held both eyes side by side */
static bool stereo_pair;              /* MAME's last frame held both eyes side by side (Wyvern F-0's two monitors) */
static int stereo_frames;             /* frames since it started */

static const StereoGame *stereo_game_for(const char *path)
{
    char lower[256];
    size_t n = 0;
    const char *base = strrchr(path, '/');
    for (const char *p = base ? base + 1 : path; *p && n + 1 < sizeof(lower); ++p)
        lower[n++] = *p == '_' ? ' ' : (char)tolower((unsigned char)*p);
    lower[n] = '\0';
    for (size_t i = 0; i < sizeof(STEREO_GAMES) / sizeof(STEREO_GAMES[0]); ++i)
        if (strstr(lower, STEREO_GAMES[i].name) && !(STEREO_GAMES[i].except && strstr(lower, STEREO_GAMES[i].except)))
            return &STEREO_GAMES[i];
    return NULL;
}

#elif defined(STATION_NAOMI)
/* NaomiStation: Flycast, the Naomi / Naomi 2 / Atomiswave (and Dreamcast) emulator (tools/build-flycast.sh,
 * tools/flycast-ps5.patch), its libretro core renamed fc_retro_*. It draws through Vulkan, as SwanStation does: it asks
 * for a context (SET_HW_RENDER), makes its device through the negotiation interface and hands over a finished image
 * each frame (set_image). */
void fc_retro_set_environment(retro_environment_t);
void fc_retro_set_video_refresh(retro_video_refresh_t);
void fc_retro_set_audio_sample(retro_audio_sample_t);
void fc_retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void fc_retro_set_input_poll(retro_input_poll_t);
void fc_retro_set_input_state(retro_input_state_t);
void fc_retro_init(void);
void fc_retro_deinit(void);
bool fc_retro_load_game(const struct retro_game_info *);
void fc_retro_unload_game(void);
void fc_retro_get_system_av_info(struct retro_system_av_info *);
void fc_retro_set_controller_port_device(unsigned, unsigned);
void fc_retro_run(void);
void fc_retro_reset(void);
size_t fc_retro_serialize_size(void);
bool fc_retro_serialize(void *, size_t);
bool fc_retro_unserialize(const void *, size_t);
void *fc_retro_get_memory_data(unsigned);
size_t fc_retro_get_memory_size(unsigned);
void fc_retro_cheat_reset(void);
void fc_retro_cheat_set(unsigned, bool, const char *);
static const CoreApi FLYCAST = CORE_API("Flycast", fc_);
#define APP_CORE (&FLYCAST)
#elif defined(STATION_XBASED)
/* ChihiroStation: xbased, the Sega Chihiro (and original Xbox) emulator (tools/build-xbased.sh), through
 * ChihiroStation's own libretro core for it (cores/xbased/xbased_libretro.c), renamed xbased_retro_*. It draws through
 * Vulkan on a device it makes through the negotiation interface, from threads of its own (the queue's lock: hw_start),
 * and hands over each finished frame (set_image). */
void xbased_retro_set_environment(retro_environment_t);
void xbased_retro_set_video_refresh(retro_video_refresh_t);
void xbased_retro_set_audio_sample(retro_audio_sample_t);
void xbased_retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void xbased_retro_set_input_poll(retro_input_poll_t);
void xbased_retro_set_input_state(retro_input_state_t);
void xbased_retro_init(void);
void xbased_retro_deinit(void);
bool xbased_retro_load_game(const struct retro_game_info *);
void xbased_retro_unload_game(void);
void xbased_retro_get_system_av_info(struct retro_system_av_info *);
void xbased_retro_set_controller_port_device(unsigned, unsigned);
void xbased_retro_run(void);
void xbased_retro_reset(void);
size_t xbased_retro_serialize_size(void);
bool xbased_retro_serialize(void *, size_t);
bool xbased_retro_unserialize(const void *, size_t);
void *xbased_retro_get_memory_data(unsigned);
size_t xbased_retro_get_memory_size(unsigned);
void xbased_retro_cheat_reset(void);
void xbased_retro_cheat_set(unsigned, bool, const char *);
static const CoreApi XBASED = CORE_API("xbased", xbased_);
#define APP_CORE (&XBASED)
#elif defined(STATION_TEST_CORE)
/* StubStation, and a new system until its emulator is in: the built-in test core (src/core/stub_core.c),
 * stub_retro_*. The emulator takes its place:
 * its libretro core built into an archive with its functions renamed (as tools/build-geargrafx.sh does), declared
 * here the same way (docs/STATION.md). */
void stub_retro_set_environment(retro_environment_t);
void stub_retro_set_video_refresh(retro_video_refresh_t);
void stub_retro_set_audio_sample(retro_audio_sample_t);
void stub_retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void stub_retro_set_input_poll(retro_input_poll_t);
void stub_retro_set_input_state(retro_input_state_t);
void stub_retro_init(void);
void stub_retro_deinit(void);
bool stub_retro_load_game(const struct retro_game_info *);
void stub_retro_unload_game(void);
void stub_retro_get_system_av_info(struct retro_system_av_info *);
void stub_retro_set_controller_port_device(unsigned, unsigned);
void stub_retro_run(void);
void stub_retro_reset(void);
size_t stub_retro_serialize_size(void);
bool stub_retro_serialize(void *, size_t);
bool stub_retro_unserialize(const void *, size_t);
void *stub_retro_get_memory_data(unsigned);
size_t stub_retro_get_memory_size(unsigned);
void stub_retro_cheat_reset(void);
void stub_retro_cheat_set(unsigned, bool, const char *);
static const CoreApi STUB = CORE_API("Stub", stub_);
#define APP_CORE (&STUB)
#else
#define APP_CORE (&SWANSTATION)
#endif

static const CoreApi *core = APP_CORE;
static bool load_game_drawing(const struct retro_game_info *info); /* (below host_load) */
#if defined(STATION_STEREO)
/* before each frame: the game's 3D kept on */
static void stereo_game_frame(void)
{
    const StereoGame *g = stereo_game;
    if (stereo_frames < 1000000)
        ++stereo_frames;
    if (!g || g->addr < 0)
        return;
    uint8_t *ram = core->get_memory_data(RETRO_MEMORY_SYSTEM_RAM);
    const size_t size = core->get_memory_size(RETRO_MEMORY_SYSTEM_RAM);
    if (!ram || (size_t)g->addr >= size || (g->addr2 >= 0 && (size_t)g->addr2 >= size) ||
        (g->if_addr >= 0 && (size_t)g->if_addr >= size))
        return;
    const bool off = g->if_addr >= 0 && (g->if_value < 0 ? !ram[g->if_addr] : ram[g->if_addr] != g->if_value);
    const uint8_t v = off ? 0 : (uint8_t)g->value;
    ram[g->addr] = v;
    if (g->addr2 >= 0)
        ram[g->addr2] = v;
}
#endif

/* a frame of the game (StereoStation: its 3D kept on first) */
static void run_core(void)
{
#if defined(STATION_STEREO)
    stereo_game_frame();
#endif
    core->run();
}

typedef struct
{
    char key[64];
    char value[160]; /* a BIOS file's name, "<zip>/<file>" (YmirStation's ymir_bios_*) */
} Option;

static Option options[MAX_OPTIONS];
static int option_count;
static bool options_dirty;

static const Paths *host_paths;
/* The game being loaded, for the HD texture pack check. */
static char loading_path[SwanStationPS5_PATH_MAX];
#if defined(STATION_NAOMI)
static bool naomi_turntables; /* Crackin' DJ: its two turntables on the two sticks (RETRO_DEVICE_MOUSE) */
#endif
static bool sbi_missing; /* the core refused the disc: a libcrypt game with no SBI file */
extern const Paths *app_paths(void);
static PadState pad_state[SwanStationPS5_MAX_PADS];
#if defined(STATION_VB)
static int vb_right_dpad; /* Settings > Controls > Right D-pad: 0 the right stick, 1 the face buttons */
static int vb_ab;         /* with the face buttons as the right D-pad, where A, B, L and R go (input_state_cb) */
#endif
#if defined(STATION_PCE)
static bool pce_six_button; /* Settings > Controls > Six-button pad */
static bool pce_turbo;      /* Turbo buttons (the two-button pad's) */
static bool pce_tap;        /* the Turbo Tap is plugged in: Settings says so, or a second controller is connected */
static int pce_turbo_rate = 15; /* their presses a second */
static unsigned turbo_frame; /* counts the frames run, for the turbo's beat */
#endif
static enum retro_pixel_format pixel_format = RETRO_PIXEL_FORMAT_0RGB1555;
static struct retro_system_av_info av_info;
static struct retro_disk_control_ext_callback disk;
static bool disk_available;
static bool loaded;
static volatile bool core_stopped; /* the core stopped the game on an error it can't go on from (host_core_stopped) */
#if defined(STATION_EMU_THREAD)
/* The emulation thread (host_run_frame): while it runs a frame, the core's callbacks land here instead */
static bool emu_threaded;                         /* frames run on the emulation thread */
static PadState emu_pads[SwanStationPS5_MAX_PADS]; /* the buttons for the frame it runs */
static uint8_t *emu_back, *emu_front;             /* its last picture, and the one on screen */
static size_t emu_back_cap, emu_front_cap;
static unsigned emu_back_w, emu_back_h;
static size_t emu_back_pitch;
static bool emu_back_new;
static int16_t emu_audio[2 * 8192]; /* its sound, given to the audio output when the frame is shown */
static size_t emu_audio_frames;
static int emu_mode;                /* 0 Automatic, 1 On, 2 Off */
static uint64_t emu_measure_us;     /* Automatic: the core's time over a stretch of frames */
static int emu_measured, emu_skip;
static uint64_t emu_thread_us;      /* the thread's frames, for the log */
static int emu_thread_frames;
#endif
static size_t state_size; /* host_state_size(), measured once per game */
static unsigned game_fixes; /* GDB_* fixes for the next game (gamedb.h) */
static GameInfo game_info;  /* the database's values for it (GDT_* in .set), empty when there are none */
static int session_renderer; /* Settings > Graphics > Renderer as the game was loaded: it cannot change while playing */
static int lid_open_frames;   /* frames left before the lid closes after a disc change */
static bool speculative;      /* run-ahead's look-ahead frames: run, drawn, not heard or felt */

static char patches_dir[SwanStationPS5_PATH_MAX];
static bool multitap;
static bool osd_wanted; /* Settings > Display OSD Messages: show the core's messages as notices */


static struct retro_memory_descriptor memory_descriptors[32];
static struct retro_memory_map memory_map;

static const void *frame_data;
static unsigned frame_w, frame_h;
static size_t frame_pitch;
static bool frame_fresh;
static uint32_t frames_new, frames_repeated; /* the core's frames: the game's own, and the ones that repeat the last */

/* ---------------------------------------------------------------- options */

static Option *find_option(const char *key)
{
    for (int i = 0; i < option_count; ++i)
        if (strcmp(options[i].key, key) == 0)
            return &options[i];
    return NULL;
}

static void set_option(const char *key, const char *value)
{
    Option *opt = find_option(key);
    if (!opt)
    {
        if (option_count >= MAX_OPTIONS)
            return;
        opt = &options[option_count++];
        str_copy(opt->key, sizeof(opt->key), key);
    }
    if (strcmp(opt->value, value) != 0)
    {
        str_copy(opt->value, sizeof(opt->value), value);
        options_dirty = true;
    }
}

/* Legacy variables look like "Description; default|other|...". */
static void register_variables(const struct retro_variable *vars)
{
    for (; vars && vars->key; ++vars)
    {
        if (find_option(vars->key))
            continue; /* keep SwanStationPS5's override */
        const char *semi = strchr(vars->value, ';');
        const char *start = semi ? semi + 1 : vars->value;
        while (*start == ' ')
            ++start;
        char value[64];
        size_t n = strcspn(start, "|");
        if (n >= sizeof(value))
            n = sizeof(value) - 1;
        memcpy(value, start, n);
        value[n] = '\0';
        set_option(vars->key, value);
    }
}

#if defined(SwanStationPS5_VULKAN) || defined(SwanStationPS5_DESKTOP)
/* SwanStation (DuckStation): the Vulkan renderer, the recompiler with LUT
 * fastmem (MMap does not survive a title's sandbox). */
static const char *region_override;

void host_set_region_override(const char *region)
{
    region_override = region;
}

static void set_option_int(const char *key, int value)
{
    char text[16];
    snprintf(text, sizeof(text), "%d", value);
    set_option(key, text);
}

/* What the game database knows the game needs, over the player's own settings: what it breaks with is turned off
 * (the rest is in apply_swanstation_options) and what it requires is turned on, with its screen and DMA timings. */
static void apply_game_fixes(void)
{
    if (!game_fixes && !game_info.set)
        return;
    if (game_fixes & GDB_NO_WIDESCREEN)
        set_option("swanstation_GPU_WidescreenHack", "false");
    if (game_fixes & GDB_PGXP_CPU)
        set_option("swanstation_GPU_PGXPCPU", "true");
    if (game_fixes & GDB_NO_TEXTURE_FILTER)
        set_option("swanstation_GPU_TextureFilter", "Nearest");
    if (game_fixes & GDB_NO_SPRITE_FILTER)
        set_option("swanstation_GPU_SpriteTextureFilter", "Nearest");
    if (game_fixes & GDB_ICACHE)
        set_option("swanstation_CPU_RecompilerICache", "true");
    if (game_fixes & GDB_PGXP_VCACHE)
        set_option("swanstation_GPU_PGXPVertexCache", "true");
    if (game_fixes & GDB_NO_PGXP_CULL)
        set_option("swanstation_GPU_PGXPCulling", "false");
    if (game_fixes & GDB_NO_TRUE_COLOR)
        set_option("swanstation_GPU_TrueColor", "false");
    if (game_fixes & GDB_SW_READBACKS)
        set_option("swanstation_GPU_UseSoftwareRendererForReadbacks", "true");
    if (game_fixes & GDB_ROUND_TEXCOORDS)
        set_option("swanstation_GPU_ForceRoundTextureCoordinates", "true");
    if (game_fixes & GDB_NO_PGXP_2D)
        set_option("swanstation_GPU_PGXPDisableOn2DPolygons", "true");
    if (game_fixes & GDB_NO_PGXP_COLOR)
        set_option("swanstation_GPU_PGXPColorCorrection", "false");
    if (game_fixes & GDB_FULL_TRUE_COLOR)
        set_option("swanstation_GPU_TrueColorFull", "true");
    if (game_fixes & GDB_NORM_DEPTH)
        set_option("swanstation_GPU_PGXPNormalizeDepth", "true");
    if (game_fixes & GDB_NO_SEEK_SPEEDUP)
        set_option("swanstation_CDROM_SeekSpeedup", "1");
    const GameInfo *g = &game_info;
    if (g->set & GDT_ACTIVE_START)
        set_option_int("swanstation_Display_ActiveStartOffset", g->active_start);
    if (g->set & GDT_ACTIVE_END)
        set_option_int("swanstation_Display_ActiveEndOffset", g->active_end);
    if (g->set & GDT_LINE_START)
        set_option_int("swanstation_Display_LineStartOffset", g->line_start);
    if (g->set & GDT_DMA_SLICE)
        set_option_int("swanstation_DMA_MaxSliceTicks", g->dma_slice);
    if (g->set & GDT_DMA_HALT)
        set_option_int("swanstation_DMA_HaltTicks", g->dma_halt);
    if (g->set & GDT_PGXP_TOLERANCE)
    {
        char text[16];
        snprintf(text, sizeof(text), "%.2f", g->pgxp_tolerance);
        set_option("swanstation_GPU_PGXPTolerance", text);
    }
    if (g->set & GDT_DEPTH_THRESHOLD)
    {
        char text[16];
        snprintf(text, sizeof(text), "%.0f", g->pgxp_depth_threshold);
        set_option("swanstation_GPU_PGXPDepthClearThreshold", text);
    }
    if (g->set & GDT_NORM_DEPTH)
    {
        const Option *depth = find_option("swanstation_GPU_PGXPDepthBuffer");
        if (g->norm_depth == 1 || (depth && !strcmp(depth->value, "true")))
            set_option("swanstation_GPU_PGXPNormalizeDepth", "true");
    }
    if (g->set & GDT_LINE_MODE)
        set_option("swanstation_GPU_LineDetectMode",
                   g->line_mode == 3 ? "AggressiveTriangles" : g->line_mode == 2 ? "BasicTriangles" : "Quads");
    if (g->set & GDT_CROP_MODE)
        set_option("swanstation_Display_CropMode", g->crop_mode == 2 ? "Borders" : g->crop_mode == 1 ? "Overscan" : "None");
    if (g->set & GDT_PGXP_PROJ)
        set_option("swanstation_GPU_PGXPPreserveProjFP", g->pgxp_proj ? "true" : "false");
    if (g->set & GDT_FILTER_UPLOADS)
    {
        set_option("swanstation_GPU_FilterFramebufferUploads", "true");
        set_option_int("swanstation_GPU_FilterFramebufferUploadsMinimumWidth", g->filter_uploads_w);
        set_option_int("swanstation_GPU_FilterFramebufferUploadsMinimumHeight", g->filter_uploads_h);
    }
}

/* The core's "GPU_Renderer": Vulkan unless the player chose Software, or (PC) there is no Vulkan screen to show it. */
static const char *renderer_option(void)
{
    if (session_renderer == 1)
        return "Software";
#if defined(SwanStationPS5_VULKAN)
#if defined(SwanStationPS5_DESKTOP)
    if (!vkp_describe()[0])
        return "Software";
#endif
    return "Vulkan";
#else
    return "Software";
#endif
}

static void apply_swanstation_options(const Settings *s)
{
    bool stretch = false;
    static const char *const regions[] = {"Auto", "NTSC-J", "NTSC-U", "PAL"};
    int level = s->internal_res >= 1 && s->internal_res <= 16 ? s->internal_res : 1;
    if (game_fixes & GDB_NO_UPSCALING)
        level = 1;
    char scale[8], cd_speed[8];
    bool crop_borders = false;
    snprintf(scale, sizeof(scale), "%d", level);
    int cd = s->cd_speed >= 1 && s->cd_speed <= 10 && !(game_fixes & GDB_NO_CD_SPEEDUP) ? s->cd_speed : 1;
    snprintf(cd_speed, sizeof(cd_speed), "%d", cd);
    bool pgxp = s->pgxp && !(game_fixes & GDB_NO_PGXP);
    set_option("swanstation_GPU_Renderer", renderer_option());
    set_option("swanstation_GPU_ResolutionScale", scale);
    set_option("swanstation_Console_Region", region_override ? region_override : regions[s->region % REGION_COUNT]);
    set_option("swanstation_GPU_TrueColor", s->true_colour ? "true" : "false");
    set_option("swanstation_GPU_PGXPEnable", pgxp ? "true" : "false");
    set_option("swanstation_BIOS_PatchFastBoot", s->boot_intro ? "false" : "true");
    set_option("swanstation_CDROM_ReadSpeedup", cd_speed);
    /* every other SwanStation option comes from Settings > (Display, Graphics, Controls, System) */
    for (int i = 0; i < SS_OPT_COUNT; ++i)
    {
        int v = s->ss_opt[i];
        const char *value = ss_opt_value(i, v);
        if (!strcmp(SS_OPTS[i].key, "swanstation_Display_ShowOSDMessages"))
        {
            /* the core always says its messages (the light bar follows the analog mode by them); whether they are
             * shown is decided here */
            osd_wanted = !strcmp(value, "true");
            value = "true";
        }
        if (!strcmp(SS_OPTS[i].key, "swanstation_Display_AspectRatio"))
        {
            stretch = !strcmp(value, "Stretch");
            if (stretch)
                value = "Custom";
        }
        set_option(SS_OPTS[i].key, value);
        if (!strcmp(SS_OPTS[i].key, "swanstation_Display_CropMode"))
            crop_borders = !strcmp(value, "Borders");
    }
    if (stretch)
    {
        set_option_int("swanstation_Display_CustomAspectRatioNumerator", plat_width());
        set_option_int("swanstation_Display_CustomAspectRatioDenominator", plat_height());
    }
    set_option("swanstation_CPU_FastmemMode", "LUT");
    apply_game_fixes();
    if (!s->game_fixes)
        set_option("swanstation_Main_ApplyGameSettings", "false");
    if ((game_fixes & GDB_NO_BORDERS_CROP) && crop_borders && !(game_info.set & GDT_CROP_MODE))
        set_option("swanstation_Display_CropMode", "Overscan");
    if (s->manual_crop)
        set_option("swanstation_Display_CropMode", "None");
    /* controls: Settings > Controls decides these, not the core's own rows */
    set_option("swanstation_ControllerPorts_MultitapMode",
               s->multitap && !(game_fixes & GDB_NO_MULTITAP) ? "Port1Only" : "Disabled");
    set_option("swanstation_Controller_EnableRumble", "true"); /* Vibration off mutes it in rumble_cb */
    const char *stick_dpad = s->analog && s->stick_dpad == STICK_DPAD_AUTO ? "true" : "false";
    for (int port = 1; port <= 4; ++port)
    {
        char key[56];
        snprintf(key, sizeof(key), "swanstation_Controller%d_AnalogDPadInDigitalMode", port);
        set_option(key, stick_dpad);
        snprintf(key, sizeof(key), "swanstation_Controller%d_AA", port);
        set_option(key, s->analog && (game_fixes & GDB_ANALOG) ? "true" : "false");
    }
}
#endif

#if defined(SwanStationPS5_CORE_YMIR)
/* YmirStation: Settings' Saturn rows as the ymir_* options cores/ymir/ymir_libretro.cpp reads (its table of them is
 * kYmirOptions, with the same values) */
static void apply_ymir_options(const Settings *s)
{
    static const char *const regions[] = {"auto", "north_america", "japan", "europe", "asia"};
    static const char *const speeds[] = {"2", "4", "8", "16"};
    static const char *const carts[] = {"auto", "none", "dram8", "dram32"};
    set_option("ymir_region", regions[(unsigned)s->saturn_region % 5]);
    set_option("ymir_cd_speed", speeds[(unsigned)s->saturn_cd_speed % 4]);
    set_option("ymir_cartridge", carts[(unsigned)s->saturn_cart % 4]);
    set_option("ymir_sh2_cache", s->saturn_sh2_cache ? "on" : "off");
    set_option("ymir_deinterlace", s->saturn_deinterlace == 2 ? "on" : s->saturn_deinterlace == 1 ? "off" : "auto");
    set_option("ymir_transparent_meshes", s->saturn_meshes ? "on" : "off");
    set_option("ymir_audio_interpolation", s->saturn_audio_interp ? "nearest" : "linear");
    set_option("ymir_backup_memory", s->saturn_bup_shared ? "shared" : "per_game");
    set_option("ymir_crosshair", "off"); /* the app draws the crosshair (controls_draw_crosshair) */
    set_option("ymir_bios_japan", s->saturn_bios[0][0] ? s->saturn_bios[0] : "auto");
    set_option("ymir_bios_overseas", s->saturn_bios[1][0] ? s->saturn_bios[1] : "auto");
}

/* The Saturn BIOSes known by their CRC-32, as cores/ymir/ymir_libretro.cpp's kKnownBIOS (MAME's sat_console.cpp), and
 * its Automatic order, for Settings > About's BIOS rows: side 0 Japan, 1 overseas */
static const struct
{
    uint32_t crc;
    bool japan;
    int machine, version;
    const char *name;
} SATURN_KNOWN[] = {
    {0x224B752Cu, true, 0, 1010, "Saturn v1.01 (Japan)"},       {0xB3C63C25u, true, 0, 1003, "Saturn v1.003 (Japan)"},
    {0x2ABA43C2u, true, 0, 1000, "Saturn v1.00 (Japan)"},       {0x4AFCF0FAu, false, 0, 1010, "Saturn v1.01a (overseas)"},
    {0xF90F0089u, false, 0, 1000, "Saturn v1.00a (overseas)"},  {0xE4D61811u, true, 1, 1000, "V-Saturn (Japan)"},
    {0x3408DBF4u, true, 1, 1020, "Hi-Saturn v1.02 (Japan)"},    {0x721E1B60u, true, 1, 1010, "Hi-Saturn v1.01 (Japan)"},
};
#define SATURN_BIOS_SIZE (512u * 1024u)

static uint32_t saturn_crc32(const uint8_t *p, size_t n)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i)
    {
        crc ^= p[i];
        for (int k = 0; k < 8; ++k)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

/* -2 not a 512 KB file, -1 one that is no known dump, else its SATURN_KNOWN index. Remembered by path, size and
 * modification time: the BIOS rows ask every frame, and reading each 512 KB file that often slows Settings down. */
static int saturn_bios_identify(const char *path)
{
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size != SATURN_BIOS_SIZE)
        return -2;
    static struct
    {
        char path[SwanStationPS5_PATH_MAX];
        long long mtime;
        int known;
    } cache[32];
    static int cached, next;
    for (int i = 0; i < cached; ++i)
        if (cache[i].mtime == (long long)st.st_mtime && !strcmp(cache[i].path, path))
            return cache[i].known;
    int known = -1;
    static uint8_t data[SATURN_BIOS_SIZE];
    FILE *f = fopen(path, "rb");
    const bool ok = f && fread(data, 1, SATURN_BIOS_SIZE, f) == SATURN_BIOS_SIZE;
    if (f)
        fclose(f);
    if (!ok)
        return -2;
    const uint32_t crc = saturn_crc32(data, SATURN_BIOS_SIZE);
    for (size_t i = 0; i < sizeof(SATURN_KNOWN) / sizeof(SATURN_KNOWN[0]) && known < 0; ++i)
        if (SATURN_KNOWN[i].crc == crc)
            known = (int)i;
    const int at = cached < 32 ? cached++ : next++ % 32;
    str_copy(cache[at].path, sizeof(cache[at].path), path);
    cache[at].mtime = st.st_mtime;
    cache[at].known = known;
    return known;
}

static int saturn_bios_rank(const char *name, int known, int side)
{
    static const char *const usual[] = {"saturn_bios.bin", "sega_101.bin", "mpr-17933.bin", "boot.bin", "bios.bin"};
    if (known >= 0)
        return (SATURN_KNOWN[known].japan == (side == 0) ? 0 : 20000) + SATURN_KNOWN[known].machine * 10000 -
               SATURN_KNOWN[known].version;
    for (int n = 0; n < 5; ++n)
        if (!strcmp(name, usual[n]))
            return 40000 + n;
    return 40005;
}

int host_saturn_bios_list(const char *dir, int side, char names[][128], int max)
{
    int rank_of[32], count = 0;
    char path[SwanStationPS5_PATH_MAX];
    if (max > 32)
        max = 32;
    BiosWalk w;
    bios_walk_begin(&w, dir);
    while (bios_walk_next(&w))
    {
        const int known = saturn_bios_identify(w.path);
        if (known < -1)
            continue;
        const char *base = strrchr(w.name, '/') ? strrchr(w.name, '/') + 1 : w.name;
        const int rank = saturn_bios_rank(base, known, side);
        /* full (a zip of every BIOS there is): the best `max` kept */
        if (count == max && (rank_of[max - 1] < rank || (rank_of[max - 1] == rank && strcmp(names[max - 1], w.name) <= 0)))
            continue;
        int at = count < max ? count++ : max - 1;
        while (at > 0 && (rank_of[at - 1] > rank || (rank_of[at - 1] == rank && strcmp(names[at - 1], w.name) > 0)))
        {
            memcpy(names[at], names[at - 1], sizeof(names[0]));
            rank_of[at] = rank_of[at - 1];
            --at;
        }
        str_copy(names[at], sizeof(names[at]), w.name);
        rank_of[at] = rank;
    }
    (void)path;
    return count;
}

void host_saturn_bios_identity(const char *dir, const char *name, char *out, size_t size)
{
    char path[SwanStationPS5_PATH_MAX];
    host_bios_path(dir, name, path, sizeof(path));
    const int known = saturn_bios_identify(path);
    snprintf(out, size, "%s", known >= 0 ? SATURN_KNOWN[known].name : "");
}
#elif defined(STATION_PCE)
/* TurboStation: the System Card a CD game starts from. Any dump in the BIOS folder counts, whatever its name, known by
 * its CRC-32 (the System Cards of Geargrafx's game_db.h): the newest there is (Automatic; the American card first for
 * an American game), or the one Settings > System > System Card asks for. It is copied, as syscard3.pce, to a folder of
 * its own that Geargrafx is given as its system folder, with a Games Express card (gexpress.pce) when there is one:
 * Geargrafx itself knows the games that need that, the Arcade Card and the Super CD-ROM². */
static const struct
{
    uint32_t crc;
    int version; /* 30, 21, 20 or 10 */
    bool usa;
    const char *name;
} SYSCARDS[] = {
    {0x6D9A73EF, 30, false, "Super CD-ROM System 3.0 (Japan)"},
    {0x0ECEA1F3, 30, false, "Super CD-ROM System 3.0 (Japan, NuFont)"},
    {0x2B5B75FE, 30, true, "TurboGrafx-CD Super System Card 3.0 (USA)"},
    {0x283B74E0, 21, false, "CD-ROM System 2.1 (Japan)"},
    {0x52520BC6, 20, false, "CD-ROM System 2.0 (Japan)"},
    {0xFF2A5EC3, 20, true, "TurboGrafx-CD System Card 2.0 (USA)"},
    {0x3F9F95A4, 10, false, "CD-ROM System 1.0 (Japan)"},
};
static const uint32_t GAMES_EXPRESS[] = {0x51A12D90, 0x16AAF05A};
#define SYSCARD_SIZE 0x40000
#define GEXPRESS_SIZE 0x8000
static char pce_system_dir[SwanStationPS5_PATH_MAX]; /* where the chosen cards are, for Geargrafx */

static uint32_t crc32_of(const uint8_t *p, size_t n)
{
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < n; ++i)
    {
        crc ^= p[i];
        for (int k = 0; k < 8; ++k)
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

/* `path`'s contents if it is `size` bytes (or that and a 512-byte copier header, left out) */
static bool read_card(const char *path, uint8_t *out, size_t size)
{
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode) || ((size_t)st.st_size != size && (size_t)st.st_size != size + 512))
        return false;
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    if ((size_t)st.st_size == size + 512)
        fseek(f, 512, SEEK_SET);
    const bool ok = fread(out, 1, size, f) == size;
    fclose(f);
    return ok;
}

static bool write_card(const char *path, const uint8_t *data, size_t size)
{
    FILE *f = fopen(path, "wb");
    bool ok = f && fwrite(data, 1, size, f) == size;
    if (f)
        ok = fclose(f) == 0 && ok;
    return ok;
}

/* About's BIOS row: the newest System Card the BIOS folder (or a zip in it) has, by name and file; false for none */
bool host_pce_syscard_found(const char *dir, char *out, size_t size)
{
    static uint8_t data[SYSCARD_SIZE];
    int best = -1;
    char file[128] = "";
    BiosWalk w;
    bios_walk_begin(&w, dir);
    while (bios_walk_next(&w))
    {
        if (!read_card(w.path, data, SYSCARD_SIZE))
            continue;
        const uint32_t crc = crc32_of(data, SYSCARD_SIZE);
        for (int i = 0; i < (int)(sizeof(SYSCARDS) / sizeof(SYSCARDS[0])); ++i)
            if (SYSCARDS[i].crc == crc && (best < 0 || SYSCARDS[i].version > SYSCARDS[best].version))
            {
                best = i;
                str_copy(file, sizeof(file), w.name);
            }
    }
    if (best >= 0)
        snprintf(out, size, "%s (%s)", SYSCARDS[best].name, file);
    return best >= 0;
}

/* Settings' System Card (0 Automatic, 1 System Card 3, 2 System Card 2, 3 System Card 1) for the CD game at `game_path`:
 * false, with `error` saying what to put in the BIOS folder, when there's none to give it */
static bool pce_prepare_bios(const char *game_path, int choice, char *error, size_t error_size)
{
    static uint8_t data[SYSCARD_SIZE], best_data[SYSCARD_SIZE], express[GEXPRESS_SIZE];
    const bool usa_game = strstr(game_path, "(USA") != NULL;
    const int wanted = choice == 1 ? 30 : choice == 2 ? 20 : choice == 3 ? 10 : 0;
    int best = -1, best_score = -1;
    bool have_express = false;
    char path[SwanStationPS5_PATH_MAX];
    BiosWalk w;
    bios_walk_begin(&w, host_paths->bios);
    while (bios_walk_next(&w))
    {
        str_copy(path, sizeof(path), w.path);
        if (!have_express && read_card(path, express, GEXPRESS_SIZE))
        {
            const uint32_t crc = crc32_of(express, GEXPRESS_SIZE);
            have_express = crc == GAMES_EXPRESS[0] || crc == GAMES_EXPRESS[1];
            continue;
        }
        if (!read_card(path, data, SYSCARD_SIZE))
            continue;
        const uint32_t crc = crc32_of(data, SYSCARD_SIZE);
        for (int i = 0; i < (int)(sizeof(SYSCARDS) / sizeof(SYSCARDS[0])); ++i)
        {
            if (SYSCARDS[i].crc != crc || (wanted && SYSCARDS[i].version / 10 != wanted / 10))
                continue;
            const int score = SYSCARDS[i].version * 2 + (SYSCARDS[i].usa == usa_game);
            if (score > best_score)
            {
                best = i;
                best_score = score;
                memcpy(best_data, data, SYSCARD_SIZE);
            }
        }
    }
    path_join(pce_system_dir, sizeof(pce_system_dir), host_paths->cache, "pce-system");
    make_dirs(pce_system_dir);
    path_join(path, sizeof(path), pce_system_dir, "gexpress.pce");
    if (!have_express || !write_card(path, express, GEXPRESS_SIZE))
        remove(path);
    path_join(path, sizeof(path), pce_system_dir, "syscard3.pce");
    if (best < 0)
    {
        remove(path);
        if (wanted)
            snprintf(error, error_size, tr("This needs System Card %d (Settings > System > System Card): put a dump of "
                                           "your own in %s"), wanted / 10, host_paths->bios);
        else
            snprintf(error, error_size, tr("CD games need a System Card: put a dump of your own (syscard3.pce, any "
                                           "name) in %s"), host_paths->bios);
        SwanStationPS5_log("host: no System Card in %s for %s", host_paths->bios, game_path);
        return false;
    }
    if (!write_card(path, best_data, SYSCARD_SIZE))
    {
        snprintf(error, error_size, "%s", tr("The System Card couldn't be prepared"));
        return false;
    }
    SwanStationPS5_log("host: System Card: %s%s", SYSCARDS[best].name, have_express ? ", and the Games Express card" : "");
    return true;
}

/* TurboStation: Settings' PC Engine rows as Geargrafx's options (platforms/libretro/libretro_core_options.h) */
static void apply_pce_options(const Settings *s)
{
    static const char *const consoles[] = {"Auto", "PC Engine (JAP)", "SuperGrafx (JAP)", "TurboGrafx-16 (USA)"};
    static const char *const cdroms[] = {"Auto", "Standard", "Super CD-ROM", "Arcade CD-ROM"};
    static const char *const cards[] = {"System Card 3", "System Card 2", "System Card 1"};
    set_option("geargrafx_console_type", consoles[(unsigned)s->pce_console % 4]);
    set_option("geargrafx_cdrom_type", cdroms[(unsigned)s->pce_cdrom % 4]);
    (void)cards;
    set_option("geargrafx_cdrom_bios", "System Card 3"); /* the card pce_prepare_bios chose, under that name */
    set_option("geargrafx_no_sprite_limit", s->pce_sprite_limit ? "Enabled" : "Disabled");
    /* the PC Engine has one controller port: a second player needs the Turbo Tap. It goes in with a second controller
     * (or always, with Settings > Controls > Turbo Tap on); one player reads the tap's first pad as the bare port */
    pce_tap = s->multitap || plat_pad_name(1) != NULL;
    set_option("geargrafx_turbotap", pce_tap ? "Enabled" : "Disabled");
    set_option("geargrafx_aspect_ratio", "4:3 DAR"); /* as on a TV, whatever the game's width */
    set_option("geargrafx_backup_ram", "Enabled");
    set_option("geargrafx_cdrom_preload", "Disabled"); /* the disc is read as it plays, NFS shares included */
    set_option("geargrafx_up_down_allowed", "Disabled");
}
#elif defined(STATION_MD)
/* MegaStation: the Sega CD's BIOS. Any dump in the BIOS folder counts, whatever its name: a 128 KB ROM with the Mega
 * Drive's header ("SEGA" at $100), its region read from the header's region field ($1F0: J, U or E). Each region's is
 * copied to a folder of its own as bios_CD_J.bin, bios_CD_U.bin or bios_CD_E.bin, the names BlastEm looks for in its
 * system folder, and BlastEm takes the one for the disc's region. Mega Drive cartridges need none.
 * The 32X's three are found the same way (host_md_32x_scan) and copied as 32X_G_BIOS.bin, 32X_M_BIOS.bin and
 * 32X_S_BIOS.bin. */
#define MD_BIOS_SIZE 0x20000
static char md_system_dir[SwanStationPS5_PATH_MAX]; /* where the BIOSes are, under BlastEm's names */
static char md_core_message[256];                    /* BlastEm's last message while loading: why it refused a game */
static uint8_t md_bios_data[3][MD_BIOS_SIZE];        /* each region's BIOS, as host_md_bios_scan found it */
static const char *const MD_REGIONS[3] = {"Japan", "USA", "Europe"};

static uint32_t md_crc32(const uint8_t *p, size_t n)
{
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < n; ++i)
    {
        crc ^= p[i];
        for (int k = 0; k < 8; ++k)
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

/* the region of the Sega CD BIOS at `path` (0 Japan, 1 USA, 2 Europe), its contents in `out`; -1 if it isn't one */
/* The Sega CD BIOSes known by their CRC-32: MAME's lists (src/mame/sega/mdconsole.cpp: segacd, megacd, megacdj, megacda,
 * segacd2, megacd2, megacd2j, aiwamcd, laseract(j), xeye, wmega(m2), cdx, multmega). Those MAME keeps byte-swapped
 * (ROM_GROUPWORD | ROM_REVERSE) have the CRC of the swapped image (swapped = true); the dumps people have are in the
 * 68000's order, as BlastEm wants them. machine 0 a Sega CD / Mega-CD, 1 another machine that played its discs.
 * region 0 Japan, 1 USA, 2 Europe; -1 the Asian Mega-CD (a PAL machine for Southeast Asia: its header says Japan). */
static const struct
{
    uint32_t crc;
    bool swapped;
    int8_t region, machine;
    int16_t version; /* for Automatic: the newest first; a letter after the number counts a little (2.00W after 2.00) */
    const char *name;
} MD_BIOS_KNOWN[] = {
    {0xC6D10268u, false, 1, 0, 110, "Sega CD Model 1 v1.10"},
    {0x8AF65F58u, false, 1, 0, 200, "Sega CD Model 2 v2.00"},
    {0x9F6F6276u, false, 1, 0, 201, "Sega CD Model 2 v2.00W"},
    {0x2E49D72Cu, false, 1, 0, 211, "Sega CD Model 2 v2.11X"},
    {0x529AC15Au, false, 2, 0, 100, "Mega-CD Model 1 v1.00"},
    {0xCB76F114u, true, 2, 0, 200, "Mega-CD 2 v2.00"},
    {0x53F1757Cu, true, 2, 0, 201, "Mega-CD 2 v2.00W"},
    {0x391A80D2u, true, 2, 0, 211, "Mega-CD 2 v2.11X"},
    {0x3773D5AAu, true, 0, 0, 100, "Mega-CD v1.00S"},
    {0x69ED6CCDu, true, 0, 0, 104, "Mega-CD v1.00G"}, /* MAME: the one revision whose CD menu cursor works */
    {0x03134289u, true, 0, 0, 101, "Mega-CD v1.00L"},
    {0xDFA95EE9u, true, 0, 0, 102, "Mega-CD v1.00O"},
    {0x9D2DA8F2u, false, 0, 0, 103, "Mega-CD v1.00P"},
    {0x41AF44C4u, false, 0, 0, 100, "Mega-CD v1.00C"},
    {0x4BE18FF6u, false, 0, 0, 111, "Mega-CD v1.11"},
    {0x1E4344E6u, true, 0, 0, 200, "Mega-CD 2 v2.00C"},
    {0x550F30BBu, false, -1, 0, 100, "Mega-CD v1.00 (Asia)"},
    {0x8052C7A0u, false, 0, 1, 211, "Aiwa CSD-GM1 v2.11"},
    {0x50CD3D23u, false, 1, 1, 104, "LaserActive v1.04"},
    {0x3B10CF41u, false, 1, 1, 102, "LaserActive v1.02"},
    {0x474AAA44u, false, 0, 1, 105, "LaserActive v1.05"},
    {0x00EEDB3Au, false, 0, 1, 102, "LaserActive v1.02"},
    {0x290F8E33u, false, 1, 1, 200, "X'EYE v2.00"},
    {0xD21FE71Du, false, 0, 1, 100, "Wondermega v1.00"},
    {0x2B19972Fu, false, 0, 1, 200, "Wondermega M2 v2.00"},
    {0xD48C44B5u, false, 1, 1, 221, "CDX v2.21X"},
    {0xAACB851Eu, false, 2, 1, 221, "Multi-Mega v2.21X"},
};
#define MD_BIOS_KNOWN_COUNT ((int)(sizeof(MD_BIOS_KNOWN) / sizeof(MD_BIOS_KNOWN[0])))

static void md_swap16(uint8_t *data, size_t size)
{
    for (size_t i = 0; i + 1 < size; i += 2)
    {
        const uint8_t t = data[i];
        data[i] = data[i + 1];
        data[i + 1] = t;
    }
}

/* Which known BIOS a 128 KB image is, or -1; *turned is set when the file holds it byte-swapped (then it's swapped back) */
static int md_bios_identify(uint8_t *data, bool *turned)
{
    *turned = false;
    const uint32_t crc = md_crc32(data, MD_BIOS_SIZE);
    md_swap16(data, MD_BIOS_SIZE);
    const uint32_t crc_swapped = md_crc32(data, MD_BIOS_SIZE);
    md_swap16(data, MD_BIOS_SIZE);
    for (int i = 0; i < MD_BIOS_KNOWN_COUNT; ++i)
    {
        if (MD_BIOS_KNOWN[i].crc == (MD_BIOS_KNOWN[i].swapped ? crc_swapped : crc))
            return i;
        if (MD_BIOS_KNOWN[i].crc == (MD_BIOS_KNOWN[i].swapped ? crc : crc_swapped))
        {
            *turned = true; /* a dump in the other byte order: put it the 68000's way */
            md_swap16(data, MD_BIOS_SIZE);
            return i;
        }
    }
    return -1;
}

/* A Sega CD BIOS: 128 KB. A known one (by its CRC) has its region from the list; any other reads "SEGA" at 0x100 and its
 * header's region at 0x1F0. 0 Japan, 1 USA, 2 Europe, -1 not one (or the Asian Mega-CD: *known says which) */
static int md_bios_region_known(const char *path, uint8_t *out, int *known)
{
    *known = -1;
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size != MD_BIOS_SIZE)
        return -1;
    FILE *f = fopen(path, "rb");
    if (!f)
        return -1;
    const bool ok = fread(out, 1, MD_BIOS_SIZE, f) == MD_BIOS_SIZE;
    fclose(f);
    if (!ok)
        return -1;
    bool turned;
    *known = md_bios_identify(out, &turned);
    if (*known >= 0)
        return MD_BIOS_KNOWN[*known].region >= 0 ? MD_BIOS_KNOWN[*known].region : 0;
    if (memcmp(out + 0x100, "SEGA", 4) != 0)
        return -1;
    for (int i = 0; i < 3; ++i)
        switch (out[0x1F0 + i])
        {
        case 'J': return 0;
        case 'U': return 1;
        case 'E': return 2;
        default: break;
        }
    SwanStationPS5_log("host: %s looks like a Sega CD BIOS, but its region (\"%.3s\") isn't J, U or E", path,
                       (const char *)out + 0x1F0);
    return -1;
}

/* md_bios_region_known without reading the file again: what each file of the BIOS folder is, remembered by its path,
 * size and modification time. The BIOS page asks every frame for each of its rows, and reading and checking each
 * 128 KB file of a full BIOS folder that often all but stalled the page. */
static int md_bios_region_cached(const char *path, int *known)
{
    static struct
    {
        char path[SwanStationPS5_PATH_MAX];
        long long size, mtime;
        int region, known;
    } cache[64];
    static int cached, next;
    static uint8_t data[MD_BIOS_SIZE];
    struct stat st;
    *known = -1;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size != MD_BIOS_SIZE)
        return -1;
    for (int i = 0; i < cached; ++i)
        if (cache[i].size == (long long)st.st_size && cache[i].mtime == (long long)st.st_mtime &&
            !strcmp(cache[i].path, path))
        {
            *known = cache[i].known;
            return cache[i].region;
        }
    const int region = md_bios_region_known(path, data, known);
    const int at = cached < 64 ? cached++ : next++ % 64;
    str_copy(cache[at].path, sizeof(cache[at].path), path);
    cache[at].size = st.st_size;
    cache[at].mtime = st.st_mtime;
    cache[at].region = region;
    cache[at].known = *known;
    return region;
}

static int md_bios_region(const char *path, uint8_t *out)
{
    int known;
    return md_bios_region_known(path, out, &known);
}

/* The 32X's BIOSes: the 68000's vectors (256 bytes), the Master SH-2's (2 KB) and the Slave's (1 KB), known by their
 * CRC-32s or, a dump of another revision, by their sizes (a 2 KB ROM saying "SEGA" is the Mega Drive's TMSS ROM, not the
 * Master's) */
static const struct
{
    uint32_t size, crc;
    const char *file;
} MD_32X[3] = {{0x100, 0x5C12EAE8u, "32X_G_BIOS.bin"}, {0x800, 0xDD9C46B8u, "32X_M_BIOS.bin"},
               {0x400, 0xBFDA1FE5u, "32X_S_BIOS.bin"}};
static uint8_t md_32x_data[3][0x800];

void host_md_32x_scan(const char *dir, char names[3][128])
{
    uint8_t data[0x800];
    char path[SwanStationPS5_PATH_MAX];
    bool exact[3] = {false, false, false};
    for (int i = 0; i < 3; ++i)
        names[i][0] = '\0';
    BiosWalk w;
    bios_walk_begin(&w, dir);
    while (bios_walk_next(&w))
    {
        str_copy(path, sizeof(path), w.path);
        struct stat st;
        if (stat(path, &st) != 0 || !S_ISREG(st.st_mode))
            continue;
        int k = -1;
        for (int i = 0; i < 3; ++i)
            if ((uint32_t)st.st_size == MD_32X[i].size)
                k = i;
        if (k < 0)
            continue;
        FILE *f = fopen(path, "rb");
        const bool ok = f && fread(data, 1, MD_32X[k].size, f) == MD_32X[k].size;
        if (f)
            fclose(f);
        if (!ok)
            continue;
        const bool known = md_crc32(data, MD_32X[k].size) == MD_32X[k].crc;
        if (!known && k == 1)
        {
            bool sega = false; /* the TMSS ROM shows "PRODUCED BY OR UNDER LICENSE FROM SEGA ENTERPRISES" */
            for (uint32_t i = 0; i + 4 <= MD_32X[k].size && !sega; ++i)
                sega = !memcmp(data + i, "SEGA", 4);
            if (sega)
                continue;
        }
        /* a known dump beats one known by its size; between two alike, the first by name */
        if (names[k][0] && (exact[k] > known || (exact[k] == known && strcmp(w.name, names[k]) > 0)))
            continue;
        str_copy(names[k], sizeof(names[k]), w.name);
        exact[k] = known;
        memcpy(md_32x_data[k], data, MD_32X[k].size);
    }
}

/* The BIOS chosen for each region (Settings > System > BIOS: a file of the BIOS folder; "" Automatic) */
static char md_bios_pick[3][128];

void host_md_bios_choose(int region, const char *name)
{
    if (region >= 0 && region < 3)
        str_copy(md_bios_pick[region], sizeof(md_bios_pick[region]), name ? name : "");
}

/* Automatic prefers a plain Sega CD / Mega-CD BIOS to one of the other machines that played its discs (JVC's X'EYE and
 * Wondermega, Pioneer's LaserActive, Aiwa's CSD-GM1, the CDX and Multi-Mega): theirs are dumps of those, with their
 * own menus, and some games know them less well. Known by the file's name; then the first by name. */
static int md_bios_rank(const char *name)
{
    static const char *const others[] = {"x'eye", "xeye", "x-eye", "wondermega", "wonder mega", "laseractive",
                                          "laser active", "pioneer", "aiwa", "csd-gm1", "cdx", "multi-mega",
                                          "multimega", "multi mega", "jvc"};
    char low[128];
    size_t n = 0;
    for (; name[n] && n < sizeof(low) - 1; ++n)
        low[n] = (char)tolower((unsigned char)name[n]);
    low[n] = '\0';
    for (size_t i = 0; i < sizeof(others) / sizeof(others[0]); ++i)
        if (strstr(low, others[i]))
            return 1;
    return 0;
}

/* The BIOS's version from its name ("v2.11x", "v2.00w", "1.00s"): 211, 200, 100; 0 when it has none */
static int md_bios_version(const char *name)
{
    for (const char *p = name; *p; ++p)
        if ((p == name || !isalnum((unsigned char)p[-1]) || p[-1] == 'v' || p[-1] == 'V') && isdigit((unsigned char)p[0]) &&
            p[1] == '.' && isdigit((unsigned char)p[2]) && isdigit((unsigned char)p[3]))
            return (p[0] - '0') * 100 + (p[2] - '0') * 10 + (p[3] - '0');
    return 0;
}

/* A bad or hacked dump, by its name's flags: [b], [b1], [h], [a] (an alternative), [o] */
static bool md_bios_flagged(const char *name)
{
    for (const char *p = strchr(name, '['); p; p = strchr(p + 1, '['))
        if (strchr("bhao", tolower((unsigned char)p[1])) && (p[2] == ']' || isdigit((unsigned char)p[2])))
            return true;
    return false;
}

/* Automatic's order. A BIOS known by its CRC first: a Sega CD / Mega-CD before another machine's, then the newest (a Model
 * 2's 2.11 before its 2.00, before a Model 1's 1.10); the Asian Mega-CD last of the known. Then the unknown ones, by
 * their names: a plain Sega CD before another machine's, a good dump before a [b] [h] [a] [o] one, the newest version. */
static int md_bios_order(const char *a, int ka, const char *b, int kb)
{
    if ((ka >= 0) != (kb >= 0))
        return ka >= 0 ? -1 : 1;
    if (ka >= 0)
    {
        const int aa = MD_BIOS_KNOWN[ka].region < 0, ab = MD_BIOS_KNOWN[kb].region < 0;
        if (aa != ab)
            return aa - ab;
        if (MD_BIOS_KNOWN[ka].machine != MD_BIOS_KNOWN[kb].machine)
            return MD_BIOS_KNOWN[ka].machine - MD_BIOS_KNOWN[kb].machine;
        if (MD_BIOS_KNOWN[ka].version != MD_BIOS_KNOWN[kb].version)
            return MD_BIOS_KNOWN[kb].version - MD_BIOS_KNOWN[ka].version;
        return strcmp(a, b);
    }
    /* by the file's own name, not its zip's */
    const char *na = strrchr(a, '/') ? strrchr(a, '/') + 1 : a, *nb = strrchr(b, '/') ? strrchr(b, '/') + 1 : b;
    const int ra = md_bios_rank(na), rb = md_bios_rank(nb);
    if (ra != rb)
        return ra - rb;
    const int fa = md_bios_flagged(na), fb = md_bios_flagged(nb);
    if (fa != fb)
        return fa - fb;
    const int va = md_bios_version(na), vb = md_bios_version(nb);
    if (va != vb)
        return vb - va;
    return strcmp(a, b);
}

int host_md_bios_list(const char *dir, int region, char names[][128], int max)
{
    int known_of[64];
    char path[SwanStationPS5_PATH_MAX];
    int count = 0;
    if (max > 64)
        max = 64;
    BiosWalk w;
    bios_walk_begin(&w, dir);
    while (bios_walk_next(&w))
    {
        int known;
        if (md_bios_region_cached(w.path, &known) != region)
            continue;
        /* full (a zip of every BIOS there is): the best `max` kept */
        if (count == max && md_bios_order(w.name, known, names[max - 1], known_of[max - 1]) >= 0)
            continue;
        int at = count < max ? count++ : max - 1;
        while (at > 0 && md_bios_order(w.name, known, names[at - 1], known_of[at - 1]) < 0)
        {
            memcpy(names[at], names[at - 1], sizeof(names[0]));
            known_of[at] = known_of[at - 1];
            --at;
        }
        str_copy(names[at], sizeof(names[at]), w.name);
        known_of[at] = known;
    }
    (void)path;
    return count;
}

/* What a file of the BIOS folder is, for the BIOS page and the log: "Sega CD Model 2 v2.11X" (a known dump), or "" */
void host_md_bios_identity(const char *dir, const char *name, char *out, size_t size)
{
    char path[SwanStationPS5_PATH_MAX];
    host_bios_path(dir, name, path, sizeof(path));
    int known;
    out[0] = '\0';
    if (md_bios_region_cached(path, &known) >= 0 && known >= 0)
        snprintf(out, size, "%s", MD_BIOS_KNOWN[known].name);
}

void host_md_bios_scan(const char *dir, char names[3][128])
{
    char found[16][128], path[SwanStationPS5_PATH_MAX];
    for (int r = 0; r < 3; ++r)
    {
        names[r][0] = '\0';
        const int count = host_md_bios_list(dir, r, found, 16);
        int pick = 0;
        for (int i = 0; i < count; ++i)
            if (md_bios_pick[r][0] && !strcmp(found[i], md_bios_pick[r]))
                pick = i;
        for (int k = 0; k < count; ++k) /* the chosen one, or the next that still reads as that region's */
        {
            const int i = (pick + k) % count;
            host_bios_path(dir, found[i], path, sizeof(path));
            if (md_bios_region(path, md_bios_data[r]) == r)
            {
                str_copy(names[r], sizeof(names[r]), found[i]);
                break;
            }
        }
    }
}

/* the BIOS folder's Sega CD BIOSes, under BlastEm's names, for the game at `game_path`: false, with `error` saying what
 * to put in the BIOS folder, for a disc whose region has none */
static bool md_prepare_bios(const char *game_path, char *error, size_t error_size)
{
    static const char *const files[3] = {"bios_CD_J.bin", "bios_CD_U.bin", "bios_CD_E.bin"};
    char names[3][128], path[SwanStationPS5_PATH_MAX];
    host_md_bios_scan(host_paths->bios, names);
    path_join(md_system_dir, sizeof(md_system_dir), host_paths->cache, "md-system");
    make_dirs(md_system_dir);
    int count = 0;
    for (int i = 0; i < 3; ++i)
    {
        path_join(path, sizeof(path), md_system_dir, files[i]);
        if (!names[i][0])
        {
            remove(path);
            continue;
        }
        FILE *f = fopen(path, "wb");
        bool ok = f && fwrite(md_bios_data[i], 1, MD_BIOS_SIZE, f) == MD_BIOS_SIZE;
        if (f)
            ok = fclose(f) == 0 && ok;
        if (!ok)
        {
            snprintf(error, error_size, "%s", tr("The Sega CD BIOS couldn't be prepared"));
            return false;
        }
        ++count;
        char identity[64];
        host_md_bios_identity(host_paths->bios, names[i], identity, sizeof(identity));
        SwanStationPS5_log("host: Sega CD BIOS for %s: %s (%s, CRC32 %08X; %s)", MD_REGIONS[i], names[i],
                           identity[0] ? identity : "not a known dump", (unsigned)md_crc32(md_bios_data[i], MD_BIOS_SIZE),
                           md_bios_pick[i][0] && !strcmp(md_bios_pick[i], names[i]) ? "chosen" : "Automatic");
    }
    /* the 32X's, for 32X games (both SH-2s' are needed: BlastEm refuses a 32X game without them) */
    char names_32x[3][128];
    host_md_32x_scan(host_paths->bios, names_32x);
    for (int i = 0; i < 3; ++i)
    {
        path_join(path, sizeof(path), md_system_dir, MD_32X[i].file);
        if (!names_32x[i][0])
        {
            remove(path);
            continue;
        }
        FILE *f = fopen(path, "wb");
        bool ok = f && fwrite(md_32x_data[i], 1, MD_32X[i].size, f) == MD_32X[i].size;
        if (f)
            ok = fclose(f) == 0 && ok;
        if (!ok)
        {
            snprintf(error, error_size, "%s", tr("The 32X BIOS couldn't be prepared"));
            return false;
        }
        SwanStationPS5_log("host: 32X BIOS %s: %s", MD_32X[i].file, names_32x[i]);
    }
    const int media = library_media_read(game_path); /* its own bytes: this one file only */
    SwanStationPS5_log("host: %s", media == LIBRARY_MD_CART  ? "a Mega Drive cartridge"
                                   : media == LIBRARY_MD_CD  ? "a Sega CD disc"
                                   : media == LIBRARY_MD_32X ? "a 32X cartridge"
                                                             : "a Sega CD 32X disc");
    /* BlastEm reads the system from the header, and a 32X CD disc with a plain Sega CD one ran without the 32X */
    set_option("blastem_system_type", media == LIBRARY_MD_32X_CD ? "32xcd" : "auto");
    if ((media == LIBRARY_MD_32X || media == LIBRARY_MD_32X_CD) && (!names_32x[1][0] || !names_32x[2][0]))
    {
        snprintf(error, error_size,
                 tr("32X games need the 32X's BIOS: put dumps of your own of its Master and Slave SH-2 BIOS (2 KB and "
                    "1 KB, any names; the 68000's 256-byte one too, if you have it) in %s"),
                 host_paths->bios);
        SwanStationPS5_log("host: no 32X SH-2 BIOS in %s for %s", host_paths->bios, game_path);
        return false;
    }
    if (media == LIBRARY_MD_CART || media == LIBRARY_MD_32X)
        return true; /* a cartridge: no Sega CD BIOS */
    if (count == 0)
    {
        snprintf(error, error_size, tr("Sega CD games need a BIOS: put a dump of your own (any name) in %s"),
                 host_paths->bios);
        SwanStationPS5_log("host: no Sega CD BIOS in %s for %s", host_paths->bios, game_path);
        return false;
    }
    /* the disc's regions, from its name as Redump gives them ("(USA)", "(Japan, USA)"): one with none of their BIOSes
     * would stop at the BIOS's region check */
    const char *name = strrchr(game_path, '/');
    name = name ? name + 1 : game_path;
    bool named = false;
    for (int i = 0; i < 3; ++i)
    {
        if (!strstr(name, MD_REGIONS[i]))
            continue;
        named = true;
        if (names[i][0])
            return true;
    }
    if (named)
    {
        const int want = strstr(name, "USA") ? 1 : strstr(name, "Europe") ? 2 : 0;
        snprintf(error, error_size, tr("This game needs a Sega CD BIOS from %s: put a dump of your own (any name) in %s"),
                 tr(MD_REGIONS[want]), host_paths->bios);
        SwanStationPS5_log("host: no %s Sega CD BIOS in %s for %s", MD_REGIONS[want], host_paths->bios, game_path);
        return false;
    }
    return true;
}

static int gun_device; /* (below: host_set_gun) */
static int md_multitap; /* 0 none, 1 Sega's Team Player, 2 EA's 4 Way Play in port 1 (host_set_md_multitap) */

void host_set_md_multitap(int tap)
{
    md_multitap = tap;
}
#if defined(STATION_VR)
static bool segavr; /* the Sega VR headset in port 2 (host_set_segavr) */
static void segavr_set_shift(int pixels); /* Settings > PS VR2 > Eye alignment (Nuclear Rush) */
#endif

/* MegaStation: BlastEm's options (libblastem.c); the rest stay its defaults (the model, the region from the game) */
static void apply_md_options(const Settings *s)
{
    (void)s;
    /* six-button pads (a few early three-button games misread one: a setting for those can follow); a light gun in
     * port 2 instead of the second pad (cores/blastem/patches: the Menacer and the Justifier), aimed by player 1 */
    set_option("blastem_io_1", "gamepad6.1");
    /* players 3 and 4: a multitap in port 1 with all four players' pads (cores/blastem/patches: libretro's ports 1 to 4
     * are its four), for the games made for one. EA's 4 Way Play takes both ports; with Sega's Team Player, port 2's pad
     * would be a fifth player (no PS5 controller for it), or the light gun */
    if (md_multitap == 2)
    {
        set_option("blastem_io_1", "ea_multitap_port_a");
        set_option("blastem_io_2", "ea_multitap_port_b");
        return;
    }
    if (md_multitap == 1)
        set_option("blastem_io_1", "sega_multitap.1");
#if defined(STATION_VR)
    segavr_set_shift(s->stereo_shift);
    /* the Sega VR headset in port 2 instead, for a game made for it played with PS VR2 on (host_set_segavr) */
    if (segavr)
    {
        set_option("blastem_io_2", "segavr");
        return;
    }
#endif
    set_option("blastem_io_2", gun_device == 1 ? "menacer" : gun_device == 2 ? "justifier"
                               : md_multitap == 1 ? "gamepad6.5" : "gamepad6.2");
}
#elif defined(STATION_SNES)
/* CycleStation: bsnes's options (target-libretro/libretro.cpp). Every shortcut off: the cycle-based PPU (no scanline
 * renderer, so no HD Mode 7), the cycle-accurate DSP, the coprocessors in step with the CPU and run from their own
 * firmware (a Cx4 game without it uses the high-level Cx4: tools/bsnes-libretro-firmware.patch), no overclocking, no
 * hotfixes, no run-ahead; the console's power-on state randomised a little, as on hardware. */
static void apply_snes_options(const Settings *s)
{
    static const char *const aspects[] = {"4:3", "8:7", "NTSC", "PAL"};
    static const char *const entropies[] = {"Low", "High", "None"};
    set_option("bsnes_ppu_fast", "OFF");
    set_option("bsnes_ppu_deinterlace", "ON");
    set_option("bsnes_ppu_no_sprite_limit", "OFF");
    set_option("bsnes_ppu_no_vram_blocking", "OFF");
    set_option("bsnes_ppu_show_overscan", s->snes_overscan ? "ON" : "OFF");
    set_option("bsnes_dsp_fast", "OFF");
    set_option("bsnes_dsp_cubic", "OFF");
    set_option("bsnes_dsp_echo_shadow", "OFF");
    set_option("bsnes_coprocessor_delayed_sync", "OFF");
    set_option("bsnes_coprocessor_prefer_hle", s->snes_hle ? "ON" : "OFF"); /* Settings: high-level coprocessors */
    set_option("bsnes_hotfixes", "OFF");
    set_option("bsnes_entropy", entropies[(unsigned)s->snes_entropy % 3]);
    set_option("bsnes_cpu_overclock", "100");
    set_option("bsnes_cpu_fastmath", "OFF");
    set_option("bsnes_cpu_sa1_overclock", "100");
    set_option("bsnes_sa1_overclock", "100");
    set_option("bsnes_cpu_sfx_overclock", "100");
    set_option("bsnes_sfx_overclock", "100");
    set_option("bsnes_run_ahead_frames", "OFF");
    set_option("bsnes_blur_emulation", s->snes_blur ? "ON" : "OFF");
    set_option("bsnes_video_filter", "None");
    set_option("bsnes_aspect_ratio", aspects[(unsigned)s->snes_aspect % 4]);
}
#elif defined(STATION_STEREO)
/* StereoStation: Gearsystem's SegaScope 3-D Glasses always give both eyes, side by side, untouched (the TV's view and
 * the headset are src/core/stereo_rgb.c's); Mesen's own defaults (its Famicom 3D System's eye: cores/mesen/patches) */
static void stereo_refresh(void);
static const char *stereo_log_name(void);
static void apply_stereo_options(const Settings *s)
{
    set_option("gearsystem_glasses", "Side by Side (Full)");
    set_option("gearsystem_glasses_swap", "Disabled");
    set_option("gearsystem_aspect_ratio", "4:3 DAR"); /* each eye's picture as on a TV, whatever the game's width */
    set_option("gearsystem_hide_left_bar", "Auto"); /* the blank column a game keeps at its left (to hide its
                                                    * scrolling) cut off: the picture clean to its edges, in 3D */
    set_option("mesen_fdsautoinsertdisk", "enabled"); /* Disk System games: the side the game asks for, put in for you */
    /* their loading and disk changes at ten times the speed (Mesen runs 10 frames for each one shown meanwhile) */
    set_option("mesen_fdsfastforwardload", s->fds_fast_load ? "enabled" : "disabled");
    /* MAME: the arcade game in the zip, by the zip's name, straight away; nothing of its own on screen, no files of
     * its own read (its .ini and .cfg); its own threads off (the frame is whole when retro_run returns, its eye with it);
     * a vertical game turned by the app (RETRO_ENVIRONMENT_SET_ROTATION) */
    set_option("mame_media_type", "rom");
    set_option("mame_softlists_enable", "disabled");
    set_option("mame_softlists_auto_media", "disabled");
    set_option("mame_boot_to_bios", "disabled");
    set_option("mame_boot_to_osd", "disabled");
    set_option("mame_read_config", "disabled");
    set_option("mame_write_config", "disabled");
    set_option("mame_mame_paths_enable", "disabled");
    set_option("mame_cheats_enable", "disabled");
    set_option("mame_auto_save", "disabled");
    set_option("mame_throttle", "disabled");
    set_option("mame_thread_mode", "disabled");
    set_option("mame_alternate_renderer", "disabled");
    set_option("mame_rotation_mode", "libretro");
    /* the Light Phaser: aimed as a light gun (input_state_cb), and its crosshair drawn by Gearsystem into each eye's
     * picture, so it shows in the headset too (the app's own is drawn over the TV's picture only) */
    static const char *const phaser_colours[] = {"White", "Red", "Green", "Yellow", "Cyan", "Magenta"};
    set_option("gearsystem_lightgun_input", "Light Gun");
    set_option("gearsystem_lightgun_crosshair", s->crosshair > 0 ? "Enabled" : "Disabled");
    set_option("gearsystem_lightgun_shape", s->crosshair == 2 || s->crosshair == 4 ? "Square" : "Cross");
    set_option("gearsystem_lightgun_color", phaser_colours[(unsigned)s->crosshair_colour % 6]);
    if (stereo_rgb_set_shift(s->stereo_shift))
    {
        stereo_refresh(); /* the eyes moved: shown at once, paused too */
        SwanStationPS5_log("3D: eye alignment %+d px (%s)", s->stereo_shift, stereo_log_name());
    }
}
#elif defined(STATION_VB)
/* RedStation: Beetle VB's options (libretro.cpp, check_variables). The accurate CPU (its pipeline timed instruction by
 * instruction), and always both eyes, side by side with no gap, in white: each pixel is just how bright that LED is.
 * The colour, the 3D view and the headset are src/core/stereo.c's, never the core's, so none of them needs a restart
 * or changes how the game runs. Its own OpenGL VR view off (vb_vr): the app shows the eyes itself. */
static void apply_vb_options(const Settings *s);
static void apply_vb_options(const Settings *s)
{
    vb_right_dpad = s->vb_right_dpad;
    vb_ab = s->vb_ab;
    set_option("vb_cpu_emulation", "accurate");
    set_option("vb_3dmode", "side-by-side");
    set_option("vb_sidebyside_separation", "0");
    set_option("vb_color_mode", "black & white");
    set_option("vb_anaglyph_preset", "disabled");
    set_option("vb_vr", "disabled");
    set_option("vb_right_analog_to_digital", "disabled"); /* the right stick is the right D-pad: input_state_cb */
    set_option("vb_opposite_directions", "disabled");
}
#endif


#if defined(STATION_SNES)
/* CycleStation: the coprocessors' firmware, found by its CRC-32 whatever the files are called (libretro-database's
 * System.dat, "Nintendo - Super Nintendo Entertainment System"), as each part alone (dsp1b.program.rom) or a chip's
 * parts in one file (program then data: dsp1b.rom, st018.rom; the order cores/bsnes/patches/0001 reads). Before a game
 * loads they're copied, under the names bsnes asks for, to a folder of the cache that bsnes is pointed at (with any file
 * already named as bsnes wants it, known or not, as before). */
static const struct
{
    const char *chip, *content;
    uint32_t size, crc;
} SNES_FIRMWARE[] = {
    {"cx4", "data", 3072, 0xB6E76A6Au},      {"dsp1", "data", 2048, 0xC8347CBDu},
    {"dsp1", "program", 6144, 0xDB9A4C92u},  {"dsp1b", "data", 2048, 0x37A252C6u},
    {"dsp1b", "program", 6144, 0x66A73998u}, {"dsp2", "data", 2048, 0xB3893C70u},
    {"dsp2", "program", 6144, 0x0C1CF838u},  {"dsp3", "data", 2048, 0x8B41A2BDu},
    {"dsp3", "program", 6144, 0xF29BE51Cu},  {"dsp4", "data", 2048, 0xEFA8B9B2u},
    {"dsp4", "program", 6144, 0x14B77AE3u},  {"st010", "data", 4096, 0x216081B2u},
    {"st010", "program", 49152, 0x691CBB4Fu}, {"st011", "data", 4096, 0x803256A7u},
    {"st011", "program", 49152, 0xA741E9FBu}, {"st018", "data", 32768, 0xB5255459u},
    {"st018", "program", 131072, 0xF73D5E10u},
};
#define SNES_FIRMWARE_COUNT ((int)(sizeof(SNES_FIRMWARE) / sizeof(SNES_FIRMWARE[0])))
static char snes_system_dir[SwanStationPS5_PATH_MAX];

static uint32_t snes_crc32(const uint8_t *p, size_t n)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i)
    {
        crc ^= p[i];
        for (int k = 0; k < 8; ++k)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

/* The known parts a file holds: each part's index in found[part] (the file's name in where[part], its offset in at[]) */
static void snes_firmware_look(const char *dir, const char *name, char where[][128], uint32_t *at, bool *have)
{
    char path[SwanStationPS5_PATH_MAX];
    host_bios_path(dir, name, path, sizeof(path));
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 2048 || st.st_size > 0x28000)
        return;
    static uint8_t data[0x28000];
    FILE *f = fopen(path, "rb");
    const bool ok = f && fread(data, 1, (size_t)st.st_size, f) == (size_t)st.st_size;
    if (f)
        fclose(f);
    if (!ok)
        return;
    for (int i = 0; i < SNES_FIRMWARE_COUNT; ++i)
    {
        if (have[i])
            continue;
        /* alone; or in a whole file: a program part at 0, a data part after its chip's program */
        uint32_t offset = 0;
        if ((uint32_t)st.st_size != SNES_FIRMWARE[i].size)
        {
            if (!strcmp(SNES_FIRMWARE[i].content, "data"))
                for (int p = 0; p < SNES_FIRMWARE_COUNT; ++p)
                    if (!strcmp(SNES_FIRMWARE[p].chip, SNES_FIRMWARE[i].chip) && !strcmp(SNES_FIRMWARE[p].content, "program"))
                        offset = SNES_FIRMWARE[p].size;
            if (offset + SNES_FIRMWARE[i].size != (uint32_t)st.st_size)
                continue;
        }
        if (snes_crc32(data + offset, SNES_FIRMWARE[i].size) == SNES_FIRMWARE[i].crc)
        {
            have[i] = true;
            at[i] = offset;
            str_copy(where[i], sizeof(where[i]), name);
        }
    }
}

/* Every known part the BIOS folder has: have[i], from which file (where[i]) at which offset (at[i]) */
static void snes_firmware_scan(const char *dir, char where[][128], uint32_t *at, bool *have)
{
    memset(have, 0, sizeof(bool) * SNES_FIRMWARE_COUNT);
    BiosWalk w;
    bios_walk_begin(&w, dir);
    while (bios_walk_next(&w))
        snes_firmware_look(dir, w.name, where, at, have);
}

/* Settings > System > Coprocessor firmware: what the folder has for a chip ("dsp1b"): the file(s) its parts are in, or
 * which part is missing; true when the chip's firmware is all there */
bool host_snes_firmware_describe(const char *dir, const char *chip, char *out, size_t size)
{
    /* the folder read again at most every few seconds: each row asks every frame */
    static char where[SNES_FIRMWARE_COUNT][128];
    static uint32_t at[SNES_FIRMWARE_COUNT];
    static bool have[SNES_FIRMWARE_COUNT];
    static uint64_t scanned_at;
    static bool scanned;
    const uint64_t now = plat_ticks_us();
    if (!scanned || now - scanned_at > 5000000u)
    {
        snes_firmware_scan(dir, where, at, have);
        scanned = true;
        scanned_at = now;
    }
    out[0] = '\0';
    bool all = true, any = false;
    for (int i = 0; i < SNES_FIRMWARE_COUNT; ++i)
    {
        if (strcmp(SNES_FIRMWARE[i].chip, chip))
            continue;
        if (!have[i])
        {
            all = false;
            continue;
        }
        any = true;
        if (!strstr(out, where[i]))
        {
            const size_t n = strlen(out);
            snprintf(out + n, size - n, "%s%s", n ? " + " : "", where[i]);
        }
    }
    if (!any)
        out[0] = '\0';
    return any && all;
}

/* Before a game loads: the known parts, and any file already under a name bsnes asks for, in snes_system_dir */
static void snes_prepare_firmware(void)
{
    path_join(snes_system_dir, sizeof(snes_system_dir), host_paths->cache, "snes-firmware");
    make_dirs(snes_system_dir);
    char where[SNES_FIRMWARE_COUNT][128], path[SwanStationPS5_PATH_MAX];
    uint32_t at[SNES_FIRMWARE_COUNT];
    bool have[SNES_FIRMWARE_COUNT];
    snes_firmware_scan(host_paths->bios, where, at, have);
    static uint8_t data[0x28000];
    for (int i = 0; i < SNES_FIRMWARE_COUNT; ++i)
    {
        char name[48];
        snprintf(name, sizeof(name), "%s.%s.rom", SNES_FIRMWARE[i].chip, SNES_FIRMWARE[i].content);
        path_join(path, sizeof(path), snes_system_dir, name);
        remove(path);
        char from[SwanStationPS5_PATH_MAX];
        /* a file named as bsnes asks, known or not, as it was before; else the known part found under any name */
        path_join(from, sizeof(from), host_paths->bios, name);
        struct stat st;
        uint32_t offset = 0, length = 0;
        if (stat(from, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0 && st.st_size <= (off_t)sizeof(data))
            length = (uint32_t)st.st_size;
        else if (have[i])
        {
            host_bios_path(host_paths->bios, where[i], from, sizeof(from));
            offset = at[i];
            length = SNES_FIRMWARE[i].size;
        }
        else
            continue;
        FILE *in = fopen(from, "rb");
        bool ok = in && fseek(in, (long)offset, SEEK_SET) == 0 && fread(data, 1, length, in) == length;
        if (in)
            fclose(in);
        FILE *out = ok ? fopen(path, "wb") : NULL;
        ok = out && fwrite(data, 1, length, out) == length;
        if (out)
            fclose(out);
        if (ok && have[i] && strcmp(where[i], name))
            SwanStationPS5_log("host: firmware %s from %s", name, where[i]);
    }
    /* a chip's whole file (dsp1b.rom, st018.rom...) named as bsnes asks: as it was */
    static const char *const chips[] = {"dsp1", "dsp1b", "dsp2", "dsp3", "dsp4", "st010", "st011", "st018", "cx4"};
    for (size_t c = 0; c < sizeof(chips) / sizeof(chips[0]); ++c)
    {
        char name[32], from[SwanStationPS5_PATH_MAX];
        snprintf(name, sizeof(name), "%s.rom", chips[c]);
        path_join(from, sizeof(from), host_paths->bios, name);
        path_join(path, sizeof(path), snes_system_dir, name);
        remove(path);
        struct stat st;
        if (stat(from, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0 || st.st_size > (off_t)sizeof(data))
            continue;
        FILE *in = fopen(from, "rb");
        bool ok = in && fread(data, 1, (size_t)st.st_size, in) == (size_t)st.st_size;
        if (in)
            fclose(in);
        FILE *out = ok ? fopen(path, "wb") : NULL;
        if (out)
        {
            fwrite(data, 1, (size_t)st.st_size, out);
            fclose(out);
        }
    }
}
#endif

#if defined(STATION_NAOMI)
/* NaomiStation: Flycast's options (shell/libretro/libretro_core_options.h, "reicast_" for its libretro history); the
 * rest stay its defaults. The cabinet's Test and Service buttons on L3 and R3 (Flycast's own places for them), a coin
 * on a tap of the touchpad (Select), Start on Options. Drawn at 1440x1080, a 1080p screen's height (a vertical game
 * turned upright is 1080 high too). */
static char naomi_set[64]; /* the game's set (its zip's name), for apply_naomi_options */

static void apply_naomi_options(const Settings *s)
{
    /* Automatic: a whole 2x for a 2D game, whose sprites and tiles show gaps at 1440x1080's 2.25x */
    static const char *const res[] = {"640x480", "1280x960", "1440x1080", "1920x1440"};
    const int choice = s->flycast_res > 0 && s->flycast_res < 5 ? s->flycast_res - 1 : arcade_game_2d(naomi_set) ? 1 : 2;
    SwanStationPS5_log("host: Flycast at %s (%s)", res[choice], s->flycast_res > 0 ? "chosen" : "automatic");
    set_option("reicast_allow_service_buttons", "enabled");
    set_option("reicast_internal_resolution", res[choice]);
    set_option("reicast_threaded_rendering", "enabled");
    set_option("reicast_boot_to_bios", "disabled");
    /* one vblank each frame the app runs, drawn or not: the app paces the game by its clock, so a game drawing at
     * 30 fps (King of Route 66) or a loading screen would otherwise hand over two or more frames of sound at once,
     * and the queue grew until it was dropped (chopped voices) */
    set_option("reicast_vblank_pacing", "enabled");
}
#endif

static void apply_settings_to_options(const Settings *s)
{
#if defined(SwanStationPS5_CORE_YMIR)
    if (core == &YMIR)
    {
        apply_ymir_options(s);
        return;
    }
#elif defined(STATION_PCE)
    if (core == &GEARGRAFX)
    {
        apply_pce_options(s);
        return;
    }
#elif defined(STATION_MD)
    if (core == &BLASTEM)
    {
        apply_md_options(s);
        return;
    }
#elif defined(STATION_SNES)
    if (core == &BSNES)
    {
        apply_snes_options(s);
        return;
    }
#elif defined(STATION_VB)
    if (core == &BEETLE_VB)
    {
        apply_vb_options(s);
        return;
    }
#elif defined(STATION_STEREO)
    if (core == &GEARSYSTEM || core == &MESEN || STEREO_MAME)
    {
        apply_stereo_options(s);
        return;
    }
#elif defined(STATION_NAOMI)
    if (core == &FLYCAST)
    {
        apply_naomi_options(s);
        return;
    }
#endif
#if defined(SwanStationPS5_VULKAN) || defined(SwanStationPS5_DESKTOP)
    if (core == &SWANSTATION)
    {
        apply_swanstation_options(s);
        return;
    }
#endif
}

/* ---------------------------------------------------------------- Vulkan rendering */

#if defined(SwanStationPS5_VULKAN)
/* SwanStation renders through Vulkan: it asks for a Vulkan context
 * (SET_HW_RENDER), creates the device itself through the negotiation
 * interface, and hands over a finished image each frame (set_image). The
 * screen (vk_present.c) moves onto that device and draws the image. */
static struct retro_hw_render_callback hw;
static bool hw_requested, hw_running;
static const struct retro_hw_render_context_negotiation_interface_vulkan *negotiation;
static struct retro_hw_render_interface_vulkan hw_interface;

static void hw_set_image(void *handle, const struct retro_vulkan_image *image, uint32_t num_semaphores,
                         const VkSemaphore *semaphores, uint32_t src_queue_family)
{
    (void)handle, (void)num_semaphores, (void)semaphores, (void)src_queue_family;
    vkp_set_game_image(image ? image->create_info.image : VK_NULL_HANDLE, image ? image->image_view : VK_NULL_HANDLE,
                       image ? image->image_layout : VK_IMAGE_LAYOUT_UNDEFINED);
}
static uint32_t hw_get_sync_index(void *handle)
{
    (void)handle;
    return vkp_sync_index();
}
static uint32_t hw_get_sync_index_mask(void *handle)
{
    (void)handle;
    return vkp_sync_index_mask();
}
static void hw_wait_sync_index(void *handle)
{
    (void)handle;
    vkp_wait_sync_index();
}
static void hw_set_command_buffers(void *handle, uint32_t num, const VkCommandBuffer *cmd)
{
    (void)handle, (void)num, (void)cmd; /* the core submits its own */
}
static void hw_queue_noop(void *handle)
{
    (void)handle; /* one thread submits: no lock needed */
}
#if defined(STATION_CHIHIRO)
static void hw_queue_lock(void *handle)
{
    (void)handle;
    vkp_queue_lock(); /* the presenter's lock (vk_present.c): a core that submits from threads of its own */
}
static void hw_queue_unlock(void *handle)
{
    (void)handle;
    vkp_queue_unlock();
}
#endif
static void hw_set_signal_semaphore(void *handle, VkSemaphore semaphore)
{
    (void)handle, (void)semaphore;
}

/* After retro_load_game: the core's device, the screen moved onto it, then
 * context_reset builds the renderer. */
static bool hw_start(char *error, size_t size)
{
    VkInstance instance;
    VkPhysicalDevice gpu;
    VkSurfaceKHR surface;
    PFN_vkGetInstanceProcAddr gipa;
    vkp_hw_context(&instance, &gpu, &surface, &gipa);
    struct retro_vulkan_context context;
    memset(&context, 0, sizeof(context));
    const char *extensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
#if defined(SwanStationPS5_DESKTOP)
    /* PC: the core makes its device through the presenter's wrapper, which hands over the presenter's own */
    const bool made = negotiation && negotiation->interface_version >= 2 && negotiation->create_device2
                          ? negotiation->create_device2(&context, instance, gpu, surface, gipa, vkp_hw_create_device, NULL)
                          : negotiation && negotiation->create_device &&
                                negotiation->create_device(&context, instance, gpu, surface, gipa, extensions, 1, NULL, 0, NULL);
    if (!made)
#else
    if (!negotiation || !negotiation->create_device ||
        !negotiation->create_device(&context, instance, gpu, surface, gipa, extensions, 1, NULL, 0, NULL))
#endif
    {
        snprintf(error, size, "The core could not create its Vulkan device.");
        return false;
    }
    char why[160];
    if (!vkp_adopt_device(context.device, context.queue, context.queue_family_index, why, sizeof(why)))
    {
        snprintf(error, size, "The screen could not move to the core's device: %s", why);
        return false;
    }
    VkDevice device;
    VkQueue queue;
    uint32_t family;
    PFN_vkGetDeviceProcAddr gdpa;
    vkp_hw_device(&device, &queue, &family, &gdpa);
    memset(&hw_interface, 0, sizeof(hw_interface));
    hw_interface.interface_type = RETRO_HW_RENDER_INTERFACE_VULKAN;
    hw_interface.interface_version = RETRO_HW_RENDER_INTERFACE_VULKAN_VERSION;
    hw_interface.instance = instance;
    hw_interface.gpu = context.gpu ? context.gpu : gpu;
    hw_interface.device = device;
    hw_interface.get_device_proc_addr = gdpa;
    hw_interface.get_instance_proc_addr = gipa;
    hw_interface.queue = queue;
    hw_interface.queue_index = family;
    hw_interface.set_image = hw_set_image;
    hw_interface.get_sync_index = hw_get_sync_index;
    hw_interface.get_sync_index_mask = hw_get_sync_index_mask;
    hw_interface.set_command_buffers = hw_set_command_buffers;
    hw_interface.wait_sync_index = hw_wait_sync_index;
#if defined(STATION_CHIHIRO)
    (void)hw_queue_noop;
    hw_interface.lock_queue = hw_queue_lock; /* xbased submits from its render and present threads */
    hw_interface.unlock_queue = hw_queue_unlock;
#else
    hw_interface.lock_queue = hw_queue_noop;
    hw_interface.unlock_queue = hw_queue_noop;
#endif
    hw_interface.set_signal_semaphore = hw_set_signal_semaphore;
    hw_running = true;
    if (hw.context_reset)
        hw.context_reset();
    SwanStationPS5_log("host: the core renders through Vulkan");
    return true;
}

/* The core asked for new geometry (internal resolution...): a new device
 * and renderer, between frames. */
static void hw_restart(void)
{
    if (hw.context_destroy)
        hw.context_destroy();
    hw_running = false;
    vkp_set_game_image(VK_NULL_HANDLE, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED);
    char error[200];
    if (!hw_start(error, sizeof(error)))
        SwanStationPS5_log("host: could not rebuild the core's renderer: %s", error);
    else
        SwanStationPS5_log("host: the core's renderer rebuilt for %ux%u", av_info.geometry.max_width,
                  av_info.geometry.max_height);
}

static void hw_stop(void)
{
    if (hw_running && hw.context_destroy)
        hw.context_destroy();
    hw_running = false;
    hw_requested = false;
    negotiation = NULL;
    vkp_set_game_image(VK_NULL_HANDLE, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED);
}
#endif

/* ---------------------------------------------------------------- callbacks */

static void RETRO_CALLCONV core_log(enum retro_log_level level, const char *fmt, ...)
{
    if (level < RETRO_LOG_INFO)
        return;
    char line[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
#if defined(SwanStationPS5_DESKTOP)
    /* a desktop driver lists hundreds of Vulkan extensions, one line each: 1 MB of log per game */
    if (strstr(line, "Available extension: "))
        return;
#endif
    SwanStationPS5_log("core: %s", line);
}

static float rumble_scale = 1.0f; /* Settings > Controls > Vibration */
static int gun_device;           /* 0 a pad, 1 GunCon, 2 Justifier in port 1 */

void host_set_gun(int device)
{
    gun_device = device;
}

static bool analog_on[4]; /* each controller's mode, from the core's messages ("Controller 1 switched to analog mode.") */

bool host_analog_mode(int port)
{
    return port >= 0 && port < 4 && analog_on[port];
}

static int special_device; /* 0 pads, 1 NeGcon in every port, 2 a mouse in port 1 */

void host_set_special(int device)
{
    special_device = device;
}

void host_set_fixes(unsigned flags, const GameInfo *info)
{
    game_fixes = flags;
    memset(&game_info, 0, sizeof(game_info));
    if (info)
        game_info = *info;
}
static int rumble_feel;          /* Settings > Controls > Rumble feel */
static uint16_t rumble_strong[SwanStationPS5_MAX_PADS], rumble_weak[SwanStationPS5_MAX_PADS];

/* Soft: lighter, the big motor tamed. Punchy: weak rumbles lifted so short
 * hits are felt, strong ones unchanged. */
static uint16_t feel(uint16_t v, bool big)
{
    float x = v / 65535.0f;
    if (rumble_feel == 1)
        x *= big ? 0.55f : 0.8f;
    else if (rumble_feel >= 2 && x > 0.0f)
        x = sqrtf(x);
    x *= rumble_scale;
    return (uint16_t)(x > 1.0f ? 65535.0f : x * 65535.0f);
}

static bool RETRO_CALLCONV rumble_cb(unsigned port, enum retro_rumble_effect effect,
                                     uint16_t strength)
{
    if (port >= SwanStationPS5_MAX_PADS)
        return false;
    if (speculative)
        return true; /* only the real frame's rumble counts */
    if (effect == RETRO_RUMBLE_STRONG)
        rumble_strong[port] = strength;
    else
        rumble_weak[port] = strength;
    plat_rumble((int)port, feel(rumble_strong[port], true), feel(rumble_weak[port], false));
    return true;
}

float host_rumble_level(int port)
{
    if (port < 0 || port >= SwanStationPS5_MAX_PADS || !loaded || rumble_scale <= 0.0f)
        return 0.0f;
    float s = rumble_strong[port] / 65535.0f, w = rumble_weak[port] / 65535.0f;
    return s > w ? s : w;
}

/* ---------------------------------------------------------------- the core's messages, translated */

/* The core's English texts (generated: tools/gen_swanstation_i18n.py); the ones with %u / %s / %d hold the
 * values the core put in. */
static const char *const OSD_MESSAGES[] = {
#include "osd_messages.inc"
#if defined(SwanStationPS5_CORE_YMIR) /* the Ymir adapter's (cores/ymir/ymir_libretro.cpp) */
    "%s needs its ROM cartridge: put its dump (%s, 2 MB) in %s",
#endif
};
#define OSD_MESSAGE_COUNT (sizeof(OSD_MESSAGES) / sizeof(OSD_MESSAGES[0]))

typedef struct
{
    const char *text;
    size_t length;
} OsdArg;

/* Does message fit the template, and what stood in place of each %u / %d / %s? */
static bool osd_match(const char *tpl, const char *msg, OsdArg *args, int n)
{
    while (*tpl)
    {
        if (tpl[0] == '%' && (tpl[1] == 'u' || tpl[1] == 'd' || tpl[1] == 's'))
        {
            if (n >= 4)
                return false;
            size_t most = strlen(msg);
            if (tpl[1] != 's')
            {
                size_t digits = 0;
                while (digits < most && msg[digits] >= '0' && msg[digits] <= '9')
                    ++digits;
                most = digits;
            }
            for (size_t len = most; len >= 1; --len)
            {
                args[n] = (OsdArg){msg, len};
                if (osd_match(tpl + 2, msg + len, args, n + 1))
                    return true;
            }
            return false;
        }
        if (*tpl != *msg)
            return false;
        ++tpl, ++msg;
    }
    return *msg == '\0';
}

static void osd_translate(const char *msg, char *out, size_t size, int depth);

/* One message (or one sentence of it): its translation, the values put back in. */
static bool osd_translate_whole(const char *msg, char *out, size_t size, int depth)
{
    for (size_t i = 0; i < OSD_MESSAGE_COUNT; ++i)
    {
        OsdArg args[4];
        if (!osd_match(OSD_MESSAGES[i], msg, args, 0))
            continue;
        const char *t = tr(OSD_MESSAGES[i]);
        size_t o = 0;
        int a = 0;
        for (; *t && o + 1 < size; ++t)
        {
            if (t[0] == '%' && (t[1] == 'u' || t[1] == 'd' || t[1] == 's') && a < 4)
            {
                char piece[256];
                size_t len = args[a].length < sizeof(piece) - 1 ? args[a].length : sizeof(piece) - 1;
                memcpy(piece, args[a].text, len);
                piece[len] = '\0';
                ++a;
                char shown[320];
                if (t[1] == 's' && depth < 3)
                    osd_translate(piece, shown, sizeof(shown), depth + 1); /* "ERROR: %s" holds another message */
                else
                    str_copy(shown, sizeof(shown), piece);
                for (const char *c = shown; *c && o + 1 < size; ++c)
                    out[o++] = *c;
                ++t;
            }
            else
                out[o++] = *t;
        }
        out[o] = '\0';
        return true;
    }
    return false;
}

/* The text in the interface language. The core joins several notes into one message ("A. B. "): each
 * sentence is translated alone. Text it does not know stays as the core wrote it. */
static void osd_translate(const char *msg, char *out, size_t size, int depth)
{
    if (osd_translate_whole(msg, out, size, depth))
        return;
    size_t o = 0;
    bool any = false;
    const char *p = msg;
    while (*p && o + 1 < size)
    {
        const char *end = strstr(p, ". ");
        size_t len = end ? (size_t)(end - p) + 1 : strlen(p); /* keeps the full stop */
        char sentence[320], done[320];
        len = len < sizeof(sentence) - 1 ? len : sizeof(sentence) - 1;
        memcpy(sentence, p, len);
        sentence[len] = '\0';
        if (osd_translate_whole(sentence, done, sizeof(done), depth))
            any = true;
        else
            str_copy(done, sizeof(done), sentence);
        for (const char *c = done; *c && o + 1 < size; ++c)
            out[o++] = *c;
        p += len;
        if (end && o + 1 < size)
        {
            out[o++] = ' ';
            p += 1; /* the space after the full stop */
        }
    }
    out[o] = '\0';
    if (!any)
        str_copy(out, size, msg);
}

static bool RETRO_CALLCONV environment(unsigned cmd, void *data)
{
    switch (cmd)
    {
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:
        *(unsigned *)data = 0; /* core falls back to SET_VARIABLES */
        return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES:
        register_variables((const struct retro_variable *)data);
        return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE:
    {
        struct retro_variable *var = (struct retro_variable *)data;
        Option *opt = find_option(var->key);
        var->value = opt ? opt->value : NULL;
        return opt != NULL;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
        *(bool *)data = options_dirty;
        options_dirty = false;
        return true;
#if defined(STATION_STEREO)
    case RETRO_ENVIRONMENT_SET_ROTATION:
        stereo_rotation = *(const unsigned *)data & 3u;
        return true;
#endif
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
    {
        enum retro_pixel_format fmt = *(const enum retro_pixel_format *)data;
        if (fmt > RETRO_PIXEL_FORMAT_RGB565)
            return false;
#if defined(STATION_STEREO)
        stereo_format = fmt; /* converted to XRGB8888 with the eyes (src/core/stereo_rgb.c) */
        pixel_format = RETRO_PIXEL_FORMAT_XRGB8888;
        return true;
#endif
        pixel_format = fmt;
        return true;
    }
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
#if defined(STATION_PCE)
        if (pce_system_dir[0]) /* the System Card chosen for this game (pce_prepare_bios) */
        {
            *(const char **)data = pce_system_dir;
            return true;
        }
#elif defined(STATION_MD)
        if (md_system_dir[0]) /* the Sega CD BIOSes, under BlastEm's names (md_prepare_bios) */
        {
            *(const char **)data = md_system_dir;
            return true;
        }
#elif defined(STATION_SNES)
        if (snes_system_dir[0]) /* the coprocessors' firmware, under bsnes's names (snes_prepare_firmware) */
        {
            *(const char **)data = snes_system_dir;
            return true;
        }
#endif
        *(const char **)data = host_paths->bios;
        return true;
    case RETRO_ENVIRONMENT_GET_CORE_ASSETS_DIRECTORY: /* where the core keeps its shader cache */
#if defined(STATION_ODIN)
        { /* Odin's game list, odin-games.json, is one of the app's assets (cores/odin/odin_libretro.cpp) */
            static char odin_assets[512];
            if (!odin_assets[0])
            {
                plat_asset_path(odin_assets, sizeof(odin_assets), "odin-games.json");
                char *slash = strrchr(odin_assets, '/');
                if (slash)
                    *slash = '\0';
            }
            *(const char **)data = odin_assets;
            return true;
        }
#endif
        *(const char **)data = host_paths->cache;
        return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *(const char **)data = host_paths->saves;
        return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        ((struct retro_log_callback *)data)->log = core_log;
        return true;
    case RETRO_ENVIRONMENT_GET_RUMBLE_INTERFACE:
        ((struct retro_rumble_interface *)data)->set_rumble_state = rumble_cb;
        return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:
        *(bool *)data = true;
        return true;
    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
        return true;
    case RETRO_ENVIRONMENT_GET_DISK_CONTROL_INTERFACE_VERSION:
        *(unsigned *)data = 1;
        return true;
    case RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE:
        memset(&disk, 0, sizeof(disk));
        memcpy(&disk, data, sizeof(struct retro_disk_control_callback));
        disk_available = true;
        return true;
    case RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE:
        memcpy(&disk, data, sizeof(disk));
        disk_available = true;
        return true;
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
    {
        const struct retro_system_av_info *next = data;
#if defined(SwanStationPS5_VULKAN)
        /* The core's Vulkan renderer reads its internal resolution only when
         * it is rebuilt: like RetroArch, rebuild the context right away. Not
         * for a timing change alone (each switch between interlaced and
         * progressive video, as from the white Sony screen to the PlayStation
         * logo): a rebuild there stalled and lost frames */
        bool resized = next->geometry.max_width != av_info.geometry.max_width ||
                       next->geometry.max_height != av_info.geometry.max_height;
        av_info = *next;
        if (hw_running && resized)
            hw_restart();
#else
        av_info = *next;
#endif
        return true;
    }
    case RETRO_ENVIRONMENT_SET_GEOMETRY:
        av_info.geometry = *(const struct retro_game_geometry *)data;
        return true;
    case RETRO_ENVIRONMENT_SET_MEMORY_MAPS:
    {
        /* kept for RetroAchievements: where PS1 RAM and scratchpad live */
        const struct retro_memory_map *m = data;
        memory_map.num_descriptors = m->num_descriptors < 32 ? m->num_descriptors : 32;
        memcpy(memory_descriptors, m->descriptors,
               memory_map.num_descriptors * sizeof(struct retro_memory_descriptor));
        memory_map.descriptors = memory_descriptors;
        return true;
    }
    case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
    case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY:
    case RETRO_ENVIRONMENT_SET_SUPPORT_ACHIEVEMENTS:
        return true;
    case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS:
        /* The core then gives its real state size (about 5 MB) rather than a
         * flat 16 MB: rewind's 40 states took 640 MB of the 1 GB heap, and
         * save states failed for want of memory */
        if (data)
            *(uint64_t *)data |= RETRO_SERIALIZATION_QUIRK_FRONT_VARIABLE_SIZE;
    case RETRO_ENVIRONMENT_SET_CONTENT_INFO_OVERRIDE:
    case RETRO_ENVIRONMENT_SET_SUBSYSTEM_INFO:
        return true;
    case RETRO_ENVIRONMENT_SET_MESSAGE:
    {
        /* the core's on-screen messages (its "Display OSD Messages" option decides whether it sends them) */
        const char *msg = ((const struct retro_message *)data)->msg;
        SwanStationPS5_log("core message: %s", msg);
        /* the DualShock's mode, for the light bar: the core says it whenever it changes (also when the game does it) */
        unsigned who;
        if (msg && sscanf(msg, "Controller %u ", &who) == 1 && who >= 1 && who <= 4)
        {
            if (strstr(msg, "analog mode"))
                analog_on[who - 1] = true;
            else if (strstr(msg, "digital mode"))
                analog_on[who - 1] = false;
        }
        /* a libcrypt game refused for want of an SBI file: host_load says it (once, in the interface's language);
         * the core's own two errors ("You are attempting..." and "System failed to boot") stay out */
        if (msg && strstr(msg, "libcrypt protected game without an SBI file"))
            sbi_missing = true;
        if (sbi_missing && msg && (strstr(msg, "libcrypt protected game") || strstr(msg, "System failed to boot")))
            return true;
#if defined(STATION_SNES)
        if (msg && !strncmp(msg, "Firmware ", 9)) /* a coprocessor's firmware missing (bsnes-libretro-firmware.patch) */
        {
            app_toast_for(msg, 6.0f);
            return true;
        }
#endif
#if defined(STATION_ODIN)
        if (msg && msg[0] && !loaded && !odin_core_message[0]) /* Odin's first reason for refusing a game: host_load shows it */
            str_copy(odin_core_message, sizeof(odin_core_message), msg);
#endif
#if defined(STATION_MD)
        if (msg && msg[0] && !loaded) /* BlastEm says why it refused a game: host_load shows it */
        {
            str_copy(md_core_message, sizeof(md_core_message), msg);
            for (size_t n = strlen(md_core_message); n && (md_core_message[n - 1] == '\n' || md_core_message[n - 1] == ' ');)
                md_core_message[--n] = '\0';
        }
#endif
        /* the core stopped the game on an emulation error (BlastEm: cores/blastem/patches/0012): the app goes back to the
         * shelf and says so */
        if (msg && loaded && strstr(msg, "ERROR: The game stopped"))
        {
            core_stopped = true;
            return true;
        }
        if (msg && msg[0] && (osd_wanted || !strncmp(msg, "ERROR: ", 7)))
        {
            char shown[512];
            osd_translate(msg, shown, sizeof(shown), 0);
#if defined(SwanStationPS5_STATION)
            app_toast_for(shown, strlen(shown) > 90 ? 8.0f : 2.5f); /* a long one (a missing ROM cartridge): time to read it */
#else
            app_toast(shown);
#endif
        }
        return true;
    }
#if defined(SwanStationPS5_VULKAN)
    case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER:
        *(unsigned *)data = RETRO_HW_CONTEXT_VULKAN;
        return vkp_describe()[0] != '\0';
    case RETRO_ENVIRONMENT_SET_HW_RENDER:
    {
        struct retro_hw_render_callback *cb = data;
        /* SwanStation; OdinStation's core for the Hikaru, whose renderer is Odin's Vulkan one; NaomiStation's Flycast */
#if defined(STATION_ODIN)
        const bool renders = core == &SWANSTATION || core == &ODIN;
#elif defined(STATION_NAOMI)
        const bool renders = core == &SWANSTATION || core == &FLYCAST;
#elif defined(STATION_XBASED)
        const bool renders = core == &SWANSTATION || core == &XBASED;
#else
        const bool renders = core == &SWANSTATION;
#endif
        if (!renders || cb->context_type != RETRO_HW_CONTEXT_VULKAN || !vkp_describe()[0])
            return false;
        hw = *cb;
        hw_requested = true;
        return true;
    }
    case RETRO_ENVIRONMENT_SET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE:
    {
        const struct retro_hw_render_context_negotiation_interface *i = data;
        if (i->interface_type != RETRO_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_VULKAN)
            return false;
        negotiation = data;
        return true;
    }
    case RETRO_ENVIRONMENT_GET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_SUPPORT:
    {
        struct retro_hw_render_context_negotiation_interface *i = data;
        if (i->interface_type != RETRO_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_VULKAN)
            return false;
#if defined(SwanStationPS5_DESKTOP)
        i->interface_version = 2; /* create_device2: the presenter's device is the core's */
#else
        i->interface_version = 1; /* create_device, not create_device2 */
#endif
        return true;
    }
    case RETRO_ENVIRONMENT_GET_HW_RENDER_INTERFACE:
        if (!hw_running)
            return false;
        *(const struct retro_hw_render_interface **)data = (const struct retro_hw_render_interface *)&hw_interface;
        return true;
#endif
    case RETRO_ENVIRONMENT_SET_MESSAGE_EXT:
        SwanStationPS5_log("core message: %s", ((const struct retro_message_ext *)data)->msg);
        return true;
    case RETRO_ENVIRONMENT_GET_MESSAGE_INTERFACE_VERSION:
        *(unsigned *)data = 1;
        return true;
    default:
        return false;
    }
}

#if defined(STATION_MD) && defined(STATION_VR)
/* MegaStation in a PS VR2 headset (host_set_vr): each frame of the game into the headset's eyes (src/core/vr_eyes.c),
 * both eyes the same picture; with the Sega VR headset (Nuclear Rush), the eye BlastEm says the frame is for. */
static bool vr_feed;
static float segavr_right, segavr_up;

void host_set_vr(bool on)
{
    if (vr_feed && !on)
        vr_eyes_clear();
    vr_feed = on;
}

void host_set_segavr(bool on)
{
    segavr = on;
}

bool host_segavr(void)
{
    return segavr;
}

bool host_segavr_waiting(void)
{
    return segavr && loaded && md_retro_segavr_waiting();
}

void host_segavr_head(float right, float up)
{
    segavr_right = right, segavr_up = up;
}

/* Eye alignment, with the Sega VR headset: each eye's picture moved sideways, the left eye's left by half the shift and
 * the right eye's right by the rest (+: apart), the uncovered edge black; each eye's last frame kept, to move it again
 * while paused */
#define SEGAVR_MAX_W 512
#define SEGAVR_MAX_H 512
static int segavr_shift;
static uint32_t segavr_last[2][SEGAVR_MAX_W * SEGAVR_MAX_H], segavr_moved[SEGAVR_MAX_W * SEGAVR_MAX_H];
static unsigned segavr_w[2], segavr_h[2];

static void segavr_put(int eye)
{
    const unsigned w = segavr_w[eye], h = segavr_h[eye];
    if (!w || !h)
        return;
    const int a = segavr_shift / 2, dx = eye == 0 ? -a : segavr_shift - a;
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x)
        {
            const int from = (int)x - dx;
            segavr_moved[y * w + x] = from >= 0 && from < (int)w ? segavr_last[eye][y * w + (unsigned)from] : 0;
        }
    vr_eyes_put(eye, segavr_moved, w, h, w * 4u);
}

static void segavr_set_shift(int pixels)
{
    pixels = pixels < -24 ? -24 : pixels > 24 ? 24 : pixels;
    if (pixels == segavr_shift)
        return;
    segavr_shift = pixels;
    {
        const char *slash = strrchr(loading_path, '/');
        SwanStationPS5_log("Sega VR: eye alignment %+d px (%s)", pixels,
                           loading_path[0] ? (slash ? slash + 1 : loading_path) : "no game");
    }
    if (segavr && vr_feed)
        for (int e = 0; e < 2; ++e)
            segavr_put(e); /* shown at once, paused too */
}

/* a frame of the game: into the headset; the right eye's kept off the TV, which shows the left eye's (the Sega VR's
 * eyes alternate, so the TV would flicker between them) */
static const void *vr_frame(const void *data, unsigned width, unsigned height, size_t pitch)
{
    if (!data || data == RETRO_HW_FRAME_BUFFER_VALID || pixel_format != RETRO_PIXEL_FORMAT_XRGB8888)
        return data;
    const int eye = segavr ? md_retro_segavr_frame_eye() : -1;
    if (vr_feed && eye >= 0 && width <= SEGAVR_MAX_W && height <= SEGAVR_MAX_H)
    {
        for (unsigned y = 0; y < height; ++y)
            memcpy(&segavr_last[eye][y * width], (const uint8_t *)data + y * pitch, width * 4u);
        segavr_w[eye] = width, segavr_h[eye] = height;
        if (segavr_shift)
            segavr_put(eye);
        else
            vr_eyes_put(eye, data, width, height, pitch);
    }
    else if (vr_feed)
        vr_eyes_put(eye, data, width, height, pitch);
    return eye == 1 ? NULL : data;
}
#endif

#if defined(STATION_STEREO)
/* the core's frame turned as it asked (stereo_rotation, anticlockwise), in its own pixel format */
static const void *stereo_turn(const void *data, unsigned *width, unsigned *height, size_t *pitch)
{
    static uint8_t *turned;
    static size_t turned_size;
    const unsigned w = *width, h = *height, r = stereo_rotation;
    const size_t bpp = stereo_format == RETRO_PIXEL_FORMAT_XRGB8888 ? 4 : 2;
    if (!r || !w || !h)
        return data;
    if (turned_size < (size_t)w * h * bpp)
    {
        free(turned);
        turned_size = (size_t)w * h * bpp;
        if (!(turned = malloc(turned_size)))
        {
            turned_size = 0;
            return data;
        }
    }
    const unsigned tw = r == 2 ? w : h, th = r == 2 ? h : w;
    for (unsigned y = 0; y < h; ++y)
    {
        const uint8_t *row = (const uint8_t *)data + y * *pitch;
        for (unsigned x = 0; x < w; ++x)
        {
            unsigned dx, dy; /* where (x, y) goes */
            if (r == 1)
                dx = y, dy = w - 1 - x; /* a quarter turn anticlockwise */
            else if (r == 2)
                dx = w - 1 - x, dy = h - 1 - y;
            else
                dx = h - 1 - y, dy = x; /* three quarters (a quarter clockwise) */
            memcpy(turned + ((size_t)dy * tw + dx) * bpp, row + x * bpp, bpp);
        }
    }
    *width = tw, *height = th, *pitch = (size_t)tw * bpp;
    return turned;
}

/* StereoStation: a frame of the game, to the eyes; what the TV shows back (src/core/stereo_rgb.c), XRGB8888 */
static const void *stereo_frame(const void *data, unsigned *width, unsigned *height, size_t *pitch)
{
    if (!data || data == RETRO_HW_FRAME_BUFFER_VALID)
        return data;
    data = stereo_turn(data, width, height, pitch);
    const int eye = core == &MESEN  ? ns_retro_glasses_frame_eye()
                    : core == &MAME ? ma_retro_glasses_frame_eye()
                                    : STEREO_RGB_BOTH_SIDE_BY_SIDE;
    stereo_sbs = core == &GEARSYSTEM && *width > *height * 3 / 2; /* both eyes in the frame (a 3D game) */
    stereo_pair = core == &MAME && eye == STEREO_RGB_BOTH_SIDE_BY_SIDE; /* (Wyvern F-0's two monitors) */
    unsigned w, h;
    size_t p;
    const uint32_t *tv = stereo_rgb_frame(data, *width, *height, *pitch, stereo_format, eye, &w, &h, &p);
    if (!tv)
        return NULL; /* nothing new for the TV (the right eye's, in 2D) */
    *width = w, *height = h, *pitch = p;
    return tv;
}

/* the game's file name, for the log's eye alignment lines (to make them a game's default) */
static const char *stereo_log_name(void)
{
    const char *slash = strrchr(loading_path, '/');
    return loading_path[0] ? (slash ? slash + 1 : loading_path) : "no game";
}

/* the TV's picture made again from the eyes (a new view, or the eyes moved), paused or not */
static void stereo_refresh(void)
{
    if (!loaded || !frame_data)
        return;
    unsigned w, h;
    size_t p;
    const uint32_t *picture = stereo_rgb_picture(&w, &h, &p); /* made again from the eyes, paused or not */
    if (!picture)
        return;
    frame_data = picture;
    frame_w = w;
    frame_h = h;
    frame_pitch = p;
    frame_fresh = true;
}

void host_stereo_view(int view)
{
    if (stereo_rgb_set_view(view))
        stereo_refresh();
}

#if defined(STATION_VR)
void host_set_vr(bool on)
{
    stereo_rgb_vr(on);
}
#endif
#endif

static void RETRO_CALLCONV video_cb(const void *data, unsigned width, unsigned height,
                                    size_t pitch)
{
#if defined(STATION_MD) && defined(STATION_VR)
    data = vr_frame(data, width, height, pitch);
#endif
#if defined(STATION_STEREO)
    data = stereo_frame(data, &width, &height, &pitch);
#endif
    if (!data)
    {
        /* duplicate frame: keep showing the previous one. SwanStation says so when the picture it shows is the one of
         * the last frame (a 30 fps game on a 60 fps core): frame interpolation takes only the game's own frames. */
#if defined(SwanStationPS5_VULKAN)
#if defined(STATION_EMU_THREAD)
        if (!emu_threaded) /* (not from the emulation thread: the picture on screen is the last one handed over) */
#endif
            vkp_frame_repeated();
#endif
        ++frames_repeated;
        return;
    }
    ++frames_new;
    if (data == RETRO_HW_FRAME_BUFFER_VALID)
    {
        /* rendered on the GPU: the image went through set_image */
        frame_data = NULL;
        frame_w = width;
        frame_h = height;
        frame_fresh = true;
        return;
    }
#if defined(STATION_EMU_THREAD)
    if (emu_threaded) /* on the emulation thread: the core's buffer is written again next frame, so a copy */
    {
        const size_t bytes = pitch * height;
        if (bytes > emu_back_cap)
        {
            uint8_t *grown = realloc(emu_back, bytes);
            if (!grown)
                return;
            emu_back = grown;
            emu_back_cap = bytes;
        }
        memcpy(emu_back, data, bytes);
        emu_back_w = width;
        emu_back_h = height;
        emu_back_pitch = pitch;
        emu_back_new = true;
        return;
    }
#endif
#if defined(STATION_VB)
    /* RedStation: the frame is both eyes; what the TV shows is made from them (src/core/stereo.c, host_vb_view) */
    if (pixel_format == RETRO_PIXEL_FORMAT_XRGB8888 && stereo_take(data, width, height, pitch))
    {
        unsigned w, h;
        size_t p;
        data = stereo_picture(&w, &h, &p);
        width = w, height = h, pitch = p;
    }
#endif
    frame_data = data;
    frame_w = width;
    frame_h = height;
    frame_pitch = pitch;
    frame_fresh = true;
}

#if defined(STATION_VB)
void host_vb_view(int view, int colour)
{
    if (!stereo_set_view(view, colour) || !loaded || !frame_data)
        return;
    unsigned w, h;
    size_t p;
    const uint32_t *picture = stereo_picture(&w, &h, &p); /* made again from the eyes, paused or not */
    if (!picture)
        return;
    frame_data = picture;
    frame_w = w;
    frame_h = h;
    frame_pitch = p;
    frame_fresh = true;
}
#endif

static uint64_t run_worst_us; /* host_run_worst_us */

#if defined(STATION_EMU_THREAD)
#include <time.h>
/* A frame of the core that ran long (over 20 ms): its wall time against the CPU time its thread really had. About the
 * same: the work itself was slow; far less: the thread was set aside meanwhile. The first 30 of a game, in the log */
static int slow_logged;
uint32_t host_frames_new(void);
static uint64_t thread_cpu_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)ts.tv_nsec / 1000u;
}
static void slow_frame_check(uint64_t wall_us, uint64_t cpu_us, const char *where)
{
    if (wall_us > 20000 && slow_logged < 30)
    {
        ++slow_logged;
        SwanStationPS5_log("host: a slow frame (%s, the game's frame %u): %.1f ms, the thread on a CPU for %.1f of them",
                           where, (unsigned)host_frames_new(), wall_us / 1000.0, cpu_us / 1000.0);
    }
}
#endif

uint64_t host_run_worst_us(bool reset)
{
    const uint64_t worst = run_worst_us;
    if (reset)
        run_worst_us = 0;
    return worst;
}

uint32_t host_frames_new(void)
{
    return frames_new;
}

uint32_t host_frames_repeated(void)
{
    return frames_repeated;
}

void host_set_speculative(bool on)
{
    speculative = on;
}

static void RETRO_CALLCONV audio_cb(int16_t left, int16_t right)
{
    if (speculative)
        return;
#if defined(STATION_EMU_THREAD)
    if (emu_threaded)
    {
        if (emu_audio_frames < sizeof(emu_audio) / sizeof(emu_audio[0]) / 2)
        {
            emu_audio[emu_audio_frames * 2] = left;
            emu_audio[emu_audio_frames * 2 + 1] = right;
            ++emu_audio_frames;
        }
        return;
    }
#endif
    int16_t frame[2] = {left, right};
    sfx_mix(frame, 1);
    plat_audio_push(frame, 1);
}

static size_t RETRO_CALLCONV audio_batch_cb(const int16_t *data, size_t frames)
{
    if (speculative)
        return frames;
#if defined(STATION_EMU_THREAD)
    if (emu_threaded)
    {
        const size_t room = sizeof(emu_audio) / sizeof(emu_audio[0]) / 2 - emu_audio_frames;
        const size_t n = frames < room ? frames : room;
        memcpy(emu_audio + emu_audio_frames * 2, data, n * 4);
        emu_audio_frames += n;
        return frames;
    }
#endif
    int16_t mixed[2 * 1024];
    for (size_t done = 0; done < frames;)
    {
        const size_t n = frames - done < 1024 ? frames - done : 1024;
        memcpy(mixed, data + done * 2, n * 4);
        sfx_mix(mixed, n);
        plat_audio_push(mixed, n);
        done += n;
    }
    return frames;
}

static void RETRO_CALLCONV input_poll_cb(void)
{
}

static int16_t RETRO_CALLCONV input_state_cb(unsigned port, unsigned device, unsigned index,
                                             unsigned id)
{
#if defined(STATION_EMU_THREAD)
    const PadState *pads = emu_threaded ? emu_pads : pad_state; /* the buttons as the frame began */
#else
    const PadState *pads = pad_state;
#endif
#if defined(STATION_SNES) || defined(STATION_MD)
    if ((device & RETRO_DEVICE_MASK) == RETRO_DEVICE_LIGHTGUN)
        port = port >= 2 ? 1 : 0; /* the gun (Super Scope, Menacer, Justifier) is in port 2: player 1's controller is the
                                   * gun, and player 2's the second Justifier (the cores' patches read it as port 3) */
#endif
#if defined(STATION_STEREO)
    /* Line of Fire's hidden 3D mode: 1 and 2 (B and A) held as the console starts */
    if (stereo_game && stereo_frames <= stereo_game->hold_frames && port == 0 &&
        (device & RETRO_DEVICE_MASK) == RETRO_DEVICE_JOYPAD)
    {
        if (id == RETRO_DEVICE_ID_JOYPAD_MASK)
            return (int16_t)(1 << RETRO_DEVICE_ID_JOYPAD_B | 1 << RETRO_DEVICE_ID_JOYPAD_A); /* (nothing else, meanwhile) */
        if (id == RETRO_DEVICE_ID_JOYPAD_B || id == RETRO_DEVICE_ID_JOYPAD_A)
            return 1;
    }
#endif
    if (port >= SwanStationPS5_MAX_PADS || !pads[port].connected)
        return 0;
    const PadState *p = &pads[port];
    switch (device & RETRO_DEVICE_MASK)
    {
    case RETRO_DEVICE_JOYPAD:
#if defined(STATION_VB)
    {
        /* RedStation: Beetle VB reads the Virtual Boy's buttons as these ids: A (JOYPAD_A), B (JOYPAD_B), L, R, Start,
         * Select, the left D-pad (the D-pad's), and the right D-pad from L2 (up), R3 (right), R2 (left) and L3 (down).
         * The PS5 pad's buttons are mapped onto them as Settings > Controls says:
         *   Right D-pad: right stick   {Cross} B, {Circle} A, L1 L, R1 R
         *   Right D-pad: face buttons  {Triangle} up, {Cross} down, {Square} left, {Circle} right; A, B, L and R on the
         *                              shoulder buttons as vb_ab says (0: R2 A, L2 B, L1 L, R1 R; 1: R1 A, L1 B, L2 L, R2 R;
         *                              2: R1 A, R2 B, L1 L, L2 R)
         * The right stick is the right D-pad either way. */
        const int dead = 0x4000; /* half the stick's travel */
        const uint32_t in = p->buttons;
#define VB_HAS(btn) ((in >> (btn)) & 1u)
#define VB_ID(id) (1u << RETRO_DEVICE_ID_JOYPAD_##id)
        uint32_t b = in & (VB_ID(UP) | VB_ID(DOWN) | VB_ID(LEFT) | VB_ID(RIGHT) | VB_ID(START) | VB_ID(SELECT));
        if (vb_right_dpad == 1)
        {
            if (VB_HAS(BTN_TRIANGLE)) b |= VB_ID(L2);
            if (VB_HAS(BTN_CROSS)) b |= VB_ID(L3);
            if (VB_HAS(BTN_SQUARE)) b |= VB_ID(R2);
            if (VB_HAS(BTN_CIRCLE)) b |= VB_ID(R3);
            static const unsigned char shoulder[3][4] = { /* the PS5 button for A, B, L, R */
                {BTN_R2, BTN_L2, BTN_L1, BTN_R1},
                {BTN_R1, BTN_L1, BTN_L2, BTN_R2},
                {BTN_R1, BTN_R2, BTN_L1, BTN_L2}};
            const unsigned char *m = shoulder[(unsigned)vb_ab % 3];
            if (VB_HAS(m[0])) b |= VB_ID(A);
            if (VB_HAS(m[1])) b |= VB_ID(B);
            if (VB_HAS(m[2])) b |= VB_ID(L);
            if (VB_HAS(m[3])) b |= VB_ID(R);
        }
        else
        {
            if (VB_HAS(BTN_CIRCLE)) b |= VB_ID(A);
            if (VB_HAS(BTN_CROSS)) b |= VB_ID(B);
            if (VB_HAS(BTN_L1)) b |= VB_ID(L);
            if (VB_HAS(BTN_R1)) b |= VB_ID(R);
        }
#undef VB_HAS
#undef VB_ID
        if (p->ry < -dead)
            b |= 1u << RETRO_DEVICE_ID_JOYPAD_L2;
        if (p->ry > dead)
            b |= 1u << RETRO_DEVICE_ID_JOYPAD_L3;
        if (p->rx < -dead)
            b |= 1u << RETRO_DEVICE_ID_JOYPAD_R2;
        if (p->rx > dead)
            b |= 1u << RETRO_DEVICE_ID_JOYPAD_R3;
        if (id == RETRO_DEVICE_ID_JOYPAD_MASK)
            return (int16_t)(b & 0xffff);
        return id < 16 ? (int16_t)((b >> id) & 1) : 0;
    }
#endif
#if defined(STATION_STEREO)
        if (core == &GEARSYSTEM)
        {
            /* The Master System's pad has no Start: its games start with button 1. Options is button 1, a tap of the touchpad (Select)
             * the console's Pause button (Gearsystem's Start). Gearsystem's Select is the console's Reset: never sent */
            const uint32_t start = 1u << RETRO_DEVICE_ID_JOYPAD_START, select = 1u << RETRO_DEVICE_ID_JOYPAD_SELECT;
            const uint32_t in = p->buttons & 0xffff;
            uint32_t b = in & ~(start | select);
            if (in & start)
                b |= 1u << RETRO_DEVICE_ID_JOYPAD_B;
            if (in & select)
                b |= start;
            if (id == RETRO_DEVICE_ID_JOYPAD_MASK)
                return (int16_t)b;
            return id < 16 ? (int16_t)((b >> id) & 1) : 0;
        }
#endif
        if (id == RETRO_DEVICE_ID_JOYPAD_MASK)
            return (int16_t)(p->buttons & 0xffff);
        return id < 16 ? (int16_t)((p->buttons >> id) & 1) : 0;
    case RETRO_DEVICE_ANALOG:
#if defined(STATION_NAOMI)
        /* Crackin' DJ's fader (the left stick's X to Flycast) on the triggers, so the sticks only spin the
         * turntables: L2 slides it left, R2 right, as far as each is pressed */
        if (naomi_turntables && index == RETRO_DEVICE_INDEX_ANALOG_LEFT && id == RETRO_DEVICE_ID_ANALOG_X)
            return (int16_t)((p->r2 * 128 + (p->r2 >> 1)) - (p->l2 * 128 + (p->l2 >> 1)));
#endif
        if (index == RETRO_DEVICE_INDEX_ANALOG_LEFT)
            return id == RETRO_DEVICE_ID_ANALOG_X ? p->lx : p->ly;
        if (index == RETRO_DEVICE_INDEX_ANALOG_RIGHT)
            return id == RETRO_DEVICE_ID_ANALOG_X ? p->rx : p->ry;
        if (index == RETRO_DEVICE_INDEX_ANALOG_BUTTON)
        {
            /* how far a button is pressed (the NeGcon's I, II and L): the triggers'
             * travel, full for the others */
            if (id == RETRO_DEVICE_ID_JOYPAD_R2)
                return (int16_t)(p->r2 * 128 + (p->r2 >> 1));
            if (id == RETRO_DEVICE_ID_JOYPAD_L2)
                return (int16_t)(p->l2 * 128 + (p->l2 >> 1));
            return id < 16 && ((p->buttons >> id) & 1) ? 0x7fff : 0;
        }
        return 0;
    case RETRO_DEVICE_MOUSE:
#if defined(STATION_NAOMI)
        /* Flycast reads a Naomi game's rotary encoders (trackballs, dials, Crackin' DJ's turntables) as the mouse's
         * motion: the sticks turn them, as far each frame as they are pushed. Crackin' DJ: the left turntable on the
         * left stick, the right one on the right stick, both by pushing up or down; the others: the left stick's X
         * and Y. */
        if (id == RETRO_DEVICE_ID_MOUSE_X || id == RETRO_DEVICE_ID_MOUSE_Y)
        {
            int16_t axis;
            if (naomi_turntables)
                axis = id == RETRO_DEVICE_ID_MOUSE_X ? (int16_t)-p->ly : p->ry;
            else
                axis = id == RETRO_DEVICE_ID_MOUSE_X ? p->lx : p->ly;
            const int dead = 4000, v = axis > dead ? axis - dead : axis < -dead ? axis + dead : 0;
            return (int16_t)((id == RETRO_DEVICE_ID_MOUSE_X ? p->mouse_dx : p->mouse_dy) + v / 640);
        }
#endif
        switch (id)
        {
        case RETRO_DEVICE_ID_MOUSE_X: return p->mouse_dx;
        case RETRO_DEVICE_ID_MOUSE_Y: return p->mouse_dy;
        case RETRO_DEVICE_ID_MOUSE_LEFT: return ((p->buttons >> BTN_R2) | (p->buttons >> BTN_CROSS)) & 1;
        case RETRO_DEVICE_ID_MOUSE_RIGHT: return ((p->buttons >> BTN_L2) | (p->buttons >> BTN_CIRCLE)) & 1;
        default: return 0;
        }
    case RETRO_DEVICE_LIGHTGUN:
        /* the controller as a gun: aimed by SwanStationPS5 (controls.c), R2 fires,
         * L2 or Square reloads (a shot off the screen), Cross / Circle are A / B */
        switch (id)
        {
        case RETRO_DEVICE_ID_LIGHTGUN_SCREEN_X:
#if defined(STATION_STEREO)
            /* Gearsystem scales the aim to its frame's width: with both eyes side by side, the left eye's half */
            if (core == &GEARSYSTEM && stereo_sbs)
                return (int16_t)(((int)p->gun_x - 0x7fff) / 2);
#endif
            return p->gun_x;
        case RETRO_DEVICE_ID_LIGHTGUN_SCREEN_Y: return p->gun_y;
        case RETRO_DEVICE_ID_LIGHTGUN_IS_OFFSCREEN: return p->gun_offscreen;
        case RETRO_DEVICE_ID_LIGHTGUN_TRIGGER: return (p->buttons >> BTN_R2) & 1;
        case RETRO_DEVICE_ID_LIGHTGUN_RELOAD: return ((p->buttons >> BTN_L2) | (p->buttons >> BTN_SQUARE)) & 1;
        case RETRO_DEVICE_ID_LIGHTGUN_AUX_A: return (p->buttons >> BTN_CROSS) & 1;
        case RETRO_DEVICE_ID_LIGHTGUN_AUX_B: return (p->buttons >> BTN_CIRCLE) & 1;
        case RETRO_DEVICE_ID_LIGHTGUN_START: return (p->buttons >> BTN_START) & 1;
        default: return 0;
        }
    default:
        return 0;
    }
}

/* ---------------------------------------------------------------- memory card */

/* One card per game, whichever emulator runs it: <saves>/<serial>_1.mcd,
 * the file the memory card manager shows. The core's card is the frontend's (SAVE_RAM): loaded from that
 * file after retro_load_game, written back when it changes. Station: the core's save RAM, whatever its size up to a
 * memory card's (the PC Engine's backup RAM: 2 KB), as <saves>/<game>STATION_SAVE_SUFFIX. */
static char card_path[SwanStationPS5_PATH_MAX];
static uint8_t card_saved[128 * 1024];
static size_t card_size; /* the core's save RAM, as core_card found it */
static int card_check;

static void card_prepare(const char *serial, const char *game_path)
{
    card_path[0] = '\0';
    if (!game_path[0])
        return; /* the BIOS with no disc: no card of a game to load or write back */
    char name[200], path[SwanStationPS5_PATH_MAX];
    if (serial[0])
        snprintf(name, sizeof(name), "%s" STATION_SAVE_SUFFIX, serial);
    else
    {
        /* no serial known: the game file's name */
        const char *base = strrchr(game_path, '/');
        snprintf(name, sizeof(name), "%.150s", base ? base + 1 : game_path);
        char *dot = strrchr(name, '.');
        if (dot)
            *dot = '\0';
        strncat(name, STATION_SAVE_SUFFIX, sizeof(name) - strlen(name) - 1);
    }
    path_join(card_path, sizeof(card_path), host_paths->saves, name);
    /* older saves name it as the disc spells its ID, sometimes lower case */
    FILE *f = fopen(card_path, "rb");
    if (f)
    {
        fclose(f);
        return;
    }
    for (char *c = name; *c; ++c)
        *c = (char)(*c >= 'A' && *c <= 'Z' ? *c + 32 : *c);
    path_join(path, sizeof(path), host_paths->saves, name);
    if ((f = fopen(path, "rb")) != NULL)
    {
        fclose(f);
        str_copy(card_path, sizeof(card_path), path);
        return;
    }
    /* a card made before the serial was known is named after the game file: it becomes the serial's */
    if (serial[0])
    {
        const char *base = strrchr(game_path, '/');
        char old[200], old_path[SwanStationPS5_PATH_MAX];
        snprintf(old, sizeof(old), "%.150s", base ? base + 1 : game_path);
        char *dot = strrchr(old, '.');
        if (dot)
            *dot = '\0';
        strncat(old, STATION_SAVE_SUFFIX, sizeof(old) - strlen(old) - 1);
        path_join(old_path, sizeof(old_path), host_paths->saves, old);
        if ((f = fopen(old_path, "rb")) != NULL)
        {
            fclose(f);
            if (rename(old_path, card_path) == 0)
                SwanStationPS5_log("host: memory card %s is now %s", old_path, card_path);
            else
                str_copy(card_path, sizeof(card_path), old_path);
        }
    }
}

/* The disc a multi-disc game was left on: <states>/<serial>.disc, the index in the playlist. The next boot starts
 * on it (the core reads the initial image before it loads the game). */
static char disc_path[SwanStationPS5_PATH_MAX];

static void disc_prepare(const char *serial, const char *game_path)
{
    char name[200];
    disc_path[0] = '\0';
    if (!game_path[0])
        return;
    if (serial[0])
        snprintf(name, sizeof(name), "%.150s", serial);
    else
    {
        const char *base = strrchr(game_path, '/');
        snprintf(name, sizeof(name), "%.150s", base ? base + 1 : game_path);
        char *dot = strrchr(name, '.');
        if (dot)
            *dot = '\0';
    }
    strncat(name, ".disc", sizeof(name) - strlen(name) - 1);
    path_join(disc_path, sizeof(disc_path), host_paths->states, name);
}

static void disc_remember(void)
{
    if (!loaded || !disc_path[0] || !disk_available || !disk.get_num_images || !disk.get_image_index ||
        disk.get_num_images() < 2)
        return;
    make_dirs(host_paths->states);
    FILE *f = fopen(disc_path, "w");
    if (!f)
        return;
    fprintf(f, "%u\n", disk.get_image_index());
    fclose(f);
}

static int forced_disc = -1;

void host_set_initial_disc(int index)
{
    forced_disc = index;
}

static void disc_restore(const char *game_path)
{
    const int forced = forced_disc;
    forced_disc = -1; /* for one load only */
    if (forced >= 0 && disk_available && disk.set_initial_image)
    {
        if (forced > 0)
        {
            disk.set_initial_image((unsigned)forced, game_path);
            SwanStationPS5_log("host: starting on disc %d (the one put in)", forced + 1);
        }
        return;
    }
    if (!disc_path[0] || !disk_available || !disk.set_initial_image)
        return;
    FILE *f = fopen(disc_path, "r");
    if (!f)
        return;
    unsigned index = 0;
    bool ok = fscanf(f, "%u", &index) == 1;
    fclose(f);
    if (ok && index > 0 && index < 16)
    {
        disk.set_initial_image(index, game_path);
        SwanStationPS5_log("host: starting on disc %u", index + 1);
    }
}

static uint8_t *core_card(void)
{
    const size_t size = card_path[0] ? core->get_memory_size(RETRO_MEMORY_SAVE_RAM) : 0;
#if defined(SwanStationPS5_STATION)
    if (size > 0 && size <= sizeof(card_saved))
#else
    if (size == sizeof(card_saved))
#endif
    {
        card_size = size;
        return core->get_memory_data(RETRO_MEMORY_SAVE_RAM);
    }
    return NULL;
}

/* The card's file is written by a thread of its own: a write to the console's storage takes 15-25 ms, and a game that
 * keeps changing its save RAM (Virtual Boy Wario Land: every few seconds) had a frame late at each. The frame only
 * copies the card (card_flush); the writer writes the newest copy, write-then-rename as before. */
static pthread_mutex_t card_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t card_wake = PTHREAD_COND_INITIALIZER, card_idle = PTHREAD_COND_INITIALIZER;
static uint8_t card_pending[128 * 1024];
static size_t card_pending_size;
static char card_pending_path[SwanStationPS5_PATH_MAX];
static bool card_has_pending, card_writing, card_failed, card_thread_started;

static void *card_writer(void *unused)
{
    (void)unused;
    static uint8_t data[128 * 1024];
    char path[SwanStationPS5_PATH_MAX], temp[SwanStationPS5_PATH_MAX + 8];
    pthread_mutex_lock(&card_lock);
    for (;;)
    {
        while (!card_has_pending)
            pthread_cond_wait(&card_wake, &card_lock);
        const size_t size = card_pending_size;
        memcpy(data, card_pending, size);
        snprintf(path, sizeof(path), "%s", card_pending_path);
        card_has_pending = false;
        card_writing = true;
        pthread_mutex_unlock(&card_lock);
        snprintf(temp, sizeof(temp), "%s.tmp", path);
        FILE *f = fopen(temp, "wb");
        bool ok = f && fwrite(data, 1, size, f) == size;
        if (f)
            ok = fclose(f) == 0 && ok;
        ok = ok && rename(temp, path) == 0;
        SwanStationPS5_log("host: memory card %s %s", path, ok ? "saved" : "could not be saved");
        pthread_mutex_lock(&card_lock);
        card_writing = false;
        if (!ok)
            card_failed = true; /* the next card_flush hands it over again, changed or not */
        pthread_cond_broadcast(&card_idle);
    }
    return NULL;
}

/* until the writer has written everything handed to it (a game unloading, or its card about to be read) */
static void card_writer_wait(void)
{
    pthread_mutex_lock(&card_lock);
    while (card_has_pending || card_writing)
        pthread_cond_wait(&card_idle, &card_lock);
    pthread_mutex_unlock(&card_lock);
}

static void card_load(void)
{
    card_writer_wait(); /* (the same game again: its last save written first) */
    uint8_t *card = core_card();
    SwanStationPS5_log("host: memory card %s, core size %zu, %s", card_path,
                       core->get_memory_size(RETRO_MEMORY_SAVE_RAM), card ? "in use" : "not available");
    if (!card)
        return;
    FILE *f = fopen(card_path, "rb");
    if (f)
    {
        size_t n = fread(card, 1, card_size, f);
        fclose(f);
        SwanStationPS5_log("host: memory card %s (%s)", card_path, n == card_size ? "loaded" : "short");
    }
    memcpy(card_saved, card, card_size);
}

/* The card, when it has changed (or the last write failed), to the writer; `wait`: and written before this returns */
static void card_flush_now(bool wait)
{
    uint8_t *card = core_card();
    pthread_mutex_lock(&card_lock);
    const bool retry = card_failed;
    card_failed = false;
    if (card && (retry || memcmp(card, card_saved, card_size) != 0))
    {
        if (!card_thread_started)
        {
            pthread_t thread;
            pthread_attr_t attr;
            pthread_attr_init(&attr);
            pthread_attr_setstacksize(&attr, 128 * 1024);
            card_thread_started = pthread_create(&thread, &attr, card_writer, NULL) == 0;
            pthread_attr_destroy(&attr);
            if (card_thread_started)
                pthread_detach(thread);
        }
        memcpy(card_pending, card, card_size);
        card_pending_size = card_size;
        snprintf(card_pending_path, sizeof(card_pending_path), "%s", card_path);
        memcpy(card_saved, card, card_size);
        card_has_pending = true;
        if (card_thread_started)
            pthread_cond_signal(&card_wake);
    }
    const bool alone = !card_thread_started && card_has_pending;
    pthread_mutex_unlock(&card_lock);
    if (alone)
    {
        /* no thread to be had: written here, as it always was */
        char temp[SwanStationPS5_PATH_MAX + 8];
        snprintf(temp, sizeof(temp), "%s.tmp", card_pending_path);
        FILE *f = fopen(temp, "wb");
        bool ok = f && fwrite(card_pending, 1, card_pending_size, f) == card_pending_size;
        if (f)
            ok = fclose(f) == 0 && ok;
        ok = ok && rename(temp, card_pending_path) == 0;
        SwanStationPS5_log("host: memory card %s %s", card_pending_path, ok ? "saved" : "could not be saved");
        pthread_mutex_lock(&card_lock);
        card_has_pending = false;
        card_failed = !ok;
        pthread_mutex_unlock(&card_lock);
    }
    if (wait)
        card_writer_wait();
}

static void card_flush(void)
{
    card_flush_now(false);
}

/* ---------------------------------------------------------------- API */

const char *host_emulator_for(const Settings *settings, const char *serial)
{
    (void)settings, (void)serial;
    return APP_CORE->name;
}

const char *host_core_name(void)
{
    return core->name;
}

static void apply_devices(const Settings *settings);
static void apply_devices_for(bool analog);
static bool devices_analog;   /* the Controller setting the devices were last chosen with */
#if defined(SwanStationPS5_CORE_YMIR)
static bool saturn_pad2_auto;    /* Player 2 controller on Automatic: port 2 empty while no second controller is */
static bool saturn_pad2_plugged; /* what port 2 holds as of the last apply_devices_for: a controller or nothing */
#endif

#if defined(STATION_ROM_EXTENSIONS)
/* A cartridge game in a zip: the file in it with one of the system's extensions (MegaStation's .bin too), else its only
 * file, unpacked into the cache as "<the zip's name>.<its extension>" - the name the saves, states and settings go by
 * stays the zip's. The zip is read whole first (a cartridge's is a few MB): over NFS, one read. The last game unpacked
 * is removed as the next one is. */
#define ZIP_GAME_MAX (64u << 20)

static bool zip_ext_is_rom(const char *ext)
{
#if defined(STATION_MD)
    if (!str_icmp(ext, "bin"))
        return true;
#endif
    for (const char *e = STATION_ROM_EXTENSIONS; *e;)
    {
        const size_t n = strcspn(e, ";");
        if (n && strlen(ext) == n && strncasecmp(ext, e, n) == 0)
            return true;
        e += n + (e[n] == ';');
    }
    return false;
}

/* (NaomiStation: unused, Flycast opens the zip itself) */
__attribute__((unused)) static bool zip_game_unpack(const char *zip, char *out, size_t out_size, char *error, size_t error_size)
{
    struct stat st;
    void *data = NULL;
    size_t size = 0;
    FILE *f = NULL;
    if (stat(zip, &st) == 0 && st.st_size > 0 && (uint64_t)st.st_size <= ZIP_GAME_MAX &&
        (data = malloc((size_t)st.st_size)) != NULL && (f = fopen(zip, "rb")) != NULL)
        size = fread(data, 1, (size_t)st.st_size, f) == (size_t)st.st_size ? (size_t)st.st_size : 0;
    if (f)
        fclose(f);
    mz_zip_archive archive;
    memset(&archive, 0, sizeof(archive));
    if (!size || !mz_zip_reader_init_mem(&archive, data, size, 0))
    {
        free(data);
        snprintf(error, error_size, "%s", tr("This zip couldn't be read"));
        SwanStationPS5_log("host: %s: not a zip that can be read (%lld bytes)", zip, (long long)st.st_size);
        return false;
    }
    const mz_uint count = mz_zip_reader_get_num_files(&archive);
    int pick = -1, files = 0, only = -1;
    bool disc = false;
    for (mz_uint i = 0; i < count; ++i)
    {
        mz_zip_archive_file_stat fs;
        if (!mz_zip_reader_file_stat(&archive, i, &fs) || fs.m_is_directory)
            continue;
        ++files;
        only = (int)i;
        static const char *const disc_exts[] = {"cue", "iso", "chd", "ccd", "mds", "toc", "img", "m3u"};
        for (size_t k = 0; k < sizeof(disc_exts) / sizeof(disc_exts[0]); ++k)
            disc |= !str_icmp(path_ext(fs.m_filename), disc_exts[k]);
        if (pick < 0 && fs.m_uncomp_size <= ZIP_GAME_MAX && zip_ext_is_rom(path_ext(fs.m_filename)))
            pick = (int)i;
    }
    if (pick < 0 && files == 1)
        pick = only;
    if (disc) /* a CD's image (MegaStation: its .bin isn't a cartridge then) */
    {
        mz_zip_reader_end(&archive);
        free(data);
        snprintf(error, error_size, "%s", tr("CD games in ZIP files are not supported. Use CHD instead"));
        SwanStationPS5_log("host: %s: a CD game's image, not played from a zip", zip);
        return false;
    }
    mz_zip_archive_file_stat fs;
    if (pick < 0 || !mz_zip_reader_file_stat(&archive, (mz_uint)pick, &fs) || fs.m_uncomp_size > ZIP_GAME_MAX)
    {
        mz_zip_reader_end(&archive);
        free(data);
        snprintf(error, error_size, "%s", tr("There's no game in this zip that this app plays"));
        SwanStationPS5_log("host: %s: no %s file in it (%d files)", zip, STATION_ROM_EXTENSIONS, files);
        return false;
    }
    char dir[SwanStationPS5_PATH_MAX], name[256];
    path_join(dir, sizeof(dir), host_paths->cache, "zip-game");
    make_dirs(dir);
    DIR *d = opendir(dir); /* the last one */
    for (struct dirent *e; d && (e = readdir(d));)
        if (e->d_name[0] != '.')
        {
            path_join(out, out_size, dir, e->d_name);
            remove(out);
        }
    if (d)
        closedir(d);
    const char *base = strrchr(zip, '/');
    snprintf(name, sizeof(name), "%.200s", base ? base + 1 : zip);
    char *dot = strrchr(name, '.');
    if (dot)
        *dot = '\0';
    const char *ext = path_ext(fs.m_filename);
    if (ext[0])
        snprintf(name + strlen(name), sizeof(name) - strlen(name), ".%.16s", ext);
    path_join(out, out_size, dir, name);
    const bool ok = mz_zip_reader_extract_to_file(&archive, (mz_uint)pick, out, 0);
    mz_zip_reader_end(&archive);
    free(data);
    if (!ok)
    {
        remove(out);
        snprintf(error, error_size, "%s", tr("This zip couldn't be read"));
        SwanStationPS5_log("host: %s: %s couldn't be unpacked", zip, fs.m_filename);
        return false;
    }
    SwanStationPS5_log("host: %s: playing %s (%u KB) from it", zip, fs.m_filename, (unsigned)(fs.m_uncomp_size >> 10));
    return true;
}
#endif

#if defined(STATION_STEREO)
static char stereo_set_path[SwanStationPS5_PATH_MAX]; /* host_set_arcade_set's, for the next host_load */

void host_set_arcade_set(const char *path)
{
    str_copy(stereo_set_path, sizeof(stereo_set_path), path ? path : "");
}
#endif

bool host_load(const char *game_path, const char *serial, const Paths *paths, const Settings *settings,
               char *error, size_t error_size)
{
    host_unload();
    host_paths = paths;
#if defined(STATION_XBASED)
    {
        void xbased_retro_chihiro_free_play(bool on);
        void xbased_retro_chihiro_render_scale(int scale);
        xbased_retro_chihiro_free_play(settings && settings->free_play);
    {
        /* Auto (0): by the TV's mode, 4x on 4K, 3x on 1440p, 2x below; else Native..4x (1..4) */
        int pick = settings ? settings->xbased_res : 0, sh = plat_screen_height();
        int scale = pick >= 1 && pick <= 4 ? pick : sh >= 2160 ? 4 : sh >= 1440 ? 3 : 2;
        xbased_retro_chihiro_render_scale(scale);
    }
    }
#endif
#if defined(STATION_STEREO)
    /* an arcade game's other ROM set, chosen as it started: played as its own game (its saves its own); kept for a
     * restart of the same game, never given to another */
    if (stereo_set_path[0] && game_path && game_path[0])
    {
        const StereoArcadeSet *own = stereo_arcade_set(game_path), *chosen = stereo_arcade_set(stereo_set_path);
        if (own && chosen && !strcmp(own->key, chosen->key))
        {
            static char chosen_set[SwanStationPS5_PATH_MAX];
            str_copy(chosen_set, sizeof(chosen_set), stereo_set_path);
            SwanStationPS5_log("host: %s: playing its ROM set %s", game_path, chosen_set);
            game_path = chosen_set;
        }
    }
#endif
#if defined(STATION_PCE) || defined(STATION_MD) || defined(SwanStationPS5_CORE_YMIR) || defined(STATION_SNES)
    bios_unzip(paths->bios); /* a BIOS zip added since: the core (Ymir looks itself) finds its files */
#endif
    str_copy(loading_path, sizeof(loading_path), game_path);
#if defined(STATION_NAOMI)
    {
        const char *slash = strrchr(game_path ? game_path : "", '/');
        naomi_turntables = !strncasecmp(slash ? slash + 1 : (game_path ? game_path : ""), "crackndj", 8);
    }
#endif
    /* (NaomiStation, ChihiroStation: the core reads MAME's sets from the zips themselves, its parent's and the BIOS's
     * too: never unpacked) */
#if defined(STATION_ROM_EXTENSIONS) && !defined(STATION_MAME_FOLDER)
    static char unzipped[SwanStationPS5_PATH_MAX];
#if defined(STATION_STEREO)
    if (!str_icmp(path_ext(game_path), "zip") && !stereo_arcade(game_path))
#elif defined(STATION_ODIN)
    if (false) /* a MAME set: Odin opens the zip itself (and its shared sets beside it), by the game list's CRCs */
#else
    if (!str_icmp(path_ext(game_path), "zip"))
#endif
    {
        if (!zip_game_unpack(game_path, unzipped, sizeof(unzipped), error, error_size))
            return false;
        game_path = unzipped; /* its name is the zip's: the saves and states are the same */
    }
#endif
    core = APP_CORE;
#if defined(STATION_STEREO)
    core = stereo_core_for(game_path);
    SwanStationPS5_log("host: %s with %s", game_path, core->name);
    /* a 3D game that starts in 2D: its 3D switched on (STEREO_GAMES), by the name on the shelf (the zip's, or the file's) */
    stereo_game = stereo_game_for(loading_path);
    stereo_frames = 0;
    stereo_rotation = 0; /* (until the core asks: MAME, for a vertical game) */
    stereo_pair = false;
    stereo_rgb_set_delay(stereo_game ? stereo_game->delay : 0);
    stereo_rgb_set_shared_rows(stereo_game ? (unsigned)stereo_game->shared_from : 0);
    if (stereo_game)
        SwanStationPS5_log("host: %s: its 3D switched on", stereo_game->name);
    SwanStationPS5_log("3D: eye alignment %+d px (%s)", settings->stereo_shift, stereo_log_name());
#endif
#if defined(STATION_MD) && defined(STATION_VR)
    if (segavr)
        SwanStationPS5_log("Sega VR: eye alignment %+d px", settings->stereo_shift);
#endif
    SwanStationPS5_log("host: emulator %s", core->name);
    card_prepare(serial ? serial : "", game_path);
    disc_prepare(serial ? serial : "", game_path);
    option_count = 0;
    disk_available = false;
    lid_open_frames = 0;
    frame_data = NULL;
    pixel_format = RETRO_PIXEL_FORMAT_0RGB1555;
    rumble_scale = settings->vibration * 0.25f;
    rumble_feel = settings->rumble_feel;
    memset(analog_on, 0, sizeof(analog_on)); /* a DualShock starts in digital mode */
    memset(rumble_strong, 0, sizeof(rumble_strong));
    memset(rumble_weak, 0, sizeof(rumble_weak));
    session_renderer = settings->renderer;
#if defined(STATION_NAOMI)
    {
        const char *path = game_path ? game_path : "", *base = strrchr(path, '/');
        snprintf(naomi_set, sizeof(naomi_set), "%s", base ? base + 1 : path);
        char *dot = strrchr(naomi_set, '.');
        if (dot)
            *dot = '\0';
    }
#endif
    apply_settings_to_options(settings);
#if defined(STATION_EMU_THREAD)
    emu_mode = settings->emu_thread % 3;
    emu_skip = 180; /* Automatic measures from the game's fourth second */
    emu_measure_us = 0;
    emu_measured = 0;
    emu_thread_us = 0;
    emu_thread_frames = 0;
#endif
#if defined(STATION_PCE)
    pce_system_dir[0] = '\0';
    {
        const char *ext = strrchr(game_path, '.');
        const bool hucard = ext && (!str_icmp(ext, ".pce") || !str_icmp(ext, ".sgx"));
        if (game_path[0] && !hucard && !pce_prepare_bios(game_path, settings->pce_syscard, error, error_size))
            return false;
    }
#elif defined(STATION_MD)
    md_system_dir[0] = '\0';
    md_core_message[0] = '\0';
    if (game_path[0] && !md_prepare_bios(game_path, error, error_size))
        return false;
#elif defined(STATION_SNES)
    snes_prepare_firmware();
#endif

#define STEP(s) (SwanStationPS5_log("host: %s", s), ps5_crash_step(s))
    STEP("retro_set_environment");
    core->set_environment(environment);
#if defined(STATION_STEREO)
    /* Mesen makes its video, sound and input handlers in retro_init and hands the callbacks to them as they're set: it
     * wants retro_init first, as RetroArch calls them (set before it, they reached nothing: a crash). MAME is given
     * them in the same order, as it was tried on the PC (tests/mame_stereo_test.c) */
    const bool init_first = core == &MESEN || STEREO_MAME;
    if (init_first)
    {
        STEP("retro_init");
        core->init();
    }
#else
    const bool init_first = false;
#endif
    core->set_video_refresh(video_cb);
    core->set_audio_sample(audio_cb);
    core->set_audio_sample_batch(audio_batch_cb);
    core->set_input_poll(input_poll_cb);
    core->set_input_state(input_state_cb);
    if (!init_first)
    {
        STEP("retro_init");
        core->init();
    }

    /* the controllers go in before the game boots: it asks what is plugged in only at the start, so a
     * NeGcon put in afterwards isn't noticed until the pad is changed again */
    multitap = settings->multitap;
    apply_devices(settings);
    STEP("retro_load_game");
    disc_restore(game_path);
    struct retro_game_info info = {game_path, NULL, 0, NULL};
#if defined(STATION_VB)
    /* Beetle VB takes the cartridge from memory, not from its path (need_fullpath false): read it whole (a Virtual Boy
     * cartridge is 2 MB at most in practice; up to 16 MB is accepted). Kept until the next game: the core reads it
     * as it loads. */
    {
        static uint8_t *vb_rom;
        free(vb_rom);
        vb_rom = NULL;
        FILE *f = fopen(game_path, "rb");
        long size = -1;
        if (f && fseek(f, 0, SEEK_END) == 0)
            size = ftell(f);
        if (f && size > 0 && size <= (16l << 20) && fseek(f, 0, SEEK_SET) == 0 && (vb_rom = malloc((size_t)size)) &&
            fread(vb_rom, 1, (size_t)size, f) == (size_t)size)
        {
            info.data = vb_rom;
            info.size = (size_t)size;
        }
        if (f)
            fclose(f);
        if (!info.data)
        {
            SwanStationPS5_log("host: couldn't read %s (%ld bytes)", game_path, size);
            snprintf(error, error_size, "The game file couldn't be read.");
            core->deinit();
            return false;
        }
    }
#endif
    sbi_missing = false;
    core_stopped = false;
#if defined(STATION_ODIN)
    odin_core_message[0] = '\0';
#endif
    if (!load_game_drawing(&info))
    {
        snprintf(error, error_size, "%s",
                 sbi_missing ? "This game has libcrypt protection: put its .sbi file next to the disc."
                             : "The core could not load this game.");
#if defined(STATION_ODIN)
        if (odin_core_message[0])
            snprintf(error, error_size, "%s", odin_core_message);
#endif
#if defined(STATION_MD)
        if (md_core_message[0])
            snprintf(error, error_size, "%s", md_core_message);
#endif
        core->deinit();
        return false;
    }
#if defined(SwanStationPS5_VULKAN)
    if (hw_requested && !hw_start(error, error_size))
    {
        SwanStationPS5_log("%s", error);
        hw_stop();
        core->unload_game();
        core->deinit();
        return false;
    }
#endif
    STEP("retro_get_system_av_info");
    core->get_system_av_info(&av_info);
    apply_devices(settings); /* again, in case loading changed them */
    loaded = true;
    state_size = 0;
#if defined(STATION_EMU_THREAD)
    slow_logged = 0;
#endif
    card_load();
    STEP("running");
#undef STEP
    SwanStationPS5_log("loaded %s: %.3f fps, %.0f Hz, base %ux%u", game_path, av_info.timing.fps,
              av_info.timing.sample_rate, av_info.geometry.base_width,
              av_info.geometry.base_height);
    return true;
}

#if defined(STATION_EMU_THREAD)
/* The emulation thread. A game too heavy to emulate and present in one 60 Hz frame (bsnes's SA-1 and Super FX games,
 * cycle-accurate) runs on a core of its own: each frame, host_run_frame waits for the frame in progress, hands its
 * picture and sound over, and starts the next with the buttons held now, while the main thread shows the one handed
 * over. Full speed, one frame later on screen (half that at 120 Hz). Settings > System > Emulation thread: Automatic
 * (the default) moves a game there once it's measured too heavy, for the rest of the session; On, Off. */
static pthread_t emu_thread;
static pthread_mutex_t emu_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t emu_cond = PTHREAD_COND_INITIALIZER;
static bool emu_running, emu_quit, emu_job; /* emu_job: a frame asked for or being run */
/* Automatic: every game's frames on the thread, but each one waited for and shown in the same refresh (no frame
 * later on screen): bsnes kept off the main thread, which the PS5 now and then sets aside for 20 ms (a 9.5 ms frame
 * taking 30: late), on a core of its own. A game measured too heavy for that goes on to run a frame ahead */
static bool emu_same_frame;
static uint64_t emu_heavy_sum;
static int emu_heavy_frames;
static uint64_t emu_job_us; /* the core's own time for the thread's last frame */
static uint64_t emu_job_cpu_us; /* of it, on a CPU */
#define EMU_HEAVY_US 13500 /* a game whose frames take longer, on average, than this leaves too little for the rest */

static void *emu_main(void *arg)
{
    (void)arg;
    pthread_mutex_lock(&emu_lock);
    for (;;)
    {
        while (!emu_job && !emu_quit)
            pthread_cond_wait(&emu_cond, &emu_lock);
        if (emu_quit)
            break;
        pthread_mutex_unlock(&emu_lock);
        const uint64_t start = plat_ticks_us(), cpu_start = thread_cpu_us();
        run_core();
        const uint64_t took = plat_ticks_us() - start, cpu = thread_cpu_us() - cpu_start;
        pthread_mutex_lock(&emu_lock);
        emu_job_us = took;
        emu_job_cpu_us = cpu;
        emu_job = false;
        pthread_cond_broadcast(&emu_cond);
    }
    pthread_mutex_unlock(&emu_lock);
    return NULL;
}

/* the frame in progress finished: the core can be touched again */
static void emu_sync(void)
{
    if (!emu_running)
        return;
    pthread_mutex_lock(&emu_lock);
    while (emu_job)
        pthread_cond_wait(&emu_cond, &emu_lock);
    pthread_mutex_unlock(&emu_lock);
}

static bool emu_start(void)
{
    if (emu_running)
        return true;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 2u << 20);
    emu_quit = false;
    emu_job = false;
    const bool ok = pthread_create(&emu_thread, &attr, emu_main, NULL) == 0;
    pthread_attr_destroy(&attr);
    if (!ok)
    {
        SwanStationPS5_log("host: the emulation thread couldn't start: frames stay on the main thread");
        return false;
    }
    emu_running = true;
    /* what is on screen now, in a buffer of the host's: the core's own is written again by the next frame */
    if (frame_data && frame_h)
    {
        const size_t bytes = frame_pitch * frame_h;
        uint8_t *copy = realloc(emu_front, bytes);
        if (copy)
        {
            memcpy(copy, frame_data, bytes);
            emu_front = copy;
            emu_front_cap = bytes;
            frame_data = emu_front;
        }
    }
    emu_audio_frames = 0;
    emu_back_new = false;
    emu_threaded = true;
    return true;
}

static void emu_stop(void)
{
    if (!emu_running)
        return;
    emu_same_frame = false;
    emu_sync();
    pthread_mutex_lock(&emu_lock);
    emu_quit = true;
    pthread_cond_broadcast(&emu_cond);
    pthread_mutex_unlock(&emu_lock);
    pthread_join(emu_thread, NULL);
    emu_running = false;
    emu_threaded = false;
}

/* the finished frame's picture and sound, handed to the main thread */
static void emu_publish(void)
{
    if (emu_back_new)
    {
        uint8_t *t = emu_front;
        size_t cap = emu_front_cap;
        emu_front = emu_back;
        emu_front_cap = emu_back_cap;
        emu_back = t;
        emu_back_cap = cap;
        frame_data = emu_front;
        frame_w = emu_back_w;
        frame_h = emu_back_h;
        frame_pitch = emu_back_pitch;
        frame_fresh = true;
        emu_back_new = false;
    }
    int16_t mixed[2 * 1024];
    for (size_t done = 0; done < emu_audio_frames;)
    {
        const size_t n = emu_audio_frames - done < 1024 ? emu_audio_frames - done : 1024;
        memcpy(mixed, emu_audio + done * 2, n * 4);
        sfx_mix(mixed, n);
        plat_audio_push(mixed, n);
        done += n;
    }
    emu_audio_frames = 0;
}
#else
static void emu_sync(void)
{
}
#endif

/* A game measured too heavy to be waited for in its refresh, so run a frame ahead on the emulation thread (a Super FX
 * game on bsnes): its frames come unevenly, and the main loop keeps more sound queued for it */
bool host_frame_ahead(void)
{
#if defined(STATION_EMU_THREAD)
    return emu_threaded && !emu_same_frame;
#else
    return false;
#endif
}

static void (*load_frame)(float progress);

void host_set_load_frame(void (*frame)(float progress))
{
    load_frame = frame;
}

#if defined(STATION_NAOMI)
#include <SDL2/SDL.h>
/* Flycast loads the game (its ROMs, its GD-ROM decrypted) on a thread of its own, as its own front end does, while the
 * app draws the loading bar from flycast_load_progress (tools/flycast-ps5.patch) */
float flycast_load_progress(void);
static const struct retro_game_info *load_info;
static SDL_atomic_t load_done;
static bool load_ok;

static int load_main(void *unused)
{
    (void)unused;
    load_ok = core->load_game(load_info);
    SDL_AtomicSet(&load_done, 1);
    return 0;
}

static bool load_game_drawing(const struct retro_game_info *info)
{
    if (!load_frame)
        return core->load_game(info);
    load_info = info;
    load_ok = false;
    SDL_AtomicSet(&load_done, 0);
    SDL_Thread *t = SDL_CreateThreadWithStackSize(load_main, "game-load", 16u << 20, NULL);
    if (!t)
        return core->load_game(info);
    while (!SDL_AtomicGet(&load_done))
        load_frame(flycast_load_progress());
    SDL_WaitThread(t, NULL);
    return load_ok;
}
#else
static bool load_game_drawing(const struct retro_game_info *info)
{
    return core->load_game(info);
}
#endif

void host_unload(void)
{
    if (!loaded)
        return;
#if defined(STATION_EMU_THREAD)
    emu_stop();
#endif
    card_flush_now(true); /* written before the game goes */
    disc_remember();
    core->unload_game();
#if defined(SwanStationPS5_VULKAN)
    hw_stop();
#endif
    core->deinit();
    loaded = false;
    state_size = 0;
    frame_data = NULL;
#if defined(STATION_VB)
    stereo_reset();
#endif
    for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
        plat_rumble(i, 0, 0);
}

bool host_loaded(void)
{
    return loaded;
}

bool host_core_stopped(void)
{
    return loaded && core_stopped;
}

void *host_memory_data(unsigned id)
{
    emu_sync();
    return loaded ? core->get_memory_data(id) : NULL;
}

size_t host_memory_size(unsigned id)
{
    emu_sync();
    return loaded ? core->get_memory_size(id) : 0;
}

const struct retro_memory_map *host_memory_map(void)
{
    return loaded && memory_map.num_descriptors ? &memory_map : NULL;
}

void host_set_pads(const PadState pads[SwanStationPS5_MAX_PADS])
{
    memcpy(pad_state, pads, sizeof(pad_state));
#if defined(SwanStationPS5_CORE_YMIR)
    /* a second controller connected or gone while a game runs: port 2 plugged in or emptied with it (Automatic) */
    if (loaded && core == &YMIR && saturn_pad2_auto && pad_state[1].connected != saturn_pad2_plugged)
    {
        emu_sync();
        apply_devices_for(devices_analog);
        SwanStationPS5_log("host: port 2 %s (a second controller %s)", saturn_pad2_plugged ? "plugged in" : "emptied",
                           saturn_pad2_plugged ? "connected" : "gone");
    }
#endif
#if defined(STATION_PCE)
    /* a second controller connected while a game runs: the Turbo Tap goes in, so player 2 plays (it stays in after) */
    if (loaded && core == &GEARGRAFX && !pce_tap && pad_state[1].connected)
    {
        emu_sync();
        pce_tap = true;
        set_option("geargrafx_turbotap", "Enabled");
        SwanStationPS5_log("host: the Turbo Tap plugged in (a second controller connected)");
    }
    /* TurboStation's turbo buttons, with the two-button pad: Square presses II (Cross) and Triangle I (Circle) over and
     * over, pce_turbo_rate times a second, held down half of each beat */
    if (pce_turbo && !pce_six_button)
    {
        const bool down = ((turbo_frame * (unsigned)pce_turbo_rate * 2u) / 60u) % 2u == 0;
        for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
        {
            uint32_t *b = &pad_state[i].buttons;
            const bool square = (*b & BIT(BTN_SQUARE)) != 0, triangle = (*b & BIT(BTN_TRIANGLE)) != 0;
            *b &= ~(BIT(BTN_SQUARE) | BIT(BTN_TRIANGLE));
            if (square && down)
                *b |= BIT(BTN_CROSS);
            if (triangle && down)
                *b |= BIT(BTN_CIRCLE);
        }
    }
#elif defined(STATION_MD)
    /* MegaStation: the six-button pad's A B C on Square Cross Circle, X Y Z on L1 Triangle R1. BlastEm reads A from
     * libretro's B, B from A, C from R, X from Y, Y from X and Z from L (as RetroArch lays out a SNES-style pad). */
    for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
    {
        const uint32_t in = pad_state[i].buttons;
        uint32_t out = in & ~(BIT(BTN_SQUARE) | BIT(BTN_CROSS) | BIT(BTN_CIRCLE) | BIT(BTN_L1) | BIT(BTN_TRIANGLE) |
                              BIT(BTN_R1));
        if (in & BIT(BTN_SQUARE))
            out |= BIT(RETRO_DEVICE_ID_JOYPAD_B); /* A */
        if (in & BIT(BTN_CROSS))
            out |= BIT(RETRO_DEVICE_ID_JOYPAD_A); /* B */
        if (in & BIT(BTN_CIRCLE))
            out |= BIT(RETRO_DEVICE_ID_JOYPAD_R); /* C */
        if (in & BIT(BTN_L1))
            out |= BIT(RETRO_DEVICE_ID_JOYPAD_Y); /* X */
        if (in & BIT(BTN_TRIANGLE))
            out |= BIT(RETRO_DEVICE_ID_JOYPAD_X); /* Y */
        if (in & BIT(BTN_R1))
            out |= BIT(RETRO_DEVICE_ID_JOYPAD_L); /* Z */
        pad_state[i].buttons = out;
    }
#endif
}

void host_run_frame(void)
{
    if (!loaded)
        return;
#if defined(STATION_MD) && defined(STATION_VR)
    /* where the player's head points, to the Sega VR headset: the compass's degrees, and up (read by the emulation
     * when the game reads the headset; a frame late at most) */
    if (segavr)
    {
        /* (its yaw grows as the head turns left: Nuclear Rush turns by 359 minus it) */
        float compass = fmodf(-segavr_right, 360.0f);
        md_retro_segavr_set_head(compass < 0 ? compass + 360.0f : compass, segavr_up);
    }
#endif
    if (lid_open_frames > 0 && --lid_open_frames == 0 && disk_available)
    {
        emu_sync(); /* not while a frame runs on the emulation thread: the drive is changed under it */
        disk.set_eject_state(false); /* the disc change, completed */
    }
#if defined(STATION_EMU_THREAD)
    if (emu_mode == 1 && !emu_running && emu_start())
        SwanStationPS5_log("host: emulation thread on (Settings > System)");
    if (emu_mode == 0 && !emu_running && !speculative)
    {
        emu_same_frame = true;
        emu_heavy_sum = 0;
        emu_heavy_frames = -120; /* past its first seconds (loading) */
        if (emu_start())
            SwanStationPS5_log("host: emulation thread on, each frame shown as it's made (Automatic)");
    }
    if (emu_threaded && emu_same_frame && !speculative)
    {
        /* the frame run now, on the thread, and waited for: shown in this very refresh */
        memcpy(emu_pads, pad_state, sizeof(emu_pads));
        pthread_mutex_lock(&emu_lock);
        emu_job = true;
        pthread_cond_broadcast(&emu_cond);
        pthread_mutex_unlock(&emu_lock);
        emu_sync();
        slow_frame_check(emu_job_us, emu_job_cpu_us, "emulation thread");
        emu_publish();
        if (emu_job_us > run_worst_us)
            run_worst_us = emu_job_us;
        if (++card_check >= 120)
        {
            card_check = 0;
            card_flush();
        }
        if (++emu_heavy_frames > 0)
        {
            emu_heavy_sum += emu_job_us;
            if (emu_heavy_frames >= 120)
            {
                const uint64_t average = emu_heavy_sum / (uint64_t)emu_heavy_frames;
                emu_heavy_sum = 0;
                emu_heavy_frames = 0;
                if (average > EMU_HEAVY_US)
                {
                    emu_same_frame = false; /* from the next frame: one ahead */
                    SwanStationPS5_log("host: %.1f ms a frame: this game runs a frame ahead on the emulation thread "
                                       "(Automatic)",
                                       average / 1000.0);
                }
            }
        }
        return;
    }
    if (emu_threaded)
    {
        emu_sync(); /* the frame started last time */
        slow_frame_check(emu_job_us, emu_job_cpu_us, "emulation thread, a frame ahead");
        emu_publish();
        if (++card_check >= 120)
        {
            card_check = 0;
            card_flush();
        }
        emu_thread_us += emu_job_us;
        if (++emu_thread_frames >= 600)
        {
            SwanStationPS5_log("host: emulation thread: %.1f ms a frame", emu_thread_us / 1000.0 / emu_thread_frames);
            emu_thread_us = 0;
            emu_thread_frames = 0;
        }
        memcpy(emu_pads, pad_state, sizeof(emu_pads));
        pthread_mutex_lock(&emu_lock);
        emu_job = true;
        pthread_cond_broadcast(&emu_cond);
        pthread_mutex_unlock(&emu_lock);
        return;
    }
    const uint64_t run_start = plat_ticks_us(), cpu_start = thread_cpu_us();
    run_core();
    if (plat_ticks_us() - run_start > run_worst_us)
        run_worst_us = plat_ticks_us() - run_start;
    slow_frame_check(plat_ticks_us() - run_start, thread_cpu_us() - cpu_start, "main thread");
    if (emu_mode == 0 && !speculative && false) /* (Automatic now starts the thread at once, above) */
    {
        /* Automatic: the game's frames measured, past its first seconds (loading); 2 s of them at a time */
        if (emu_skip > 0)
            --emu_skip;
        else
        {
            emu_measure_us += plat_ticks_us() - run_start;
            if (++emu_measured >= 120)
            {
                const uint64_t average = emu_measure_us / (uint64_t)emu_measured;
                emu_measure_us = 0;
                emu_measured = 0;
                if (average > EMU_HEAVY_US && emu_start())
                    SwanStationPS5_log("host: %.1f ms a frame: this game moves to the emulation thread (Automatic)",
                                       average / 1000.0);
            }
        }
    }
#else
    run_core();
#endif
#if defined(STATION_PCE)
    ++turbo_frame;
#endif
    if (++card_check >= 120) /* every 2 s: games write a save in a burst */
    {
        card_check = 0;
        card_flush();
    }
}

#if defined(STATION_XBASED)
void app_restart_into_state(const char *state_path);
#endif

void host_reset(void)
{
#if defined(STATION_EMBEDDED)
    if (embedded_host_active())
    {
        embedded_host_reset();
        return;
    }
#endif
    emu_sync();
#if defined(STATION_XBASED)
    /* xbased can't start its game again in this process: the title starts again with it (main.c) */
    if (loaded)
        app_restart_into_state(NULL);
    return;
#endif
    if (loaded)
        core->reset();
}

/* Which controller is in each port: the DualShock or digital pad, then a NeGcon, a mouse or a light gun
 * over it. Also while a game runs: the core builds the controllers again on the next frame. */
#if defined(SwanStationPS5_CORE_YMIR)
/* YmirStation: the Saturn controller in each port (Settings > Controls): the Control Pad, the 3D Control Pad (analog),
 * the Arcade Racer (analog subclass 1) or, in port 1, the Virtua Gun (aimed by controls.c, as gun_device says) */
static int saturn_pads[2];
#endif


static void apply_devices_for(bool analog)
{
    devices_analog = analog;
#if defined(SwanStationPS5_CORE_YMIR)
    if (core == &YMIR)
    {
        /* by controls_saturn_pad's SATURN_*: Control Pad, 3D Control Pad, Virtua Gun (a second one in port 2: player 2's,
         * aimed by the second controller), Arcade Racer */
        static const unsigned devices[2][5] = {
            {RETRO_DEVICE_JOYPAD, RETRO_DEVICE_ANALOG, RETRO_DEVICE_LIGHTGUN, RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_ANALOG, 1),
             RETRO_DEVICE_JOYPAD},
            {RETRO_DEVICE_JOYPAD, RETRO_DEVICE_ANALOG, RETRO_DEVICE_LIGHTGUN, RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_ANALOG, 1),
             RETRO_DEVICE_NONE},
        };
        saturn_pad2_plugged = pad_state[1].connected;
        for (unsigned port = 0; port < 2; ++port)
        {
            unsigned device = devices[port][(unsigned)saturn_pads[port] % 5];
            if (port == 1 && saturn_pad2_auto && !saturn_pad2_plugged)
                device = RETRO_DEVICE_NONE; /* as on a Saturn with one controller: nothing in port 2 */
            if (device == RETRO_DEVICE_LIGHTGUN && !gun_device)
                device = RETRO_DEVICE_JOYPAD; /* (no gun aimed: the Control Pad) */
            core->set_controller_port_device(port, device);
        }
        return;
    }
#elif defined(STATION_PCE)
    if (core == &GEARGRAFX)
    {
        /* the PC Engine's pad in each of the Turbo Tap's five ports (plugged in with a second controller, even while a
         * game runs: apply_pce_options): the two-button one, or the Avenue Pad 6 (Geargrafx's joypad subclass 2) */
        (void)analog;
        const unsigned device = RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_JOYPAD, (pce_six_button ? 2 : 0));
        for (unsigned port = 0; port < 5u; ++port)
            core->set_controller_port_device(port, device);
        return;
    }
#elif defined(STATION_SNES)
    if (core == &BSNES)
    {
        /* the SNES pad in port 1, and in port 2 or the Super Multitap there (players 2 to 4). The PS5 pad's buttons are
         * where the SNES's are ({Cross} B, {Circle} A, {Square} Y, {Triangle} X, L1 L, R1 R): no remapping. */
        (void)analog;
        /* port 1: player 1's pad (with a light gun too: the gun games' menus are worked from it, as their manuals say),
         * or the SNES Mouse */
        core->set_controller_port_device(0, special_device == 2 ? RETRO_DEVICE_MOUSE : RETRO_DEVICE_JOYPAD);
        /* the Justifier: the pair (bsnes's Justifiers, subclass 2), the second aimed by player 2 */
        core->set_controller_port_device(1, gun_device ? RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, (gun_device == 2 ? 2 : 0))
                                            : multitap ? RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_JOYPAD, 0)
                                                       : RETRO_DEVICE_JOYPAD);
        if (gun_device)
            SwanStationPS5_log("host: the %s in port 2, aimed by player 1's controller%s",
                               gun_device == 2 ? "Justifiers" : "Super Scope",
                               gun_device == 2 ? " (the second by player 2's)" : "");
        if (special_device == 2)
            SwanStationPS5_log("host: the SNES Mouse in port 1 (the touchpad)");
        return;
    }
#elif defined(STATION_MD)
    if (core == &BLASTEM)
    {
        /* a pad in each of the two ports (six-button: apply_md_options), or a light gun in port 2 (an option too) */
        (void)analog;
        for (unsigned port = 0; port < 2u; ++port)
            core->set_controller_port_device(port, RETRO_DEVICE_JOYPAD);
        if (gun_device)
            SwanStationPS5_log("host: the %s in port 2, aimed by player 1's controller%s",
                               gun_device == 2 ? "Justifiers" : "Menacer",
                               gun_device == 2 ? " (the second by player 2's)" : "");
        return;
    }
#elif defined(STATION_STEREO)
    /* the console's own pad in both ports, for both cores: Gearsystem's Master System pad (its joypad subclass 0) and
     * Mesen's standard controller (the same number). Not the analog default below: to Gearsystem, analog subclass 1 is
     * the Sports Pad, a trackball (the D-pad did nothing) */
    (void)analog;
    /* MAME: its own pad, as it comes (Continental Circus's wheel on the left stick, its pedal on R2, the brake on L2;
     * a tap of the touchpad (Select) is the coin slot and Options the start button) */
    for (unsigned port = 0; port < 2u; ++port)
        core->set_controller_port_device(port, RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_JOYPAD, 0));
    if (gun_device && core == &GEARSYSTEM)
    {
        /* Sega's Light Phaser in port 1 (Gearsystem's lightgun subclass 0), aimed by tilting player 1's controller */
        core->set_controller_port_device(0, RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, 0));
        SwanStationPS5_log("host: the Light Phaser in port 1, aimed by player 1's controller");
    }
    return;
#elif defined(STATION_VB)
    if (core == &BEETLE_VB)
    {
        /* the Virtual Boy's one controller (its two D-pads: input_state_cb) */
        (void)analog;
        core->set_controller_port_device(0, RETRO_DEVICE_JOYPAD);
        return;
    }
#endif
    /* DualShock starts in digital mode, so it is also safe for digital-only games. */
    unsigned device = analog ? RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_ANALOG, (core == &SWANSTATION ? 0 : 1))
                                       : RETRO_DEVICE_JOYPAD;
    for (unsigned port = 0; port < (multitap ? 4u : 2u); ++port)
        core->set_controller_port_device(port, device);
    /* NeGcon Rumble (analog subclass 3) in every port, or a mouse in port 1 */
    if (special_device == 1)
        for (unsigned port = 0; port < (multitap ? 4u : 2u); ++port)
            core->set_controller_port_device(port, RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_ANALOG, 3));
    if (special_device == 2)
        core->set_controller_port_device(0, RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_MOUSE, 0));
    if (special_device)
        SwanStationPS5_log("host: %s", special_device == 1 ? "NeGcon in each port" : "a mouse in port 1");
    /* a light gun in port 1: GunCon is subclass 0, the Justifier 1, in both cores */
    if (gun_device)
    {
        core->set_controller_port_device(0, RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, gun_device - 1));
        SwanStationPS5_log("host: port 1 is a %s", gun_device == 1 ? "GunCon" : "Justifier");
    }
}

static void apply_devices(const Settings *settings)
{
#if defined(STATION_PCE)
    pce_six_button = settings->pce_six_button;
    pce_turbo = settings->pce_turbo;
    pce_turbo_rate = settings->pce_turbo_rate + 4;
#endif
#if defined(SwanStationPS5_CORE_YMIR)
    saturn_pads[0] = controls_saturn_pad(0, settings); /* Automatic: what the game's disc says it works with */
    saturn_pads[1] = controls_saturn_pad(1, settings);
    saturn_pad2_auto = controls_saturn_pad2_automatic(settings);
#endif
    apply_devices_for(settings->analog);
}

void host_apply_devices(const Settings *settings)
{
    emu_sync();
    if (loaded)
        apply_devices(settings);
}

void host_apply_settings(const Settings *settings)
{
    emu_sync();
#if defined(STATION_PCE)
    pce_turbo = settings->pce_turbo; /* Settings > Controls, while a game runs too */
    pce_turbo_rate = settings->pce_turbo_rate + 4;
#endif
    rumble_scale = settings->vibration * 0.25f;
    rumble_feel = settings->rumble_feel;
    apply_settings_to_options(settings);
}

double host_fps(void)
{
    return av_info.timing.fps > 1.0 ? av_info.timing.fps : 59.94;
}

int host_sample_rate(void)
{
    return av_info.timing.sample_rate > 1000.0 ? (int)(av_info.timing.sample_rate + 0.5) : 44100;
}

float host_aspect(void)
{
#if defined(STATION_VB)
    return stereo_aspect(); /* the view's shape, not the core's frame's (both eyes) */
#elif defined(STATION_STEREO)
    /* the TV's view's shape: one eye's (Gearsystem's frame holds both side by side, its aspect ratio theirs), or both
     * side by side for cross-eyed */
    float eye = av_info.geometry.aspect_ratio > 0.0f ? av_info.geometry.aspect_ratio : 4.0f / 3.0f;
    if (core == &GEARSYSTEM || stereo_pair)
        eye *= 0.5f;
    return stereo_rgb_view() == 4 ? eye * 2.0f : eye;
#endif
    return av_info.geometry.aspect_ratio > 0.0f ? av_info.geometry.aspect_ratio : 4.0f / 3.0f;
}

const void *host_frame(int *width, int *height, size_t *pitch, int *format, bool *fresh)
{
    *width = (int)frame_w;
    *height = (int)frame_h;
    *pitch = frame_pitch;
    *format = (int)pixel_format;
    *fresh = frame_fresh;
    frame_fresh = false;
    return frame_data;
}

#if defined(STATION_XBASED)
/* xbased writes its states itself, and loads one only as the game boots (cores/xbased/xbased_libretro.c) */
bool xbased_retro_chihiro_state_save(const char *path);
const char *xbased_retro_chihiro_state_compat(const char *path);
void app_restart_into_state(const char *state_path);
#endif

bool host_save_state(const char *path)
{
#if defined(STATION_EMBEDDED)
    if (embedded_host_active())
        return embedded_host_save_state(path);
#endif
#if defined(STATION_XBASED)
    emu_sync();
    return loaded && xbased_retro_chihiro_state_save(path);
#endif
    size_t size = host_state_size();
    if (size == 0)
    {
        SwanStationPS5_log("host: save state: the emulator gives no state size");
        return false;
    }
    void *buffer = malloc(size);
    if (!buffer)
    {
        SwanStationPS5_log("host: save state: no memory for %zu bytes", size);
        return false;
    }
    bool ok = core->serialize(buffer, size);
    if (!ok)
        SwanStationPS5_log("host: save state: the emulator couldn't write its state (%zu bytes)", size);
    else
    {
        char temp[SwanStationPS5_PATH_MAX];
        snprintf(temp, sizeof(temp), "%s.tmp", path);
        FILE *f = fopen(temp, "wb");
        ok = f && fwrite(buffer, 1, size, f) == size;
        if (f)
            ok = (fclose(f) == 0) && ok;
        if (!ok)
            SwanStationPS5_log("host: save state: couldn't write %s (errno %d)", temp, errno);
        ok = ok && rename(temp, path) == 0;
        if (!ok)
            remove(temp);
    }
    free(buffer);
    return ok;
}

void host_set_patches_dir(const char *dir)
{
    str_copy(patches_dir, sizeof(patches_dir), dir ? dir : "");
}

size_t host_state_size(void)
{
    emu_sync();
    if (!loaded)
        return 0;
#if defined(STATION_PCE)
    /* Geargrafx reads a state's header from its end: a state padded with room to spare isn't one it can load (Continue
     * booted the game afresh). Its exact size, measured each time (a few hundred KB: quick). */
    return core->serialize_size();
#endif
    if (state_size == 0)
    {
        /* The core measures by saving a whole state: once per game, with room
         * to spare in case a later state is a little larger */
        size_t size = core->serialize_size();
        state_size = size ? size + 512 * 1024 : size;
        SwanStationPS5_log("host: states take %zu KB", state_size / 1024);
    }
    return state_size;
}

bool host_serialize(void *buffer, size_t size)
{
    emu_sync();
    return loaded && core->serialize(buffer, size);
}

bool host_unserialize(const void *buffer, size_t size)
{
    emu_sync();
    if (!loaded || !core->unserialize(buffer, size))
        return false;
    plat_audio_clear();
    ra_clear_indicators(); /* the game jumped: the challenge icons and attempt timers shown are no longer known */
    return true;
}

bool host_capture(uint8_t *rgba, int w, int h)
{
#if defined(STATION_EMBEDDED)
    if (embedded_host_active())
        return embedded_host_capture(rgba, w, h);
#endif
#if defined(SwanStationPS5_VULKAN)
    if (loaded && hw_running && !frame_data && frame_w && frame_h) /* rendered on the GPU */
        return vkp_capture_game(rgba, w, h, (int)frame_w, (int)frame_h);
#endif
    if (!loaded || !frame_data || frame_w == 0 || frame_h == 0)
        return false;
    for (int y = 0; y < h; ++y)
    {
        unsigned sy = (unsigned)((y * 2 + 1) * frame_h / (2 * (unsigned)h));
        const uint8_t *row = (const uint8_t *)frame_data + sy * frame_pitch;
        for (int x = 0; x < w; ++x)
        {
            unsigned sx = (unsigned)((x * 2 + 1) * frame_w / (2 * (unsigned)w));
            uint8_t *o = &rgba[((size_t)y * w + x) * 4];
            if (pixel_format == RETRO_PIXEL_FORMAT_XRGB8888)
            {
                uint32_t c = ((const uint32_t *)row)[sx];
                o[0] = (c >> 16) & 0xff, o[1] = (c >> 8) & 0xff, o[2] = c & 0xff;
            }
            else
            {
                uint16_t c = ((const uint16_t *)row)[sx];
                if (pixel_format == RETRO_PIXEL_FORMAT_RGB565)
                    o[0] = (c >> 11) << 3, o[1] = ((c >> 5) & 63) << 2, o[2] = (c & 31) << 3;
                else
                    o[0] = ((c >> 10) & 31) << 3, o[1] = ((c >> 5) & 31) << 3, o[2] = (c & 31) << 3;
            }
            o[3] = 255;
        }
    }
    return true;
}

int host_capture_begin(uint8_t *rgba, int w, int h)
{
#if defined(SwanStationPS5_VULKAN)
    if (loaded && hw_running && !frame_data && frame_w && frame_h)
        return vkp_capture_begin(w, h, (int)frame_w, (int)frame_h) ? 0 : -1;
#endif
    return host_capture(rgba, w, h) ? 1 : -1;
}

int host_capture_poll(uint8_t *rgba, int w, int h, bool wait)
{
#if defined(SwanStationPS5_VULKAN)
    return vkp_capture_poll(rgba, w, h, wait);
#else
    (void)rgba, (void)w, (void)h, (void)wait;
    return -1;
#endif
}

bool host_load_state(const char *path)
{
#if defined(STATION_EMBEDDED)
    if (embedded_host_active())
        return embedded_host_load_state(path);
#endif
#if defined(STATION_XBASED)
    {
        emu_sync();
        if (!loaded || !path_exists(path))
            return false;
        const char *why = xbased_retro_chihiro_state_compat(path);
        if (why)
        {
            SwanStationPS5_log("host: load state %s: %s", path, why);
            return false;
        }
        /* the game starts again in a new process, booting into the state (it doesn't come back here when it does) */
        app_restart_into_state(path);
        return false;
    }
#endif
    emu_sync();
    if (!loaded)
        return false;
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    bool ok = false;
    void *buffer = size > 0 ? malloc((size_t)size) : NULL;
    if (buffer && fread(buffer, 1, (size_t)size, f) == (size_t)size)
        ok = core->unserialize(buffer, (size_t)size);
    free(buffer);
    fclose(f);
    if (ok)
    {
        plat_audio_clear();
        ra_clear_indicators();
    }
    return ok;
}

void host_cheat_reset(void)
{
    emu_sync();
    if (loaded)
        core->cheat_reset();
}

void host_cheat_set(unsigned index, const char *code)
{
    emu_sync();
    if (loaded)
        core->cheat_set(index, true, code);
}

int host_disc_count(void)
{
    return disk_available && disk.get_num_images ? (int)disk.get_num_images() : 1;
}

int host_disc_index(void)
{
    return disk_available && disk.get_image_index ? (int)disk.get_image_index() : 0;
}

bool host_disc_select(int index)
{
    if (!disk_available || index < 0 || index >= host_disc_count())
        return false;
    emu_sync(); /* the core swaps the disc it reads from: not mid-frame on the emulation thread */
    /* Open the lid and swap; it closes about a second later (host_run_frame),
     * as a hand would: closed at once, games didn't notice the change. */
    if (!disk.get_eject_state() && !disk.set_eject_state(true))
        return false;
    bool ok = disk.set_image_index((unsigned)index);
    lid_open_frames = 60;
    if (ok)
        disc_remember();
    return ok;
}
