/*
 * SwanStationPS5 - game library scanning.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "library.h"
#if defined(STATION_ARCADE_SHELF) && !defined(STATION_ODIN)
#include "arcade.h"
#endif

#include "disc.h"
#include "gamedb.h"
#if defined(SwanStationPS5_CORE_YMIR)
#include "saturn_db.h"
#endif
#if defined(STATION_MD)
#include "ra/chd_reader.h"
#endif

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <pthread.h>

#define MAX_DIR_FILES 64
#define MAX_ROOT_ENTRIES 4096 /* entries read from the games folder (static: 1 MB of names) */

#if defined(STATION_STEREO)
#include "core/stereo_titles.h"
#endif
#if defined(STATION_ODIN)
#include "core/odin_titles.h"
#endif

/* Loadable images, best first: a playlist beats a single disc. */
#if defined(STATION_ROM_EXTENSIONS)
/* A zip named as another frontend's art or media folder (media.zip, images.zip, downloaded_media.zip...): a folder of
 * scraped pictures zipped up beside the games, not a game. Zips are known by name alone (none is opened while the
 * library is scanned: a folder of them on a share would be read whole). */
static bool zip_is_art(const char *name)
{
    static const char *const ART[] = {"media", "images", "downloaded_media", "covers", "boxart", "boxarts", "box2dfront",
                                      "screenshots", "screenshot", "snaps", "titles", "titlescreens", "marquees", "wheels",
                                      "logos", "videos", "manuals", "thumbnails", "Named_Boxarts", "Named_Snaps",
                                      "Named_Titles", "Named_Logos", "support", "boxes", "fanart", "scraped"};
    const char *dot = strrchr(name, '.');
    const size_t len = dot ? (size_t)(dot - name) : strlen(name);
    for (size_t i = 0; i < sizeof(ART) / sizeof(ART[0]); ++i)
        if (strlen(ART[i]) == len && strncasecmp(name, ART[i], len) == 0)
            return true;
    return false;
}
#endif

static int image_rank_any(const char *name);

static int image_rank(const char *name)
{
#if defined(STATION_STEREO)
    /* StereoStation plays the 3D games only (in 2D too, on a TV): no other game is listed */
    if (!stereo_title_known(name))
        return 0;
#endif
#if defined(STATION_ODIN)
    /* OdinStation lists the MAME sets Odin's core runs, and nothing else: a whole MAME folder can be the games folder,
     * its thousands of other sets (and the shared sets, as tms320c31) left off the shelf (src/core/odin_titles.h) */
    if (!odin_title_known(name))
        return 0;
#endif
    return image_rank_any(name);
}

static int image_rank_any(const char *name)
{
    const char *ext = path_ext(name);
    if (str_icmp(ext, "m3u") == 0)
        return 6;
    if (str_icmp(ext, "pbp") == 0)
        return 5;
    if (str_icmp(ext, "chd") == 0)
        return 4;
    if (str_icmp(ext, "cue") == 0 || str_icmp(ext, "ccd") == 0 || str_icmp(ext, "mds") == 0)
        return 3;
    if (str_icmp(ext, "iso") == 0 || str_icmp(ext, "img") == 0 || str_icmp(ext, "mdf") == 0 ||
        str_icmp(ext, "ecm") == 0)
        return 2;
    if (str_icmp(ext, "bin") == 0)
        return 1; /* only used when no sheet describes it */
#if defined(STATION_ROM_EXTENSIONS)
    /* a zip: a cartridge game in it (host.c unpacks it as the game starts; it isn't opened here, for a folder of them on
     * a share would be read whole) */
    if (str_icmp(ext, "zip") == 0)
        return zip_is_art(name) ? 0 : 4;
    /* the system's cartridge files (TurboStation: HuCards and SuperGrafx cards, .pce and .sgx): a game each */
    for (const char *e = STATION_ROM_EXTENSIONS; *e;)
    {
        const size_t n = strcspn(e, ";");
        if (n && strlen(ext) == n && strncasecmp(ext, e, n) == 0)
            return 4;
        e += n + (e[n] == ';');
    }
#endif
    return 0;
}

static bool contains_icase(const char *haystack, const char *needle)
{
    size_t n = strlen(needle);
    for (; *haystack; ++haystack)
    {
        size_t i = 0;
        while (i < n && haystack[i] &&
               tolower((unsigned char)haystack[i]) == tolower((unsigned char)needle[i]))
            ++i;
        if (i == n)
            return true;
    }
    return false;
}

static void extract_serial(const char *name, char *serial, size_t size)
{
    static const char *prefixes[] = {"SLUS", "SCUS", "SLES", "SCES", "SLPS", "SCPS",
                                     "SLPM", "SIPS", "SLKA", "PAPX", "SCED"};
    serial[0] = '\0';
    for (size_t p = 0; p < sizeof(prefixes) / sizeof(prefixes[0]); ++p)
    {
        const char *hit = strstr(name, prefixes[p]);
        if (!hit)
            continue;
        size_t n = 4;
        while (n < 12 && (isdigit((unsigned char)hit[n]) || hit[n] == '-' || hit[n] == '_' ||
                          hit[n] == '.'))
            ++n;
        if (n > 6)
        {
            str_copy(serial, size < n + 1 ? size : n + 1, hit);
            return;
        }
    }
}

/* "Resident Evil 2 [U] [SLUS-00421]" -> "Resident Evil 2"
 * "Chrono Cross (USA) (Disc 1)"      -> "Chrono Cross (USA)" */
static void clean_title(const char *raw, char *out, size_t size)
{
#if defined(STATION_ODIN)
    {
        /* an arcade set: its game's name, not the zip's short code */
        const OdinTitle *odin = odin_title_of(raw);
        if (odin)
        {
            str_copy(out, size, odin->title);
            return;
        }
    }
#endif
#if defined(STATION_STEREO)
    {
        /* an arcade game: its name, not its zip's short code */
        const StereoTitleInfo *info = stereo_title_info(raw);
        if (info && info->name)
        {
            str_copy(out, size, info->name);
            return;
        }
    }
#endif
    char buf[256];
    str_copy(buf, sizeof(buf), raw);
    char *dot = strrchr(buf, '.');
    if (dot && image_rank_any(buf) > 0)
        *dot = '\0';

    char result[256];
    size_t w = 0;
    for (const char *p = buf; *p && w + 1 < sizeof(result);)
    {
        if (*p == '[')
        {
            const char *end = strchr(p, ']');
            if (end)
            {
                p = end + 1;
                continue;
            }
        }
        if (*p == '(' && (strncmp(p, "(Disc", 5) == 0 || strncmp(p, "(disc", 5) == 0 ||
                          strncmp(p, "(CD", 3) == 0 || strncmp(p, "(SwanStationPS5)", 7) == 0 ||
                          strncmp(p, "(" SwanStationPS5_NAME ")", sizeof(SwanStationPS5_NAME) + 1) == 0))
        {
            const char *end = strchr(p, ')');
            if (end)
            {
                p = end + 1;
                continue;
            }
        }
        result[w++] = (*p == '_') ? ' ' : *p;
        ++p;
    }
    result[w] = '\0';

    /* collapse whitespace */
    char *src = result, *dst = result;
    bool space = true;
    for (; *src; ++src)
    {
        if (isspace((unsigned char)*src))
        {
            if (!space)
                *dst++ = ' ';
            space = true;
        }
        else
        {
            *dst++ = *src;
            space = false;
        }
    }
    while (dst > result && dst[-1] == ' ')
        --dst;
    *dst = '\0';
    str_copy(out, size, result[0] ? result : raw);
}

/* The serial in the name of the first disc a playlist lists ("... [SLES-01734] [CD1].chd"): the discs of a
 * playlist often can't be read here (.chd), yet carry their serial in the file name. */
static void serial_from_playlist(const char *path, char *serial, size_t size)
{
    serial[0] = '\0';
    if (str_icmp(path_ext(path), "m3u") != 0)
        return;
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    char line[300];
    while (fgets(line, sizeof(line), f))
    {
        line[strcspn(line, "\r\n")] = '\0';
        if (!line[0] || line[0] == '#')
            continue;
        extract_serial(line, serial, size);
        break;
    }
    fclose(f);
}

/* every region of a name's tags (bit 1 USA, 2 Europe, 3 Japan, 4 World), or only the first tag with one */
static int name_regions(const char *name, bool first)
{
    int mask = 0;
    static const struct
    {
        const char *tag;
        int region;
    } TAGS[] = {{"USA", 1}, {"US", 1}, {"U", 1},      {"World", 1},  {"Canada", 1}, {"Europe", 2}, {"EU", 2},
                {"E", 2},   {"UK", 2}, {"GB", 2},     {"France", 2}, {"FR", 2},     {"Germany", 2}, {"DE", 2},
                {"Spain", 2}, {"ES", 2}, {"Italy", 2}, {"IT", 2},    {"Japan", 3},  {"JP", 3},     {"J", 3},
                {"Australia", 2}, {"Netherlands", 2}, {"Sweden", 2}, {"Scandinavia", 2}, {"Brazil", 1}, {"Asia", 3},
                {"Korea", 3}};
    for (const char *p = name ? strchr(name, '(') : NULL; p; p = strchr(p + 1, '('))
    {
        const char *end = strchr(p, ')');
        if (!end)
            break;
        /* the tag's parts, split at ", " and "-" */
        const char *q = p + 1;
        while (q < end)
        {
            while (q < end && (*q == ' ' || *q == ',' || *q == '-'))
                ++q;
            const char *e = q;
            while (e < end && *e != ',' && *e != '-')
                ++e;
            const char *t = e;
            while (t > q && t[-1] == ' ')
                --t;
            bool named = false;
            for (size_t i = 0; i < sizeof(TAGS) / sizeof(TAGS[0]) && !named; ++i)
                if ((size_t)(t - q) == strlen(TAGS[i].tag) && !strncmp(q, TAGS[i].tag, (size_t)(t - q)))
                {
                    named = true;
                    mask |= 1 << TAGS[i].region;
                    if (!strcmp(TAGS[i].tag, "World"))
                        mask |= 1 << 4 | 1 << 2 | 1 << 3;
                }
            /* GoodTools' country letters run together: (UE), (JU), (JUE), (4) USA and Brazil: its first letter */
            if (!named && t - q >= 2 && t - q <= 4)
            {
                bool letters = true;
                for (const char *c = q; c < t; ++c)
                    letters = letters && strchr("JUEWBKFGSIHAC4", *c) && *c;
                if (letters)
                    for (const char *c = q; c < t; ++c)
                    {
                        if (*c == 'U' || *c == 'W' || *c == '4')
                            mask |= 1 << 1;
                        if (*c == 'W')
                            mask |= 1 << 4 | 1 << 2 | 1 << 3;
                        if (*c == 'E' || *c == 'F' || *c == 'G' || *c == 'S' || *c == 'I' || *c == 'H')
                            mask |= 1 << 2;
                        if (*c == 'J')
                            mask |= 1 << 3;
                    }
            }
            q = e;
            if (first && mask)
                return mask;
        }
    }
    return mask;
}

int library_name_region(const char *name)
{
    const int mask = name_regions(name, true);
    for (int r = 1; r <= 3; ++r)
        if (mask & 1 << r)
            return r; /* "(Japan, USA)": Japan, its first */
    return 0;
}

/* How much a picture's (or a cheat file's) name suits a game of region `want` (library_game_region): its own region
 * first, then "World", then a name without one; another region's is pushed back, so a European box only shows on a
 * European game when no other is near; with the game's region unknown, USA's and World's are a little ahead. */
int library_region_bonus(const char *candidate, int want)
{
    const int mask = name_regions(candidate, false);
    if (!want)
        return mask & (1 << 1 | 1 << 4) ? 20 : 0;
    if (mask & 1 << 4)
        return 90;
    if (mask & 1 << want)
        return 100;
    return mask ? -60 : 0;
}



/* The key a game's cover is kept under (covers/boxart/<key>.png, covers/custom/<key>.png): its id, which is its serial
 * when it has one (a serial is one region's), else its title, the same for every region's release; so a game without a
 * serial gets its region after it ("Sonic_the_Hedgehog_USA"), or USA and Europe would share one cover. */
void library_cover_key(const Game *g, char *out, size_t size)
{
    static const char *const suffix[] = {"", "_USA", "_Europe", "_Japan"};
    if (g->serial[0])
    {
        str_copy(out, size, g->id);
        return;
    }
    /* the title's id (as before 0.9.0, so covers already kept by region stay theirs): a revision or a hack of the game
     * shows the same box */
    char title_id[64];
    library_title_id(g, title_id, sizeof(title_id));
    snprintf(out, size, "%s%s", title_id, suffix[library_name_region(g->disc_name[0] ? g->disc_name : g->title) & 3]);
}

/* 0 unknown, 1 USA, 2 Europe, 3 Japan: the shelf's, the covers' and the cheats' */
int library_game_region(const Game *g)
{
    const char *serial = g->serial;
    const int by_name = library_name_region(g->disc_name[0] ? g->disc_name : g->title) & 3;
    /* no product number (no-serial systems' games, and discs without one): the region in the file's name, No-Intro's
     * "(USA)", GoodTools' "(U)" or TOSEC's "(JP)" */
#if defined(STATION_STEREO)
    /* StereoStation: a name without a region tag (TOSEC's often): a Disk System game is Japan's (the only one it came
     * out in), and so is a name saying Japan without brackets ("..._Japan_En_...") */
    if (!serial[0] && !by_name)
    {
        const char *name = g->disc_name[0] ? g->disc_name : g->title;
        if (!str_icmp(path_ext(g->path), "fds") || strstr(name, "Japan") || strstr(g->path, "_Japan"))
            return 3;
        /* else by the game (src/core/stereo_titles.h): the NES's 3D games came out in America only, the Famicom's in
         * Japan only, Out Run 3-D and Line of Fire in Europe only, and the other SegaScope games are taken as the
         * American releases. An arcade game: none (its sets are its regions: the version menu) */
        const StereoTitleInfo *info = stereo_title_info(g->path);
        if (info && strcmp(info->platform, "Arcade"))
        {
            if (!strcmp(info->platform, "NES"))
                return 1;
            if (!strncmp(info->platform, "Famicom", 7))
                return 3;
            return !strcmp(info->key, "outrun3d") || !strcmp(info->key, "lineoffire") ? 2 : 1;
        }
    }
#endif
    if (!serial[0])
        return by_name;
#if defined(SwanStationPS5_CORE_YMIR)
    /* YmirStation: the region of the disc's Redump name, else the shape of its product number, else the file's name */
    const GameInfo *info = gamedb_get(serial);
    const int code = saturn_region_code(info ? info->region : "", serial);
    return code ? code : by_name;
#else
    if (!strncmp(serial, "SLUS", 4) || !strncmp(serial, "SCUS", 4) || !strncmp(serial, "PAPX", 4))
        return 1;
    if (!strncmp(serial, "SLES", 4) || !strncmp(serial, "SCES", 4) || !strncmp(serial, "SCED", 4))
        return 2;
    if (!strncmp(serial, "SLPS", 4) || !strncmp(serial, "SCPS", 4) || !strncmp(serial, "SLPM", 4) ||
        !strncmp(serial, "SCPM", 4))
        return 3;
    return by_name ? by_name : 3;
#endif
}

int library_media(const Game *g)
{
#if defined(STATION_PCE)
    const char *ext = g ? path_ext(g->path) : "";
    if (str_icmp(ext, "sgx") == 0)
        return 2;
    if (str_icmp(ext, "pce") == 0 || str_icmp(ext, "zip") == 0 || !ext[0])
    {
        /* a SuperGrafx card dumped as .pce: in a SuperGrafx folder, tagged so, or one of the SuperGrafx's own five
         * (Darius Plus and Darius Alpha also run on a PC Engine) */
        static const char *const SGX[] = {"supergrafx", "(sgx)", "aldynes", "battle ace", "daimakaimura",
                                          "granzort", "1941 - counter attack", "1941 counter attack"};
        char lower[SwanStationPS5_PATH_MAX];
        size_t n = 0;
        for (const char *p = g ? g->path : ""; *p && n + 1 < sizeof(lower); ++p)
            lower[n++] = (char)tolower((unsigned char)*p);
        lower[n] = '\0';
        for (size_t i = 0; i < sizeof(SGX) / sizeof(SGX[0]); ++i)
            if (strstr(lower, SGX[i]))
                return 2;
        return 0;
    }
    return 1; /* .cue, .chd, .m3u...: a CD */
#elif defined(STATION_MD)
    return g && g->path[0] ? library_media_of_path(g->path) : LIBRARY_MD_CART;
#elif defined(STATION_STEREO)
    /* by what the game is (src/core/stereo_titles.h: every game the shelf shows is there), else by its file */
    if (!g)
        return LIBRARY_STEREO_SMS;
    const StereoTitleInfo *info = stereo_title_info(g->path);
    if (info)
        return !strcmp(info->platform, "Arcade")                ? LIBRARY_STEREO_ARCADE
               : !strcmp(info->platform, "Famicom Disk System") ? LIBRARY_STEREO_FDS
               : !strcmp(info->platform, "Master System")       ? LIBRARY_STEREO_SMS
                                                                : LIBRARY_STEREO_NES;
    const char *ext = path_ext(g->path);
    return !str_icmp(ext, "fds")                                                     ? LIBRARY_STEREO_FDS
           : !str_icmp(ext, "nes") || !str_icmp(ext, "unf") || !str_icmp(ext, "unif") ? LIBRARY_STEREO_NES
                                                                                     : LIBRARY_STEREO_SMS;
#else
    (void)g;
    return 0;
#endif
}

#if defined(STATION_MD)
/* MegaStation: what a file is.
 * library_media_read reads its first bytes, as BlastEm tells them apart (system.c): a cartridge has "SEGA" at $100 (a 32X
 * one also the 32X's security code at $512), a disc's first sector starts "SEGADISCSYSTEM" (a Sega CD 32X disc's has
 * " 32X" at $104). For the game being started.
 * library_media_of_path, for the shelf (every game, as it sorts them into tabs), reads nothing: a .bin of more than
 * MD_DISC_BIN bytes is a disc (the largest cartridges are 5 MB, 8 MB for homebrew; a disc's image is tens of MB), and a
 * 32X game is a .32x, or one whose name or folder says "32X" (Redump's "(Sega CD 32X)", a "32X" folder). */
#define MD_DISC_BIN (16L << 20)
#define MD_HEAD 0x600

/* `n` bytes at `offset` of the file at `path` */
static bool md_read(const char *path, long offset, uint8_t *out, size_t n)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    const bool ok = fseek(f, offset, SEEK_SET) == 0 && fread(out, 1, n, f) == n;
    fclose(f);
    return ok;
}

/* a disc's first sector (2048 bytes, the data of its first track) */
static bool md_disc_sector(const char *path, uint8_t *out, int depth)
{
    const char *ext = path_ext(path);
    if (!str_icmp(ext, "chd"))
        return ra_chd_first_sector(path, out);
    if (!str_icmp(ext, "iso"))
        return md_read(path, 0, out, 2048);
    if (str_icmp(ext, "cue") && str_icmp(ext, "m3u"))
    {
        /* a track of raw sectors: its sync bytes, then the header, then the data */
        uint8_t raw[16];
        static const uint8_t sync[12] = {0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0};
        if (!md_read(path, 0, raw, sizeof(raw)))
            return false;
        return md_read(path, memcmp(raw, sync, sizeof(sync)) == 0 ? 16 : 0, out, 2048);
    }
    if (depth > 2)
        return false;
    /* a .cue's first FILE, an .m3u's first disc: beside it */
    FILE *f = fopen(path, "r");
    if (!f)
        return false;
    char line[512], name[SwanStationPS5_PATH_MAX] = "";
    const bool cue = !str_icmp(ext, "cue");
    while (!name[0] && fgets(line, sizeof(line), f))
    {
        char *s = line;
        while (*s == ' ' || *s == '\t')
            ++s;
        s[strcspn(s, "\r\n")] = '\0';
        if (!cue)
        {
            if (s[0] && s[0] != '#')
                str_copy(name, sizeof(name), s);
        }
        else if (!strncasecmp(s, "FILE", 4))
        {
            char *q = strchr(s, '"');
            char *e = q ? strchr(q + 1, '"') : NULL;
            if (q && e)
            {
                *e = '\0';
                str_copy(name, sizeof(name), q + 1);
            }
        }
    }
    fclose(f);
    if (!name[0])
        return false;
    char dir[SwanStationPS5_PATH_MAX], full[SwanStationPS5_PATH_MAX];
    str_copy(dir, sizeof(dir), path);
    char *slash = strrchr(dir, '/');
    if (slash)
        *slash = '\0';
    if (name[0] == '/')
        str_copy(full, sizeof(full), name);
    else
        path_join(full, sizeof(full), slash ? dir : ".", name);
    return md_disc_sector(full, out, depth + 1);
}

int library_media_read(const char *path)
{
    const char *ext = path_ext(path);
    uint8_t head[MD_HEAD];
    if (!str_icmp(ext, "32x"))
        return LIBRARY_MD_32X;
    if (!str_icmp(ext, "smd"))
        return LIBRARY_MD_CART; /* interleaved: its header isn't where a plain dump's is */
    const bool disc_file = !str_icmp(ext, "chd") || !str_icmp(ext, "cue") || !str_icmp(ext, "iso") ||
                           !str_icmp(ext, "m3u");
    if (!disc_file && md_read(path, 0, head, sizeof(head)) && !memcmp(head + 0x100, "SEGA", 4) &&
        memcmp(head, "SEGADISCSYSTEM", 14) != 0)
    {
        static const char mars[] = "MARS Initial & Security Program";
        return !memcmp(head + 0x512, mars, sizeof(mars) - 1) || !memcmp(head + 0x100, "SEGA 32X", 8) ? LIBRARY_MD_32X
                                                                                                      : LIBRARY_MD_CART;
    }
    uint8_t sector[2048];
    if (md_disc_sector(path, sector, 0) && !memcmp(sector, "SEGADISCSYSTEM", 14))
        /* a 32X CD's later discs (Fahrenheit's second) can carry a plain Sega CD header: the name says the rest */
        return !memcmp(sector + 0x104, " 32X", 4) || contains_icase(path, "32x") ? LIBRARY_MD_32X_CD : LIBRARY_MD_CD;
    if (!disc_file)
        return LIBRARY_MD_CART; /* a cartridge without the usual header (BlastEm still plays most) */
    /* a disc that couldn't be read: its name may say */
    return strstr(path, "32X") ? LIBRARY_MD_32X_CD : LIBRARY_MD_CD;
}

int library_media_of_path(const char *path)
{
    /* remembered by path (the shelf asks for every game as it sorts them into tabs): a table of 64-bit hashes, probed in
     * turn, so a thousand games don't push each other out */
    enum { SLOTS = 16384 };
    static struct
    {
        uint64_t hash; /* 0: empty */
        int8_t media;
    } cache[SLOTS];
    static int used;
    uint64_t h = 1469598103934665603ull;
    for (const char *p = path; *p; ++p)
        h = (h ^ (uint8_t)*p) * 1099511628211ull;
    h |= 1; /* never 0 */
    unsigned slot = (unsigned)(h % SLOTS);
    for (int probe = 0; probe < SLOTS && cache[slot].hash; ++probe, slot = (slot + 1) % SLOTS)
        if (cache[slot].hash == h)
            return cache[slot].media;
    if (used >= SLOTS * 3 / 4) /* full: start again (a library this big is rare) */
    {
        memset(cache, 0, sizeof(cache));
        used = 0;
        slot = (unsigned)(h % SLOTS);
    }
    const char *ext = path_ext(path);
    bool disc = !str_icmp(ext, "chd") || !str_icmp(ext, "cue") || !str_icmp(ext, "iso") || !str_icmp(ext, "m3u");
    if (!str_icmp(ext, "bin"))
    {
        struct stat st;
        disc = stat(path, &st) == 0 && st.st_size > MD_DISC_BIN;
    }
    const bool s32x = !str_icmp(ext, "32x") || contains_icase(path, "32x");
    const int media = disc ? (s32x ? LIBRARY_MD_32X_CD : LIBRARY_MD_CD) : (s32x ? LIBRARY_MD_32X : LIBRARY_MD_CART);
    cache[slot].hash = h;
    cache[slot].media = (int8_t)media;
    ++used;
    return media;
}
#endif

/* The core's disc serial (a .chd can't be read here): SwanStation's PS1 game code, or Ymir's Saturn product number. */
#if defined(SwanStationPS5_CORE_YMIR)
bool ymir_retro_ds(const char *path, char *out, size_t size);
#define core_disc_code ymir_retro_ds
#elif defined(SwanStationPS5_STATION)
/* a system whose games carry no product number (the PC Engine's HuCards and CDs): none to read */
static bool core_disc_code(const char *path, char *out, size_t size)
{
    (void)path;
    if (size)
        out[0] = '\0';
    return false;
}
#else
bool swanstation_retro_ds(const char *path, char *out, size_t size);
#define core_disc_code swanstation_retro_ds
#endif

typedef struct
{
    char path[SwanStationPS5_PATH_MAX];
    long long size;
    long long mtime;
    char serial[16];
} SerialEntry;

static SerialEntry *serial_cache;
static int serial_cache_count, serial_cache_cap;
static char serial_cache_path[SwanStationPS5_PATH_MAX];
static bool serial_cache_dirty;

static void serial_cache_add(const SerialEntry *e)
{
    if (serial_cache_count == serial_cache_cap)
    {
        int cap = serial_cache_cap ? serial_cache_cap * 2 : 128;
        SerialEntry *grown = realloc(serial_cache, (size_t)cap * sizeof(SerialEntry));
        if (!grown)
            return;
        serial_cache = grown;
        serial_cache_cap = cap;
    }
    serial_cache[serial_cache_count++] = *e;
}

void library_serial_cache_load(const char *file)
{
    free(serial_cache);
    serial_cache = NULL;
    serial_cache_count = serial_cache_cap = 0;
    serial_cache_dirty = false;
    str_copy(serial_cache_path, sizeof(serial_cache_path), file);
    FILE *f = fopen(file, "r");
    if (!f)
        return;
    char line[SwanStationPS5_PATH_MAX + 80];
    while (fgets(line, sizeof(line), f))
    {
        line[strcspn(line, "\r\n")] = '\0';
        char *size = strchr(line, '\t');
        if (!size)
            continue;
        *size++ = '\0';
        char *mtime = strchr(size, '\t');
        if (!mtime)
            continue;
        *mtime++ = '\0';
        char *serial = strchr(mtime, '\t');
        if (!serial)
            continue;
        *serial++ = '\0';
        SerialEntry e;
        str_copy(e.path, sizeof(e.path), line);
        e.size = atoll(size);
        e.mtime = atoll(mtime);
        str_copy(e.serial, sizeof(e.serial), serial);
        serial_cache_add(&e);
    }
    fclose(f);
}

static void serial_cache_save(void)
{
    if (!serial_cache_dirty || !serial_cache_path[0])
        return;
    FILE *f = fopen(serial_cache_path, "w");
    if (!f)
        return;
    for (int i = 0; i < serial_cache_count; ++i)
        fprintf(f, "%s\t%lld\t%lld\t%s\n", serial_cache[i].path, serial_cache[i].size, serial_cache[i].mtime,
                serial_cache[i].serial);
    fclose(f);
    serial_cache_dirty = false;
}

/* The serial a core's code becomes. A PS1 code is formatted ("SLUS_010.41" -> "SLUS-01041"); a Saturn product number
 * ("MK-81086", "T-8104G", "GS-9001", "T-7001H-50") has no fixed shape, so YmirStation keeps it as the disc spells it,
 * when it is plain letters, digits and dashes and fits. */
static bool saturn_or_ps1_serial(const char *code, char *serial, size_t size)
{
#if defined(SwanStationPS5_STATION)
    size_t n = strlen(code);
    if (n == 0 || n >= size)
        return false;
    for (size_t i = 0; i < n; ++i)
        if (!isalnum((unsigned char)code[i]) && code[i] != '-')
            return false;
    str_copy(serial, size, code);
    return true;
#else
    return disc_format_serial(code, serial, size);
#endif
}

/* The core opens the image, which is slow for a .chd: what it answers is remembered
 * by path, size and modification time ("-" when the disc has no serial). */
static bool core_serial(const char *path, char *serial, size_t size)
{
    struct stat st;
    if (stat(path, &st) != 0)
        return false;
    for (int i = 0; i < serial_cache_count; ++i)
    {
        SerialEntry *e = &serial_cache[i];
        if (e->size != (long long)st.st_size || e->mtime != (long long)st.st_mtime || strcmp(e->path, path) != 0)
            continue;
        if (e->serial[0] == '-')
            return false;
        str_copy(serial, size, e->serial);
        return true;
    }
    char code[32];
    bool ok = core_disc_code(path, code, sizeof(code)) && saturn_or_ps1_serial(code, serial, size);
    SerialEntry e;
    str_copy(e.path, sizeof(e.path), path);
    e.size = st.st_size;
    e.mtime = st.st_mtime;
    str_copy(e.serial, sizeof(e.serial), ok ? serial : "-");
    for (int i = 0; i < serial_cache_count; ++i)
        if (strcmp(serial_cache[i].path, path) == 0)
        {
            serial_cache[i] = e;
            serial_cache_dirty = true;
            return ok;
        }
    serial_cache_add(&e);
    serial_cache_dirty = true;
    return ok;
}

/* The id before 0.9.0, of a game without a serial: its title, letters and digits kept and the rest '_'; the same for
 * every region's release, revision and hack of a game, whose states, settings and records it shared */
void library_title_id(const Game *g, char *out, size_t size)
{
    size_t w = 0;
    for (const char *p = g->title; *p && w + 1 < size && w + 1 < 64; ++p)
        out[w++] = isalnum((unsigned char)*p) ? *p : '_';
    if (size)
        out[w] = '\0';
}

static uint32_t name_crc32(const char *s)
{
    uint32_t crc = 0xffffffffu;
    for (; *s; ++s)
    {
        crc ^= (unsigned char)*s;
        for (int k = 0; k < 8; ++k)
            crc = crc >> 1 ^ (0xedb88320u & (0u - (crc & 1)));
    }
    return ~crc;
}

/* The id of a game without a serial: its file's own name, every tag of it (region, revision, hack, translation),
 * letters and digits kept and the rest '_', so no two games share their save states, settings or play records
 * ("Sonic_the_Hedgehog__USA__Europe_"). A multi-disc game's disc number is left out: one id for the set. A name too
 * long for an id keeps its start and a checksum of the whole. */
static void name_id(const Game *g, char *out, size_t size)
{
    char name[sizeof(g->disc_name)];
    str_copy(name, sizeof(name), g->disc_name[0] ? g->disc_name : g->title);
    char *disc = strstr(name, " (Disc ");
    if (disc)
    {
        const char *close = strchr(disc, ')');
        const char *rest = close ? close + 1 : disc + strlen(disc);
        memmove(disc, rest, strlen(rest) + 1);
    }
    char clean[sizeof(name)];
    size_t w = 0;
    for (const char *p = name; *p && w + 1 < sizeof(clean); ++p)
        clean[w++] = isalnum((unsigned char)*p) ? *p : '_';
    while (w && clean[w - 1] == '_')
        --w;
    clean[w] = '\0';
    if (!w)
    {
        library_title_id(g, out, size);
        return;
    }
    if (w < size && w < 64)
        str_copy(out, size, clean);
    else
        snprintf(out, size, "%.54s_%08x", clean, (unsigned)name_crc32(clean));
}

/* Serial from the disc itself (exact), else serial.txt written by the sync
 * tool (needed for .chd), else whatever the file name carried. Then the id. */
static void finish_game(Game *g)
{
#if defined(STATION_NAME_REGIONS)
    /* a system without serials (MegaStation, TurboStation, StubStation): nothing to read in the game's files, which on an
     * NFS share cost an open and a read of each game (the PS1's SYSTEM.CNF looked for in every .bin) and a look for a
     * serial.txt beside it: twenty seconds for a folder of a thousand. The id is the file's name (name_id). */
    if (!g->serial[0])
    {
        name_id(g, g->id, sizeof(g->id));
        return;
    }
#endif
    char serial[16];
    char txt[SwanStationPS5_PATH_MAX];
    if (disc_read_serial(g->path, serial, sizeof(serial)) || core_serial(g->path, serial, sizeof(serial)))
        str_copy(g->serial, sizeof(g->serial), serial);
    else
    {
        path_join(txt, sizeof(txt), g->folder, "serial.txt");
        FILE *f = fopen(txt, "r");
        if (f)
        {
            char line[64] = "";
            if (fgets(line, sizeof(line), f) && disc_format_serial(line, serial, sizeof(serial)))
                str_copy(g->serial, sizeof(g->serial), serial);
            fclose(f);
        }
    }

    if (!g->serial[0])
    {
        serial_from_playlist(g->path, serial, sizeof(serial));
        if (serial[0])
            str_copy(g->serial, sizeof(g->serial), serial);
    }
    if (g->serial[0])
    {
        str_copy(g->id, sizeof(g->id), g->serial);
        return;
    }
#if !defined(STATION_NAME_REGIONS) /* TurboStation, StubStation: games without serials */
    SwanStationPS5_log("library: no serial found in %s (put it in the file or folder name, or a serial.txt beside it)",
              g->path);
#endif
#if defined(SwanStationPS5_STATION)
    name_id(g, g->id, sizeof(g->id));
#else
    library_title_id(g, g->id, sizeof(g->id));
#endif
}

static Game *add_game(Library *lib)
{
    if (lib->count == lib->capacity)
    {
        int cap = lib->capacity ? lib->capacity * 2 : 64;
        Game *grown = realloc(lib->games, (size_t)cap * sizeof(Game));
        if (!grown)
            return NULL;
        lib->games = grown;
        lib->capacity = cap;
    }
    Game *g = &lib->games[lib->count++];
    memset(g, 0, sizeof(*g));
    return g;
}

bool library_add_game(Library *lib, const Game *g)
{
    Game *n = add_game(lib);
    if (!n)
        return false;
    *n = *g;
    return true;
}

bool library_remove_path(Library *lib, const char *path)
{
    for (int i = 0; i < lib->count; ++i)
        if (strcmp(lib->games[i].path, path) == 0)
        {
            memmove(&lib->games[i], &lib->games[i + 1], (size_t)(lib->count - i - 1) * sizeof(Game));
            --lib->count;
            return true;
        }
    return false;
}

static void set_disc_name(Game *g, const char *file)
{
    str_copy(g->disc_name, sizeof(g->disc_name), file);
    char *dot = strrchr(g->disc_name, '.');
    if (dot)
        *dot = '\0';
}

static int cmp_names(const void *a, const void *b)
{
    return str_icmp((const char *)a, (const char *)b);
}

typedef char NameBuf[256];

/* The .txt files (guides) of each folder the scan lists, kept so starting a game needn't list its folder again over
 * the network to find them (8 s for a Saturn folder on an NFS share, while the game was reading its disc from it) */
typedef struct
{
    char *folder;
    char *names; /* each name followed by '\0', the list by an empty one */
    bool has_guides;
} TextNote;
static TextNote *text_notes;
static int text_note_count, text_note_cap;
static pthread_mutex_t text_note_lock = PTHREAD_MUTEX_INITIALIZER;

static bool is_text_name(const char *name)
{
    const size_t len = strlen(name);
    return len > 4 && !strcasecmp(name + len - 4, ".txt") && name[0] != '.';
}

static void note_texts(const char *dir, const char *const *names, int n)
{
    size_t bytes = 1;
    bool guides = false;
    for (int i = 0; i < n; ++i)
    {
        if (is_text_name(names[i]))
            bytes += strlen(names[i]) + 1;
        if (!strcasecmp(names[i], "guides"))
            guides = true;
    }
    char *list = malloc(bytes);
    if (!list)
        return;
    size_t at = 0;
    for (int i = 0; i < n; ++i)
        if (is_text_name(names[i]))
        {
            const size_t len = strlen(names[i]) + 1;
            memcpy(list + at, names[i], len);
            at += len;
        }
    list[at] = '\0';
    pthread_mutex_lock(&text_note_lock);
    TextNote *note = NULL;
    for (int i = 0; i < text_note_count && !note; ++i)
        if (!strcmp(text_notes[i].folder, dir))
            note = &text_notes[i];
    if (!note && text_note_count == text_note_cap)
    {
        TextNote *grown = realloc(text_notes, (size_t)(text_note_cap ? text_note_cap * 2 : 64) * sizeof(*grown));
        if (grown)
        {
            text_notes = grown;
            text_note_cap = text_note_cap ? text_note_cap * 2 : 64;
        }
    }
    if (!note && text_note_count < text_note_cap)
    {
        note = &text_notes[text_note_count++];
        note->folder = strdup(dir);
        note->names = NULL;
        if (!note->folder)
            --text_note_count, note = NULL;
    }
    if (note)
    {
        free(note->names);
        note->names = list;
        note->has_guides = guides;
    }
    else
        free(list);
    pthread_mutex_unlock(&text_note_lock);
}

int library_folder_texts(const char *folder, char (*names)[256], int max, bool *has_guides)
{
    int count = -1;
    pthread_mutex_lock(&text_note_lock);
    for (int i = 0; i < text_note_count; ++i)
        if (!strcmp(text_notes[i].folder, folder))
        {
            count = 0;
            for (const char *p = text_notes[i].names; *p && count < max; p += strlen(p) + 1)
                str_copy(names[count++], 256, p);
            if (has_guides)
                *has_guides = text_notes[i].has_guides;
            break;
        }
    pthread_mutex_unlock(&text_note_lock);
    return count;
}

/* Reads up to MAX_DIR_FILES loadable entries of `dir`, sorted by name. */
static int list_images(const char *dir, NameBuf *names)
{
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    int n = 0, texts = 0;
    static NameBuf text_names[MAX_DIR_FILES];
    static const char *text_ptrs[MAX_DIR_FILES];
    struct dirent *e;
    while ((e = readdir(d)) && n < MAX_DIR_FILES)
    {
        if (texts < MAX_DIR_FILES && (is_text_name(e->d_name) || !strcasecmp(e->d_name, "guides")))
        {
            str_copy(text_names[texts], sizeof(NameBuf), e->d_name);
            text_ptrs[texts] = text_names[texts];
            ++texts;
        }
        if (e->d_name[0] == '.' || image_rank(e->d_name) == 0)
            continue;
        str_copy(names[n++], sizeof(NameBuf), e->d_name);
    }
    closedir(d);
    note_texts(dir, text_ptrs, texts);
    qsort(names, (size_t)n, sizeof(NameBuf), cmp_names);
    return n;
}

/* A playlist's text written only when the file there doesn't already hold it: each scan lists the same multi-disc
 * games again, and their playlists rarely change (no writes, nothing to log). playlist_written: whether it was. */
static bool playlist_written;

static bool write_text_if_changed(const char *path, const char *text)
{
    const size_t len = strlen(text);
    FILE *f = fopen(path, "rb");
    if (f)
    {
        static char old[MAX_DIR_FILES * (SwanStationPS5_PATH_MAX + 2)];
        const size_t n = fread(old, 1, sizeof(old), f);
        fclose(f);
        if (n == len && !memcmp(old, text, len))
        {
            playlist_written = false;
            return true;
        }
    }
    f = fopen(path, "w");
    if (!f)
        return false;
    const bool ok = fwrite(text, 1, len, f) == len;
    playlist_written = true;
    return fclose(f) == 0 && ok;
}

static bool write_m3u(const char *path, NameBuf *discs, int count)
{
    static char text[MAX_DIR_FILES * (sizeof(NameBuf) + 1) + 1];
    size_t at = 0;
    text[0] = '\0';
    for (int i = 0; i < count; ++i)
        at += (size_t)snprintf(text + at, sizeof(text) - at, "%s\n", discs[i]);
    return write_text_if_changed(path, text);
}

/* Where a multi-disc game's playlist goes when its own folder can't take one (an NFS share, which the app only
 * reads; a read-only drive): the app's cache (library_set_playlist_dir), the discs by their full paths. */
static char playlist_dir[SwanStationPS5_PATH_MAX];

void library_set_playlist_dir(const char *dir)
{
    str_copy(playlist_dir, sizeof(playlist_dir), dir ? dir : "");
}

/* A playlist of `discs` (names in `dir`) for the game `title`: beside them, else in the cache. Its path in `out`. */
static bool write_playlist(const char *dir, const char *title, NameBuf *discs, int count, char *out, size_t size)
{
    char file[200];
    snprintf(file, sizeof(file), "%.150s.m3u", title);
    path_join(out, size, dir, file);
    if (write_m3u(out, discs, count))
        return true;
    if (!playlist_dir[0])
        return false;
    /* in the cache: named by the title and its folder (two folders may hold a game of the same name) */
    uint32_t h = 2166136261u;
    for (const char *p = dir; *p; ++p)
        h = (h ^ (uint8_t)*p) * 16777619u;
    snprintf(file, sizeof(file), "%.150s [%08x].m3u", title, (unsigned)h);
    path_join(out, size, playlist_dir, file);
    make_dirs(playlist_dir);
    static char text[MAX_DIR_FILES * (SwanStationPS5_PATH_MAX + 1) + 1];
    size_t at = 0;
    text[0] = '\0';
    for (int i = 0; i < count; ++i)
    {
        char full[SwanStationPS5_PATH_MAX];
        path_join(full, sizeof(full), dir, discs[i]);
        at += (size_t)snprintf(text + at, sizeof(text) - at, "%s\n", full);
    }
    return write_text_if_changed(out, text);
}

static void scan_root(Library *lib, const char *root);

/* A folder of disc files is one game when they are its discs ("Game (Disc 1)", "Game CD2"...): else it is a folder of
 * games (a "games" folder with a CHD each) and every file is its own. `discs` are the files of the best kind. */
static bool folder_is_one_game(NameBuf *discs, int disc_count)
{
    if (disc_count <= 1)
        return true;
    char first[160], other[160];
    clean_title(discs[0], first, sizeof(first));
    bool same_title = true, all_marked = true;
    for (int i = 0; i < disc_count; ++i)
    {
        clean_title(discs[i], other, sizeof(other));
        if (str_icmp(first, other) != 0)
            same_title = false;
        if (!contains_icase(discs[i], "disc") && !contains_icase(discs[i], "cd"))
            all_marked = false;
    }
    return same_title || all_marked;
}

#if defined(STATION_MAME_FOLDER)
/* A whole MAME ROMs or CHDs folder, left out as it is read: a zip or 7z that isn't on the game list, and a folder named
 * as a MAME set is (lower-case letters, digits and '_', at most 16: another system's CHDs, or a GD-ROM game's, which
 * the core finds by itself). A folder named otherwise (Naomi, "Chihiro games") is still looked in. */
static bool mame_skip_entry(const char *name)
{
    const char *ext = path_ext(name);
    if (!str_icmp(ext, "zip") || !str_icmp(ext, "7z"))
    {
        ArcadeGame set;
        return !arcade_game_info(name, &set);
    }
    if (ext[0])
        return false;
    size_t n = 0;
    for (; name[n]; ++n)
        if (!((name[n] >= 'a' && name[n] <= 'z') || (name[n] >= '0' && name[n] <= '9') || name[n] == '_'))
            return false;
    return n > 0 && n <= 16;
}

/* MAME's layout, as Flycast and xbased read it: a GD-ROM game is its zip (the PIC chip) and a folder of the same name beside it
 * with its CHD (ikaruga.zip, ikaruga/gdl-0010.chd): the folder is part of the zip's game, not a game of its own. */
static bool mame_chd_folder(const char *root, const char *folder)
{
    static const char *const exts[] = {".zip", ".7z"};
    char path[SwanStationPS5_PATH_MAX];
    for (size_t i = 0; i < sizeof(exts) / sizeof(exts[0]); ++i)
    {
        snprintf(path, sizeof(path), "%s/%s%s", root, folder, exts[i]);
        if (path_exists(path))
            return true;
    }
    return false;
}

/* The boards' BIOS sets, MAME's names: beside the games they are BIOSes, not games */
static bool mame_bios_zip(const char *name)
{
    static const char *const bios[] = {STATION_BIOS_SETS};
    const char *ext = path_ext(name);
    if (str_icmp(ext, "zip") && str_icmp(ext, "7z"))
        return false;
    const size_t n = strlen(name) - strlen(ext) - 1;
    for (size_t i = 0; i < sizeof(bios) / sizeof(bios[0]); ++i)
        if (strlen(bios[i]) == n && !strncasecmp(name, bios[i], n))
            return true;
    return false;
}
#endif

/* One folder = one game. Returns true instead when the folder holds several games (a "games" folder with a CHD each):
 * then nothing was added, and the caller scans it as a root, each file its own game. */
static bool scan_game_folder(Library *lib, const char *dir, const char *folder_name)
{
    static NameBuf names[MAX_DIR_FILES];
    static NameBuf discs[MAX_DIR_FILES];
    int n = list_images(dir, names);
    if (n == 0)
        return false;

    int best = -1, best_rank = 0;
    bool has_sheet = false;
    int disc_count = 0;
    for (int i = 0; i < n; ++i)
    {
        int rank = image_rank(names[i]);
        if (rank == 3)
            has_sheet = true;
        if (rank > best_rank)
        {
            best_rank = rank;
            best = i;
        }
    }
    /* Collect disc images of the winning kind (cue/chd/pbp...). */
    for (int i = 0; i < n; ++i)
        if (image_rank(names[i]) == best_rank && best_rank != 6)
            str_copy(discs[disc_count++], sizeof(NameBuf), names[i]);
    if (best_rank == 1 && has_sheet)
        return false;

    /* Several playlists, or several discs that are not one game's: a folder of games, not a game */
    int playlists = 0;
    for (int i = 0; i < n; ++i)
        playlists += image_rank(names[i]) == 6;
    if (best_rank >= 2 && (best_rank == 6 ? playlists > 1 : !folder_is_one_game(discs, disc_count)))
        return true;

    Game *g = add_game(lib);
    if (!g)
        return false;
    clean_title(folder_name, g->title, sizeof(g->title));
    extract_serial(folder_name, g->serial, sizeof(g->serial));
    if (!g->serial[0])
        extract_serial(names[best], g->serial, sizeof(g->serial));
    g->discs = 1;

    if (best_rank == 6)
    {
        path_join(g->path, sizeof(g->path), dir, names[best]);
        /* count lines for the disc indicator */
        FILE *f = fopen(g->path, "r");
        if (f)
        {
            char line[512];
            int lines = 0;
            while (fgets(line, sizeof(line), f))
                if (line[0] && line[0] != '#' && line[0] != '\n' && line[0] != '\r')
                    ++lines;
            fclose(f);
            g->discs = lines > 0 ? lines : 1;
        }
    }
    else if (disc_count > 1 && (contains_icase(discs[0], "disc") || contains_icase(discs[0], "cd")))
    {
        char m3u[SwanStationPS5_PATH_MAX];
        if (write_playlist(dir, g->title, discs, disc_count, m3u, sizeof(m3u)))
        {
            str_copy(g->path, sizeof(g->path), m3u);
            g->discs = disc_count;
            if (playlist_written)
                SwanStationPS5_log("library: wrote %s (%d discs)", m3u, disc_count);
        }
        else
            path_join(g->path, sizeof(g->path), dir, discs[0]);
    }
    else
        path_join(g->path, sizeof(g->path), dir, names[best]);

    str_copy(g->folder, sizeof(g->folder), dir);
    set_disc_name(g, disc_count > 0 ? discs[0] : names[best]);
    finish_game(g);
    return false;
}

/* The folders of games found in a root are scanned once its own entries are done: scan_root keeps its lists in static
 * buffers, so it cannot run inside its own loop. `depth` keeps a loop of links from running away. */
/* A disc's number from its name ("(Disc 2)"), 0 when it has none */
static int disc_number(const char *name)
{
    const char *p = name;
    while ((p = strchr(p, '(')) != NULL)
    {
        if (!strncasecmp(p, "(Disc", 5))
            return atoi(p + 5);
        ++p;
    }
    return 0;
}

/* Another disc of the set already has this one's number */
static bool disc_number_taken(NameBuf *entries, const int *members, int count, const char *name)
{
    const int number = disc_number(name);
    for (int k = 0; k < count; ++k)
        if (disc_number(entries[members[k]]) == number)
            return true;
    return false;
}

/* The title without the tags a set's discs may differ by: the system ("(Sega CD)", "(32X CD)", "(Mega-CD)") and a
 * disc's role ("(Key Disc)"), so Fahrenheit's Sega CD key disc and its 32X disc are one game */
static void loose_title(const char *raw, char *out, size_t size)
{
    char title[160];
    clean_title(raw, title, sizeof(title));
    static const char *const TAGS[] = {"(Sega CD 32X)", "(Sega CD)", "(32X CD)", "(32X)", "(Mega-CD)", "(Mega CD)",
                                       "(Key Disc)", "(SCD)"};
    for (size_t t = 0; t < sizeof(TAGS) / sizeof(TAGS[0]); ++t)
        for (char *hit; (hit = strcasestr(title, TAGS[t])) != NULL;)
            memmove(hit, hit + strlen(TAGS[t]), strlen(hit + strlen(TAGS[t])) + 1);
    char *src = title, *dst = title;
    bool space = true;
    for (; *src; ++src)
    {
        if (*src == ' ' && space)
            continue;
        space = *src == ' ';
        *dst++ = *src;
    }
    while (dst > title && dst[-1] == ' ')
        --dst;
    *dst = '\0';
    str_copy(out, size, title);
}

static void scan_root(Library *lib, const char *root)
{
    static int depth;
    char **sub = NULL;
    int sub_count = 0, sub_cap = 0;
    DIR *d = opendir(root);
    if (!d)
        return;
    static NameBuf entries[MAX_ROOT_ENTRIES];
    int n = 0;
    struct dirent *e;
#if defined(STATION_ODIN)
    enum { ODIN_MAX_FOLDERS = 64, ODIN_MAME_FOLDER = 256 };
    static NameBuf odin_folder[ODIN_MAX_FOLDERS];
    int odin_folders = 0, odin_seen = 0;
#endif
    while ((e = readdir(d)) && n < MAX_ROOT_ENTRIES)
    {
        if (e->d_name[0] == '.')
            continue;
#if defined(STATION_MAME_FOLDER)
        if (mame_skip_entry(e->d_name))
            continue; /* (a whole MAME folder has tens of thousands: only the game list's take a place) */
#elif defined(STATION_ODIN)
        /* A MAME folder holds thousands of sets, and its CHD games' folders: only the sets OdinStation runs are kept,
         * so they are among the MAX_ROOT_ENTRIES read wherever readdir puts them. What may be a folder of games (a
         * name with no extension) is looked into only in a small folder, not in a MAME folder (ODIN_MAME_FOLDER
         * entries or more), where each would be one more listing over NFS. */
        ++odin_seen;
        if (!odin_title_known(e->d_name))
        {
            if (!strchr(e->d_name, '.') && odin_folders < ODIN_MAX_FOLDERS)
                str_copy(odin_folder[odin_folders++], sizeof(NameBuf), e->d_name);
            continue;
        }
#endif
        str_copy(entries[n++], sizeof(NameBuf), e->d_name);
    }
    closedir(d);
#if defined(STATION_ODIN)
    if (odin_seen < ODIN_MAME_FOLDER)
        for (int i = 0; i < odin_folders && n < MAX_ROOT_ENTRIES; ++i)
            str_copy(entries[n++], sizeof(NameBuf), odin_folder[i]);
#endif
    qsort(entries, (size_t)n, sizeof(NameBuf), cmp_names);
    {
        static const char *ptrs[MAX_ROOT_ENTRIES];
        for (int i = 0; i < n; ++i)
            ptrs[i] = entries[i];
        note_texts(root, ptrs, n);
    }

    bool root_has_sheet = false;
    for (int i = 0; i < n; ++i)
        if (image_rank(entries[i]) == 3)
            root_has_sheet = true;

    /* Multi-disc games lying loose here ("FF VII (Disc 1).cue", "(Disc 2).cue"...)
     * are one game, as in their own folder: the discs a playlist (.m3u) here
     * already lists are skipped, the others get one written, and the shelf
     * shows the game once, from disc 1. */
    static bool skip[MAX_ROOT_ENTRIES];
    memset(skip, 0, sizeof(skip));
    for (int i = 0; i < n; ++i)
        if (image_rank(entries[i]) == 6)
        {
            /* a playlist made elsewhere (VLC...) may hold a PC's paths: it counts
             * only when every disc it lists is here */
            char m3u[SwanStationPS5_PATH_MAX], line[300];
            path_join(m3u, sizeof(m3u), root, entries[i]);
            FILE *f = fopen(m3u, "r");
            int listed[MAX_DIR_FILES], count = 0;
            bool valid = f != NULL;
            while (f && fgets(line, sizeof(line), f))
            {
                line[strcspn(line, "\r\n")] = '\0';
                if (!line[0] || line[0] == '#')
                    continue;
                int found = -1;
                for (int k = 0; k < n && found < 0; ++k)
                    if (!str_icmp(entries[k], line))
                        found = k;
                if (found < 0)
                    valid = false;
                else if (count < MAX_DIR_FILES)
                    listed[count++] = found;
            }
            if (f)
                fclose(f);
            if (valid && count > 0)
                for (int k = 0; k < count; ++k)
                    skip[listed[k]] = true;
            else
            {
                skip[i] = true; /* not usable here: SwanStationPS5 groups the discs itself */
                SwanStationPS5_log("library: %s lists discs that aren't beside it, ignored", m3u);
            }
        }
    for (int i = 0; i < n; ++i)
    {
        int rank = image_rank(entries[i]);
        if (skip[i] || rank < 2 || rank == 6 || !str_icmp(path_ext(entries[i]), "zip") /* cartridges */ ||
            !(contains_icase(entries[i], "(disc") || contains_icase(entries[i], "(cd")))
            continue;
        char title[160], other[160];
        clean_title(entries[i], title, sizeof(title));
        static NameBuf discs[MAX_DIR_FILES];
        int count = 0, members[MAX_DIR_FILES];
        for (int k = i; k < n && count < MAX_DIR_FILES; ++k)
        {
            if (skip[k] || image_rank(entries[k]) != rank || !str_icmp(path_ext(entries[k]), "zip") ||
                !(contains_icase(entries[k], "(disc") || contains_icase(entries[k], "(cd")))
                continue;
            clean_title(entries[k], other, sizeof(other));
            if (str_icmp(title, other) != 0)
                continue;
            members[count] = k;
            str_copy(discs[count++], sizeof(NameBuf), entries[k]);
        }
        if (count < 2)
            continue;
        for (int k = 0; k < count; ++k)
            skip[members[k]] = true;
        Game *g = add_game(lib);
        if (!g)
            return;
        str_copy(g->title, sizeof(g->title), title);
        extract_serial(discs[0], g->serial, sizeof(g->serial));
        str_copy(g->folder, sizeof(g->folder), root);
        char m3u_name[200], m3u[SwanStationPS5_PATH_MAX];
        snprintf(m3u_name, sizeof(m3u_name), "%.190s.m3u", title);
        path_join(m3u, sizeof(m3u), root, m3u_name);
        if (path_exists(m3u))
        {
            /* that name is taken by a playlist that didn't work here: keep it */
            snprintf(m3u_name, sizeof(m3u_name), "%.180s (" SwanStationPS5_NAME ").m3u", title);
            path_join(m3u, sizeof(m3u), root, m3u_name);
        }
        char first[SwanStationPS5_PATH_MAX];
        path_join(first, sizeof(first), root, discs[0]);
        if (write_m3u(m3u, discs, count) || write_playlist(root, title, discs, count, m3u, sizeof(m3u)))
        {
            str_copy(g->path, sizeof(g->path), m3u);
            if (playlist_written)
                SwanStationPS5_log("library: wrote %s (%d discs)", m3u, count);
        }
        else
            str_copy(g->path, sizeof(g->path), first);
        g->discs = count;
        set_disc_name(g, discs[0]);
        finish_game(g);
    }
    /* discs left alone whose names differ only by a system or a role tag (Fahrenheit (Disc 1) (Sega CD) and (Disc 2)
     * (32X CD)): one game, when their disc numbers differ */
    for (int i = 0; i < n; ++i)
    {
        int rank = image_rank(entries[i]);
        if (skip[i] || rank < 2 || rank == 6 || !str_icmp(path_ext(entries[i]), "zip") /* cartridges */ ||
            !(contains_icase(entries[i], "(disc") || contains_icase(entries[i], "(cd")))
            continue;
        char title[160], other[160];
        loose_title(entries[i], title, sizeof(title));
        static NameBuf discs[MAX_DIR_FILES];
        int count = 0, members[MAX_DIR_FILES];
        for (int k = i; k < n && count < MAX_DIR_FILES; ++k)
        {
            if (skip[k] || image_rank(entries[k]) != rank || !str_icmp(path_ext(entries[k]), "zip") ||
                !(contains_icase(entries[k], "(disc") || contains_icase(entries[k], "(cd")))
                continue;
            loose_title(entries[k], other, sizeof(other));
            if (str_icmp(title, other) != 0 || disc_number_taken(entries, members, count, entries[k]))
                continue;
            members[count] = k;
            str_copy(discs[count++], sizeof(NameBuf), entries[k]);
        }
        if (count < 2)
            continue;
        /* the game's name: its 32X disc's when one is (the session then has the 32X: library_media_read) */
        clean_title(discs[0], title, sizeof(title));
        for (int k = 0; k < count; ++k)
            if (contains_icase(discs[k], "32x"))
                clean_title(discs[k], title, sizeof(title));
        for (int k = 0; k < count; ++k)
            skip[members[k]] = true;
        Game *g = add_game(lib);
        if (!g)
            return;
        str_copy(g->title, sizeof(g->title), title);
        extract_serial(discs[0], g->serial, sizeof(g->serial));
        str_copy(g->folder, sizeof(g->folder), root);
        char m3u_name[200], m3u[SwanStationPS5_PATH_MAX];
        snprintf(m3u_name, sizeof(m3u_name), "%.190s.m3u", title);
        path_join(m3u, sizeof(m3u), root, m3u_name);
        if (path_exists(m3u))
        {
            /* that name is taken by a playlist that didn't work here: keep it */
            snprintf(m3u_name, sizeof(m3u_name), "%.180s (" SwanStationPS5_NAME ").m3u", title);
            path_join(m3u, sizeof(m3u), root, m3u_name);
        }
        char first[SwanStationPS5_PATH_MAX];
        path_join(first, sizeof(first), root, discs[0]);
        if (write_m3u(m3u, discs, count) || write_playlist(root, title, discs, count, m3u, sizeof(m3u)))
        {
            str_copy(g->path, sizeof(g->path), m3u);
            if (playlist_written)
                SwanStationPS5_log("library: wrote %s (%d discs)", m3u, count);
        }
        else
            str_copy(g->path, sizeof(g->path), first);
        g->discs = count;
        set_disc_name(g, discs[0]);
        finish_game(g);
    }

    for (int i = 0; i < n; ++i)
    {
        if (skip[i])
            continue;
#if defined(STATION_MAME_FOLDER)
        {
            /* a whole MAME ROMs folder: only the sets on the game list are games (the others not even looked at) */
            ArcadeGame set;
            const char *ext = path_ext(entries[i]);
            if ((!str_icmp(ext, "zip") || !str_icmp(ext, "7z")) && !arcade_game_info(entries[i], &set))
                continue;
        }
#endif
        char full[SwanStationPS5_PATH_MAX];
        path_join(full, sizeof(full), root, entries[i]);
        if (path_is_dir(full))
        {
#if defined(STATION_STEREO)
            if (!str_icmp(entries[i], "samples"))
                continue; /* the arcade games' samples (MAME's, beside them: subroc3d.zip), not games */
#endif
#if defined(STATION_MAME_FOLDER)
            {
                ArcadeGame set;
                if (mame_chd_folder(root, entries[i]) || arcade_game_info(entries[i], &set))
                    continue; /* a GD-ROM game's CHD, in the folder named as its set (ikaruga/ beside ikaruga.zip,
                               * or in MAME's chds folder) */
            }
#endif
            if (scan_game_folder(lib, full, entries[i]) && depth < 3)
            {
                if (sub_count == sub_cap)
                {
                    char **grown = realloc(sub, (size_t)(sub_cap ? sub_cap * 2 : 8) * sizeof(*sub));
                    if (!grown)
                        continue;
                    sub = grown;
                    sub_cap = sub_cap ? sub_cap * 2 : 8;
                }
                sub[sub_count] = strdup(full);
                if (sub[sub_count])
                    ++sub_count;
            }
            continue;
        }
        int rank = image_rank(entries[i]);
        if (rank == 0 || (rank == 1 && root_has_sheet))
            continue;
#if defined(STATION_MAME_FOLDER)
        if (mame_bios_zip(entries[i]))
            continue; /* a BIOS beside the games (the core finds it there too), not a game */
#endif
#if defined(STATION_STEREO)
        {
            /* an arcade game's other ROM sets: one game, its best set beside it (the others are offered as it starts) */
            const StereoArcadeSet *set = stereo_arcade_set(entries[i]);
            bool better = false;
            for (int k = 0; set && k < n && !better; ++k)
            {
                const StereoArcadeSet *other = k != i ? stereo_arcade_set(entries[k]) : NULL;
                better = other && !strcmp(other->key, set->key) && other->rank < set->rank;
            }
            if (better)
                continue;
        }
#endif
        Game *g = add_game(lib);
        if (!g)
            break; /* the library is full */
        clean_title(entries[i], g->title, sizeof(g->title));
        extract_serial(entries[i], g->serial, sizeof(g->serial));
        str_copy(g->path, sizeof(g->path), full);
        str_copy(g->folder, sizeof(g->folder), root);
        set_disc_name(g, entries[i]);
        g->discs = 1;
        if (rank == 6)
        {
            /* a playlist: one disc per line */
            FILE *f = fopen(full, "r");
            char line[300];
            int lines = 0;
            while (f && fgets(line, sizeof(line), f))
                lines += line[0] && line[0] != '\n' && line[0] != '\r' && line[0] != '#';
            if (f)
                fclose(f);
            g->discs = lines > 0 ? lines : 1;
        }
        finish_game(g);
    }

    ++depth;
    for (int i = 0; i < sub_count; ++i)
    {
        scan_root(lib, sub[i]);
        free(sub[i]);
    }
    --depth;
    free(sub);
}

static int cmp_games(const void *a, const void *b)
{
    return str_icmp(((const Game *)a)->title, ((const Game *)b)->title);
}

void library_scan(Library *lib, const char *const *roots, int root_count)
{
    lib->count = 0;
    library_scan_append(lib, roots, root_count);
}

/* The same file reached through two roots that overlap (<folder> and <folder>/games) is one game. Only an identical
 * path counts: the same game on another source (NFS, /data, a drive) is another path and stays, each with its folder
 * tag on the shelf. */
static void drop_same_path(Library *lib)
{
    int kept = 0;
    for (int i = 0; i < lib->count; ++i)
    {
        bool seen = false;
        for (int k = 0; k < kept && !seen; ++k)
            seen = strcmp(lib->games[k].path, lib->games[i].path) == 0;
        if (seen)
            continue;
        if (kept != i)
            lib->games[kept] = lib->games[i];
        ++kept;
    }
    lib->count = kept;
}

#if defined(STATION_ARCADE_SHELF) && !defined(STATION_ODIN)
/* The arcade shelf: the game list names the games (Supermodel: the host's Games.xml titles; NaomiStation: its own,
 * src/core/naomi_games.c); a file it doesn't know as a game (a BIOS, a part of another set, another system's game in a
 * whole MAME ROMs folder) is left off the shelf. A game's sets (its regions and revisions) are one game on the
 * shelf: its best set (the host's first, the console's before a share's), the others hidden and offered as it starts. */
static void host_titles(Library *lib)
{
    int kept = 0;
    for (int i = 0; i < lib->count; ++i)
    {
        ArcadeGame info;
        memset(&info, 0, sizeof(info));
        if (!arcade_game_info(lib->games[i].path, &info))
            continue;
        if (kept != i)
            lib->games[kept] = lib->games[i];
        Game *g = &lib->games[kept];
        str_copy(g->title, sizeof(g->title), info.title);
        str_copy(g->set, sizeof(g->set), info.set[0] ? info.set : g->path);
        str_copy(g->version, sizeof(g->version), info.version);
        str_copy(g->maker, sizeof(g->maker), info.maker);
        str_copy(g->board, sizeof(g->board), info.board);
        str_copy(g->media, sizeof(g->media), info.media);
        g->non_game = info.non_game;
        str_copy(g->about, sizeof(g->about), info.about);
        g->year = info.year;
        g->set_rank = info.rank * 2 + (strncmp(g->path, "/nfs/", 5) == 0);
        g->set_hidden = false;
        ++kept;
    }
    if (kept != lib->count)
        SwanStationPS5_log("library: %d files that are not games left off the shelf", lib->count - kept);
    lib->count = kept;
    int hidden = 0;
    for (int i = 0; i < lib->count; ++i)
        for (int k = 0; k < lib->count && !lib->games[i].set_hidden; ++k)
        {
            const Game *a = &lib->games[i], *b = &lib->games[k];
            if (k != i && !strcmp(a->set, b->set) && (b->set_rank < a->set_rank || (b->set_rank == a->set_rank && k < i)))
            {
                lib->games[i].set_hidden = true;
                ++hidden;
            }
        }
    if (hidden)
        SwanStationPS5_log("library: %d other sets of games kept for their games' version menus", hidden);
}
#endif

#if defined(STATION_ODIN)
#include "embed.h"
/* What the arcade shelf (Supermodel-PS5's, STATION_ARCADE_SHELF) asks of a game: embed.h's question, answered from
 * odin_titles.h here, where Supermodel's host answers it from its game list */
bool embed_game_info(const char *path, EmbedGame *out)
{
    memset(out, 0, sizeof(*out));
    const OdinTitle *t = path ? odin_title_of(path) : NULL;
    if (!t)
        return false;
    const OdinGameInfo *info = odin_game_info(t->group);
    str_copy(out->title, sizeof(out->title), t->title);
    str_copy(out->set, sizeof(out->set), t->group);
    str_copy(out->version, sizeof(out->version), t->version);
    out->rank = t->rank;
    if (info)
    {
        str_copy(out->maker, sizeof(out->maker), info->maker);
        str_copy(out->board, sizeof(out->board), info->board);
        str_copy(out->controls, sizeof(out->controls), info->controls);
        out->year = info->year;
        out->players = info->players;
    }
    return true;
}

/* A game's MAME sets are one game on the shelf: its best one (the USA's where there is one, else MAME's parent; the
 * console's before a share's), the others hidden and offered as it starts */
static void odin_groups(Library *lib)
{
    for (int i = 0; i < lib->count; ++i)
    {
        Game *g = &lib->games[i];
        const OdinTitle *t = odin_title_of(g->path);
        str_copy(g->set, sizeof(g->set), t ? t->group : g->path);
        str_copy(g->version, sizeof(g->version), t ? t->version : "");
        const OdinGameInfo *info = t ? odin_game_info(t->group) : NULL;
        str_copy(g->maker, sizeof(g->maker), info ? info->maker : "");
        str_copy(g->board, sizeof(g->board), info ? info->board : "");
        g->about[0] = '\0';
        g->year = info ? info->year : 0;
        g->set_rank = (t ? t->rank : 0) * 2 + (strncmp(g->path, "/nfs/", 5) == 0);
        g->set_hidden = false;
    }
    int hidden = 0;
    for (int i = 0; i < lib->count; ++i)
        for (int k = 0; k < lib->count && !lib->games[i].set_hidden; ++k)
        {
            const Game *a = &lib->games[i], *b = &lib->games[k];
            if (k != i && !strcmp(a->set, b->set) && (b->set_rank < a->set_rank || (b->set_rank == a->set_rank && k < i)))
            {
                lib->games[i].set_hidden = true;
                ++hidden;
            }
        }
    if (hidden)
        SwanStationPS5_log("library: %d other sets of games kept for their games' version menus", hidden);
}
#endif

void library_scan_append(Library *lib, const char *const *roots, int root_count)
{
    for (int i = 0; i < root_count; ++i)
        if (path_is_dir(roots[i]))
            scan_root(lib, roots[i]);
    drop_same_path(lib);
#if defined(STATION_ARCADE_SHELF) && !defined(STATION_ODIN)
    host_titles(lib);
#endif
#if defined(STATION_ODIN)
    odin_groups(lib);
#endif
    if (lib->count > 1)
        qsort(lib->games, (size_t)lib->count, sizeof(Game), cmp_games);
    serial_cache_save();
    SwanStationPS5_log("library: %d games", lib->count);
}

bool library_load_index(Library *lib, const char *index_path)
{
    FILE *f = fopen(index_path, "r");
    if (!f)
        return false;
    lib->count = 0;
    char line[1024];
    while (fgets(line, sizeof(line), f))
    {
        line[strcspn(line, "\r\n")] = '\0';
        if (!line[0] || line[0] == '#')
            continue;
        char *field[5] = {0};
        char *p = line;
        for (int i = 0; i < 5 && p; ++i)
        {
            field[i] = p;
            p = strchr(p, '\t');
            if (p)
                *p++ = '\0';
        }
        if (!field[3] || !field[3][0])
            continue;
        Game *g = add_game(lib);
        if (!g)
            break;
        clean_title(field[0][0] ? field[0] : "Game", g->title, sizeof(g->title));
        str_copy(g->serial, sizeof(g->serial), field[1] ? field[1] : "");
        g->discs = field[2] ? atoi(field[2]) : 1;
        if (g->discs < 1)
            g->discs = 1;
        str_copy(g->path, sizeof(g->path), field[3]);
        str_copy(g->folder, sizeof(g->folder), field[3]);
        char *slash = strrchr(g->folder, '/');
        if (slash)
            *slash = '\0';
        /* already without extension; don't cut names like "Dr. Mario" at the dot */
        str_copy(g->disc_name, sizeof(g->disc_name), field[4] && field[4][0] ? field[4] : g->title);
        if (g->serial[0])
            str_copy(g->id, sizeof(g->id), g->serial);
        else
            finish_game(g); /* derive an id from the title */
    }
    fclose(f);
    if (lib->count > 1)
        qsort(lib->games, (size_t)lib->count, sizeof(Game), cmp_games);
    SwanStationPS5_log("library: %d games from index %s", lib->count, index_path);
    return true;
}

void library_free(Library *lib)
{
    free(lib->games);
    memset(lib, 0, sizeof(*lib));
}
