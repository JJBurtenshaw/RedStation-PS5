/*
 * The arcade shelf (STATION_ARCADE_SHELF): Supermodel's shelf and NaomiStation. A game is a ROM set; what is known of it comes
 * from a game list, by its file's name: the host's inside another app (embed_game_info, STATION_EMBEDDED), else the
 * app's own (NaomiStation: src/core/naomi_games.c). The sets of one game (its releases and revisions) share `set`: one
 * game on the shelf, its sets offered as it starts.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_ARCADE_H
#define STATION_ARCADE_H

#include <stdbool.h>

typedef struct
{
    char title[96];    /* the game's name, without its version */
    char set[96];      /* the same for each of the game's sets */
    char version[96];  /* this set's ("Japan, Revision A"), "" for none */
    char maker[48];
    int year;          /* 0 unknown */
    int rank;          /* the order of the game's sets: 0 its main (parent) set */
    char board[32];    /* its arcade board or system ("Model 3 Step 2.1", "Naomi 2", "Atomiswave") */
    char media[16];    /* what the game came on ("Cartridge", "GD-ROM"), "" when the board says it */
    char about[240];   /* a line about the game, for Details ("" for none) */
    char controls[48]; /* its cabinet's controls, English, a %d the number of buttons ("Joystick, %d buttons") */
    int buttons;
    int players;       /* how many play at once on one cabinet; 0 unknown (no "Players" pill on the shelf) */
    bool non_game;     /* not a game to play: a firmware or setup disc, a satellite unit (Settings > Library > Hide non-games) */
} ArcadeGame;

/* What the game list knows of the game at path (or of a file name); false when it isn't a game it knows. */
bool arcade_game_info(const char *path, ArcadeGame *out);

#if defined(STATION_ARCADE_ART)
/* Where a set's title screen (snap false) or gameplay picture (snap true) is downloaded from; false for a set not on
 * the list. NaomiStation: libretro-thumbnails' file, made a URL, or else ArcadeDB's by the set's name
 * (src/core/naomi_games.c, naomi_art.inc). ChihiroStation: ArcadeDB's (src/core/chihiro_games.c). */
bool arcade_art_url(const char *set, bool snap, char *url, size_t size);
/* ArcadeDB's scraper service, for a set's pictures (adb.arcadeitalia.net/service_scraper.php); after # the picture */
#define ARCADE_ART_ADB "https://adb.arcadeitalia.net/service_scraper.php?ajax=query_mame&game_name="
/* the address arcade_art_url gave made a picture's: ArcadeDB's service asked for its picture's (blocking: a worker
 * thread's, src/art.c); false when it has none */
bool arcade_art_resolve(char *url, size_t size);
/* true when the picture at `path` is nearly one colour, or mostly a mid grey: ArcadeDB's "title screen" of a game MAME
 * doesn't run (a black frame, the BIOS's "naomi multi system." screen or its NAOMI logo), not the game's (src/art.c) */
bool arcade_art_plain(const char *path);
/* a game drawn mostly in 2D (sprites and tiles), by its set or its parent's: Flycast's Automatic resolution gives it 2x */
bool arcade_game_2d(const char *set);
/* A set's picture from an art pack on the console or a drive (MAME's layout, as progettoSNAPS's packs: titles/<set>.png
 * and snap/<set>.png), not nearly plain: its path in `out`. Looked for in <data folder>/artwork, and on each drive in
 * <drive>/<the app's folder>/artwork and <drive>/artwork (src/art.c). */
bool arcade_art_pack(const char *set, bool snap, char *out, size_t size);
#endif

#endif
