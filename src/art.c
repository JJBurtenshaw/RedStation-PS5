/*
 * SwanStationPS5 - game art downloaded on demand: bezels (The Bezel Project), title
 * screens and gameplay pictures (libretro-thumbnails).
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Each source has a list of its PlayStation pictures in assets/ (written by
 * tools/make-art-index.py, Redump-style names as the cheat files). A game's
 * best match is downloaded once, on a thread, into <root>/art/<kind>/<id>.png;
 * from then on it comes from there. One download at a time.
 */
#include "art.h"

#include "app.h"
#include "cheats.h"
#include "covers.h"
#include "net.h"
#include "platform/platform.h"
#include "stb_image.h"

#include <SDL2/SDL.h>
#include <sys/stat.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(STATION_SUPERMODEL)
#include <dirent.h>
#include <time.h>
#include "../third_party/miniz/miniz.h"
#endif

static const struct
{
    const char *folder; /* under <root>/art */
    const char *index;  /* in assets/ */
    const char *base;   /* the download address, before the picture's name */
} KINDS[LIBRARY_MEDIA_COUNT][ART_KIND_COUNT] = {
#if defined(SwanStationPS5_CORE_YMIR)
    {
        /* YmirStation: the Saturn's (lists written by tools/make-art-index.py; a missing list means no pictures) */
        [ART_BEZEL] = {"bezels", "saturn-bezels-index.txt",
                       "https://raw.githubusercontent.com/thebezelproject/bezelproject-Saturn/master/"
                       "retroarch/overlay/GameBezels/Saturn/"},
        [ART_SNAP] = {"snaps", "saturn-snaps-index.txt",
                      "https://raw.githubusercontent.com/libretro-thumbnails/Sega_-_Saturn/master/Named_Snaps/"},
        [ART_TITLE] = {"titles", "saturn-titles-index.txt",
                       "https://raw.githubusercontent.com/libretro-thumbnails/Sega_-_Saturn/master/Named_Titles/"},
    },
#elif defined(STATION_PCE)
    /* TurboStation: the PC Engine's, one set of lists per media (library_media: HuCards, CDs, SuperGrafx; lists written
     * by tools/make-art-index.py --pce) */
#define BEZELS "https://raw.githubusercontent.com/thebezelproject/"
#define THUMBS "https://raw.githubusercontent.com/libretro-thumbnails/"
    {
        [ART_BEZEL] = {"bezels", "pce-bezels-index.txt", BEZELS "bezelproject-PCEngine/master/retroarch/overlay/GameBezels/PCEngine/"},
        [ART_SNAP] = {"snaps", "pce-snaps-index.txt", THUMBS "NEC_-_PC_Engine_-_TurboGrafx_16/master/Named_Snaps/"},
        [ART_TITLE] = {"titles", "pce-titles-index.txt", THUMBS "NEC_-_PC_Engine_-_TurboGrafx_16/master/Named_Titles/"},
    },
    {
        [ART_BEZEL] = {"bezels", "pcecd-bezels-index.txt", BEZELS "bezelproject-PCE-CD/master/retroarch/overlay/GameBezels/PCE-CD/"},
        [ART_SNAP] = {"snaps", "pcecd-snaps-index.txt", THUMBS "NEC_-_PC_Engine_CD_-_TurboGrafx-CD/master/Named_Snaps/"},
        [ART_TITLE] = {"titles", "pcecd-titles-index.txt", THUMBS "NEC_-_PC_Engine_CD_-_TurboGrafx-CD/master/Named_Titles/"},
    },
    {
        [ART_BEZEL] = {"bezels", "sgx-bezels-index.txt", BEZELS "bezelproject-SuperGrafx/master/retroarch/overlay/GameBezels/SuperGrafx/"},
        [ART_SNAP] = {"snaps", "sgx-snaps-index.txt", THUMBS "NEC_-_PC_Engine_SuperGrafx/master/Named_Snaps/"},
        [ART_TITLE] = {"titles", "sgx-titles-index.txt", THUMBS "NEC_-_PC_Engine_SuperGrafx/master/Named_Titles/"},
    },
#elif defined(STATION_MD)
    /* MegaStation: one set of lists per media (library_media: Mega Drive cartridges, Sega CD discs, 32X cartridges, Sega
     * CD 32X discs, these in the Mega-CD's folders; lists written by tools/make-art-index.py --md) */
#define BEZELS "https://raw.githubusercontent.com/thebezelproject/"
#define THUMBS "https://raw.githubusercontent.com/libretro-thumbnails/"
#define MD_CD_LISTS                                                                                                    \
    {                                                                                                                  \
        [ART_BEZEL] = {"bezels", "mdcd-bezels-index.txt", BEZELS "bezelproject-SegaCD/master/retroarch/overlay/GameBezels/SegaCD/"}, \
        [ART_SNAP] = {"snaps", "mdcd-snaps-index.txt", THUMBS "Sega_-_Mega-CD_-_Sega_CD/master/Named_Snaps/"},          \
        [ART_TITLE] = {"titles", "mdcd-titles-index.txt", THUMBS "Sega_-_Mega-CD_-_Sega_CD/master/Named_Titles/"},      \
    }
    {
        [ART_BEZEL] = {"bezels", "md-bezels-index.txt", BEZELS "bezelproject-MegaDrive/master/retroarch/overlay/GameBezels/MegaDrive/"},
        [ART_SNAP] = {"snaps", "md-snaps-index.txt", THUMBS "Sega_-_Mega_Drive_-_Genesis/master/Named_Snaps/"},
        [ART_TITLE] = {"titles", "md-titles-index.txt", THUMBS "Sega_-_Mega_Drive_-_Genesis/master/Named_Titles/"},
    },
    MD_CD_LISTS,
    {
        [ART_BEZEL] = {"bezels", "32x-bezels-index.txt", BEZELS "bezelproject-Sega32X/master/retroarch/overlay/GameBezels/Sega32X/"},
        [ART_SNAP] = {"snaps", "32x-snaps-index.txt", THUMBS "Sega_-_32X/master/Named_Snaps/"},
        [ART_TITLE] = {"titles", "32x-titles-index.txt", THUMBS "Sega_-_32X/master/Named_Titles/"},
    },
    MD_CD_LISTS,
#elif defined(STATION_STEREO)
    /* StereoStation: one set of lists per media (library_media: Master System, NES and Famicom cartridges, Disk System,
     * arcade; tools/make-art-index.py --stereo). No bezels: the eyes' pictures fill the view */
#define THUMBS "https://raw.githubusercontent.com/libretro-thumbnails/"
#define STEREO_LISTS(prefix, folder)                                                                                   \
    {                                                                                                                  \
        [ART_BEZEL] = {"bezels", "stereo-bezels-index.txt", ""}, /* (no such list) */                                 \
        [ART_SNAP] = {"snaps", prefix "-snaps-index.txt", THUMBS folder "/master/Named_Snaps/"},                       \
        [ART_TITLE] = {"titles", prefix "-titles-index.txt", THUMBS folder "/master/Named_Titles/"},                   \
    }
    STEREO_LISTS("sms", "Sega_-_Master_System_-_Mark_III"),
    STEREO_LISTS("nes", "Nintendo_-_Nintendo_Entertainment_System"),
    STEREO_LISTS("fds", "Nintendo_-_Family_Computer_Disk_System"),
    STEREO_LISTS("fbneo", "FBNeo_-_Arcade_Games"),
#elif defined(STATION_ART_PREFIX)
    /* another system's: the folders its profile names, the lists tools/make-art-index.py --system writes (a missing
     * list means no pictures: StubStation has none) */
    {
        [ART_BEZEL] = {"bezels", STATION_ART_PREFIX "-bezels-index.txt",
                       "https://raw.githubusercontent.com/thebezelproject/bezelproject-" STATION_BEZELS
                       "/master/retroarch/overlay/GameBezels/" STATION_BEZEL_FOLDER "/"},
        [ART_SNAP] = {"snaps", STATION_ART_PREFIX "-snaps-index.txt",
                      "https://raw.githubusercontent.com/libretro-thumbnails/" STATION_THUMBNAILS "/master/Named_Snaps/"},
        [ART_TITLE] = {"titles", STATION_ART_PREFIX "-titles-index.txt",
                       "https://raw.githubusercontent.com/libretro-thumbnails/" STATION_THUMBNAILS "/master/Named_Titles/"},
    },
#else
    {
        [ART_BEZEL] = {"bezels", "bezels-index.txt",
                       "https://raw.githubusercontent.com/thebezelproject/bezelproject-PSX/master/"
                       "retroarch/overlay/GameBezels/PSX/"},
        [ART_SNAP] = {"snaps", "snaps-index.txt",
                      "https://raw.githubusercontent.com/libretro-thumbnails/Sony_-_PlayStation/master/Named_Snaps/"},
        [ART_TITLE] = {"titles", "titles-index.txt",
                       "https://raw.githubusercontent.com/libretro-thumbnails/Sony_-_PlayStation/master/Named_Titles/"},
    },
#endif
};

enum
{
    ST_NEW,     /* not looked at yet */
    ST_LOADED,  /* texture holds it */
    ST_WAITING, /* a download is wanted (or running) */
    ST_NONE,    /* there's no such picture, or it couldn't be had: not this session */
};

#define SLOTS 8

typedef struct
{
    const Game *game;
    int kind, state;
    PlatTexture *texture;
    char name[256];      /* the match in the list */
    uint64_t used;
    bool verify;         /* loaded from a copy of another frontend's picture (its .src): checked once against it */
} Slot;

static Slot slots[SLOTS];
static uint64_t clock_tick;

static SDL_atomic_t busy;   /* a download is running */
static SDL_atomic_t result; /* 0 none, 1 arrived, 2 failed: for the slot below */
static int fetch_slot = -1;
static char fetch_url[700], fetch_dest[SwanStationPS5_PATH_MAX];
/* another frontend's picture beside the game, looked for first (covers_local_art): the game's folder and names, copied
 * for the thread; local_kind -1 for none (a bezel) */
static char local_folder[SwanStationPS5_PATH_MAX], local_file[160], local_disc[160];
#if defined(STATION_SUPERMODEL)
static char local_title[160]; /* Supermodel's shelf: the title as it names the pictures picked on it (Dead_or_Alive) */
#endif
static int local_kind = -1;
static bool verify_only;         /* the thread only checks a copy made before against its picture (Slot.verify) */
static const Game *fetch_game;   /* the slot's game and kind when it started: the slot may hold another since */
static int fetch_kind;

/* <the copy>.src: the size and date of the picture it was copied from, then its path */
static void source_stamp(const char *from, char *out, size_t size)
{
    struct stat st;
    if (stat(from, &st) == 0)
        snprintf(out, size, "%lld %lld\n%s", (long long)st.st_size, (long long)st.st_mtime, from);
    else
        out[0] = '\0';
}

/* The picture beside the game copied in as this slot's: true when there was one */
static bool fetch_local(char *temp)
{
    char from[SwanStationPS5_PATH_MAX];
    if (local_kind < 0)
        return false;
    if (!covers_local_art(local_folder, local_file, local_disc, local_kind, from, sizeof(from)))
    {
#if defined(STATION_SUPERMODEL)
        if (!local_title[0] || !covers_local_art(local_folder, local_title, NULL, local_kind, from, sizeof(from)))
            return false;
#else
        return false;
#endif
    }
    FILE *in = fopen(from, "rb"), *out = in ? fopen(temp, "wb") : NULL;
    bool ok = in && out;
    static char buffer[1 << 16];
    for (size_t n; ok && (n = fread(buffer, 1, sizeof(buffer), in)) > 0;)
        ok = fwrite(buffer, 1, n, out) == n;
    ok = ok && !ferror(in);
    if (in)
        fclose(in);
    if (out)
        ok = fclose(out) == 0 && ok;
    /* a spine is narrow: media/boxes is Skraper's folder for its box sides in one layout and for its 3D boxes in
     * another, so a picture there no narrower than a box isn't taken for a spine */
    int iw = 0, ih = 0, ic = 0;
    if (ok && local_kind == LOCAL_ART_SPINE && stbi_info(temp, &iw, &ih, &ic) && ih > 0 && (float)iw / (float)ih > 0.4f)
    {
        SwanStationPS5_log("art: %s isn't a spine (%dx%d), not used", from, iw, ih);
        ok = false;
    }
    /* a box's top end is a wide strip */
    if (ok && local_kind == LOCAL_ART_TOP && stbi_info(temp, &iw, &ih, &ic) && ih > 0 && (float)iw / (float)ih < 2.5f)
    {
        SwanStationPS5_log("art: %s isn't a box top (%dx%d), not used", from, iw, ih);
        ok = false;
    }
    /* a back is a flat scan: a picture with see-through corners is a 3D box (media/boxes in Skraper's other layout) */
    if (ok && local_kind == LOCAL_ART_BACK)
    {
        int w = 0, h = 0, n = 0;
        uint8_t *rgba = stbi_load(temp, &w, &h, &n, 4);
        if (rgba && n == 4 && w > 0 && h > 0 && rgba[3] < 16 && rgba[((size_t)w - 1) * 4 + 3] < 16 &&
            rgba[((size_t)(h - 1) * w) * 4 + 3] < 16 && rgba[((size_t)h * w - 1) * 4 + 3] < 16)
        {
            SwanStationPS5_log("art: %s is a 3D box, not a back, not used", from);
            ok = false;
        }
        stbi_image_free(rgba);
    }
    ok = ok && rename(temp, fetch_dest) == 0;
    if (!ok)
        remove(temp);
    else
    {
        /* what it was copied from, to see later whether that changed (a library scraped again) */
        char src[SwanStationPS5_PATH_MAX + 16], stamp[SwanStationPS5_PATH_MAX + 64];
        snprintf(src, sizeof(src), "%s.src", fetch_dest);
        source_stamp(from, stamp, sizeof(stamp));
        FILE *f = fopen(src, "w");
        if (f)
        {
            fputs(stamp, f);
            fclose(f);
        }
    }
    SwanStationPS5_log("art: %s from %s: %s", fetch_dest, from, ok ? "ok" : "failed");
    return ok;
}

static void art_path(const Game *g, int kind, char *out, size_t size)
{
    char dir[SwanStationPS5_PATH_MAX], sub[64], file[120];
    snprintf(sub, sizeof(sub), "art/%s", kind == ART_DISC    ? "discs"
                                         : kind == ART_LOGO  ? "logos"
                                         : kind == ART_BACK  ? "backs"
                                         : kind == ART_SPINE ? "spines"
                                         : kind == ART_TOP   ? "tops"
                                                             : KINDS[0][kind].folder);
    path_join(dir, sizeof(dir), app.paths.root, sub);
    snprintf(file, sizeof(file), "%.100s.png", g->id);
    path_join(out, size, dir, file);
}

static int fetch_main(void *unused)
{
    (void)unused;
    char temp[SwanStationPS5_PATH_MAX + 8];
    snprintf(temp, sizeof(temp), "%s.part", fetch_dest);
    if (verify_only)
    {
        /* the copy made before: copied again when its picture has changed (3: as it was) */
        char src[SwanStationPS5_PATH_MAX + 16], had[SwanStationPS5_PATH_MAX + 64] = "", now[SwanStationPS5_PATH_MAX + 64];
        snprintf(src, sizeof(src), "%s.src", fetch_dest);
        FILE *f = fopen(src, "r");
        const size_t n = f ? fread(had, 1, sizeof(had) - 1, f) : 0;
        if (f)
            fclose(f);
        had[n] = '\0';
        const char *from = strchr(had, '\n');
        source_stamp(from ? from + 1 : "", now, sizeof(now));
        const bool same = from && !strcmp(had, now);
        SDL_AtomicSet(&result, !same && fetch_local(temp) ? 1 : 3);
        SDL_AtomicSet(&busy, 0);
        return 0;
    }
    if (fetch_local(temp))
    {
        SDL_AtomicSet(&result, 1);
        SDL_AtomicSet(&busy, 0);
        return 0;
    }
    if (!fetch_url[0]) /* nothing to download: none in the list, or no network */
    {
        SDL_AtomicSet(&result, 2);
        SDL_AtomicSet(&busy, 0);
        return 0;
    }
    NetResult r = net_download(fetch_url, temp);
    if (r == NET_OK)
    {
        /* a git symlink of libretro-thumbnails (one picture shared by several games): its text is the picture's name,
         * in the same folder: that one instead */
        FILE *f = fopen(temp, "rb");
        char text[300] = "";
        size_t n = f ? fread(text, 1, sizeof(text) - 1, f) : 0;
        const bool more = f && fgetc(f) != EOF;
        if (f)
            fclose(f);
        while (n > 0 && (text[n - 1] == '\n' || text[n - 1] == '\r' || text[n - 1] == ' '))
            --n;
        text[n] = '\0';
        const char *name = strrchr(text, '/') ? strrchr(text, '/') + 1 : text;
        const size_t len = strlen(name);
        if (!more && len > 4 && (unsigned char)text[0] != 0x89 && !strcmp(name + len - 4, ".png") &&
            strrchr(fetch_url, '/'))
        {
            char url[700];
            size_t w = (size_t)(strrchr(fetch_url, '/') + 1 - fetch_url);
            memcpy(url, fetch_url, w);
            for (const unsigned char *c = (const unsigned char *)name; *c && w + 4 < sizeof(url); ++c)
            {
                if (isalnum(*c) || strchr("-._~", *c))
                    url[w++] = (char)*c;
                else
                    w += (size_t)snprintf(url + w, sizeof(url) - w, "%%%02X", *c);
            }
            url[w] = '\0';
            SwanStationPS5_log("art: %s is the same picture as %s", fetch_dest, name);
            r = net_download(url, temp);
        }
    }
    bool ok = r == NET_OK && rename(temp, fetch_dest) == 0;
    if (!ok)
        remove(temp);
    SwanStationPS5_log("art: download %s: %s", fetch_dest, ok ? "ok" : r == NET_NOT_FOUND ? "not found" : "failed");
    SDL_AtomicSet(&result, ok ? 1 : 2);
    SDL_AtomicSet(&busy, 0);
    return 0;
}

static bool fetch_start(int s, bool verify)
{
    Slot *slot = &slots[s];
    const bool remote = slot->name[0] && net_available();
    const int kind = slot->kind == ART_SNAP    ? LOCAL_ART_SNAP
                     : slot->kind == ART_TITLE ? LOCAL_ART_TITLE
                     : slot->kind == ART_DISC  ? LOCAL_ART_DISC
                     : slot->kind == ART_LOGO  ? LOCAL_ART_LOGO
                     : slot->kind == ART_BACK  ? LOCAL_ART_BACK
                     : slot->kind == ART_SPINE ? LOCAL_ART_SPINE
                     : slot->kind == ART_TOP   ? LOCAL_ART_TOP
                                               : -1;
    if ((!verify && !remote && (kind < 0 || !slot->game->folder[0])) || !SDL_AtomicCAS(&busy, 0, 1))
        return false;
    verify_only = verify;
    fetch_game = slot->game;
    fetch_kind = slot->kind;
    local_kind = slot->game->folder[0] ? kind : -1;
    str_copy(local_folder, sizeof(local_folder), slot->game->folder);
    covers_file_name(slot->game, local_file, sizeof(local_file));
    str_copy(local_disc, sizeof(local_disc), slot->game->disc_name);
#if defined(STATION_SUPERMODEL)
    library_title_id(slot->game, local_title, sizeof(local_title));
#endif
    fetch_url[0] = '\0';
    if (remote && !verify)
    {
        str_copy(fetch_url, sizeof(fetch_url), KINDS[library_media(slot->game)][slot->kind].base);
        size_t w = strlen(fetch_url);
        for (const unsigned char *p = (const unsigned char *)slot->name; *p && w + 4 < sizeof(fetch_url); ++p)
        {
            if (isalnum(*p) || strchr("-._~", *p))
                fetch_url[w++] = (char)*p;
            else
                w += (size_t)snprintf(fetch_url + w, sizeof(fetch_url) - w, "%%%02X", *p);
        }
        fetch_url[w] = '\0';
    }
    art_path(slot->game, slot->kind, fetch_dest, sizeof(fetch_dest));
    char dir[SwanStationPS5_PATH_MAX];
    str_copy(dir, sizeof(dir), fetch_dest);
    char *cut = strrchr(dir, '/');
    if (cut)
        *cut = '\0';
    make_dirs(dir);
    fetch_slot = s;
    SDL_Thread *t = SDL_CreateThread(fetch_main, "art-download", NULL);
    if (t)
    {
        SDL_DetachThread(t);
        return true;
    }
    SDL_AtomicSet(&busy, 0);
    return false;
}

static bool load(Slot *slot)
{
    char path[SwanStationPS5_PATH_MAX];
    art_path(slot->game, slot->kind, path, sizeof(path));
    int w, h, n;
    uint8_t *rgba = stbi_load(path, &w, &h, &n, 4);
    if (!rgba)
        return false;
    slot->texture = plat_texture_create_mips(rgba, w, h);
    stbi_image_free(rgba);
    return slot->texture != NULL;
}

static void finished(void)
{
    int r = SDL_AtomicGet(&result);
    if (!r || fetch_slot < 0)
        return;
    SDL_AtomicSet(&result, 0);
    Slot *slot = &slots[fetch_slot];
    fetch_slot = -1;
    if (slot->game != fetch_game || slot->kind != fetch_kind)
        return; /* the slot went to another picture meanwhile */
    if (slot->state == ST_LOADED) /* a check of its copy (Slot.verify): a new copy is loaded in its place */
    {
        if (r == 1)
        {
            PlatTexture *was = slot->texture;
            slot->texture = NULL;
            if (load(slot))
                plat_texture_free(was);
            else
                slot->texture = was;
        }
        return;
    }
    if (slot->state != ST_WAITING)
        return;
    slot->state = r == 1 && load(slot) ? ST_LOADED : ST_NONE;
}

PlatTexture *art_get(const Game *g, int kind)
{
    if (!g || kind < 0 || kind >= ART_KIND_COUNT)
        return NULL;
    finished();
    ++clock_tick;
    int s = -1, oldest = 0;
    for (int i = 0; i < SLOTS; ++i)
    {
        if (slots[i].game == g && slots[i].kind == kind)
            s = i;
        if (slots[i].used < slots[oldest].used)
            oldest = i;
    }
    if (s < 0)
    {
        /* reuse the least recently shown slot (never the one downloading) */
        s = oldest == fetch_slot ? (oldest + 1) % SLOTS : oldest;
        Slot *slot = &slots[s];
        plat_texture_free(slot->texture);
        memset(slot, 0, sizeof(*slot));
        slot->game = g;
        slot->kind = kind;
    }
    Slot *slot = &slots[s];
    slot->used = clock_tick;
    if (slot->state == ST_NEW)
    {
        if (load(slot))
        {
            slot->state = ST_LOADED;
            char path[SwanStationPS5_PATH_MAX], src[SwanStationPS5_PATH_MAX + 8];
            art_path(g, kind, path, sizeof(path));
            snprintf(src, sizeof(src), "%s.src", path);
            slot->verify = app.global.local_art && path_exists(src); /* (on the console: no trip to a share) */
        }
#if defined(STATION_SUPERMODEL)
        else if (kind < ART_DISC && kind == ART_BEZEL &&
#else
        else if (kind < ART_DISC && (kind == ART_BEZEL || app.global.cover_download) &&
#endif
                 cheats_best_in_index(g, KINDS[library_media(g)][kind].index, slot->name, sizeof(slot->name)))
        {
            SwanStationPS5_log("art: %s %s -> %s", KINDS[0][kind].folder, g->title, slot->name);
            slot->state = ST_WAITING;
        }
        else if (kind != ART_BEZEL && g->folder[0]) /* another frontend's picture beside it, maybe: the thread looks */
        {
            slot->name[0] = '\0';
            slot->state = ST_WAITING;
        }
        else
            slot->state = ST_NONE;
    }
    if (slot->state == ST_WAITING && fetch_slot != s)
        fetch_start(s, false);
    else if (slot->state == ST_LOADED && slot->verify && fetch_slot < 0 && fetch_start(s, true))
        slot->verify = false; /* once a session: its picture beside the game may have been scraped again */
    return slot->state == ST_LOADED ? slot->texture : NULL;
}

bool art_set_own(const Game *g, int kind, const void *png, size_t len)
{
    if (!g || kind < 0 || kind >= ART_KIND_COUNT || SDL_AtomicGet(&busy))
        return false;
    char path[SwanStationPS5_PATH_MAX], dir[SwanStationPS5_PATH_MAX], src[SwanStationPS5_PATH_MAX + 8];
    art_path(g, kind, path, sizeof(path));
    str_copy(dir, sizeof(dir), path);
    char *slash = strrchr(dir, '/');
    if (slash)
        *slash = '\0';
    make_dirs(dir);
    FILE *f = fopen(path, "wb");
    if (!f)
        return false;
    const bool ok = fwrite(png, 1, len, f) == len;
    if (fclose(f) != 0 || !ok)
    {
        remove(path);
        return false;
    }
    snprintf(src, sizeof(src), "%s.src", path);
    remove(src); /* (the player's own: never checked against a share again) */
    for (int i = 0; i < SLOTS; ++i)
        if (slots[i].game == g && slots[i].kind == kind)
        {
            plat_texture_free(slots[i].texture);
            memset(&slots[i], 0, sizeof(slots[i])); /* loaded again from the new file when next shown */
        }
    SwanStationPS5_log("art: %s is the player's own now", path);
    return true;
}

int art_clear_local(void)
{
    if (SDL_AtomicGet(&busy))
        return -1; /* a picture is being fetched: not under its feet */
    int removed = 0;
    for (int kind = ART_SNAP; kind < ART_KIND_COUNT; ++kind)
    {
        Game none;
        memset(&none, 0, sizeof(none));
        str_copy(none.id, sizeof(none.id), "x");
        char path[SwanStationPS5_PATH_MAX];
        art_path(&none, kind, path, sizeof(path)); /* <root>/art/<kind's folder>/x.png: its folder */
        char *slash = strrchr(path, '/');
        if (slash)
            *slash = '\0';
        removed += covers_remove_files(path);
    }
    for (int i = 0; i < SLOTS; ++i)
    {
        if (slots[i].kind == ART_BEZEL && slots[i].game)
            continue;
        plat_texture_free(slots[i].texture);
        memset(&slots[i], 0, sizeof(slots[i]));
    }
    SwanStationPS5_log("art: cleared %d local pictures", removed);
    return removed;
}

bool art_pending(const Game *g, int kind)
{
    for (int i = 0; i < SLOTS; ++i)
        if (slots[i].game == g && slots[i].kind == kind)
            return slots[i].state == ST_WAITING;
    return false;
}

#if defined(STATION_SUPERMODEL)
/* Export pictures: every game's pictures kept on the console, in one zip laid out as the shelf looks for them beside
 * the games (media/screenshottitle, media/screenshot, media/support), named as it matches them, to unzip in the ROMs
 * folder of a share (or of another console). Those picked on the shelf (covers/custom/<Title_Name>) go in under the
 * title; a game with one has no other title screen put in, so the pick wins wherever the zip is unzipped. */
typedef struct
{
    mz_zip_archive zip;
    char (*names)[160];
    int count, cap;
} Export;

static void export_add(Export *x, const char *from, const char *name)
{
    struct stat st;
    if (stat(from, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0)
        return;
    for (int i = 0; i < x->count; ++i)
        if (!strcmp(x->names[i], name))
            return;
    if (x->count == x->cap)
    {
        const int cap = x->cap ? x->cap * 2 : 256;
        void *grown = realloc(x->names, (size_t)cap * sizeof(*x->names));
        if (!grown)
            return;
        x->names = grown;
        x->cap = cap;
    }
    if (!mz_zip_writer_add_file(&x->zip, name, from, NULL, 0, MZ_NO_COMPRESSION)) /* (pictures don't shrink) */
    {
        SwanStationPS5_log("art export: %s could not be added", from);
        return;
    }
    str_copy(x->names[x->count++], sizeof(x->names[0]), name);
}

int art_export_zip(char *out, size_t size)
{
    const time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    char name[96];
    snprintf(name, sizeof(name), "supermodel-pictures-%04d%02d%02d-%02d%02d%02d.zip", tm.tm_year + 1900, tm.tm_mon + 1,
             tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
    path_join(out, size, app.paths.root, name);
    Export x;
    memset(&x, 0, sizeof(x));
    if (!mz_zip_writer_init_file(&x.zip, out, 0))
    {
        SwanStationPS5_log("art export: %s could not be written", out);
        return -1;
    }
    char custom[SwanStationPS5_PATH_MAX], from[SwanStationPS5_PATH_MAX], to[256], set[160], key[80], file[200];
    covers_custom_dir(custom, sizeof(custom));
    static const char *const exts[] = {"png", "jpg", "jpeg"};
    for (int i = 0; i < app.library.count; ++i)
    {
        const Game *g = &app.library.games[i];
        covers_file_name(g, set, sizeof(set));
        if (!set[0])
            continue;
        /* the shelf's picture picked on it: under the title, as it keeps it */
        bool picked = false;
        library_cover_key(g, key, sizeof(key));
        for (int e = 0; e < 3; ++e)
        {
            snprintf(file, sizeof(file), "%s.%s", key, exts[e]);
            path_join(from, sizeof(from), custom, file);
            if (path_exists(from))
            {
                snprintf(to, sizeof(to), "media/screenshottitle/%s", file);
                export_add(&x, from, to);
                picked = true;
                break;
            }
        }
        /* the pictures the shelf keeps for Details, by set: title screen, gameplay, cabinet */
        static const struct
        {
            int kind;
            const char *folder;
        } KEPT[] = {{ART_TITLE, "media/screenshottitle"}, {ART_SNAP, "media/screenshot"}, {ART_DISC, "media/support"}};
        for (size_t k = 0; k < sizeof(KEPT) / sizeof(KEPT[0]); ++k)
        {
            if (KEPT[k].kind == ART_TITLE && picked)
                continue;
            art_path(g, KEPT[k].kind, from, sizeof(from));
            snprintf(to, sizeof(to), "%s/%s.png", KEPT[k].folder, set);
            export_add(&x, from, to);
        }
    }
    /* the game menu's Just save it: screenshots/<set>-<date>-<time>.png, as they are */
    char shots[SwanStationPS5_PATH_MAX];
    path_join(shots, sizeof(shots), app.paths.root, STATION_SCREENSHOTS);
    DIR *d = opendir(shots);
    if (d)
    {
        for (struct dirent *e; (e = readdir(d));)
        {
            const size_t n = strlen(e->d_name);
            if (e->d_name[0] == '.' || n < 5 || strcmp(e->d_name + n - 4, ".png") || n > 150)
                continue;
            path_join(from, sizeof(from), shots, e->d_name);
            snprintf(to, sizeof(to), "media/screenshot/%s", e->d_name);
            export_add(&x, from, to);
        }
        closedir(d);
    }
    const bool ok = mz_zip_writer_finalize_archive(&x.zip);
    mz_zip_writer_end(&x.zip);
    const int count = x.count;
    free(x.names);
    if (!ok || !count)
    {
        remove(out);
        SwanStationPS5_log("art export: %s", ok ? "no pictures to export" : "the zip could not be finished");
        return ok ? 0 : -1;
    }
    SwanStationPS5_log("art export: %d pictures in %s", count, out);
    return count;
}
#endif
