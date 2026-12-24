/*
 * NaomiStation's game list: every Naomi, Naomi 2 and Atomiswave game Flycast runs, by its MAME set name (the zip's
 * name), with its title, maker, year, system and media (naomi_games.inc, made by tools/make-naomi-games.py).
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "../SwanStationPS5.h"
#if defined(STATION_NAOMI)
#include "../arcade.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static const struct
{
    const char *name, *parent, *title, *version, *maker;
    int year;
    const char *system, *media;
    int non_game;
    const char *rom_parent, *bios;
} GAMES[] = {
#include "naomi_games.inc"
};

/* The sets a game on an NFS share is copied with before it starts (src/main.c, nfs_copy_begin): its own, the parent set
 * whose ROMs it shares and its BIOS set, one a line. 0 for a GD-ROM game, which isn't copied: its zip is small and
 * its disc (MAME's chds folder) is read as it plays; -1 for a set not on the list. */
int arcade_sets_of(const char *name, char *out, size_t size)
{
    for (size_t i = 0; i < sizeof(GAMES) / sizeof(GAMES[0]); ++i)
        if (!strcasecmp(GAMES[i].name, name))
        {
            if (!strcmp(GAMES[i].media, "GD-ROM"))
                return 0;
            int n = snprintf(out, size, "%s\n", GAMES[i].name);
            if (GAMES[i].rom_parent[0] && n >= 0 && (size_t)n < size)
                n += snprintf(out + n, size - (size_t)n, "%s\n", GAMES[i].rom_parent);
            if (GAMES[i].bios[0] && n >= 0 && (size_t)n < size)
                n += snprintf(out + n, size - (size_t)n, "%s\n", GAMES[i].bios);
            return n;
        }
    return -1;
}

/* The games drawn mostly in 2D, sprites and tiles, by their main set: at 1440x1080 (2.25x) their sprites and tiles show
 * single-pixel gaps (Street Fighter Zero 3 Upper), so Settings' Automatic resolution gives them a whole 2x */
static const char *const GAMES_2D[] = {
    "ausfache", "azumanga", "capsnk", "cfield", "cleoftp", "cvs2", "cvsgd", "fotns", "ggisuka", "ggx", "ggx15",
    "ggxx", "ggxxac", "ggxxrl", "ggxxsla", "gwing2", "jingystm", "karous", "kofnw", "kofxi", "kov7sprt",
    "kurucham", "magicpop", "mbaa", "meltyb", "meltybld", "mslug6", "mvsc2", "ngbc", "puyoda", "puyofev",
    "qmegamis", "rhytngk", "rumblef", "rumblef2", "samsptk", "sfz3ugd", "shikgam2", "sl2007", "ss2005",
    "starseek", "suchie3", "takoron", "tetgiano", "tetkiwam", "trgheart", "usagiym",
};

bool arcade_game_2d(const char *set)
{
    const char *main_set = set;
    for (size_t i = 0; i < sizeof(GAMES) / sizeof(GAMES[0]); ++i)
        if (!strcasecmp(GAMES[i].name, set))
        {
            if (GAMES[i].parent[0])
                main_set = GAMES[i].parent;
            break;
        }
    for (size_t i = 0; i < sizeof(GAMES_2D) / sizeof(GAMES_2D[0]); ++i)
        if (!strcasecmp(GAMES_2D[i], main_set))
            return true;
    return false;
}

/* How many play at once on one cabinet, by the game's main set (its parent's for another): MAME's controls for each
 * game (naomi.cpp, dc_atomiswave.cpp), one cabinet's for the racing, flight, card and medal games, which link
 * cabinets for more; a game not here shows no "Players" pill */
static const struct
{
    const char *set;
    int players;
} PLAYERS[] = {
    {"18wheelr", 1}, {"alienfnt", 2}, {"alpilot", 1}, {"anmlbskt", 2}, {"anpanman2", 1}, {"asndynmt", 2},
    {"ausfache", 2}, {"azumanga", 2}, {"basschal", 1}, {"bdrdown", 2}, {"beachspi", 2}, {"blokpong", 2},
    {"capsnk", 2}, {"cfield", 2}, {"chocomk", 2}, {"claychal", 2}, {"cleoftp", 2}, {"clubk2k3", 1},
    {"clubkcyc", 1}, {"clubkprz", 1}, {"clubkpzb", 1}, {"confmiss", 2}, {"crackndj", 2}, {"crakndj2", 2},
    {"crzytaxi", 1}, {"csmash", 2}, {"cspike", 2}, {"cvs2", 2}, {"cvsgd", 2}, {"deathcox", 2},
    {"demofist", 2}, {"derbyoc", 1}, {"derbyoc2", 1}, {"dirtypig", 2}, {"doa2m", 2}, {"dolphin", 2},
    {"dragntr", 1}, {"dragntr2", 1}, {"dragntr3", 1}, {"dybb99", 2}, {"dybbnao", 2}, {"dygolf", 1},
    {"f355", 1}, {"f355twn2", 1}, {"fotns", 2}, {"ftspeed", 1}, {"ggisuka", 4}, {"ggram2", 2},
    {"ggx", 2}, {"ggx15", 2}, {"ggxx", 2}, {"ggxxac", 2}, {"ggxxrl", 2}, {"ggxxsla", 2},
    {"gram2000", 2}, {"gundmct", 2}, {"gundmxgd", 2}, {"gunsur2", 1}, {"gwing2", 2}, {"hmgeo", 2},
    {"hopper", 1}, {"ikaruga", 2}, {"illvelo", 2}, {"inidv3cy", 1}, {"initd", 1}, {"initdv2j", 1},
    {"initdv3e", 1}, {"inunoos", 1}, {"jambo", 1}, {"jingystm", 2}, {"karous", 2}, {"keyboard", 1},
    {"kingrt66", 1}, {"kofnw", 2}, {"kofxi", 2}, {"kov7sprt", 2}, {"kurucham", 2}, {"lupinsho", 2},
    {"luptype", 2}, {"mamonoro", 2}, {"manicpnc", 2}, {"marstv", 2}, {"maxspeed", 1}, {"mazan", 2},
    {"mbaa", 2}, {"meltyb", 2}, {"meltybld", 2}, {"moeru", 2}, {"mok", 2}, {"monkeyba", 1},
    {"mslug6", 2}, {"mushi2k3", 2}, {"mushi2k61", 2}, {"mushi2k62", 2}, {"mushik2e", 2}, {"mushik4e", 2},
    {"mushike", 2}, {"mvsc2", 2}, {"ngbc", 2}, {"ninjaslt", 2}, {"ntvmys", 1}, {"otrigger", 1},
    {"pjustic", 2}, {"pstone", 2}, {"pstone2", 2}, {"psyvar2", 2}, {"puyoda", 2}, {"puyofev", 2},
    {"qmegamis", 2}, {"quizqgd", 2}, {"radirgy", 2}, {"radirgyn", 2}, {"rangrmsn", 1}, {"rhytngk", 1},
    {"ringout", 4}, {"rumblef", 2}, {"rumblef2", 2}, {"salmankt", 2}, {"samba", 2}, {"samba2k", 2},
    {"samsptk", 2}, {"senko", 2}, {"senkosp", 2}, {"sfz3ugd", 2}, {"sgdrvsim", 1}, {"sgtetris", 2},
    {"shaktam", 2}, {"shaktamb", 2}, {"shaktmsp", 2}, {"shikgam2", 2}, {"shootopl", 2}, {"shootpl", 2},
    {"shootplm", 2}, {"shors2k2", 1}, {"sl2007", 2}, {"slasho", 2}, {"smlg99", 2}, {"soulsurf", 2},
    {"spawn", 2}, {"spkrbtl", 2}, {"sprtjam", 2}, {"sprtshot", 2}, {"ss2005", 1}, {"sstrkfgt", 1},
    {"starseek", 2}, {"suchie3", 1}, {"sushibar", 2}, {"takoron", 2}, {"tduno", 1}, {"tduno2", 1},
    {"tetkiwam", 2}, {"tokyobus", 1}, {"toukon4", 2}, {"toyfight", 2}, {"trgheart", 2}, {"trizeal", 2},
    {"undefeat", 2}, {"usagiym", 1}, {"vathlete", 2}, {"vf4", 2}, {"vf4cart", 2}, {"vf4evo", 2},
    {"vf4tuned", 2}, {"vfurlong", 1}, {"virnbao", 2}, {"vonot", 2}, {"vs2_2k", 2}, {"vstrik3", 2},
    {"vtenis2c", 2}, {"vtennis", 2}, {"waidrive", 2}, {"wccf116", 1}, {"wccf212e", 1}, {"wccf234j", 1},
    {"wccf310j", 1}, {"wccf322e", 1}, {"wccf341j", 1}, {"wccf400j", 1}, {"wldkicks", 2}, {"wldrider", 1},
    {"wrungpo", 1}, {"wsbbgd", 2}, {"wwfroyal", 2}, {"xtrmhnt2", 2}, {"xtrmhunt", 2}, {"zerogu2", 2},
    {"zombrvn", 2}, {"zunou", 1},
};

static int players_of_set(const char *set)
{
    for (size_t i = 0; set && i < sizeof(PLAYERS) / sizeof(PLAYERS[0]); ++i)
        if (!strcasecmp(PLAYERS[i].set, set))
            return PLAYERS[i].players;
    return 0;
}

bool arcade_game_info(const char *path, ArcadeGame *out)
{
    if (!path || !out)
        return false;
    /* the set: the file's name without its folder and extension (ikaruga.zip, ikaruga.7z) */
    const char *slash = strrchr(path, '/');
    const char *name = slash ? slash + 1 : path;
    const char *dot = strrchr(name, '.');
    const size_t n = dot ? (size_t)(dot - name) : strlen(name);
    for (size_t i = 0; i < sizeof(GAMES) / sizeof(GAMES[0]); ++i)
        if (strlen(GAMES[i].name) == n && !strncasecmp(GAMES[i].name, name, n))
        {
            memset(out, 0, sizeof(*out));
            str_copy(out->title, sizeof(out->title), GAMES[i].title);
            str_copy(out->set, sizeof(out->set), GAMES[i].parent[0] ? GAMES[i].parent : GAMES[i].name);
            str_copy(out->version, sizeof(out->version), GAMES[i].version);
            str_copy(out->maker, sizeof(out->maker), GAMES[i].maker);
            out->year = GAMES[i].year;
            out->rank = GAMES[i].parent[0] ? 1 : 0;
            str_copy(out->board, sizeof(out->board), GAMES[i].system);
            str_copy(out->media, sizeof(out->media), GAMES[i].media);
            out->non_game = GAMES[i].non_game != 0;
            out->players = players_of_set(GAMES[i].parent[0] ? GAMES[i].parent : GAMES[i].name);
            return true;
        }
    return false;
}
/* libretro-thumbnails' pictures of each set (tools/make-naomi-art.py) */
static const char *const NAOMI_ART_REPOS[] = {"Sega_-_Naomi", "Sega_-_Naomi_2", "Atomiswave"};
static const struct
{
    const char *set;
    int repo;
    const char *title, *snap;
} ART[] = {
#include "naomi_art.inc"
};

bool arcade_art_url(const char *set, bool snap, char *url, size_t size)
{
    if (!set || !url || size < 200)
        return false;
    for (size_t i = 0; i < sizeof(ART) / sizeof(ART[0]); ++i)
    {
        if (strcasecmp(ART[i].set, set))
            continue;
        const char *file = snap ? ART[i].snap : ART[i].title;
        if (!file[0])
            return false;
        size_t w = (size_t)snprintf(url, size, "https://raw.githubusercontent.com/libretro-thumbnails/%s/master/%s/",
                                    NAOMI_ART_REPOS[ART[i].repo], snap ? "Named_Snaps" : "Named_Titles");
        for (const unsigned char *p = (const unsigned char *)file; *p && w + 4 < size; ++p)
        {
            if (isalnum(*p) || strchr("-._~", *p))
                url[w++] = (char)*p;
            else
                w += (size_t)snprintf(url + w, size - w, "%%%02X", *p);
        }
        url[w] = '\0';
        return true;
    }
    /* a set libretro-thumbnails doesn't have (medal, prize and card games, Club Kart for Cycraft, Dragon Treasure...):
     * ArcadeDB's pictures of MAME's sets, by the set's name */
    for (size_t i = 0; i < sizeof(GAMES) / sizeof(GAMES[0]); ++i)
        if (!strcasecmp(GAMES[i].name, set))
        {
            snprintf(url, size, ARCADE_ART_ADB "%s#%s", GAMES[i].name, snap ? "ingame" : "title");
            return true;
        }
    return false;
}

#endif
