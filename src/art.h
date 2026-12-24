/*
 * SwanStationPS5 - game art downloaded on demand: bezels, title screens, gameplay.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef SwanStationPS5_ART_H
#define SwanStationPS5_ART_H

#include "library.h"
#include "platform/platform.h"

enum ArtKind
{
    ART_BEZEL, /* The Bezel Project: artwork around a 4:3 picture, 1920x1080 */
    ART_SNAP,  /* libretro-thumbnails: a gameplay picture */
    ART_TITLE, /* libretro-thumbnails: the title screen */
    ART_DISC,
    ART_LOGO,
    ART_BACK,  /* the box's back, only from another frontend's art beside the game */
    ART_SPINE, /* the box's spine (side), likewise */
    ART_TOP,   /* the box's top end (CycleStation's boxes), likewise */  /* the game's logo (a wheel or marquee picture), only from another frontend's art beside the game */  /* a scan of the disc or cartridge, only from another frontend's art beside the game (covers_local_art) */
    ART_KIND_COUNT
};

/* The game's picture, from <root>/art or downloaded (NULL until it's there,
 * or when there is none). Call it each frame the picture is shown. */
PlatTexture *art_get(const Game *g, int kind);
/* A download for it is waiting or running. */
bool art_pending(const Game *g, int kind);
/* Settings > Library > Clear all local covers: the copies of scraped art, the downloaded screenshots and title screens,
 * and the player's own pictures (art_set_own) kept under <root>/art (not the bezels) are deleted and forgotten. Returns how many files went. */
int art_clear_local(void);
/* The game's pictures kept under <root>/art (not its bezel), deleted and forgotten: fetched again as they're next
 * shown. -1 while a picture is being fetched, else how many files went. */
int art_clear_game(const Game *g);
/* where the game's picture of that kind is kept: <root>/art/<kind's folder>/<id>.png */
void art_path(const Game *g, int kind, char *out, size_t size);
/* The game's own picture of that kind, a PNG of the player's (the in-game menu's Screenshot): kept under <root>/art as
 * a download would be, and shown from now on. */
bool art_set_own(const Game *g, int kind, const void *png, size_t len);
#if defined(STATION_ARCADE_SHELF)
/* Every game's pictures kept on the console in a zip laid out as media/ folders (out: its path). The number of
 * pictures in it, 0 for none (no zip), -1 when it couldn't be written. */
int art_export_zip(char *out, size_t size);
#endif

#endif
