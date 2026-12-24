/*
 * SwanStationPS5 - cover art: local lookup, background download and decoding.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Lookup order for a game:
 *   1. <root>/covers/custom/<key>.png|jpg, picked on the shelf (Details, then Square); <key> is library_cover_key's,
 *      the id with the region after it for a game without a serial (a pick before 0.9.0, under <id>, still counts)
 *   2. in the game's own folder: cover.png|jpg, or an image named like the
 *      disc file ("Crash Bandicoot.cue" -> "Crash Bandicoot.png")
 *   3. in <root>/covers/: an image named like the game's title, the disc
 *      file or the serial (the way DuckStation finds covers)
 *   4. <root>/covers/default/<serial>.jpg or covers/3d/<serial>.png
 *   5. download from xlenore/psx-covers into (4), when enabled
 *   6. no serial (or nothing for it): by name, from libretro-thumbnails'
 *      Named_Boxarts (assets/boxarts-index.txt), into covers/boxart/<key>.png
 *   7. fallback-cover.png beside the game (picked up by the sync tool)
 *   8. a generated title card
 * Worker threads (COVER_WORKERS) do the file I/O and the JPEG/PNG decoding, nearest the cursor first; downloads, the
 * art lists and title cards go one at a time (net_lock). The main thread only uploads finished pixels, at most a few
 * per frame, nearest first. After a fast scroll, covers no longer near the cursor leave the queue.
 */
#include "covers.h"

#include "cheats.h"
#include "gamedb.h"
#include "saturn_db.h"
#include "net.h"
#if defined(STATION_ARCADE_ART)
#include "arcade.h"
#endif
#include "stb_image.h"
#include "ui/text.h"

#include <SDL2/SDL.h>
#include <ctype.h>
#include <dirent.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#define KEEP_RADIUS 40  /* textures kept around the cursor (scrolling back needs no decoding) */
#define LOAD_RADIUS 16  /* covers requested around the cursor (the grid and spines show more) */
#define MAX_HEIGHT 1080 /* decoded covers are scaled down to this: the interface's canvas is 1080 high, a cover never more */
#define QUEUE_SIZE 64
#define COVER_WORKERS 3 /* decoding in parallel: the PS5 has eight cores, and nothing else runs on the shelf */

typedef enum
{
    SLOT_EMPTY,
    SLOT_QUEUED,
    SLOT_READY, /* pixels decoded, waiting for upload */
    SLOT_LOADED,
} SlotState;

typedef struct
{
    SlotState state;
    PlatTexture *texture;
    bool placeholder; /* texture is a title card, real art may still arrive */
    int8_t source;    /* where the cover came from (CoverSource) */
    uint8_t *pixels;
    int w, h;
    uint32_t color; /* average colour, for the shelf's background tint */
    /* copies, so the worker never touches the Library */
    char title[96];
    char serial[16];
    char id[64];
    char key[80];     /* the key its cover is kept under (library_cover_key): the id, with the region of a game without a serial */
    char legacy[64];  /* the id before 0.9.0, the title's (library_title_id): where its covers were kept */
    bool id_shared;   /* another game of the library has the same legacy id (another region's release of it) */
    int region;       /* library_game_region: its region's box art first */
    char disc_name[160];
    char file_name[160]; /* the game's file's name, without its extension (its playlist's for a multi-disc game) */
    char folder[SwanStationPS5_PATH_MAX];
    char full_name[160]; /* YmirStation: the disc's Redump name, the name of its box art (copied: gamedb isn't the worker's) */
    int media;           /* library_media: the art list it is looked up in */
#if defined(STATION_STEREO)
    bool fds;            /* a Disk System game: its cover's blank bottom strip cut off (fds_crop_bottom) */
#endif
    bool busy;           /* a worker has it */
} Slot;

static Slot *slots;
static int slot_count;
static Paths paths;
static int style;
static bool download_enabled;
static bool local_art_enabled = true; /* Settings > Library > Use scraped art beside games (covers_local_art) */
static int network_failures;

#if defined(STATION_STEREO)
/* StereoStation: a Disk System game's cover is its case's insert, often scanned with the blank strip along its bottom
 * (plain paper, white or grey, where the disk's band shows below the insert): that strip cut off, so the case
 * (src/ui/case3d.c, the Disk System's) shows the insert as it is and the disk's band below it. A row of the strip:
 * light, and nearly all of it one shade (within 24 of its middle shade, which drifts with the scan's lighting). At most
 * the bottom quarter; the new height returned. */
static int fds_crop_bottom(const uint8_t *px, int w, int h)
{
    int y = h - 1;
    for (; y > h * 3 / 4; --y)
    {
        const uint8_t *row = px + (size_t)y * w * 4;
        unsigned hist[64] = {0};
        int n = 0;
        for (int x = w / 20; x < w - w / 20; x += 2, ++n)
        {
            const uint8_t *p = row + x * 4;
            hist[(p[0] * 77 + p[1] * 150 + p[2] * 29) >> 10]++; /* luma / 4 */
        }
        int mid = 0;
        for (unsigned seen = 0; mid < 64 && (seen += hist[mid]) * 2 < (unsigned)n; ++mid)
            ;
        unsigned near = 0;
        for (int b = mid - 6; b <= mid + 6; ++b)
            if (b >= 0 && b < 64)
                near += hist[b];
        if (n == 0 || mid * 4 < 140 || near * 100 < (unsigned)n * 95) /* (a row of the picture: the strip ends) */
            break;
    }
    return h - 1 - y < h / 40 ? h : y + 1; /* (a sliver: kept) */
}
#endif

static SDL_Thread *workers[COVER_WORKERS];
static SDL_mutex *lock;
static SDL_mutex *net_lock; /* downloads, the art lists' matching and title cards: one worker at a time */
static SDL_cond *wake;
static bool quit;
static unsigned generation; /* covers_start's: a job a worker started for an older library is dropped */
static int queue[QUEUE_SIZE];
static int queue_len;
static int downloading;

/* The covers looked for by name and not found, and when: not looked for again for a week (a game no list has, like
 * a test cartridge, was asked of the network at every start). <cache>/covers-missed.txt: "<time>\t<key>" lines.
 * Download covers (all, or again) forgets them. */
#define MISS_DAYS 7
static SDL_mutex *miss_lock;
static char (*miss_keys)[80];
static int64_t *miss_times;
static int miss_count, miss_cap;
static bool misses_loaded;

static void misses_path(char *out, size_t size)
{
    path_join(out, size, paths.cache, "covers-missed.txt");
}

static void misses_load(void)
{
    SDL_LockMutex(miss_lock);
    if (!misses_loaded)
    {
        misses_loaded = true;
        char path[SwanStationPS5_PATH_MAX], line[160];
        misses_path(path, sizeof(path));
        FILE *f = fopen(path, "r");
        const int64_t now = (int64_t)time(NULL);
        while (f && fgets(line, sizeof(line), f))
        {
            line[strcspn(line, "\r\n")] = '\0';
            char *tab = strchr(line, '\t');
            if (!tab)
                continue;
            *tab = '\0';
            const int64_t when = strtoll(line, NULL, 10);
            if (now - when > MISS_DAYS * 86400 || when > now)
                continue;
            if (miss_count == miss_cap)
            {
                const int cap = miss_cap ? miss_cap * 2 : 64;
                char(*keys)[80] = realloc(miss_keys, (size_t)cap * sizeof(*keys));
                int64_t *times = keys ? realloc(miss_times, (size_t)cap * sizeof(*times)) : NULL;
                if (keys)
                    miss_keys = keys;
                if (!times)
                    break;
                miss_times = times;
                miss_cap = cap;
            }
            str_copy(miss_keys[miss_count], sizeof(miss_keys[0]), tab + 1);
            miss_times[miss_count++] = when;
        }
        if (f)
            fclose(f);
    }
    SDL_UnlockMutex(miss_lock);
}

static bool missed_recently(const char *key)
{
    misses_load();
    bool missed = false;
    SDL_LockMutex(miss_lock);
    for (int i = 0; i < miss_count && !missed; ++i)
        missed = !strcmp(miss_keys[i], key);
    SDL_UnlockMutex(miss_lock);
    return missed;
}

static void remember_miss(const char *key)
{
    misses_load();
    SDL_LockMutex(miss_lock);
    char path[SwanStationPS5_PATH_MAX];
    misses_path(path, sizeof(path));
    FILE *f = fopen(path, "a");
    if (f)
    {
        fprintf(f, "%lld\t%s\n", (long long)time(NULL), key);
        fclose(f);
    }
    if (miss_count == miss_cap)
    {
        const int cap = miss_cap ? miss_cap * 2 : 64;
        char(*keys)[80] = realloc(miss_keys, (size_t)cap * sizeof(*keys));
        int64_t *times = keys ? realloc(miss_times, (size_t)cap * sizeof(*times)) : NULL;
        if (keys)
            miss_keys = keys;
        if (times)
        {
            miss_times = times;
            miss_cap = cap;
        }
    }
    if (miss_count < miss_cap)
    {
        str_copy(miss_keys[miss_count], sizeof(miss_keys[0]), key);
        miss_times[miss_count++] = (int64_t)time(NULL);
    }
    SDL_UnlockMutex(miss_lock);
}

static void misses_forget(void)
{
    SDL_LockMutex(miss_lock);
    miss_count = 0;
    misses_loaded = true;
    char path[SwanStationPS5_PATH_MAX];
    misses_path(path, sizeof(path));
    remove(path);
    SDL_UnlockMutex(miss_lock);
}

void covers_url(char *out, size_t size, int cover_style, const char *serial)
{
    (void)cover_style;
    snprintf(out, size, "https://raw.githubusercontent.com/xlenore/psx-covers/main/covers/%s/%s.%s",
             /* cover_style == COVER_BOX3D ? "3d" : */ "default", serial,
             /* cover_style == COVER_BOX3D ? "png" : */ "jpg");
}

static void cache_path(char *out, size_t size, const char *serial)
{
    char file[64];
    snprintf(file, sizeof(file), "%s/%s.%s", /* style == COVER_BOX3D ? "3d" : */ "default", serial,
             /* style == COVER_BOX3D ? "png" : */ "jpg");
    path_join(out, size, paths.covers, file);
}

/* ---------------------------------------------------------------- worker */

static uint8_t *downscale(uint8_t *src, int *w, int *h)
{
    if (*h <= MAX_HEIGHT)
        return src;
    int nh = MAX_HEIGHT, nw = *w * MAX_HEIGHT / *h;
    uint8_t *dst = malloc((size_t)nw * nh * 4);
    if (!dst)
        return src;
    /* box filter: average the source pixels covering each destination pixel */
    for (int y = 0; y < nh; ++y)
    {
        int sy0 = y * *h / nh, sy1 = (y + 1) * *h / nh;
        for (int x = 0; x < nw; ++x)
        {
            int sx0 = x * *w / nw, sx1 = (x + 1) * *w / nw;
            /* colours weighted by their alpha: a logo's clear pixels (often black) don't darken its edges */
            uint64_t sum[3] = {0, 0, 0};
            unsigned alpha = 0, n = 0;
            for (int sy = sy0; sy < sy1; ++sy)
                for (int sx = sx0; sx < sx1; ++sx, ++n)
                {
                    const uint8_t *p = src + ((size_t)sy * *w + sx) * 4;
                    for (int c = 0; c < 3; ++c)
                        sum[c] += (uint64_t)p[c] * p[3];
                    alpha += p[3];
                }
            uint8_t *d = dst + ((size_t)y * nw + x) * 4;
            for (int c = 0; c < 3; ++c)
                d[c] = (uint8_t)(alpha ? sum[c] / alpha : 0);
            d[3] = (uint8_t)(n ? alpha / n : 0);
        }
    }
    stbi_image_free(src);
    *w = nw;
    *h = nh;
    return dst;
}

static uint8_t *title_card(const char *title, int *w, int *h)
{
    *w = 480;
    *h = 480;
    uint8_t *px = malloc((size_t)*w * *h * 4);
    if (!px)
        return NULL;
    for (int y = 0; y < *h; ++y)
        for (int x = 0; x < *w; ++x)
        {
            uint8_t *p = &px[((size_t)y * *w + x) * 4];
            float t = (float)y / *h;
            p[0] = (uint8_t)(30 + 12 * t);
            p[1] = (uint8_t)(36 + 10 * t);
            p[2] = (uint8_t)(78 + 30 * t);
            p[3] = 255;
            if (x < 6 || y < 6 || x >= *w - 6 || y >= *h - 6)
                p[0] = 70, p[1] = 86, p[2] = 170; /* frame */
        }
    text_render_rgba(px, *w, *h, 30, 30, FONT_BOLD, 0xff9fb4ffu, *w - 60, SwanStationPS5_TITLE);
    text_render_rgba(px, *w, *h, 170, 46, FONT_BOLD, 0xffffffffu, *w - 70, title);
    return px;
}

/* whether the file at `path` is a picture stb_image reads; when it isn't, the log says what it holds and it goes (so
 * that the next name is tried, and the next session doesn't keep it) */
static bool picture_ok(const char *path, const char *title)
{
    int w = 0, h = 0, comp = 0;
    if (stbi_info(path, &w, &h, &comp) && w > 0 && h > 0)
        return true;
    char head[40] = "";
    size_t n = 0;
    long size = -1;
    FILE *f = fopen(path, "rb");
    if (f)
    {
        n = fread(head, 1, sizeof(head) - 1, f);
        fseek(f, 0, SEEK_END);
        size = ftell(f);
        fclose(f);
    }
    for (size_t i = 0; i < n; ++i)
        if ((unsigned char)head[i] < 0x20 || (unsigned char)head[i] > 0x7e)
            head[i] = '.';
    head[n] = '\0';
    SwanStationPS5_log("covers: %s: the download isn't a picture (%ld bytes: \"%s\"), skipped", title, size, head);
    remove(path);
    return false;
}

static uint8_t *load_image(const char *path, int *w, int *h)
{
    int comp;
    uint8_t *px = stbi_load(path, w, h, &comp, 4);
    return px ? downscale(px, w, h) : NULL;
}

void *tdefl_write_image_to_png_file_in_memory(const void *image, int w, int h, int num_chans, size_t *len_out);
void mz_free(void *p);

/* A picture on a share or a drive (/nfs, /mnt): decoded from a copy kept on the console (<cache>/local-art), made the
 * first time and again when the picture changes (its size or date): a share's file is read once, not each session. The
 * copy is the file itself when it is already no taller than MAX_HEIGHT (a JPEG stays a JPEG), else the picture scaled
 * down, as a PNG. */
static uint8_t *load_image_kept(const char *path, int *w, int *h)
{
    if (strncmp(path, "/nfs/", 5) && strncmp(path, "/mnt/", 5))
        return load_image(path, w, h);
    struct stat st;
    if (stat(path, &st) != 0 || st.st_size <= 0 || st.st_size > (64 << 20))
        return NULL;
    uint32_t hash = 2166136261u;
    for (const unsigned char *c = (const unsigned char *)path; *c; ++c)
        hash = (hash ^ *c) * 16777619u;
    char dir[SwanStationPS5_PATH_MAX], file[32], kept[SwanStationPS5_PATH_MAX], stamp_path[SwanStationPS5_PATH_MAX];
    char stamp[64], had[64] = "";
    path_join(dir, sizeof(dir), paths.cache, "local-art");
    snprintf(file, sizeof(file), "%08x.img", (unsigned)hash);
    path_join(kept, sizeof(kept), dir, file);
    snprintf(file, sizeof(file), "%08x.txt", (unsigned)hash);
    path_join(stamp_path, sizeof(stamp_path), dir, file);
    snprintf(stamp, sizeof(stamp), "a %lld %lld", /* ("a": kept with its alpha) */ (long long)st.st_size, (long long)st.st_mtime);
    FILE *f = fopen(stamp_path, "r");
    if (f)
    {
        if (!fgets(had, sizeof(had), f))
            had[0] = '\0';
        fclose(f);
    }
    if (!strcmp(had, stamp))
    {
        uint8_t *px = load_image(kept, w, h);
        if (px)
            return px;
    }
    /* the share's file, read once */
    uint8_t *bytes = malloc((size_t)st.st_size);
    f = bytes ? fopen(path, "rb") : NULL;
    const bool read_ok = f && fread(bytes, 1, (size_t)st.st_size, f) == (size_t)st.st_size;
    if (f)
        fclose(f);
    int comp, sw = 0, sh = 0;
    uint8_t *px = read_ok ? stbi_load_from_memory(bytes, (int)st.st_size, &sw, &sh, &comp, 4) : NULL;
    if (!px)
    {
        free(bytes);
        return NULL;
    }
    const bool shrunk = sh > MAX_HEIGHT;
    *w = sw;
    *h = sh;
    px = downscale(px, w, h);
    make_dirs(dir);
    remove(stamp_path); /* (written last: a copy cut short is never taken for a good one) */
    bool wrote = false;
    FILE *out = fopen(kept, "wb");
    if (out)
    {
        if (!shrunk)
            wrote = fwrite(bytes, 1, (size_t)st.st_size, out) == (size_t)st.st_size;
        else
        {
            /* RGB, unless the picture has see-through parts (a logo's, a cabinet's): then RGBA */
            const size_t count = (size_t)*w * *h;
            bool clear = false;
            for (size_t i = 0; i < count && !clear; ++i)
                clear = px[i * 4 + 3] < 255;
            uint8_t *rgb = clear ? NULL : malloc(count * 3);
            size_t len = 0;
            void *png = NULL;
            if (clear)
                png = tdefl_write_image_to_png_file_in_memory(px, *w, *h, 4, &len);
            else if (rgb)
            {
                for (size_t i = 0; i < count; ++i)
                    memcpy(rgb + i * 3, px + i * 4, 3);
                png = tdefl_write_image_to_png_file_in_memory(rgb, *w, *h, 3, &len);
                free(rgb);
            }
            wrote = png && fwrite(png, 1, len, out) == len;
            if (png)
                mz_free(png);
        }
        wrote = fclose(out) == 0 && wrote;
    }
    free(bytes);
    if (wrote && (f = fopen(stamp_path, "w")) != NULL)
    {
        fputs(stamp, f);
        fclose(f);
    }
    else
        remove(kept);
    return px;
}

uint8_t *covers_decode(const char *path, int *w, int *h)
{
    return load_image(path, w, h);
}

uint8_t *covers_for_serial(const char *serial, int *w, int *h)
{
#if defined(SwanStationPS5_STATION)
    (void)serial, (void)w, (void)h;
    return NULL; /* a Station app: no covers by serial (xlenore's are PlayStation ones), by name instead */
#endif
    char path[SwanStationPS5_PATH_MAX];
    cache_path(path, sizeof(path), serial);
    if (!path_exists(path) && download_enabled && network_failures < 3)
    {
        char url[256], dir[SwanStationPS5_PATH_MAX];
        covers_url(url, sizeof(url), style, serial);
        str_copy(dir, sizeof(dir), path);
        *strrchr(dir, '/') = '\0';
        make_dirs(dir);
        net_download(url, path);
    }
    return path_exists(path) ? load_image(path, w, h) : NULL;
}

static const char *const IMAGE_EXTS[] = {"png", "jpg", "jpeg"};

bool covers_is_image(const char *name)
{
    for (size_t i = 0; i < 3; ++i)
        if (str_icmp(path_ext(name), IMAGE_EXTS[i]) == 0)
            return true;
    return false;
}

/* <dir>/<name>.png|jpg|jpeg, the first that decodes. */
static uint8_t *load_named(const char *dir, const char *name, int *w, int *h)
{
    if (!dir[0] || !name[0])
        return NULL;
    for (size_t i = 0; i < 3; ++i)
    {
        char file[200], path[SwanStationPS5_PATH_MAX];
        snprintf(file, sizeof(file), "%s.%s", name, IMAGE_EXTS[i]);
        path_join(path, sizeof(path), dir, file);
        uint8_t *px = path_exists(path) ? load_image_kept(path, w, h) : NULL;
        if (px)
            return px;
    }
    return NULL;
}

void covers_file_name(const Game *g, char *out, size_t size)
{
    const char *base = strrchr(g->path, '/');
    str_copy(out, size, base ? base + 1 : g->path);
    char *dot = strrchr(out, '.');
    if (dot)
        *dot = '\0';
}

/* ---------------------------------------------------------------- other frontends' art, beside the games
 * A library scraped for RetroPie / EmulationStation (Skraper, Skyscraper: media/box2dfront/, media/screenshot/...),
 * ES-DE's folder names (covers/, screenshots/, titlescreens/), RetroArch's thumbnail folders (Named_Boxarts/...), or the
 * older single folder (images/<name>-thumb.png): looked for in the game's folder and the one above it (a system folder
 * with its games in region subfolders), by the game's file name. Whether each of those folders exists is asked once
 * until the library is scanned again: on a share, every question is a trip to the server. Off in Settings (local_art). */
static const char *const LOCAL_DIRS[8][8] = {
    [LOCAL_ART_COVER] = {"media/box2dfront", "media/covers", "covers", "boxart", "Named_Boxarts", "boxarts"},
    [LOCAL_ART_SNAP] = {"media/screenshot", "media/screenshots", "media/snap", "screenshots", "snaps", "Named_Snaps",
                        "snap"}, /* (MAME's own: snap/<set>.png) */
    [LOCAL_ART_TITLE] = {"media/sstitle", "media/screenshottitle", "media/titlescreens", "media/titles", "titlescreens",
                         "titles", "Named_Titles"},
    [LOCAL_ART_DISC] = {"media/support", "media/disc", "media/discs", "media/physicalmedia", "physicalmedia", "support",
                        "discs"},
    [LOCAL_ART_LOGO] = {"media/wheel", "media/wheels", "media/logos", "media/marquee", "media/marquees", "marquees",
                        "wheels", "logos"},
    [LOCAL_ART_BACK] = {"media/box2dback", "media/boxback", "media/boxbacks", "media/back", "media/backcovers", "backcovers",
                        "boxbacks", "media/boxes"},
    [LOCAL_ART_SPINE] = {"media/box2dside", "media/boxes", "media/boxside", "media/boxsides", "media/sides", "media/spine",
                         "media/spines", "spines"},
    [LOCAL_ART_TOP] = {"media/box2dtop", "media/boxtop", "media/boxtops", "media/top", "media/tops", "media/boxes", "tops"},
};
/* images/<name><suffix>, by kind: the cover's -image is a cover in one frontend's layout, a screenshot in another's */
static const char *const LOCAL_SUFFIXES[8][4] = {
    [LOCAL_ART_COVER] = {"-thumb", "-boxart", "-image"},
    [LOCAL_ART_DISC] = {"-support", "-disc", "-cd"},
    [LOCAL_ART_LOGO] = {"-wheel", "-marquee"},
    [LOCAL_ART_BACK] = {"-boxback", "-back"},
    [LOCAL_ART_SPINE] = {"-boxside", "-spine"},
    [LOCAL_ART_TOP] = {"-boxtop", "-top"},
};

static SDL_mutex *dir_lock;
static struct
{
    uint32_t hash;
    bool exists;
} dir_cache[512]; /* until the library is scanned again (covers_local_forget) */

static void hashed_forget(void);
#if defined(STATION_ARCADE_SHELF)
static void flyers_forget(void);
#endif

void covers_local_forget(void)
{
#if defined(STATION_ARCADE_SHELF)
    flyers_forget();
#endif
    if (dir_lock)
        SDL_LockMutex(dir_lock);
    memset(dir_cache, 0, sizeof(dir_cache));
    hashed_forget();
    if (dir_lock)
        SDL_UnlockMutex(dir_lock);
}

static bool dir_exists_cached(const char *dir)
{
    uint32_t h = 2166136261u;
    for (const unsigned char *c = (const unsigned char *)dir; *c; ++c)
        h = (h ^ *c) * 16777619u;
    h |= 1u;
    const size_t at = h % (sizeof(dir_cache) / sizeof(dir_cache[0]));
    if (dir_lock)
        SDL_LockMutex(dir_lock);
    const bool known = dir_cache[at].hash == h;
    const bool exists = dir_cache[at].exists;
    if (dir_lock)
        SDL_UnlockMutex(dir_lock);
    if (known)
        return exists;
    const bool is = path_is_dir(dir);
    if (dir_lock)
        SDL_LockMutex(dir_lock);
    dir_cache[at].hash = h;
    dir_cache[at].exists = is;
    if (dir_lock)
        SDL_UnlockMutex(dir_lock);
    return is;
}

/* <dir>/<name>.png|jpg|jpeg that exists */
/* Skraper names some pictures "<game> <32 hex digits>.png" (a checksum after the name): a folder's such names, listed
 * once (until the library is scanned again) and found by the name before the checksum */
#define HASHED_DIRS 24
static struct
{
    uint32_t hash;           /* the folder's path's; 0: unused */
    int count;
    char (*stems)[160];      /* each picture's name without its checksum and extension */
    char (*files)[200];      /* and its file's name */
} hashed[HASHED_DIRS];
static int hashed_next;

static void hashed_forget(void)
{
    for (int i = 0; i < HASHED_DIRS; ++i)
    {
        free(hashed[i].stems);
        free(hashed[i].files);
    }
    memset(hashed, 0, sizeof(hashed));
    hashed_next = 0;
}

static bool is_checksum_tail(const char *stem, size_t n)
{
    if (n < 34 || stem[n - 33] != ' ')
        return false;
    for (size_t i = n - 32; i < n; ++i)
        if (!isxdigit((unsigned char)stem[i]))
            return false;
    return true;
}

#if defined(STATION_ARCADE_SHELF)
/* "-20261207-183512": the date and time after the game's set in the name of a screenshot Supermodel's shelf saves
 * (screenshots/<set>-<date>-<time>.png) */
static bool is_dated_tail(const char *stem, size_t n)
{
    if (n < 17 || stem[n - 16] != '-' || stem[n - 7] != '-')
        return false;
    for (size_t i = n - 15; i < n; ++i)
        if (i != n - 7 && !isdigit((unsigned char)stem[i]))
            return false;
    return true;
}
#endif

/* Skraper's media/boxes holds a game's box back, spine and top together, each "<game> <checksum>.png": told apart by
 * shape. A spine is narrow, a top (the box's end) is wide, a back is shaped like a box; a picture the same size as the
 * game's front cover is the front again, not its back. */
static bool shape_fits(const char *path, int kind, long long front_size)
{
    int w = 0, h = 0, c = 0;
    if (!stbi_info(path, &w, &h, &c) || w <= 0 || h <= 0)
        return false;
    const float aspect = (float)w / (float)h;
    if (kind == LOCAL_ART_SPINE)
        return aspect <= 0.4f;
    if (kind == LOCAL_ART_TOP)
        return aspect >= 2.5f;
    if (kind == LOCAL_ART_BACK)
    {
        struct stat st;
        if (front_size > 0 && stat(path, &st) == 0 && (long long)st.st_size == front_size)
            return false;
        return aspect > 0.4f && aspect < 2.5f;
    }
    return true;
}

static bool hashed_image(const char *dir, const char *name, char *out, size_t size, int kind, long long front_size)
{
    uint32_t h = 2166136261u;
    for (const unsigned char *c = (const unsigned char *)dir; *c; ++c)
        h = (h ^ *c) * 16777619u;
    h |= 1u;
    bool found = false;
    if (dir_lock)
        SDL_LockMutex(dir_lock);
    int at = -1;
    for (int i = 0; i < HASHED_DIRS && at < 0; ++i)
        if (hashed[i].hash == h)
            at = i;
    if (at < 0)
    {
        /* list it once: only the names with a checksum are kept */
        at = hashed_next++ % HASHED_DIRS;
        free(hashed[at].stems);
        free(hashed[at].files);
        memset(&hashed[at], 0, sizeof(hashed[at]));
        hashed[at].hash = h;
        int cap = 0;
        DIR *d = opendir(dir);
        for (struct dirent *e; d && (e = readdir(d));)
        {
            if (e->d_name[0] == '.' || !covers_is_image(e->d_name) || strlen(e->d_name) >= 200)
                continue;
            char stem[200];
            str_copy(stem, sizeof(stem), e->d_name);
            char *dot = strrchr(stem, '.');
            if (dot)
                *dot = '\0';
            const size_t n = strlen(stem);
            size_t tail = 33;
#if defined(STATION_ARCADE_SHELF)
            if (is_dated_tail(stem, n))
                tail = 16;
            else
#endif
            if (!is_checksum_tail(stem, n))
                continue;
            if (n - tail >= 160)
                continue;
            if (hashed[at].count == cap)
            {
                cap = cap ? cap * 2 : 64;
                void *a = realloc(hashed[at].stems, (size_t)cap * sizeof(*hashed[at].stems));
                void *b = a ? realloc(hashed[at].files, (size_t)cap * sizeof(*hashed[at].files)) : NULL;
                if (a)
                    hashed[at].stems = a;
                if (!a || !b)
                    break;
                hashed[at].files = b;
            }
            memcpy(hashed[at].stems[hashed[at].count], stem, n - tail);
            hashed[at].stems[hashed[at].count][n - tail] = '\0';
            str_copy(hashed[at].files[hashed[at].count], sizeof(hashed[at].files[0]), e->d_name);
            ++hashed[at].count;
        }
        if (d)
            closedir(d);
    }
    /* every picture of the game's (a back, a spine and a top can share a folder and a name) */
    char matches[4][200];
    int match_count = 0;
    for (int i = 0; i < hashed[at].count && match_count < 4; ++i)
        if (!strcmp(hashed[at].stems[i], name))
            str_copy(matches[match_count++], sizeof(matches[0]), hashed[at].files[i]);
#if defined(STATION_ARCADE_SHELF)
    /* several screenshots of a game: the newest (the date in their names) first */
    for (int i = 1; i < match_count; ++i)
        for (int j = i; j > 0 && strcmp(matches[j], matches[j - 1]) > 0; --j)
        {
            char t[200];
            str_copy(t, sizeof(t), matches[j]);
            str_copy(matches[j], sizeof(matches[j]), matches[j - 1]);
            str_copy(matches[j - 1], sizeof(matches[j - 1]), t);
        }
#endif
    if (dir_lock)
        SDL_UnlockMutex(dir_lock);
    const bool by_shape = kind == LOCAL_ART_BACK || kind == LOCAL_ART_SPINE || kind == LOCAL_ART_TOP;
    for (int i = 0; i < match_count && !found; ++i)
    {
        path_join(out, size, dir, matches[i]);
        found = !by_shape || shape_fits(out, kind, front_size);
    }
    return found;
}

static bool named_image(const char *dir, const char *name, char *out, size_t size, int kind, long long front_size)
{
    for (size_t i = 0; i < 3; ++i)
    {
        char file[220];
        snprintf(file, sizeof(file), "%s.%s", name, IMAGE_EXTS[i]);
        path_join(out, size, dir, file);
        if (path_exists(out))
            return (kind != LOCAL_ART_BACK && kind != LOCAL_ART_SPINE && kind != LOCAL_ART_TOP) ||
                   shape_fits(out, kind, front_size);
    }
    return hashed_image(dir, name, out, size, kind, front_size);
}

#if defined(STATION_ARCADE_SHELF)
#include "arcade.h"
/* Supermodel's shelf: flyers saved from The Arcade Flyer Archive, named "<title>-<flyer id>-<page>.jpg" as it names
 * them ("out-run-2-05741-01.jpg"), matched by the game's title made the same way. Each folder is listed once. */
typedef struct
{
    char slug[96];
    int page;
    char file[128];
} Flyer;
typedef struct
{
    char dir[SwanStationPS5_PATH_MAX];
    Flyer *flyers;
    int count;
} FlyerDir;
static FlyerDir flyer_dirs[8];
static int flyer_dir_count;
static SDL_mutex *flyer_lock;

/* "Daytona USA 2: Battle on the Edge" -> "daytona-usa-2-battle-on-the-edge"; apostrophes go ("Virtua Striker 2 '99"
 * -> "virtua-striker-2-99"), "&" is "and" */
static void flyer_slug(const char *title, char *out, size_t size)
{
    size_t n = 0;
    bool dash = false;
    for (const char *c = title; *c && n + 4 < size; ++c)
    {
        const unsigned char ch = (unsigned char)*c;
        if (ch == '\'')
            continue;
        if (ch == '&')
        {
            if (n)
                out[n++] = '-';
            memcpy(out + n, "and", 3);
            n += 3;
            dash = true;
            continue;
        }
        if (isalnum(ch))
        {
            if (dash && n)
                out[n++] = '-';
            dash = false;
            out[n++] = (char)tolower(ch);
        }
        else
            dash = true;
    }
    out[n] = '\0';
}

/* "out-run-2-05741-01.jpg": its title's part and page; false for a file not named that way */
static bool flyer_parse(const char *file, Flyer *f)
{
    if (!covers_is_image(file))
        return false;
    const char *dot = strrchr(file, '.');
    size_t len = (size_t)(dot - file);
    /* from the end: -<digits page>, -<digits id> */
    size_t i = len;
    size_t page_digits = 0, id_digits = 0;
    while (i > 0 && isdigit((unsigned char)file[i - 1]))
        --i, ++page_digits;
    if (!page_digits || i == 0 || file[i - 1] != '-')
        return false;
    const size_t page_at = i;
    --i;
    while (i > 0 && isdigit((unsigned char)file[i - 1]))
        --i, ++id_digits;
    if (id_digits < 3 || i < 2 || file[i - 1] != '-')
        return false;
    const size_t slug_len = i - 1;
    if (slug_len >= sizeof(f->slug) || strlen(file) >= sizeof(f->file))
        return false;
    memcpy(f->slug, file, slug_len);
    f->slug[slug_len] = '\0';
    for (char *c = f->slug; *c; ++c)
        *c = (char)tolower((unsigned char)*c);
    f->page = atoi(file + page_at);
    str_copy(f->file, sizeof(f->file), file);
    return true;
}

static const FlyerDir *flyer_dir(const char *dir)
{
    for (int i = 0; i < flyer_dir_count; ++i)
        if (!strcmp(flyer_dirs[i].dir, dir))
            return &flyer_dirs[i];
    if (flyer_dir_count >= (int)(sizeof(flyer_dirs) / sizeof(flyer_dirs[0])))
        return NULL;
    FlyerDir *d = &flyer_dirs[flyer_dir_count];
    str_copy(d->dir, sizeof(d->dir), dir);
    d->flyers = NULL;
    d->count = 0;
    int capacity = 0;
    DIR *listing = opendir(dir);
    struct dirent *e;
    while (listing && (e = readdir(listing)))
    {
        Flyer f;
        if (!flyer_parse(e->d_name, &f))
            continue;
        if (d->count == capacity)
        {
            capacity = capacity ? capacity * 2 : 64;
            Flyer *grown = realloc(d->flyers, sizeof(Flyer) * (size_t)capacity);
            if (!grown)
                break;
            d->flyers = grown;
        }
        d->flyers[d->count++] = f;
    }
    if (listing)
        closedir(listing);
    ++flyer_dir_count;
    if (d->count)
        SwanStationPS5_log("covers: %d flyers in %s", d->count, dir);
    return d;
}

/* How well a flyer's title fits a game's, 0 for not at all. The same words or letters ("outrun-2" is "out-run-2"):
 * best. Else they must start with the same words, one ending there ("daytona-usa" for "daytona-usa-special-edition",
 * "virtua-fighter-3" for "virtua-fighter-3-team-battle") or both going on after three or more ("daytona-usa-2-battle-
 * on-the-edge" for "daytona-usa-2-power-edition"), and never where a number follows on one side: "out-run" isn't
 * "out-run-2"'s, "sega-rally" isn't "sega-rally-2"'s. */
static int flyer_score(const char *flyer, const char *title)
{
    {
        const char *x = flyer, *y = title;
        for (;; ++x, ++y)
        {
            while (*x == '-')
                ++x;
            while (*y == '-')
                ++y;
            if (*x != *y || !*x)
                break;
        }
        if (!*x && !*y)
            return 1000;
    }
    int words = 0;
    const char *x = flyer, *y = title;
    for (;;)
    {
        const char *xe = strchr(x, '-'), *ye = strchr(y, '-');
        const size_t xl = xe ? (size_t)(xe - x) : strlen(x), yl = ye ? (size_t)(ye - y) : strlen(y);
        if (!xl || xl != yl || strncmp(x, y, xl))
            break;
        ++words;
        x += xl + (xe ? 1 : 0);
        y += yl + (ye ? 1 : 0);
        if (!xe || !ye)
            break;
    }
    /* where they part: what follows on each side */
    const bool x_end = !*x, y_end = !*y;
    if (x_end && y_end)
        return 1000;
    if ((!x_end && isdigit((unsigned char)*x)) || (!y_end && isdigit((unsigned char)*y)))
        return 0;
    if (x_end || y_end)
        return words >= 1 && (x_end ? strlen(flyer) : strlen(title)) >= 4 ? 100 + words : 0;
    return words >= 3 ? words : 0;
}

/* the best flyer of a title in a folder (its first page, else its lowest) */
static bool flyer_for(const FlyerDir *d, const char *slug, char *out, size_t size)
{
    const Flyer *best = NULL;
    int best_score = 0;
    for (int i = 0; i < d->count; ++i)
    {
        const Flyer *f = &d->flyers[i];
        const int score = flyer_score(f->slug, slug);
        if (score > best_score || (score && score == best_score && f->page < best->page))
        {
            best = f;
            best_score = score;
        }
    }
    if (best)
        path_join(out, size, d->dir, best->file);
    return best != NULL;
}

static void flyers_forget(void)
{
    if (flyer_lock)
        SDL_LockMutex(flyer_lock);
    for (int i = 0; i < flyer_dir_count; ++i)
        free(flyer_dirs[i].flyers);
    flyer_dir_count = 0;
    if (flyer_lock)
        SDL_UnlockMutex(flyer_lock);
}

__attribute__((unused)) static bool flyer_of_game(const char *base, const char *file_name, char *out, size_t size)
{
    ArcadeGame info;
    if (!file_name || !file_name[0] || !arcade_game_info(file_name, &info))
        return false;
    char slugs[2][96];
    flyer_slug(info.title, slugs[0], sizeof(slugs[0]));
    flyer_slug(info.set, slugs[1], sizeof(slugs[1]));
    static const char *const DIRS[] = {"media/flyers", "media/flyer", "media", "flyers"};
    bool found = false;
    SDL_LockMutex(flyer_lock);
    for (size_t k = 0; k < sizeof(DIRS) / sizeof(DIRS[0]) && !found; ++k)
    {
        char dir[SwanStationPS5_PATH_MAX];
        path_join(dir, sizeof(dir), base, DIRS[k]);
        if (!dir_exists_cached(dir))
            continue;
        const FlyerDir *d = flyer_dir(dir);
        for (int t = 0; t < 2 && d && !found; ++t)
            found = slugs[t][0] && (t == 0 || strcmp(slugs[0], slugs[1])) && flyer_for(d, slugs[t], out, size);
    }
    SDL_UnlockMutex(flyer_lock);
    return found;
}

/* every flyer that fits the game (each page, each variant) for the picker: the best first */
static int flyers_of_game_all(const char *base, const char *file_name, char (*out)[SwanStationPS5_PATH_MAX], int max)
{
    ArcadeGame info;
    if (max <= 0 || !file_name || !file_name[0] || !arcade_game_info(file_name, &info))
        return 0;
    char slugs[2][96];
    flyer_slug(info.title, slugs[0], sizeof(slugs[0]));
    flyer_slug(info.set, slugs[1], sizeof(slugs[1]));
    static const char *const DIRS[] = {"media/flyers", "media/flyer", "media", "flyers"};
    int scores[64];
    int pages[64];
    int count = 0;
    if (max > 64)
        max = 64;
    if (!flyer_lock)
        return 0;
    SDL_LockMutex(flyer_lock);
    for (size_t k = 0; k < sizeof(DIRS) / sizeof(DIRS[0]); ++k)
    {
        char dir[SwanStationPS5_PATH_MAX];
        path_join(dir, sizeof(dir), base, DIRS[k]);
        if (!dir_exists_cached(dir))
            continue;
        const FlyerDir *d = flyer_dir(dir);
        for (int i = 0; d && i < d->count; ++i)
        {
            int score = flyer_score(d->flyers[i].slug, slugs[0]);
            if (slugs[1][0])
            {
                const int by_set = flyer_score(d->flyers[i].slug, slugs[1]);
                score = by_set > score ? by_set : score;
            }
            if (!score)
                continue;
            /* in order: higher score, then lower page */
            int at = count;
            while (at > 0 && (scores[at - 1] < score || (scores[at - 1] == score && pages[at - 1] > d->flyers[i].page)))
                --at;
            if (at >= max)
                continue;
            const int last = count < max ? count : max - 1;
            for (int j = last; j > at; --j)
            {
                memcpy(out[j], out[j - 1], SwanStationPS5_PATH_MAX);
                scores[j] = scores[j - 1];
                pages[j] = pages[j - 1];
            }
            path_join(out[at], SwanStationPS5_PATH_MAX, d->dir, d->flyers[i].file);
            scores[at] = score;
            pages[at] = d->flyers[i].page;
            if (count < max)
                ++count;
        }
    }
    SDL_UnlockMutex(flyer_lock);
    return count;
}
#endif

bool covers_local_art(const char *folder, const char *file_name, const char *disc_name, int kind, char *out,
                      size_t size)
{
    if (!local_art_enabled || !folder || !folder[0] || kind < 0 || kind > LOCAL_ART_TOP)
        return false;
    if (!dir_lock)
        dir_lock = SDL_CreateMutex(); /* (first from the covers' start, before any worker) */
#if defined(STATION_ARCADE_SHELF)
    if (!flyer_lock)
        flyer_lock = SDL_CreateMutex();
#endif
    /* the names: the game's file's, its disc's, and either as RetroArch names its thumbnails (&*:`<>?\|"/ as _) */
    char names[4][160];
    int count = 0;
    const char *given[2] = {file_name, disc_name};
    for (int g = 0; g < 2; ++g)
    {
        if (!given[g] || !given[g][0])
            continue;
        str_copy(names[count], sizeof(names[count]), given[g]);
        char ra[160];
        str_copy(ra, sizeof(ra), given[g]);
        for (char *c = ra; *c; ++c)
            if (strchr("&*:`<>?\\|\"/", *c))
                *c = '_';
        ++count;
        if (strcmp(ra, names[count - 1]))
            str_copy(names[count++], sizeof(names[0]), ra);
    }
    for (int a = 0; a < count; ++a)
        for (int b = a + 1; b < count; ++b)
            if (!strcmp(names[a], names[b]))
                names[b][0] = '\0';
    /* a back: the front's size, to know the front again where a folder holds both */
    long long front_size = 0;
    if (kind == LOCAL_ART_BACK)
    {
        char front[SwanStationPS5_PATH_MAX];
        struct stat st;
        if (covers_local_art(folder, file_name, disc_name, LOCAL_ART_COVER, front, sizeof(front)) &&
            stat(front, &st) == 0)
            front_size = (long long)st.st_size;
    }
    char bases[2][SwanStationPS5_PATH_MAX], dir[SwanStationPS5_PATH_MAX];
    str_copy(bases[0], sizeof(bases[0]), folder);
    str_copy(bases[1], sizeof(bases[1]), folder);
    char *up = strrchr(bases[1], '/');
    const int levels = up && up != bases[1] ? 2 : 1;
    if (up)
        *up = '\0';
    for (int l = 0; l < levels; ++l)
    {
#if defined(STATION_ARCADE_SHELF)
        /* Supermodel's shelf: each game's title screen (Skraper's screenshottitle), or with none its screenshot, the
         * shelf's pictures all the same shape; with neither, the shelf makes one from its name (draw_poster). Flyers,
         * logos and other art are picked by hand (Details, then Square). */
        if (kind == LOCAL_ART_COVER)
        {
            /* (and MAME's own: titles/<set>.png, snap/<set>.png) */
            static const char *const SHOTS[] = {"media/screenshottitle", "media/titlescreens", "media/titles", "titles",
                                                "media/screenshot",      "media/screenshots",  "media/snap",
                                                "media/snaps",           "snap",               "snaps"};
            for (size_t k = 0; k < sizeof(SHOTS) / sizeof(SHOTS[0]); ++k)
            {
                path_join(dir, sizeof(dir), bases[l], SHOTS[k]);
                if (!dir_exists_cached(dir))
                    continue;
                for (int n = 0; n < count; ++n)
                    if (names[n][0] && (named_image(dir, names[n], out, size, kind, front_size) ||
                                        hashed_image(dir, names[n], out, size, kind, front_size)))
                        return true;
            }
            continue;
        }
#endif
        for (int d = 0; d < 8 && LOCAL_DIRS[kind][d]; ++d)
        {
            path_join(dir, sizeof(dir), bases[l], LOCAL_DIRS[kind][d]);
            if (!dir_exists_cached(dir))
                continue;
            for (int n = 0; n < count; ++n)
                if (names[n][0] && named_image(dir, names[n], out, size, kind, front_size))
                    return true;
        }
#if defined(STATION_ARCADE_SHELF)
        /* Supermodel's shelf: flyers the player saved themselves, ahead of Skraper's choice ("<set>.jpg", or
         * "<set> <checksum>.jpg" as Skraper names them) */
        if (kind == LOCAL_ART_COVER)
        {
            static const char *const FLYERS[] = {"media/flyers", "media/flyer", "flyers"};
            for (size_t f = 0; f < sizeof(FLYERS) / sizeof(FLYERS[0]); ++f)
            {
                path_join(dir, sizeof(dir), bases[l], FLYERS[f]);
                if (!dir_exists_cached(dir))
                    continue;
                for (int n = 0; n < count; ++n)
                    if (names[n][0] && (named_image(dir, names[n], out, size, kind, front_size) ||
                                        hashed_image(dir, names[n], out, size, kind, front_size)))
                        return true;
            }
        }
#endif
        /* Skraper's media/images: in its RetroPie and Recalbox defaults the "4 images mix" (a cover, a screenshot and a
         * logo in one picture), so not a cover; with a media/mix folder beside it, the mix went there and images holds
         * the box (Skraper's Recalbox layout with Box 2D chosen). Without one, the mix is the picture named as the game
         * (the one its gamelist names), and the box front, when Skraper also kept it there, is the one with the checksum
         * after the name ("<game> <32 hex digits>.png"): that one alone. */
        if (kind == LOCAL_ART_COVER)
        {
            char mix[SwanStationPS5_PATH_MAX];
            path_join(mix, sizeof(mix), bases[l], "media/mix");
            path_join(dir, sizeof(dir), bases[l], "media/images");
            if (dir_exists_cached(dir))
            {
                const bool mix_apart = dir_exists_cached(mix);
                for (int n = 0; n < count; ++n)
                    if (names[n][0] && (mix_apart ? named_image(dir, names[n], out, size, kind, front_size)
                                                  : hashed_image(dir, names[n], out, size, kind, front_size)))
                        return true;
            }
        }
#if defined(STATION_ARCADE_SHELF)
        if (kind == LOCAL_ART_COVER)
        {
            /* Supermodel's shelf: what Skraper keeps beside an arcade game's set, said once a folder, then its mix (a
             * flyer and screenshots in one picture) as the poster when it has no flyer */
            static char logged[4][SwanStationPS5_PATH_MAX];
            path_join(dir, sizeof(dir), bases[l], "media");
            bool seen = false;
            for (int k = 0; k < 4 && !seen; ++k)
                seen = !strcmp(logged[k], dir);
            if (!seen && dir_exists_cached(dir))
            {
                static int next_log;
                str_copy(logged[next_log], sizeof(logged[0]), dir);
                next_log = (next_log + 1) % 4;
                char list[400] = "";
                DIR *d = opendir(dir);
                struct dirent *e;
                while (d && (e = readdir(d)))
                    if (e->d_name[0] != '.' && strlen(list) + strlen(e->d_name) + 3 < sizeof(list))
                    {
                        strcat(list, list[0] ? ", " : "");
                        strcat(list, e->d_name);
                    }
                if (d)
                    closedir(d);
                SwanStationPS5_log("covers: %s holds: %s", dir, list[0] ? list : "(nothing)");
            }
            static const char *const MIXES[] = {"media/mixrbv2", "media/mixrbv1", "media/mix", "media/images"};
            for (size_t m = 0; m < sizeof(MIXES) / sizeof(MIXES[0]); ++m)
            {
                path_join(dir, sizeof(dir), bases[l], MIXES[m]);
                if (!dir_exists_cached(dir))
                    continue;
                for (int n = 0; n < count; ++n)
                    if (names[n][0] && named_image(dir, names[n], out, size, kind, front_size))
                        return true;
            }
        }
#endif
        if (!LOCAL_SUFFIXES[kind][0])
            continue;
        path_join(dir, sizeof(dir), bases[l], "images");
        if (!dir_exists_cached(dir))
            continue;
        for (size_t x = 0; x < 4 && LOCAL_SUFFIXES[kind][x]; ++x)
            for (int n = 0; n < count; ++n)
            {
                char name[200];
                snprintf(name, sizeof(name), "%.160s%s", names[n], LOCAL_SUFFIXES[kind][x]);
                if (names[n][0] && named_image(dir, name, out, size, kind, front_size))
                    return true;
            }
    }
    return false;
}

/* a file of a folder that is the game's picture: "<name>.<image>" or "<name> <checksum>.<image>" */
static bool picture_of(const char *file, const char *name)
{
    const size_t n = strlen(name);
    if (!n || strncasecmp(file, name, n) != 0 || !covers_is_image(file))
        return false;
    const char *rest = file + n;
    if (*rest == '.')
        return !strchr(rest + 1, '.');
    if (*rest != ' ')
        return false;
    size_t hex = 0;
    for (++rest; isxdigit((unsigned char)rest[hex]); ++hex)
        ;
    return hex == 32 && rest[hex] == '.';
}

int covers_local_all(const char *folder, const char *file_name, const char *disc_name, char (*out)[SwanStationPS5_PATH_MAX],
                     int max)
{
    int count = 0;
    if (!folder || !folder[0])
        return 0;
#if defined(STATION_ARCADE_SHELF)
    {
        /* the flyer matched by title, in the game's folder or the one above */
        char up_dir[SwanStationPS5_PATH_MAX];
        str_copy(up_dir, sizeof(up_dir), folder);
        char *cut = strrchr(up_dir, '/');
        if (cut && cut != up_dir)
            *cut = '\0';
        count += flyers_of_game_all(folder, file_name, out + count, max - count);
        if (cut)
            count += flyers_of_game_all(up_dir, file_name, out + count, max - count);
    }
#endif
    char bases[2][SwanStationPS5_PATH_MAX];
    str_copy(bases[0], sizeof(bases[0]), folder);
    str_copy(bases[1], sizeof(bases[1]), folder);
    char *up = strrchr(bases[1], '/');
    const int levels = up && up != bases[1] ? 2 : 1;
    if (up)
        *up = '\0';
    for (int l = 0; l < levels && count < max; ++l)
    {
        char media[SwanStationPS5_PATH_MAX];
        path_join(media, sizeof(media), bases[l], "media");
        DIR *d = opendir(media);
        if (!d)
            continue;
        char kinds[32][64];
        int nk = 0;
        struct dirent *e;
        while ((e = readdir(d)) && nk < 32)
            if (e->d_name[0] != '.' && strcasecmp(e->d_name, "videos") && strcasecmp(e->d_name, "manuals") &&
                strlen(e->d_name) < sizeof(kinds[0]))
                str_copy(kinds[nk++], sizeof(kinds[0]), e->d_name);
        closedir(d);
        for (int k = 0; k < nk && count < max; ++k)
        {
            char dir[SwanStationPS5_PATH_MAX];
            path_join(dir, sizeof(dir), media, kinds[k]);
            DIR *kd = opendir(dir);
            if (!kd)
                continue;
            while ((e = readdir(kd)) && count < max)
                if ((file_name && picture_of(e->d_name, file_name)) || (disc_name && picture_of(e->d_name, disc_name)))
                    path_join(out[count++], SwanStationPS5_PATH_MAX, dir, e->d_name);
            closedir(kd);
        }
    }
    return count;
}

void covers_custom_dir(char *out, size_t size)
{
    path_join(out, size, paths.covers, "custom");
}

/* YmirStation: the Saturn's box art (libretro-thumbnails' Sega_-_Saturn, and its list in
 * assets/saturn-boxarts-index.txt, written by tools/make-art-index.py) instead of the PlayStation's. */
#if defined(SwanStationPS5_CORE_YMIR)
#define ART_BY_NAME 1 /* matched by the game's name only */
#define BOXARTS_BASE "https://raw.githubusercontent.com/libretro-thumbnails/Sega_-_Saturn/master/Named_Boxarts/"
#define BOXARTS_INDEX "saturn-boxarts-index.txt"
#elif defined(STATION_PCE)
/* TurboStation: three of libretro-thumbnails' folders, by the game's media (library_media): HuCards, CDs, SuperGrafx */
#define ART_BY_NAME 1
#define THUMBS "https://raw.githubusercontent.com/libretro-thumbnails/"
static const char *const BOXARTS_BASES[LIBRARY_MEDIA_COUNT] = {
    THUMBS "NEC_-_PC_Engine_-_TurboGrafx_16/master/Named_Boxarts/",
    THUMBS "NEC_-_PC_Engine_CD_-_TurboGrafx-CD/master/Named_Boxarts/",
    THUMBS "NEC_-_PC_Engine_SuperGrafx/master/Named_Boxarts/"};
static const char *const BOXARTS_INDEXES[LIBRARY_MEDIA_COUNT] = {"pce-boxarts-index.txt", "pcecd-boxarts-index.txt",
                                                                 "sgx-boxarts-index.txt"};
#define BOXARTS_BASE BOXARTS_BASES[job->media]
#define BOXARTS_INDEX BOXARTS_INDEXES[job->media]
#elif defined(STATION_MD)
/* MegaStation: libretro-thumbnails' folders by the game's media (library_media): Mega Drive cartridges, Sega CD discs,
 * 32X cartridges, and Sega CD 32X discs (in the Mega-CD's folder) */
#define ART_BY_NAME 1
#define THUMBS "https://raw.githubusercontent.com/libretro-thumbnails/"
static const char *const BOXARTS_BASES[LIBRARY_MEDIA_COUNT] = {
    THUMBS "Sega_-_Mega_Drive_-_Genesis/master/Named_Boxarts/", THUMBS "Sega_-_Mega-CD_-_Sega_CD/master/Named_Boxarts/",
    THUMBS "Sega_-_32X/master/Named_Boxarts/", THUMBS "Sega_-_Mega-CD_-_Sega_CD/master/Named_Boxarts/"};
static const char *const BOXARTS_INDEXES[LIBRARY_MEDIA_COUNT] = {"md-boxarts-index.txt", "mdcd-boxarts-index.txt",
                                                                 "32x-boxarts-index.txt", "mdcd-boxarts-index.txt"};
#define BOXARTS_BASE BOXARTS_BASES[job->media]
#define BOXARTS_INDEX BOXARTS_INDEXES[job->media]
#elif defined(STATION_STEREO)
/* StereoStation: libretro-thumbnails' folders by the game's media (library_media): Master System, NES (the Famicom's
 * cartridges are in it), Famicom Disk System, and the arcade games (their flyers, in its FBNeo folder: the sets' names
 * are MAME's too); lists written by tools/make-art-index.py --stereo */
#define ART_BY_NAME 1
#define THUMBS "https://raw.githubusercontent.com/libretro-thumbnails/"
static const char *const BOXARTS_BASES[LIBRARY_MEDIA_COUNT] = {
    THUMBS "Sega_-_Master_System_-_Mark_III/master/Named_Boxarts/",
    THUMBS "Nintendo_-_Nintendo_Entertainment_System/master/Named_Boxarts/",
    THUMBS "Nintendo_-_Family_Computer_Disk_System/master/Named_Boxarts/",
    THUMBS "FBNeo_-_Arcade_Games/master/Named_Boxarts/"};
#undef THUMBS
static const char *const BOXARTS_INDEXES[LIBRARY_MEDIA_COUNT] = {"sms-boxarts-index.txt", "nes-boxarts-index.txt",
                                                                 "fds-boxarts-index.txt", "fbneo-boxarts-index.txt"};
#define BOXARTS_BASE BOXARTS_BASES[job->media]
#define BOXARTS_INDEX BOXARTS_INDEXES[job->media]
#elif defined(STATION_ART_PREFIX)
/* another system's: libretro-thumbnails' folder its profile names (STATION_THUMBNAILS; none: no downloads), and its
 * list, assets/<prefix>-boxarts-index.txt (tools/make-art-index.py --system) */
#define ART_BY_NAME 1
#define BOXARTS_BASE "https://raw.githubusercontent.com/libretro-thumbnails/" STATION_THUMBNAILS "/master/Named_Boxarts/"
#define BOXARTS_INDEX STATION_ART_PREFIX "-boxarts-index.txt"
#define BOXARTS_NONE (!STATION_THUMBNAILS[0])
#else
#define ART_BY_NAME 0
#define BOXARTS_BASE "https://raw.githubusercontent.com/libretro-thumbnails/Sony_-_PlayStation/master/Named_Boxarts/"
#define BOXARTS_INDEX "boxarts-index.txt"
#endif

#ifndef BOXARTS_NONE
#define BOXARTS_NONE 0
#endif

/* libretro-thumbnails keeps one picture for games that share it (a Rev 1 and its first release, say): the others are
 * git symlinks, and GitHub's raw files give their target's name (a few bytes of text, "Mega Man X (USA).png") instead
 * of the picture. True, with the picture's file name in `target`, when the file at `path` is one. */
static bool link_target(const char *path, char *target, size_t size)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    char text[300];
    const size_t n = fread(text, 1, sizeof(text) - 1, f);
    const bool more = n >= sizeof(text) - 1; /* (no fgetc: a whole read says it) */
    fclose(f);
    if (more || n < 5 || (unsigned char)text[0] == 0x89 || (unsigned char)text[0] == 0xff)
        return false; /* a picture (PNG, JPEG), or too long to be a name */
    size_t end = n;
    while (end > 0 && (text[end - 1] == ' ' || text[end - 1] == '\r' || text[end - 1] == '\n' || text[end - 1] == '\t'))
        --end;
    text[end] = '\0';
    const char *name = strrchr(text, '/') ? strrchr(text, '/') + 1 : text;
    const size_t len = strlen(name);
    if (len < 5 || (strcmp(name + len - 4, ".png") && strcmp(name + len - 4, ".jpg")))
        return false;
    for (const char *c = name; *c; ++c)
        if ((unsigned char)*c < 0x20)
            return false;
    str_copy(target, size, name);
    return true;
}

static bool download_by_name(const Slot *job, const char *file, const char *path);

/* the picture a link file at `path` names, downloaded in its place (once: a link to a link is left) */
static bool follow_link(const Slot *job, const char *path)
{
    char target[300];
    if (!link_target(path, target, sizeof(target)))
        return false;
    remove(path);
    static _Thread_local int depth;
    if (depth > 0)
        return false;
    ++depth;
    const bool ok = download_by_name(job, target, path);
    --depth;
    SwanStationPS5_log("covers: %s: the same picture as %s: %s", job->title, target, ok ? "ok" : "failed");
    return ok;
}

/* Named_Boxarts/<file> into `path`; true when it came. Runs on the worker thread. */
static bool download_by_name(const Slot *job, const char *file, const char *path)
{
    (void)job; /* the base depends on it on a system with several art folders */
    if (BOXARTS_NONE) /* a system without a libretro-thumbnails folder (StubStation) */
        return false;
    char url[700], dir[SwanStationPS5_PATH_MAX];
    size_t w = (size_t)snprintf(url, sizeof(url), "%s", BOXARTS_BASE);
    for (const unsigned char *p = (const unsigned char *)file; *p && w + 4 < sizeof(url); ++p)
    {
        if (isalnum(*p) || strchr("-._~", *p))
            url[w++] = (char)*p;
        else
            w += (size_t)snprintf(url + w, sizeof(url) - w, "%%%02X", *p);
    }
    url[w] = '\0';
    str_copy(dir, sizeof(dir), path);
    *strrchr(dir, '/') = '\0';
    make_dirs(dir);
    NetResult r = net_download(url, path);
    if (r == NET_UNAVAILABLE && ++network_failures == 3)
        SwanStationPS5_log("covers: network unavailable, downloads paused");
    if (r == NET_OK)
        network_failures = 0;
    if (r == NET_OK && path_exists(path))
    {
        char target[300];
        if (link_target(path, target, sizeof(target)))
            return follow_link(job, path);
        return true;
    }
    return false;
}

/* When no name in the art list is the game's (cheats_best_in_index: every word of the shorter name in the longer, most
 * of them shared), the closest one that is still clearly it: three quarters of the words shared, the same numbers
 * ("Sonic 2" is "Sonic the Hedgehog 2", not "Sonic 3"), its region first */
static bool closest_in_index(const Slot *job, char *name, size_t size)
{
    char path[SwanStationPS5_PATH_MAX];
    plat_asset_path(path, sizeof(path), BOXARTS_INDEX);
    FILE *f = fopen(path, "r");
    if (!f)
        return false;
    const char *want = job->full_name[0] ? job->full_name : job->title;
    int best = 0, second = 0;
    char line[256], runner[256] = "";
    while (fgets(line, sizeof(line), f))
    {
        line[strcspn(line, "\r\n")] = '\0';
        if (!line[0] || line[0] == '#' || strstr(line, "(Beta") || strstr(line, "(Proto") || strstr(line, "(Demo"))
            continue;
        int score = titles_similarity(want, line);
        if (score < 750)
            continue;
        score += library_region_bonus(line, job->region);
        if (score > best)
        {
            second = best;
            str_copy(runner, sizeof(runner), name);
            best = score;
            str_copy(name, size, line);
        }
        else if (score > second)
        {
            second = score;
            str_copy(runner, sizeof(runner), line);
        }
    }
    fclose(f);
    if (best > 0)
    {
        char then[300] = "";
        if (second)
            snprintf(then, sizeof(then), "; then %s (%d)", runner, second);
        SwanStationPS5_log("covers: %s (region %d): closest %s (%d)%s", job->title, job->region, name, best, then);
    }
    return best > 0;
}

/* Finds or fetches the art for one slot. Runs on the worker thread. */
static uint8_t *produce(const Slot *job, int *w, int *h, bool *placeholder, int *source)
{
    int unused_source;
    if (!source)
        source = &unused_source;
    char path[SwanStationPS5_PATH_MAX];
    *placeholder = false;
    covers_custom_dir(path, sizeof(path));
    const char *names[][2] = {
        {path, job->key},                       /* picked on the shelf */
        {path, job->legacy},                    /* picked before 0.9.0, when covers weren't kept by region: still yours */
        {job->folder, "cover"},                 /* beside the game */
        {job->folder, job->disc_name},
        {paths.covers, job->title},             /* in covers/, by name */
        {paths.covers, job->disc_name},
        {paths.covers, job->serial},
    };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
    {
        uint8_t *px = load_named(names[i][0], names[i][1], w, h);
        if (px)
        {
            *source = i < 2 ? COVER_FROM_PICKED : i < 4 ? COVER_FROM_BESIDE : COVER_FROM_FOLDER;
            return px;
        }
        if (i == 3) /* after those beside the game: another frontend's art of it (covers_local_art) */
        {
            char local[SwanStationPS5_PATH_MAX];
            if (covers_local_art(job->folder, job->file_name, job->disc_name, LOCAL_ART_COVER, local, sizeof(local)) &&
                (px = load_image_kept(local, w, h)) != NULL)
            {
                *source = COVER_FROM_SCRAPED;
                return px;
            }
#if defined(STATION_ARCADE_SHELF)
            /* or named as the shelf keeps the pictures picked on it (covers/custom/Dead_or_Alive.png), copied to the
             * games' media folders (screenshottitle...) to share them */
            if (covers_local_art(job->folder, job->key, job->legacy, LOCAL_ART_COVER, local, sizeof(local)) &&
                (px = load_image_kept(local, w, h)) != NULL)
            {
                *source = COVER_FROM_SCRAPED;
                return px;
            }
#endif
        }
    }
    if (job->serial[0] && !ART_BY_NAME) /* YmirStation: no Saturn covers by serial (xlenore's are PlayStation ones) */
    {
        cache_path(path, sizeof(path), job->serial);
        if (!path_exists(path) && download_enabled && network_failures < 3)
        {
            SDL_LockMutex(net_lock);
            char url[256], dir[SwanStationPS5_PATH_MAX];
            covers_url(url, sizeof(url), style, job->serial);
            str_copy(dir, sizeof(dir), path);
            *strrchr(dir, '/') = '\0';
            make_dirs(dir);
            NetResult r = net_download(url, path);
            if (r == NET_UNAVAILABLE && ++network_failures == 3)
                SwanStationPS5_log("covers: network unavailable, downloads paused");
            if (r == NET_OK)
                network_failures = 0;
            SDL_UnlockMutex(net_lock);
        }
        uint8_t *px = path_exists(path) ? load_image(path, w, h) : NULL;
        if (px)
        {
            *source = COVER_FROM_DOWNLOAD;
            return px;
        }
    }
#if defined(STATION_ARCADE_ART)
    /* NaomiStation, ChihiroStation: the game's title screen from libretro-thumbnails (src/core/naomi_art.inc) or ArcadeDB,
     * as the shelf's picture of it, kept in covers/titles/<set>.png; not looked for again within a week of finding none.
     * ArcadeDB's title screen is often a black frame or the BIOS's screen (a game MAME doesn't run): a nearly plain
     * picture isn't taken, its in-game picture is instead (and with neither, the name's poster) */
    {
        char file[140], url[700];
        snprintf(file, sizeof(file), "titles/%.100s.png", job->file_name);
        path_join(path, sizeof(path), paths.covers, file);
        const bool from_adb =
            arcade_art_url(job->file_name, false, url, sizeof(url)) && strstr(url, "service_scraper.php") != NULL;
        if (from_adb && path_exists(path) && arcade_art_plain(path)) /* (kept before the check came) */
            remove(path);
        /* (ArcadeDB's are asked whatever an earlier look remembered: those weren't looked for then) */
        if (!path_exists(path) && download_enabled && network_failures < 3 && url[0] &&
            (from_adb || !missed_recently(job->key)))
        {
            SDL_LockMutex(net_lock);
            char dir[SwanStationPS5_PATH_MAX], target[300];
            str_copy(dir, sizeof(dir), path);
            *strrchr(dir, '/') = '\0';
            make_dirs(dir);
            for (int k = 0; k < (from_adb ? 2 : 1) && !path_exists(path); ++k)
            {
                if (k == 1 && !arcade_art_url(job->file_name, true, url, sizeof(url)))
                    break;
                NetResult r = arcade_art_resolve(url, sizeof(url)) ? net_download(url, path) : NET_NOT_FOUND;
                /* a git symlink (one picture for several sets): the picture it names, in the same folder */
                if (r == NET_OK && link_target(path, target, sizeof(target)) && strrchr(url, '/'))
                {
                    size_t w = (size_t)(strrchr(url, '/') + 1 - url);
                    for (const unsigned char *c = (const unsigned char *)target; *c && w + 4 < sizeof(url); ++c)
                    {
                        if (isalnum(*c) || strchr("-._~", *c))
                            url[w++] = (char)*c;
                        else
                            w += (size_t)snprintf(url + w, sizeof(url) - w, "%%%02X", *c);
                    }
                    url[w] = '\0';
                    remove(path);
                    r = net_download(url, path);
                }
                if (r == NET_UNAVAILABLE && ++network_failures == 3)
                    SwanStationPS5_log("covers: network unavailable, downloads paused");
                if (r == NET_OK)
                    network_failures = 0;
                if (r != NET_OK || !picture_ok(path, job->title))
                    remove(path);
                if (from_adb && path_exists(path) && arcade_art_plain(path))
                {
                    SwanStationPS5_log("covers: %s's %s is nearly one colour, not used", job->title,
                                       k ? "in-game picture" : "title screen");
                    remove(path);
                }
                SwanStationPS5_log("covers: %s's %s (%s): %s", job->title, k ? "in-game picture" : "title screen", url,
                                   path_exists(path) ? "ok" : "none");
            }
            /* (ArcadeDB, for a set libretro-thumbnails lacks: asked again next time, not remembered as none) */
            if (!path_exists(path) && network_failures == 0 && !from_adb)
                remember_miss(job->key);
            SDL_UnlockMutex(net_lock);
        }
        /* none downloaded: an art pack's title screen, or its in-game picture (arcade_art_pack) */
        for (int k = 0; k < 2 && !path_exists(path); ++k)
        {
            char from[SwanStationPS5_PATH_MAX], dir[SwanStationPS5_PATH_MAX];
            if (!arcade_art_pack(job->file_name, k == 1, from, sizeof(from)))
                continue;
            str_copy(dir, sizeof(dir), path);
            *strrchr(dir, '/') = '\0';
            make_dirs(dir);
            const bool ok = file_copy(from, path) && picture_ok(path, job->title);
            if (!ok)
                remove(path);
            SwanStationPS5_log("covers: %s's picture from the art pack %s: %s", job->title, from, ok ? "ok" : "failed");
        }
        uint8_t *px = path_exists(path) ? load_image(path, w, h) : NULL;
        if (px)
        {
            *source = COVER_FROM_DOWNLOAD;
            return px;
        }
    }
#endif
    /* by name: libretro-thumbnails' box art, for discs without a (known) serial */
    {
        char file[140];
        snprintf(file, sizeof(file), "boxart/%.100s.png", job->key);
        path_join(path, sizeof(path), paths.covers, file);
        /* one download at a time (and the art lists' matching): the cover already here is decoded without waiting; not
         * looked for again within a week of finding none */
        const bool missed = !path_exists(path) && missed_recently(job->key);
        const bool fetch = !path_exists(path) && download_enabled && network_failures < 3 && !missed;
        if (fetch)
            SDL_LockMutex(net_lock);
        /* YmirStation: the box art named like the disc's Redump name (one picture for every disc of a set) */
        if (ART_BY_NAME && fetch && job->full_name[0] && !path_exists(path))
        {
            char candidates[3][256];
            int count = 0;
            saturn_thumbnail_name(job->full_name, candidates[count++], sizeof(candidates[0]));
            char whole[256];
            if (saturn_without_disc(job->full_name, whole, sizeof(whole)))
                saturn_thumbnail_name(whole, candidates[count++], sizeof(candidates[0]));
            /* a revision ("Mega Man X (USA) (Rev 1)") shares its first release's picture: that name too */
            {
                const char *rev = strstr(candidates[0], " (Rev ");
                const char *close = rev ? strchr(rev + 2, ')') : NULL;
                if (rev && close)
                {
                    snprintf(candidates[count], sizeof(candidates[0]), "%.*s%s", (int)(rev - candidates[0]), candidates[0],
                             close + 1);
                    ++count;
                }
            }
            bool got = false;
            for (int c = 0; c < count && !got; ++c)
            {
                char file[270];
                snprintf(file, sizeof(file), "%s.png", candidates[c]);
                got = download_by_name(job, file, path) && picture_ok(path, job->title);
                if (got)
                    SwanStationPS5_log("covers: %s by its Redump name (%s): ok", job->title, candidates[c]);
            }
            if (!got && network_failures < 3)
                SwanStationPS5_log("covers: %s: no box art named %s, trying the closest name", job->title, candidates[0]);
        }
        if (fetch && !path_exists(path) && network_failures < 3)
        {
            Game g;
            memset(&g, 0, sizeof(g));
            str_copy(g.title, sizeof(g.title), job->title);
            str_copy(g.disc_name, sizeof(g.disc_name), job->disc_name);
            str_copy(g.serial, sizeof(g.serial), job->serial);
            char name[256], top[3][256];
            int scores[3];
            const int found = cheats_top_in_index(&g, BOXARTS_INDEX, top, scores, 3);
            if (found)
            {
                str_copy(name, sizeof(name), top[0]);
                bool ok = download_by_name(job, name, path) && picture_ok(path, job->title);
                /* what it was chosen over, for a wrong cover's report */
                char others[600] = "";
                for (int c = 1; c < found; ++c)
                    snprintf(others + strlen(others), sizeof(others) - strlen(others), "%s%s (%d)", c > 1 ? ", " : "; then ",
                             top[c], scores[c]);
                SwanStationPS5_log("covers: %s (region %d) by name: %s (%d): %s%s", job->title, job->region, name,
                                   scores[0], ok ? "ok" : "failed", others);
            }
            else if (closest_in_index(job, name, sizeof(name)))
            {
                bool ok = download_by_name(job, name, path) && picture_ok(path, job->title);
                SwanStationPS5_log("covers: %s by its closest name (%s): %s", job->title, name, ok ? "ok" : "failed");
            }
        }
        if (fetch && !path_exists(path) && network_failures == 0)
            remember_miss(job->key); /* none found (the network itself working): not asked again for a week */
        if (fetch)
            SDL_UnlockMutex(net_lock);
        uint8_t *px = path_exists(path) ? load_image(path, w, h) : NULL;
        if (!px && path_exists(path) && download_enabled && network_failures < 3)
        {
            /* an earlier version kept a link file there: the picture it names instead */
            char target[300];
            if (link_target(path, target, sizeof(target)))
            {
                SDL_LockMutex(net_lock);
                follow_link(job, path);
                SDL_UnlockMutex(net_lock);
                px = path_exists(path) ? load_image(path, w, h) : NULL;
            }
            else
                picture_ok(path, job->title); /* what it holds, in the log; gone, so the next session fetches it again */
        }
        if (px)
        {
            *source = COVER_FROM_DOWNLOAD;
            return px;
        }
    }
    /* art found beside the game files by tools/SwanStationPS5_sync.py: better than nothing */
    if (job->folder[0])
    {
        path_join(path, sizeof(path), job->folder, "fallback-cover.png");
        uint8_t *px = path_exists(path) ? load_image(path, w, h) : NULL;
        if (px)
        {
            *source = COVER_FROM_BESIDE;
            return px;
        }
    }
    *placeholder = true;
    *source = COVER_FROM_NONE;
    SDL_LockMutex(net_lock); /* the text renderer is shared */
    uint8_t *card = title_card(job->title, w, h);
    SDL_UnlockMutex(net_lock);
    return card;
}

static int worker_main(void *unused)
{
    (void)unused;
    SDL_LockMutex(lock);
    while (!quit)
    {
        if (queue_len == 0)
        {
            SDL_CondWait(wake, lock);
            continue;
        }
        int index = queue[0]; /* the nearest the cursor (covers_update_view keeps the queue in that order) */
        memmove(queue, queue + 1, (size_t)--queue_len * sizeof(int));
        if (index >= slot_count || slots[index].state != SLOT_QUEUED || slots[index].busy)
            continue;
        slots[index].busy = true;
        Slot job = slots[index]; /* copy: strings stay valid without the lock */
        const unsigned job_generation = generation;
        ++downloading;
        SDL_UnlockMutex(lock);

        int w = 0, h = 0;
        bool placeholder;
        int source = COVER_FROM_NONE;
        uint8_t *px = produce(&job, &w, &h, &placeholder, &source);

        SDL_LockMutex(lock);
        --downloading;
        if (job_generation != generation) /* the library changed under it */
        {
            free(px);
            continue;
        }
        if (index < slot_count)
            slots[index].busy = false;
        if (index < slot_count && slots[index].state == SLOT_QUEUED && px)
        {
#if defined(STATION_STEREO)
            if (slots[index].fds)
                h = fds_crop_bottom(px, w, h); /* (the rows below stay in the buffer, unused) */
#endif
            slots[index].pixels = px;
            slots[index].w = w;
            slots[index].h = h;
            /* average of a sparse grid, darkened towards the theme */
            uint64_t sum[3] = {0, 0, 0};
            int samples = 0;
            for (int y = h / 16; y < h; y += h / 8 + 1)
                for (int x = w / 16; x < w; x += w / 8 + 1, ++samples)
                    for (int c = 0; c < 3; ++c)
                        sum[c] += px[((size_t)y * w + x) * 4 + c];
            if (samples)
                slots[index].color = 0xff000000u | (uint32_t)(sum[0] / samples) << 16 |
                                     (uint32_t)(sum[1] / samples) << 8 | (uint32_t)(sum[2] / samples);
            slots[index].placeholder = placeholder;
            slots[index].source = (int8_t)source;
            slots[index].state = SLOT_READY;
        }
        else
        {
            free(px);
            if (index < slot_count && slots[index].state == SLOT_QUEUED)
                slots[index].state = SLOT_EMPTY;
        }
    }
    SDL_UnlockMutex(lock);
    return 0;
}

/* ---------------------------------------------------------------- main thread */

static void free_slots(void)
{
    for (int i = 0; i < slot_count; ++i)
    {
        plat_texture_free(slots[i].texture);
        free(slots[i].pixels);
    }
    free(slots);
    slots = NULL;
    slot_count = 0;
}

void covers_start(const Library *lib, const Paths *p, const Settings *settings)
{
    if (!lock)
    {
        lock = SDL_CreateMutex();
        miss_lock = SDL_CreateMutex();
        net_lock = SDL_CreateMutex();
        if (!dir_lock)
            dir_lock = SDL_CreateMutex();
        wake = SDL_CreateCond();
    }
    SDL_LockMutex(lock);
    free_slots();
    queue_len = 0;
    ++generation;
    paths = *p;
    style = settings->cover_style;
#if defined(STATION_ARCADE_SHELF) && !defined(STATION_ARCADE_ART)
    download_enabled = false; /* the PlayStation's cover sites have no arcade flyers: the share's own art only */
#else
    download_enabled = settings->cover_download && net_available();
#endif
    local_art_enabled = settings->local_art;
    covers_local_forget(); /* a rescan (and every restart of the covers): the art folders are looked for again */
    network_failures = 0;
    slot_count = lib->count;
    slots = calloc((size_t)(slot_count ? slot_count : 1), sizeof(Slot));
    for (int i = 0; i < slot_count; ++i)
    {
        str_copy(slots[i].title, sizeof(slots[i].title), lib->games[i].title);
        str_copy(slots[i].serial, sizeof(slots[i].serial), lib->games[i].serial);
        str_copy(slots[i].id, sizeof(slots[i].id), lib->games[i].id);
        str_copy(slots[i].disc_name, sizeof(slots[i].disc_name), lib->games[i].disc_name);
        str_copy(slots[i].folder, sizeof(slots[i].folder), lib->games[i].folder);
        covers_file_name(&lib->games[i], slots[i].file_name, sizeof(slots[i].file_name));
#if defined(STATION_STEREO)
        slots[i].fds = !str_icmp(path_ext(lib->games[i].path), "fds");
#endif
        const GameInfo *info = gamedb_get(lib->games[i].serial);
        if (info)
            str_copy(slots[i].full_name, sizeof(slots[i].full_name), info->full_name);
#if defined(STATION_NAME_REGIONS)
        /* no game list: the file's own name, as No-Intro and Redump name it, is the box art's name */
        else if (strchr(lib->games[i].disc_name, '('))
            str_copy(slots[i].full_name, sizeof(slots[i].full_name), lib->games[i].disc_name);
#endif
        slots[i].media = library_media(&lib->games[i]);
        library_cover_key(&lib->games[i], slots[i].key, sizeof(slots[i].key));
        if (lib->games[i].serial[0])
            str_copy(slots[i].legacy, sizeof(slots[i].legacy), lib->games[i].id);
        else
            library_title_id(&lib->games[i], slots[i].legacy, sizeof(slots[i].legacy));
        slots[i].region = library_game_region(&lib->games[i]);
    }
    /* covers were kept by id (the title, for a game without a serial), one for every region's release of a game: a
     * game alone with its id takes its cover over under its new key; for games sharing one, it's left (it was one of
     * theirs, maybe the other's) and each gets its own */
    int moved = 0;
    for (int i = 0; i < slot_count; ++i)
    {
        if (!strcmp(slots[i].key, slots[i].legacy))
            continue; /* a game with a serial: its id is its own */
        for (int k = 0; k < slot_count && !slots[i].id_shared; ++k)
            slots[i].id_shared = k != i && !strcmp(slots[k].legacy, slots[i].legacy);
        if (slots[i].id_shared)
            continue;
        char from[SwanStationPS5_PATH_MAX], to[SwanStationPS5_PATH_MAX], file[160];
        snprintf(file, sizeof(file), "boxart/%.100s.png", slots[i].legacy);
        path_join(from, sizeof(from), paths.covers, file);
        snprintf(file, sizeof(file), "boxart/%.100s.png", slots[i].key);
        path_join(to, sizeof(to), paths.covers, file);
        if (path_exists(from) && !path_exists(to) && rename(from, to) == 0)
            ++moved;
    }
    if (moved)
        SwanStationPS5_log("covers: %d covers now kept under their game's region", moved);
    SDL_UnlockMutex(lock);
    for (int i = 0; i < COVER_WORKERS; ++i)
        if (!workers[i])
            workers[i] = SDL_CreateThread(worker_main, "covers", NULL);
    SwanStationPS5_log("covers: %d games, style %d, downloads %s", slot_count, style,
              download_enabled ? "on" : "off");
}

void covers_stop(void)
{
    if (!lock)
        return;
    SDL_LockMutex(lock);
    quit = true;
    SDL_CondBroadcast(wake);
    SDL_UnlockMutex(lock);
    for (int i = 0; i < COVER_WORKERS; ++i)
    {
        if (workers[i])
            SDL_WaitThread(workers[i], NULL);
        workers[i] = NULL;
    }
    free_slots();
}

void covers_update(int center)
{
    covers_update_view(NULL, slot_count, center);
}

/* view[k] = library index shown at shelf position k (NULL: the library order). */
void covers_update_view(const int *view, int count, int center_pos)
{
    if (!slots)
        return;
    SDL_LockMutex(lock);
    /* how far each game is from the cursor */
    static int *distance;
    static int distance_size;
    if (distance_size < slot_count)
    {
        int *grown = realloc(distance, sizeof(int) * (size_t)slot_count);
        if (!grown)
        {
            SDL_UnlockMutex(lock);
            return;
        }
        distance = grown;
        distance_size = slot_count;
    }
    for (int i = 0; i < slot_count; ++i)
        distance[i] = 1 << 30;
    for (int k = 0; k < count; ++k)
    {
        int i = view ? view[k] : k;
        if (i >= 0 && i < slot_count)
            distance[i] = k > center_pos ? k - center_pos : center_pos - k;
    }
    /* upload a few finished images per frame, the nearest first */
    int uploads = 0;
    for (int d = 0; d <= KEEP_RADIUS && uploads < 3; ++d)
        for (int side = -1; side <= 1 && uploads < 3; side += 2)
        {
            int k = center_pos + d * side;
            int i = k >= 0 && k < count ? (view ? view[k] : k) : -1;
            if (i >= 0 && i < slot_count && slots[i].state == SLOT_READY)
            {
                Slot *s = &slots[i];
                PlatTexture *t = plat_texture_create_mips(s->pixels, s->w, s->h);
                free(s->pixels);
                s->pixels = NULL;
                plat_texture_free(s->texture);
                s->texture = t;
                s->state = SLOT_LOADED;
                ++uploads;
            }
            if (d == 0)
                break;
        }
    /* free far textures and far pixels; far covers still queued leave the queue (a fast scroll left them behind) */
    for (int i = 0; i < slot_count; ++i)
    {
        int d = distance[i];
        Slot *s = &slots[i];
        if (d > KEEP_RADIUS && s->state == SLOT_LOADED)
        {
            plat_texture_free(s->texture);
            s->texture = NULL;
            s->state = SLOT_EMPTY;
        }
        else if (d > KEEP_RADIUS && s->state == SLOT_READY)
        {
            free(s->pixels);
            s->pixels = NULL;
            s->state = SLOT_EMPTY;
        }
        else if (d > LOAD_RADIUS && s->state == SLOT_QUEUED && !s->busy)
            s->state = SLOT_EMPTY;
    }
    /* the queue again, nearest first: what was queued and is still near, and what is near and not loaded */
    queue_len = 0;
    for (int d = 0; d <= LOAD_RADIUS; ++d)
        for (int side = -1; side <= 1; side += 2)
        {
            int k = center_pos + d * side;
            if (k >= 0 && k < count && queue_len < QUEUE_SIZE)
            {
                int i = view ? view[k] : k;
                if (i >= 0 && i < slot_count && !slots[i].busy &&
                    (slots[i].state == SLOT_EMPTY || slots[i].state == SLOT_QUEUED))
                {
                    slots[i].state = SLOT_QUEUED;
                    queue[queue_len++] = i;
                }
            }
            if (d == 0)
                break;
        }
    if (queue_len)
        SDL_CondBroadcast(wake);
    SDL_UnlockMutex(lock);
}

PlatTexture *covers_get(int index)
{
    return (slots && index >= 0 && index < slot_count) ? slots[index].texture : NULL;
}

int covers_source(int index)
{
    return slots && index >= 0 && index < slot_count && slots[index].texture ? slots[index].source : COVER_FROM_NONE;
}

bool covers_is_placeholder(int index)
{
    return slots && index >= 0 && index < slot_count && slots[index].texture && slots[index].placeholder;
}

uint32_t covers_color(int index)
{
    return (slots && index >= 0 && index < slot_count && slots[index].texture) ? slots[index].color
                                                                               : 0;
}

void covers_reload(int index)
{
    if (!slots || index < 0 || index >= slot_count)
        return;
    SDL_LockMutex(lock);
    Slot *s = &slots[index];
    if (s->state == SLOT_READY || s->state == SLOT_LOADED)
    {
        free(s->pixels);
        s->pixels = NULL;
        s->state = SLOT_EMPTY; /* the old texture stays on screen until the new one is up */
    }
    SDL_UnlockMutex(lock);
}

int covers_downloading(void)
{
    if (!lock)
        return 0;
    SDL_LockMutex(lock);
    int n = queue_len + downloading;
    SDL_UnlockMutex(lock);
    return n;
}

/* ---------------------------------------------------------------- finding a cover */

/* Settings > Library and the shelf's cover picker: the box art libretro-thumbnails has under names like the game's (or
 * the words typed), best first, from the art list its media is looked up in (assets/<prefix>-boxarts-index.txt) */
int covers_candidates(int index, const char *query, char (*names)[200], int max)
{
    if (!slots || index < 0 || index >= slot_count || max <= 0 || BOXARTS_NONE)
        return 0;
    Slot copy;
    SDL_LockMutex(lock);
    copy = slots[index];
    SDL_UnlockMutex(lock);
    const Slot *job = &copy;
    (void)job; /* (BOXARTS_INDEX: the list for its media) */
    const char *want = query && query[0] ? query : copy.full_name[0] ? copy.full_name : copy.title;
    char path[SwanStationPS5_PATH_MAX];
    plat_asset_path(path, sizeof(path), BOXARTS_INDEX);
    FILE *f = fopen(path, "r");
    if (!f)
    {
        /* the build couldn't write the list (tools/make-art-index.py: GitHub refused, or no network then) */
        SwanStationPS5_log("covers: no box art list %s: nothing to search", path);
        return -1;
    }
    int lines = 0;
    /* the game's region comes first among names as alike */
    int scores[64] = {0}, n = 0;
    if (max > 64)
        max = 64;
    char line[256];
    while (fgets(line, sizeof(line), f))
    {
        line[strcspn(line, "\r\n")] = '\0';
        if (!line[0] || line[0] == '#')
            continue;
        ++lines;
        /* the words typed: each of them in the name; else the game's own name, alike */
        int score = query && query[0] ? titles_query_score(want, line) : titles_similarity(want, line);
        if (score < 300)
            continue;
        score += library_region_bonus(line, copy.region);
        if (strstr(line, "(Beta") || strstr(line, "(Proto") || strstr(line, "(Demo") || strstr(line, "(Sample"))
            score -= 60;
        int at = n < max ? n : max - 1;
        if (n == max && score <= scores[at])
            continue;
        while (at > 0 && scores[at - 1] < score)
        {
            scores[at] = scores[at - 1];
            str_copy(names[at], sizeof(names[0]), names[at - 1]);
            --at;
        }
        scores[at] = score;
        str_copy(names[at], sizeof(names[0]), line);
        if (n < max)
            ++n;
    }
    fclose(f);
    SwanStationPS5_log("covers: %s: \"%s\" in %d box art names: %d like it%s%s", copy.title, want, lines, n,
                       n ? ", first " : "", n ? names[0] : "");
    return n;
}

/* Fetches candidate `name` (an art list's file name) for game `index` into covers/online/; its path in `path`. It
 * blocks: call it from a thread. */
bool covers_fetch_candidate(int index, const char *name, char *path, size_t size)
{
    if (!slots || index < 0 || index >= slot_count || !net_available())
        return false;
    Slot copy;
    SDL_LockMutex(lock);
    copy = slots[index];
    SDL_UnlockMutex(lock);
    char file[260];
    snprintf(file, sizeof(file), "online/%.200s", name);
    path_join(path, size, paths.covers, file);
    if (path_exists(path))
        return true;
    SDL_LockMutex(net_lock);
    bool ok = download_by_name(&copy, name, path) && picture_ok(path, copy.title);
    SDL_UnlockMutex(net_lock);
    SwanStationPS5_log("covers: %s: fetched %s to choose from: %s", copy.title, name, ok ? "ok" : "failed");
    return ok;
}

/* Settings > Library > Look for every missing cover: every game's cover looked up in turn (beside the game first, then
 * downloaded when downloads are on), on a thread of its own, one at a time beside the shelf's workers; a game whose
 * cover arrives shows it */
static SDL_atomic_t fetch_all_done, fetch_all_total, fetch_all_found, fetch_all_running, fetch_all_again;

/* a cover picked on the shelf: what it shows whatever is downloaded */
static bool has_custom(const Slot *job)
{
    char dir[SwanStationPS5_PATH_MAX];
    covers_custom_dir(dir, sizeof(dir));
    for (int k = 0; k < 2; ++k)
        for (size_t i = 0; i < 3; ++i)
        {
            char file[200], path[SwanStationPS5_PATH_MAX];
            snprintf(file, sizeof(file), "%s.%s", k ? job->legacy : job->key, IMAGE_EXTS[i]);
            path_join(path, sizeof(path), dir, file);
            if (path_exists(path))
                return true;
        }
    return false;
}

static int fetch_all_main(void *unused)
{
    (void)unused;
    const int total = SDL_AtomicGet(&fetch_all_total);
    for (int i = 0; i < total && !quit; ++i)
    {
        Slot copy;
        SDL_LockMutex(lock);
        const bool ok = slots && i < slot_count;
        if (ok)
            copy = slots[i];
        SDL_UnlockMutex(lock);
        if (!ok)
            break;
        char file[140], path[SwanStationPS5_PATH_MAX], old[SwanStationPS5_PATH_MAX];
        snprintf(file, sizeof(file), "boxart/%.100s.png", copy.key);
        path_join(path, sizeof(path), paths.covers, file);
        snprintf(old, sizeof(old), "%s.old", path);
        /* every cover again (covers_fetch_all(true)): the one downloaded before set aside (kept if none comes); picks stay */
        const bool again = SDL_AtomicGet(&fetch_all_again) && !has_custom(&copy) && path_exists(path) &&
                           rename(path, old) == 0;
        if (!path_exists(path) && (!has_custom(&copy) || !SDL_AtomicGet(&fetch_all_again)))
        {
            int w, h;
            bool placeholder = true;
            uint8_t *px = produce(&copy, &w, &h, &placeholder, NULL);
            free(px);
            const bool fetched = path_exists(path);
            if (again && !fetched)
                rename(old, path);
            else if (again)
                remove(old);
            if (!placeholder && (!again || fetched))
                SDL_AtomicAdd(&fetch_all_found, 1);
            if (!placeholder)
                covers_reload(i); /* the shelf shows it the next time it's near */
        }
        SDL_AtomicSet(&fetch_all_done, i + 1);
    }
    SwanStationPS5_log("covers: looked for every %scover: %d of %d games, %d found",
                       SDL_AtomicGet(&fetch_all_again) ? "" : "missing ", SDL_AtomicGet(&fetch_all_done),
                       total, SDL_AtomicGet(&fetch_all_found));
    SDL_AtomicSet(&fetch_all_running, 0);
    return 0;
}

int covers_remove_files(const char *dir)
{
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    int removed = 0;
    struct dirent *e;
    char path[SwanStationPS5_PATH_MAX];
    while ((e = readdir(d)) != NULL)
    {
        if (e->d_name[0] == '.' && (!e->d_name[1] || (e->d_name[1] == '.' && !e->d_name[2])))
            continue;
        path_join(path, sizeof(path), dir, e->d_name);
        if (remove(path) == 0) /* (a folder isn't removed while it holds files) */
            ++removed;
    }
    closedir(d);
    rmdir(dir);
    return removed;
}

int covers_clear_local(void)
{
    if (SDL_AtomicGet(&fetch_all_running))
        return -1;
    /* the downloaded covers (by serial, by name, looked at in the picker) and the copies of scraped art */
    /* and the covers picked by hand (Details, then Square, and the in-game menu's Screenshot used on the shelf) */
    static const char *const covers_dirs[] = {"default", "3d", "boxart", "online", "custom"};
    char dir[SwanStationPS5_PATH_MAX];
    int removed = 0;
    for (size_t i = 0; i < sizeof(covers_dirs) / sizeof(covers_dirs[0]); ++i)
    {
        path_join(dir, sizeof(dir), paths.covers, covers_dirs[i]);
        removed += covers_remove_files(dir);
    }
    path_join(dir, sizeof(dir), paths.cache, "local-art");
    removed += covers_remove_files(dir);
    misses_forget(); /* the games noted as having no cover: looked for again */
    SwanStationPS5_log("covers: cleared %d local covers", removed);
    return removed;
}

bool covers_fetch_all(bool again)
{
    /* no network needed: the art beside the games (on the console, a drive or an NFS share) comes first, and downloads
     * are only tried when they're on and the network is there (produce) */
    if (!slots || !SDL_AtomicCAS(&fetch_all_running, 0, 1))
        return false;
#if defined(STATION_ARCADE_SHELF)
    /* Supermodel's shelf: no downloads, every game's flyer and scraped art looked for again, on the console and the
     * shares (their folders listed again too) */
    covers_local_forget();
#endif
    misses_forget(); /* asked for: every cover looked for again */
    SDL_AtomicSet(&fetch_all_again, again);
    SDL_AtomicSet(&fetch_all_done, 0);
    SDL_AtomicSet(&fetch_all_found, 0);
    SDL_AtomicSet(&fetch_all_total, slot_count);
    SDL_Thread *t = SDL_CreateThread(fetch_all_main, "covers-all", NULL);
    if (!t)
    {
        SDL_AtomicSet(&fetch_all_running, 0);
        return false;
    }
    SDL_DetachThread(t);
    return true;
}

bool covers_fetch_all_progress(int *done, int *total, int *found)
{
    *done = SDL_AtomicGet(&fetch_all_done);
    *total = SDL_AtomicGet(&fetch_all_total);
    *found = SDL_AtomicGet(&fetch_all_found);
    return SDL_AtomicGet(&fetch_all_running) != 0;
}
