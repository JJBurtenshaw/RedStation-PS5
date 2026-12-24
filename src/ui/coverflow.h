/*
 * SwanStationPS5 - the game shelf (home screen).
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef SwanStationPS5_COVERFLOW_H
#define SwanStationPS5_COVERFLOW_H

#include "../library.h"

enum ShelfCategory
{
    CAT_ALL,
    CAT_RECENT,
    CAT_FAVORITES,
    CAT_MULTI_DISC,
    CAT_USA,
    CAT_EUROPE,
    CAT_JAPAN,
    CAT_MULTIPLAYER, /* 2 players or more (DuckStation's database) */
    CAT_SUPERGRAFX,  /* TurboStation: the SuperGrafx's games (.sgx); none elsewhere, so not shown */
    CAT_CART,        /* MegaStation: Mega Drive cartridges, Sega CD discs, 32X cartridges, Sega CD 32X discs (library_media) */
    CAT_DISC,
    CAT_32X,
    CAT_32X_DISC,
    CAT_MODEL1, /* Supermodel's shelf: the arcade boards, each with its steppings and variants (Game.board) */
    CAT_MODEL2,
    CAT_MODEL3,
    CAT_SYSTEM32,
    CAT_PRO1000,
    CAT_SEGA,        /* StereoStation: the Master System's games (Gearsystem), and the NES's, Famicom's and Disk System's */
    CAT_NINTENDO,
    CAT_ARCADE, /* StereoStation's arcade games */
    CAT_NAOMI,  /* NaomiStation: its systems (Game.board) */
    CAT_NAOMI2,
    CAT_ATOMISWAVE,
    CAT_COUNT
};

enum SortMode
{
    SORT_TITLE,
    SORT_RECENT,
    SORT_MOST_PLAYED,
    SORT_REGION,
    SORT_COUNT
};

/* The shelf's backdrop (also behind settings): a gradient tinted with the
 * selected game's cover colour. */
void shelf_backdrop(void);
/* Region name from a serial's prefix ("USA", "Europe", "Japan"), translated. */
const char *shelf_region_name(const Game *g);
/* The name shown for a game: DuckStation's when its database knows the disc, else the file or folder name. */
const char *shelf_game_title(const Game *g);
/* The game the shelf's cursor is on, or NULL */
const Game *shelf_current_game(void);
/* "Folder: '/data'", the storage a game is loaded from; "" when unknown. */
void shelf_folder_tag(const Game *g, char *out, size_t size);
#if defined(STATION_ARCADE_SHELF)
void shelf_controls_tag(const Game *g, char *out, size_t size); /* "Joystick, 3 buttons", "Light gun"... */
void shelf_draw_launch_backdrop(void);     /* the launched game's title screen, zoomed, on black */
void shelf_draw_loading(float progress); /* a game loading: its picture and the loading screen (progress < 0: unknown) */
/* the arcade apps' loading screen (LindberghStation's) over what is drawn: heading over the game's name, a bar, a line
 * with a spinner (progress < 0: unknown), a warning and a hint (each NULL for none), faded by alpha */
void shelf_draw_loading_screen(const char *heading, float progress, const char *line, const char *warning,
                               const char *hint, float alpha, bool moving); /* moving false: no spinner (a last frame) */
#endif
const char *shelf_sort_name(int sort);

#endif
