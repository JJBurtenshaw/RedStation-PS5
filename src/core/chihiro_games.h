/*
 * ChihiroStation's game list (chihiro_games.c): what's known of each of MAME's Chihiro sets.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_CHIHIRO_GAMES_H
#define STATION_CHIHIRO_GAMES_H

typedef struct
{
    const char *name, *parent, *title, *version, *maker;
    int year;
    const char *media; /* "GD-ROM", "CD / DVD-ROM" */
    int non_game;      /* a firmware, update or region disc */
    const char *disc;  /* its CHD's name, in a folder of the set's name (hotd3/gdx-0001.chd) */
    int number;        /* GDX-nnnn, 0 another kind of disc */
    const char *controls;
    int media_board;   /* 1 or 3, 0 unknown */
    int card;          /* its cabinet has a card reader */
    int xbased;        /* xbased knows it (native/arcade/profiles.c) */
} ChihiroGame;

/* The game a path (or a set's name) is, NULL a set not on the list */
const ChihiroGame *chihiro_game(const char *path);

#endif
