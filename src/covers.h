/*
 * SwanStationPS5 - cover art: local lookup, background download and decoding.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef SwanStationPS5_COVERS_H
#define SwanStationPS5_COVERS_H

#include "library.h"
#include "platform/platform.h"

/* (Re)binds the cover cache to a freshly scanned library. */
void covers_start(const Library *lib, const Paths *paths, const Settings *settings);
void covers_stop(void);

/* Main thread, once per frame: uploads finished images, requests the covers
 * around `center` and frees the ones far away. */
void covers_update(int center);
/* The same for a filtered or sorted shelf: view[k] is the library index at
 * shelf position k, center_pos the selected position. */
void covers_update_view(const int *view, int count, int center_pos);

/* Texture for game `index`; a generated title card until the art is ready. */
PlatTexture *covers_get(int index);
/* true when the picture is only a generated title card (no real cover found) */
bool covers_is_placeholder(int index);
/* Where a game's cover came from: picked on the shelf, beside the game (cover.png, an image of its name), another
 * frontend's art (Skraper, ES-DE, RetroArch: covers_local_art), the covers folder, downloaded (libretro-thumbnails), or
 * none yet (a title card) */
enum CoverSource
{
    COVER_FROM_NONE,
    COVER_FROM_PICKED,
    COVER_FROM_BESIDE,
    COVER_FROM_SCRAPED,
    COVER_FROM_FOLDER,
    COVER_FROM_DOWNLOAD
};
int covers_source(int index);
/* Average colour of a loaded cover (0 until it has loaded). */
uint32_t covers_color(int index);

/* Downloads still queued, for the "Downloading covers" indicator. */
int covers_downloading(void);

/* URL of a cover in xlenore/psx-covers (also used by tools/SwanStationPS5_sync.py). */
void covers_url(char *out, size_t size, int style, const char *serial);

/* The cover for a disc serial, from the cache or downloaded; RGBA to free(), NULL when there is none. It blocks:
 * call it from a thread. The file stays in the cache, so the shelf finds it when the game is added. */
uint8_t *covers_for_serial(const char *serial, int *w, int *h);

/* Forgets game `index`'s cover so it is looked up again (after a pick). */
void covers_reload(int index);
/* Where picked covers are kept: <root>/covers/custom/<game id>.<ext> */
void covers_custom_dir(char *out, size_t size);
/* .png / .jpg / .jpeg */
bool covers_is_image(const char *name);

/* Art another frontend keeps beside the games (RetroPie / EmulationStation's media/ folders as Skraper and Skyscraper
 * write them, ES-DE's folder names, RetroArch's Named_* thumbnails, images/<name>-thumb): the path of the picture of
 * that kind for the game in `folder` with that file and disc name; false when there's none. Asks the folder's server:
 * not for the main thread. */
enum
{
    LOCAL_ART_COVER,
    LOCAL_ART_SNAP,
    LOCAL_ART_TITLE,
    LOCAL_ART_DISC, /* a scan of the disc or cartridge (Skraper's "support" picture, ES-DE's physical media) */
    LOCAL_ART_LOGO,  /* the game's logo (Skraper's wheel, a marquee) */
    LOCAL_ART_BACK,  /* the box's back */
    LOCAL_ART_SPINE, /* the box's spine (side) */
    LOCAL_ART_TOP    /* the box's top end (CycleStation's cardboard boxes) */
};
bool covers_local_art(const char *folder, const char *file_name, const char *disc_name, int kind, char *out,
                      size_t size);
/* The art folders are looked for again (after a rescan): covers_start does it */
void covers_local_forget(void);
/* The game's file name without its extension */
void covers_file_name(const Game *g, char *out, size_t size);
/* Finding a cover: the box art names that match game `index` (or `query`, when given), best first; fetching one of
 * them into covers/online/ to look at and pick (blocks: a thread's); and every missing cover looked up in the background,
 * with its progress (false once it's over). */
/* (-1: the app has no list of box art names to search) */
int covers_candidates(int index, const char *query, char (*names)[200], int max);
/* Every picture of a game in another frontend's media folders beside it (Skraper's media/<kind>/<name>.png, and its
 * "<name> <checksum>.png"), whatever the kind: for the cover picker. How many, at most `max`. */
int covers_local_all(const char *folder, const char *file_name, const char *disc_name, char (*out)[SwanStationPS5_PATH_MAX],
                     int max);
bool covers_fetch_candidate(int index, const char *name, char *path, size_t size);
/* again: every game's downloaded cover fetched anew (the old one kept when no other comes; picks stay) */
bool covers_fetch_all(bool again);
bool covers_fetch_all_progress(int *done, int *total, int *found);
/* Settings > Library > Clear all local covers: deletes the covers the app keeps on the console (downloaded, and its copies
 * of art scraped beside the games, and the covers picked by hand in covers/custom) and what it noted as missing; the
 * player's own images in covers/ stay. Returns how many files went (-1: not now, every cover is being looked for). The covers are started again
 * afterwards by the caller (app_restart_covers). */
int covers_clear_local(void);
/* deletes the files directly in `dir` (not its folders), and the folder when it's empty then; how many went */
int covers_remove_files(const char *dir);
/* Decodes an image to RGBA, scaled down like the shelf's covers; free() it. */
uint8_t *covers_decode(const char *path, int *w, int *h);

#endif
