/*
 * StereoStation: the 3D games it plays, by their file names (src/library.c lists these and no other games). Every 3D game
 * released for the SegaScope 3-D Glasses, the Famicom 3D System, the American NES's red and blue glasses and Orb-3D's
 * Pulfrich glasses, and the arcade's stereoscopic games. A name is matched with its letters and
 * digits only, lower case ("Out Run 3-D (USA).sms" as "outrun3dusasms"), so No-Intro's, TOSEC's and other spellings all
 * match.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_STEREO_TITLES_H
#define STATION_STEREO_TITLES_H

#include <ctype.h>
#include <stdbool.h>
#include <string.h>

static inline bool stereo_title_known(const char *path)
{
    static const char *const TITLES[] = {
        /* Master System: the SegaScope 3-D Glasses */
        "bladeeagle", "mazehunter", "missiledefense", "outrun3d", "poseidonwars", "spaceharrier3d", "zaxxon3d",
        "lineoffire",
        /* Famicom: the Famicom 3D System */
        "attackanimal", "cosmicepsilon", "falsion", "highwaystar", "tobidase", "hotrally", "ankokunomaou",
        /* NES: red and blue glasses; Orb-3D's Pulfrich glasses */
        "worldrunner", "radracer", "orb3d",
        /* the arcade's, by MAME's names for their zips */
        "subroc3d", "tceptor2", "contcirc", "wyvernf0",
    };
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    char flat[256];
    size_t n = 0;
    for (const char *p = base; *p && n + 1 < sizeof(flat); ++p)
        if (isalnum((unsigned char)*p))
            flat[n++] = (char)tolower((unsigned char)*p);
    flat[n] = '\0';
    if (strstr(flat, "radracerii") || strstr(flat, "radracer2"))
        return false; /* (no 3D) */
    if (!strncmp(flat, "jj", 2) && (base[2] == ' ' || base[2] == '_' || base[2] == '(' || base[2] == '.'))
        return true; /* JJ: Tobidase Daisakusen Part II */
    for (size_t i = 0; i < sizeof(TITLES) / sizeof(TITLES[0]); ++i)
        if (strstr(flat, TITLES[i]))
            return true;
    return false;
}

/* What the details panel says about a game (src/ui/coverflow.c): its maker and year, the system it came out on, its 3D,
 * and a line or two about it. Found by the same flattened name; the first entry that matches wins (so JJ before
 * Tobidase Daisakusen, whose name it carries). */
typedef struct
{
    const char *key;       /* in the flattened name (above) */
    const char *developer; /* (its publisher too when another company published it) */
    int year;
    const char *platform;
    const char *tech;
    const char *about;
    const char *name; /* an arcade game's name (its zip's is a short code); NULL: the file's name is the name */
} StereoTitleInfo;

static inline const StereoTitleInfo *stereo_title_info(const char *path)
{
#define SEGASCOPE "SegaScope 3-D Glasses"
#define FAMICOM_3D "Famicom 3D System"
#define ANAGLYPH "Red and blue glasses"
    static const StereoTitleInfo INFO[] = {
        {"bladeeagle", "Sega", 1988, "Master System", SEGASCOPE,
         "A vertically scrolling shooter: fly a starfighter through nine stages, switching between three heights to hit "
         "what's above and below you.", NULL},
        {"mazehunter", "Sega", 1987, "Master System", SEGASCOPE,
         "An overhead maze action game: fight the monsters through layered mazes to find each floor's way out.", NULL},
        {"missiledefense", "Sega", 1987, "Master System", SEGASCOPE,
         "A light gun game: shoot down nuclear missiles with the Light Phaser as they launch, cross the sky and fall.", NULL},
        {"outrun3d", "Sega", 1989, "Master System", SEGASCOPE,
         "Out Run rebuilt for 3D: race a convertible against the clock over branching roads, with three difficulty "
         "settings that change the routes and the weather.", NULL},
        {"poseidonwars", "Sega", 1989, "Master System", SEGASCOPE,
         "A naval rail shooter based on the arcade's SubRoc-3D: sink enemy ships and planes, and rise from cadet to "
         "admiral.", NULL},
        {"spaceharrier3d", "Sega", 1988, "Master System", SEGASCOPE,
         "A new Space Harrier, made for the glasses: fly into a fantasy world, shooting the dragons and robots that "
         "rush at you from the horizon.", NULL},
        {"zaxxon3d", "Sega", 1987, "Master System", SEGASCOPE,
         "Zaxxon seen from behind your ship: fly through enemy fortresses and space battles, shooting what's ahead.", NULL},
        {"lineoffire", "Sanritsu Denki (Sega)", 1991, "Master System", SEGASCOPE,
         "An overhead shooter based on the arcade light gun game. Its 3D mode is hidden (buttons 1 and 2 held as the "
         "console starts): StereoStation turns it on for you.", NULL},
        {"attackanimal", "Pony Canyon", 1987, "Famicom", FAMICOM_3D,
         "A Space Harrier-style shooter: fly into the screen through school-themed stages, shooting waves of enemies.", NULL},
        {"cosmicepsilon", "Asmik", 1989, "Famicom", FAMICOM_3D,
         "A space shooter seen from behind your fighter: fly into the screen through waves of enemies and bosses.", NULL},
        {"falsion", "Konami", 1987, "Famicom Disk System", FAMICOM_3D,
         "Konami's space shooter seen from behind your fighter: fly into the screen through waves of enemies and "
         "bosses.", NULL},
        {"hotrally", "Nintendo", 1988, "Famicom Disk System", FAMICOM_3D,
         "Famicom Grand Prix II: a rally race with Mario and friends at the wheel, over off-road courses with jumps.", NULL},
        {"highwaystar", "Square", 1987, "Famicom", FAMICOM_3D,
         "Square's racing game (Rad Racer outside Japan): drive a sports car across the country against the clock.", NULL},
        {"ankokunomaou", "Jaleco", 1988, "Famicom Disk System", FAMICOM_3D,
         "Fuuun Shourin Ken's sequel: a kung fu adventure against the Dark Demon King.", NULL},
        {"jj", "Square", 1987, "Famicom", FAMICOM_3D,
         "Tobidase Daisakusen's sequel, on a cartridge: run and jump into the screen through new worlds, shooting the "
         "monsters.", NULL},
        {"tobidase", "Square", 1987, "Famicom Disk System", FAMICOM_3D,
         "Square's into-the-screen platformer (3-D WorldRunner outside Japan): run across alien worlds, jumping gaps "
         "and shooting the serpents.", NULL},
        {"worldrunner", "Square (Acclaim)", 1987, "NES", ANAGLYPH,
         "Tobidase Daisakusen in America: run into the screen across alien worlds, jumping gaps and shooting the "
         "serpents. Its 3D mode is turned on for you.", NULL},
        {"radracer", "Square (Nintendo)", 1987, "NES", ANAGLYPH,
         "Square's racing game: drive a sports car across America against the clock. Its 3D mode is turned on for you "
         "in each race.", NULL},
        {"orb3d", "Software Toolworks", 1990, "NES", "Pulfrich glasses",
         "A space game like Pong with puzzles: bounce your ship between paddles and fly it into fuel bays, to stop a "
         "growing black hole.", NULL},
        {"subroc3d", "Sega", 1982, "Arcade", "Shutter viewer (cabinet)",
         "A submarine shooter, the first video game in stereoscopic 3D: torpedo the ships and planes in sight of your "
         "periscope.",
         "SubRoc-3D"},
        {"tceptor2", "Namco", 1986, "Arcade", "LCD shutter goggles",
         "Thunder Ceptor's 3D sequel: fly low over the land and on into space, shooting the waves of enemies.",
         "3-D Thunder Ceptor II"},
        {"contcirc", "Taito", 1987, "Arcade", "LCD shutter glasses",
         "A Formula One racer: overtake enough cars before each checkpoint to stay in the race, around the season's "
         "tracks.",
         "Continental Circus"},
        {"wyvernf0", "Taito", 1985, "Arcade", "Two monitors and a mirror",
         "A vertically scrolling shooter. Its cabinet mixed two monitors in a half-silvered mirror: the ground below, "
         "your jet and the air's enemies floating over it.",
         "Wyvern F-0"},
    };
#undef SEGASCOPE
#undef FAMICOM_3D
#undef ANAGLYPH
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    char flat[256];
    size_t n = 0;
    for (const char *p = base; *p && n + 1 < sizeof(flat); ++p)
        if (isalnum((unsigned char)*p))
            flat[n++] = (char)tolower((unsigned char)*p);
    flat[n] = '\0';
    for (size_t i = 0; i < sizeof(INFO) / sizeof(INFO[0]); ++i)
    {
        if (!strcmp(INFO[i].key, "jj"))
        {
            /* JJ: its name starts with it (as stereo_title_known finds it), or it's Tobidase Daisakusen Part II */
            if ((!strncmp(flat, "jj", 2) && (base[2] == ' ' || base[2] == '_' || base[2] == '(' || base[2] == '.' ||
                                             base[2] == '-' || base[2] == ':')) ||
                (strstr(flat, "tobidase") && (strstr(flat, "partii") || strstr(flat, "part2"))))
                return &INFO[i];
            continue;
        }
        if (strstr(flat, INFO[i].key))
            return &INFO[i];
    }
    return NULL;
}

/* An arcade game's ROM sets (MAME's zip names): one game on the shelf (its best set beside it there: the
 * World's, else the USA's, else the latest revision), and the others offered as it starts. */
typedef struct
{
    const char *set;   /* the zip's name, without .zip */
    const char *key;   /* its game's (StereoTitleInfo's key) */
    const char *label; /* in the menu that offers them */
    int rank;          /* 0 first: the one the shelf shows and the menu starts on */
} StereoArcadeSet;

static inline const StereoArcadeSet *stereo_arcade_set(const char *path)
{
    static const StereoArcadeSet SETS[] = {
        {"subroc3d", "subroc3d", "World", 0},
        {"tceptor2", "tceptor2", "World", 0},
        {"contcirc", "contcirc", "World", 0},
        {"contcircu", "contcirc", "USA", 1},
        {"contcircua", "contcirc", "USA (alternate)", 2},
        {"contcircj", "contcirc", "Japan", 3},
        {"wyvernf0", "wyvernf0", "Rev 1", 0},
        {"wyvernf0a", "wyvernf0", "First release", 1},
    };
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    const char *dot = strrchr(base, '.');
    if (!dot || (strcmp(dot, ".zip") && strcmp(dot, ".ZIP")))
        return NULL;
    const size_t len = (size_t)(dot - base);
    for (size_t i = 0; i < sizeof(SETS) / sizeof(SETS[0]); ++i)
        if (strlen(SETS[i].set) == len)
        {
            size_t k = 0;
            while (k < len && tolower((unsigned char)base[k]) == SETS[i].set[k])
                ++k;
            if (k == len)
                return &SETS[i];
        }
    return NULL;
}

#endif
