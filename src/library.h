/*
 * SwanStationPS5 - game library scanning.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef SwanStationPS5_LIBRARY_H
#define SwanStationPS5_LIBRARY_H

#include "SwanStationPS5.h"

typedef struct
{
    char title[96];
    char serial[16];               /* e.g. SLUS-00421 when the name carries it */
    char path[SwanStationPS5_PATH_MAX];     /* what the core loads: .m3u/.cue/.chd/.pbp/... */
    char id[64];                   /* stable key for save states */
    char disc_name[160];           /* first disc file name without extension, for .cht lookup */
    char folder[SwanStationPS5_PATH_MAX];   /* directory holding the game files */
    int discs;
#if defined(STATION_ARCADE_SHELF)
    /* the host's: one game's ROM sets are one game on the shelf (the best set, rank 0 first), the others hidden and
     * offered as it starts (coverflow.c); its maker and year for a poster made without a flyer */
    char set[96];      /* the game's key: the sets of one game share it */
    char version[96];  /* this set's version ("Japan, Revision A"; "" for none) */
    char maker[48];
    char board[32];    /* the arcade board or system, shown under its name */
    char media[16];    /* what it came on ("Cartridge", "GD-ROM"), "" when the board says it */
    char about[240];   /* a line about the game (Details) */
    int year;
    int set_rank;      /* the host's order of the game's sets (its parent set first), then the console's before a share's */
    bool set_hidden;   /* one of the game's other sets: not on the shelf */
    bool non_game;     /* not a game to play (a firmware or setup disc): left off with Hide non-games */
#endif
} Game;

/* The console's BIOS booted with no disc (Settings > System > Start BIOS): a Game with no path */
static inline bool game_is_bios(const Game *g)
{
    return g && !g->path[0];
}

typedef struct
{
    Game *games;
    int count;
    int capacity;
} Library;

/* Scans every existing root. Each root holds one game per folder, or loose
 * images. Multi-disc folders without an .m3u get one written for them. */
/* Where multi-disc games' playlists go when their folder can't take one (an NFS share): the app's cache. */
void library_set_playlist_dir(const char *dir);
void library_scan(Library *lib, const char *const *roots, int root_count);
/* The same, adding to the games the library already has (from the sync index, when folders can't be listed). */
void library_scan_append(Library *lib, const char *const *roots, int root_count);

/* For a sandboxed SwanStationPS5 (folders can't be listed): reads the index written by
 * tools/SwanStationPS5_sync.py, one game per line:
 *   title <TAB> serial <TAB> discs <TAB> /data/SwanStationPS5/games/.../file.m3u <TAB> disc name
 * Returns false when the index can't be opened. */
bool library_load_index(Library *lib, const char *index_path);
void library_free(Library *lib);

/* Where the serials the core read from .chd and the like are remembered (a tab-separated file); call before scanning. */
void library_serial_cache_load(const char *file);

/* Adds a game that is not in a folder (a disc played from the drive) as the last one; library_remove_path takes it out
 * again by its path. Both leave the games before it where they are. */
bool library_add_game(Library *lib, const Game *g);

/* Station: which of the system's media a game is, for the art lists it is looked up in (src/covers.c, src/art.c):
 * 0 for every game of a system with one kind; TurboStation: 0 a HuCard, 1 a CD, 2 a SuperGrafx card; MegaStation:
 * LIBRARY_MD_* (from the file's own first bytes, not its extension: a .bin is a cartridge or a disc's track). */
#if defined(STATION_PCE)
#define LIBRARY_MEDIA_COUNT 3
#elif defined(STATION_MD)
#define LIBRARY_MEDIA_COUNT 4
enum
{
    LIBRARY_MD_CART,   /* a Mega Drive / Genesis cartridge */
    LIBRARY_MD_CD,     /* a Sega CD / Mega-CD disc */
    LIBRARY_MD_32X,    /* a 32X cartridge */
    LIBRARY_MD_32X_CD, /* a Sega CD 32X disc */
};
/* the same for a file by its path (what the core is given: a cartridge, a .cue, .chd, .iso or .m3u), without reading
 * it: its extension, its name, and for a .bin its size (one stat: a game on an NFS share costs a round trip, not a read) */
int library_media_of_path(const char *path);
/* ...and from the file's own first bytes, as BlastEm tells them apart: for the game being started (src/core/host.c) */
int library_media_read(const char *path);
#elif defined(STATION_STEREO)
/* StereoStation: a Master System game, an NES or Famicom cartridge, a Disk System disk, an arcade game */
#define LIBRARY_MEDIA_COUNT 4
enum
{
    LIBRARY_STEREO_SMS,
    LIBRARY_STEREO_NES,
    LIBRARY_STEREO_FDS,
    LIBRARY_STEREO_ARCADE,
};
#else
#define LIBRARY_MEDIA_COUNT 1
#endif
int library_media(const Game *g);
/* The region in a file name's tags: 0 none, 1 USA, 2 Europe, 3 Japan. No-Intro and Redump's "(USA)", "(Japan, USA)",
 * "(Europe)"..., and TOSEC's "(US)", "(JP)", "(EU)", "(JP-US)"... (the first tag with a region; lower-case tags such as
 * TOSEC's languages, "(en)", are not regions). */
int library_name_region(const char *name);
/* A game's region, 0 unknown, 1 USA, 2 Europe, 3 Japan: from its serial, or its file name's tags without one */
int library_game_region(const Game *g);
/* the id a game without a serial had before 0.9.0: its title's (library_migrate_ids moves what it kept) */
void library_title_id(const Game *g, char *out, size_t size);
/* what a picture's or a cheat file's name with region tags scores for a game of that region: +100 its own, +90 World,
 * -60 another's */
int library_region_bonus(const char *candidate, int want);
/* the key its cover is kept under: its id, with its region after it when it has no serial */
void library_cover_key(const Game *g, char *out, size_t size);
bool library_remove_path(Library *lib, const char *path);

/* The .txt files the last scan saw in `folder` (their names, up to `max`), and whether it has a "guides" folder:
 * -1 when the scan didn't list that folder */
int library_folder_texts(const char *folder, char (*names)[256], int max, bool *has_guides);

#endif
