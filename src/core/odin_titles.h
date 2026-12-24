/*
 * OdinStation: the MAME sets it plays, by their zip's name (src/library.c lists these and no other file, so a whole
 * MAME folder can be the games folder), and the name each is shown under. The Gaelco 3D and C82 boards' sets, as Odin's game
 * list (third_party/odin/odin-games.json) names them; a board joins here when cores/odin/odin_libretro.cpp runs it.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_ODIN_TITLES_H
#define STATION_ODIN_TITLES_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <strings.h>

typedef struct
{
    const char *set;     /* the zip's name, MAME's */
    const char *title;   /* the game's name, the same for each of its sets: one game on the shelf */
    const char *group;   /* the game's parent set: its sets share it */
    const char *version; /* this set's, in the menu of versions as the game starts */
    int rank;            /* the order in that menu, 0 first: the USA's where there is one, else MAME's parent */
} OdinTitle;

/* The set a path names: its file name without the extension, when the extension is .zip or .7z; NULL otherwise */
static inline const OdinTitle *odin_title_of(const char *path)
{
    static const OdinTitle TITLES[] = {
        /* Gaelco 3D */
        {"radikalba", "Radikal Bikers", "radikalb", "USA (Atari license)", 0},
        {"radikalb", "Radikal Bikers", "radikalb", "World", 1},
        {"footbpow", "Football Power", "footbpow", "Version 4.6 (prototype)", 0},
        {"footbpow14", "Football Power", "footbpow", "Version 1.4", 1},
        {"footbpow12", "Football Power", "footbpow", "Version 1.2", 2},
        {"footbpow11", "Football Power", "footbpow", "Version 1.1", 3},
        {"speedup", "Speed Up", "speedup", "Version 2.20", 0},
        {"speedup21", "Speed Up", "speedup", "Version 2.10", 1},
        {"speedup20", "Speed Up", "speedup", "Version 2.00, 18 February", 2},
        {"speedup20a", "Speed Up", "speedup", "Version 2.00, 17 February", 3},
        {"speedup12", "Speed Up", "speedup", "Version 1.20", 4},
        {"speedup10", "Speed Up", "speedup", "Version 1.00", 5},
        {"surfplnt", "Surf Planet", "surfplnt", "Version 4.1", 0},
        {"surfplnt40", "Surf Planet", "surfplnt", "Version 4.0", 1},
        {"surfplnt31", "Surf Planet", "surfplnt", "Version 3.1", 2},
        {"surfplnt30", "Surf Planet", "surfplnt", "Version 3.0", 3},
        {"surfplnt20", "Surf Planet", "surfplnt", "Version 2.0", 4},
        {"surfplnt12", "Surf Planet", "surfplnt", "Version 1.2", 5},
        {"surfplnt10", "Surf Planet", "surfplnt", "Version 1.0", 6},
        /* Gaelco C82 */
        {"rollext", "Rolling Extreme", "rollext", "", 0},
        /* Gaelco PowerVR (Neon 250) */
        {"atvtrack", "ATV Track", "atvtrack", "Set 1", 0},
        {"atvtracka", "ATV Track", "atvtrack", "Set 2", 1},
        {"gfootbal", "Gaelco Football", "gfootbal", "", 0},
        {"smashdrv", "Smashing Drive", "smashdrv", "USA (New York)", 0},
        {"smashdrvb", "Smashing Drive", "smashdrv", "UK", 1},
        {"smashdrvs", "Smashing Drive", "smashdrv", "Spain, Portugal", 2},
        /* SEGA Hikaru (the shared sets hikaru and mie aren't games) */
        {"airtrix", "Air Trix", "airtrix", "Revision A", 0},
        {"airtrixo", "Air Trix", "airtrix", "Original", 1},
        {"braveff", "Brave Firefighters", "braveff", "", 0},
        {"pharrier", "Planet Harriers", "pharrier", "", 0},
        {"swracer", "Star Wars Racer Arcade", "swracer", "", 0},
        {"sgnascar", "NASCAR Arcade", "sgnascar", "Revision A", 0},
        {"sgnascaro", "NASCAR Arcade", "sgnascar", "Original", 1},
        {"von4", "Cyber Troopers Virtual-On Force", "von4", "", 0},
    };
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    const char *dot = strrchr(base, '.');
    if (!dot || (strcasecmp(dot, ".zip") != 0 && strcasecmp(dot, ".7z") != 0))
        return NULL;
    const size_t len = (size_t)(dot - base);
    for (size_t i = 0; i < sizeof(TITLES) / sizeof(TITLES[0]); ++i)
        if (strlen(TITLES[i].set) == len && strncasecmp(base, TITLES[i].set, len) == 0)
            return &TITLES[i];
    return NULL;
}

/* What a game's cabinet was: its board, maker, year, controls (English, as the shelf's tags say them) and players */
typedef struct
{
    const char *group, *board, *maker;
    int year;
    const char *controls;
    int players; /* how many play at once on one cabinet */
} OdinGameInfo;

static inline const OdinGameInfo *odin_game_info(const char *group)
{
    static const OdinGameInfo INFO[] = {
        {"radikalb", "Gaelco 3D", "Gaelco", 1998, "Motorbike handlebars", 1},
        {"footbpow", "Gaelco 3D", "Gaelco", 1999, "Trackballs", 2},
        {"speedup", "Gaelco 3D", "Gaelco", 1996, "Wheel and pedals", 1},
        {"surfplnt", "Gaelco 3D", "Gaelco", 1997, "Surfboard", 1},
        {"rollext", "Gaelco TMS320C82", "Gaelco", 1999, "Skates platform", 1},
        {"atvtrack", "Gaelco PowerVR", "Gaelco", 2002, "Quad bike handlebars", 1},
        {"gfootbal", "Gaelco PowerVR", "Gaelco", 2002, "A ball to kick", 1},
        {"smashdrv", "Gaelco PowerVR", "Gaelco", 2000, "Wheel and pedals", 1},
        {"airtrix", "Hikaru", "Sega", 2000, "Skateboard", 1},
        {"braveff", "Hikaru", "Sega", 1999, "Fire hose", 2},
        {"pharrier", "Hikaru", "Sega", 2000, "Flight stick", 1},
        {"swracer", "Hikaru", "Sega", 2000, "Pod controls", 1},
        {"sgnascar", "Hikaru", "Sega", 2000, "Wheel and pedals", 1},
        {"von4", "Hikaru", "Sega", 2001, "Twin sticks", 2},
    };
    for (size_t i = 0; group && i < sizeof(INFO) / sizeof(INFO[0]); ++i)
        if (!strcmp(INFO[i].group, group))
            return &INFO[i];
    return NULL;
}

static inline bool odin_title_known(const char *path)
{
    return odin_title_of(path) != NULL;
}

#endif
