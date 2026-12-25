/*
 * SwanStationPS5 - the game shelf (home screen).
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Covers stand on a shelf: the selected one faces you, its neighbours turn
 * away towards the edges. Categories (L1/R1) filter it, OPTIONS sorts it, and
 * the background takes the colour of the selected cover. Everything here is
 * drawn with blits and fills, the software renderer's fast paths.
 */
#include "coverflow.h"

#include "../app.h"
#include "../art.h"
#include "../config.h"
#include "../core/host.h"
#include "../cheats.h" /* cheats_best_in_index: the player-count lists */
#include "../covers.h"
#if defined(STATION_ARCADE_SHELF)
#include "../arcade.h" /* the game list: the games' controls */
#endif
#include "../net.h"
#include "../gamedb.h"
#include "../saturn_db.h"
#include "../play.h"
#include "../profiles.h"
#include "../i18n.h"
#include "../platform/platform.h"
#include "../ra/achievements.h"
#include "../stats.h"
#include "../tips.h"
#include "../update.h"
#include "case3d.h"
#if defined(STATION_STEREO)
#include "../core/stereo_titles.h"
#endif
#include "draw.h"
#include "icons.h"
#include "sfx.h"
#include "text.h"
#include "theme.h"

#include "stb_image.h"

#include <SDL2/SDL.h>
#include <dirent.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#define CENTER_X 960.0f
#define CENTER_Y 430.0f
#if defined(STATION_ARCADE_SHELF)
#define STATION_SUPERMODEL_SHELF 1
#else
#define STATION_SUPERMODEL_SHELF 0
#endif
#if defined(STATION_ARCADE_SHELF)
#define FLOW_SHIFT 175.0f
#define TITLE_SHIFT -40.0f /* the name, tags and pictures one group, centred on the screen: the name 109 px over the pictures */
#define POSTER_DROP 55.0f   /* (the pictures' middle this far under the screen's) */
#define ZOOM_TIME 0.6f    /* a game starting: everything but its picture fades out as the picture comes forward */
#define ZOOM_GROW 0.08f
#else
#define FLOW_SHIFT 100.0f /* the cover row of the default layout sits lower, centred with its title and tags */
#define TITLE_SHIFT 0.0f
#define POSTER_DROP 0.0f
#endif
#define COVER_H 500.0f
/* YmirStation: the shelf's cases are as wide as each other, a tall one (a North American Saturn game's) about 1.75 times
 * as high as a CD jewel case. A tall case (case3d_max_stretch) stands TALL_CASE_H * COVER_H high, the shelf's table
 * CASE_DROP lower and the title and tags CASE_LIFT higher to make room for it; a square case is that much smaller
 * (except when every case is square: then they keep COVER_H, as SwanStationPS5's). */
#define TALL_CASE_H 1.25f
#define PCE_CASE_H 1.2f /* STATION_JEWEL_ONLY (TurboStation): every case square, this much over COVER_H */
#if defined(STATION_JEWEL_ONLY)
#define STATION_SQUARE_CASES 1
#else
#define STATION_SQUARE_CASES 0
#endif
#define CASE_DROP 90.0f
#if defined(STATION_BOXES)
#define STATION_BOX_CASES 1 /* CycleStation's boxes stand in the row's middle: no drop, no lift */
#else
#define STATION_BOX_CASES 0
#endif
#define CASE_LIFT 62.0f
#define SIDE_GAP 400.0f  /* centre to the first neighbour */
#define STACK_GAP 120.0f /* between further neighbours */
#define SIDE_SCALE 0.74f
#if defined(STATION_ARCADE_SHELF)
#define CASE_SIDE_GAP 580.0f  /* Supermodel's posters: well clear of the selected one */
#elif defined(STATION_STEREO)
#define CASE_SIDE_GAP 470.0f  /* StereoStation's: its first neighbours clear of the selected case's sides */
#elif defined(STATION_MD) || defined(SwanStationPS5_CORE_YMIR)
#define CASE_SIDE_GAP 440.0f  /* MegaStation's snap cases and YmirStation's Saturn cases: the first neighbours closer in */
#elif defined(STATION_VB)
#define CASE_SIDE_GAP 480.0f  /* RedStation's boxes, narrower than CycleStation's: closer in, as near the selected one */
#else
#define CASE_SIDE_GAP 520.0f  /* the same, with 3D cases: apart enough to see the side of the first neighbour */
#endif
#if defined(STATION_ARCADE_SHELF)
#define CASE_STACK_GAP 135.0f /* (spread out to the screen's edges) */
#elif defined(STATION_VB)
#define CASE_STACK_GAP 110.0f
#elif defined(STATION_STEREO)
#define CASE_STACK_GAP 150.0f /* (spread out to the screen's edges) */
#else
#define CASE_STACK_GAP 125.0f
#endif
/* STATION_BOXES: a box's height on the shelf over COVER_H (its middle in the row's): a North American Super Nintendo
 * box's for CycleStation; RedStation's near-square Virtual Boy boxes, narrower, larger */
#if defined(STATION_VB)
#define BOX_SHELF_H 1.06f
#else
#define BOX_SHELF_H 0.86f
#endif
#define BUZZ_TIME 0.09f /* a press at the end of the shelf (or with a single game) buzzes the controller this long */
#define NUDGE_SPEED 4.2f /* the knock a left or right press gives the case, radians per second (a spring brings it back) */
#define SIDE_YAW 0.45f   /* the jewel cases beside the selected one turn towards it (radians) */
#define SIDE_SQUEEZE 1.0f /* the covers beside the selected one keep their width */
#define LAUNCH_TIME 0.5f /* the fade to black */
#define POSTER_TIME 1.0f /* Supermodel's shelf: a poster's fade to its cabinet, before the fade to black */
#define QUIT_HOLD 2.0f   /* seconds O is held on the shelf to close the app */
#define DISC_TIME 0.95f  /* before it, with the disc animation: the disc slides out and spins up */
#define CASE_SPIN_START 0.8f /* with the 3D cases: when the CD starts to spin (the sound of the disc starts then) */
#define CASE_DISC_TIME 2.4f /* the same with the 3D cases: the lid opens and the CD spins up on its tray */
#define LAUNCH_STICK 0.1f /* with the 3D cases: how far the right stick turns the case while the CD spins (1 = all the way) */
static bool shelf_cases(void);
/* Details: the game has a box back to turn the case round to (Triangle) */
static bool has_back(const Game *g)
{
#if defined(STATION_ARCADE_SHELF)
    (void)g;
    return false; /* (the shelf's title screens have no back) */
#else
    return g && shelf_cases() && app.global.art_backs && art_get(g, ART_BACK) != NULL;
#endif
}

static float disc_time(void)
{
    return shelf_cases() ? CASE_DISC_TIME : DISC_TIME;
}

#if defined(STATION_STUB)
/* StubStation: its test games for the other apps' cartridge cases, told by their names (tools/make-stub-test-games.py):
 * 1 MegaStation's snap case with a Mega Drive cartridge, 2 with a 32X one, 3 CycleStation's cardboard box with a Super
 * Nintendo cartridge, 4 a Super Famicom box; 0 a case as the cover makes it */
static int stub_case_kind(const Game *g)
{
    if (!g)
        return 0;
    if (strstr(g->title, "Snap Case Test"))
        return strstr(g->title, "32X") ? 2 : 1;
    if (strstr(g->title, "Cardboard Box Test"))
        return strstr(g->title, "Japan") ? 4 : 3;
    return 0;
}
#endif

#if defined(STATION_STEREO)
/* StereoStation: each game's case, by its file: 1 a Master System cartridge's snap case (as the Mega Drive's: the same
 * size), 2 an NES game's cardboard box, 3 a Famicom game's (a Japanese one), 4 a Famicom Disk System game's case. A zip
 * by the folder it's in (an "nes", "famicom" or "fds" one), else as a Master System game */
static int stereo_case_kind(const Game *g)
{
    if (!g)
        return 1;
    {
        /* 5: an arcade game: a poster, not a case (draw_poster) */
        const StereoTitleInfo *info = stereo_title_info(g->path);
        if (info && !strcmp(info->platform, "Arcade"))
            return 5;
    }
    const char *ext = path_ext(g->path);
    if (!str_icmp(ext, "fds"))
        return 4;
    bool nes = !str_icmp(ext, "nes") || !str_icmp(ext, "unf") || !str_icmp(ext, "unif");
    if (!str_icmp(ext, "zip"))
    {
        char lower[SwanStationPS5_PATH_MAX];
        size_t n = 0;
        for (const char *p = g->path; *p && n + 1 < sizeof(lower); ++p)
            lower[n++] = (char)tolower((unsigned char)*p);
        lower[n] = '\0';
        if (strstr(lower, "/fds/") || strstr(lower, "disk system"))
            return 4;
        nes = strstr(lower, "/nes/") || strstr(lower, "famicom");
    }
    if (!nes)
        return 1;
    if (library_game_region(g) == 3)
        return 3;
    /* a name with no region in brackets, "..._Japan_...": Japan too */
    char lower[SwanStationPS5_PATH_MAX];
    size_t n = 0;
    for (const char *p = g->path; *p && n + 1 < sizeof(lower); ++p)
        lower[n++] = (char)tolower((unsigned char)*p);
    lower[n] = '\0';
    const char *base = strrchr(lower, '/');
    return library_game_region(g) == 0 && strstr(base ? base : lower, "japan") ? 3 : 2;
}
#endif

/* Details: a Serial row, unless the system has no serials (STATION_NAME_REGIONS) and the game's name carried none */
static bool shows_serial(const Game *g)
{
#if defined(STATION_NAME_REGIONS)
    return g->serial[0] != '\0';
#else
    (void)g;
    return true;
#endif
}

/* Station: whether the game starting comes on a cartridge (or a HuCard) rather than a disc: its own animation settings */
static bool launch_is_cart(int game)
{
#if defined(STATION_SNES) || defined(STATION_VB) || defined(STATION_STEREO)
    (void)game;
    return true;
#elif defined(STATION_PCE)
    return game >= 0 && library_media(&app.library.games[game]) != 1;
#elif defined(STATION_MD)
    return game >= 0 && (library_media(&app.library.games[game]) == LIBRARY_MD_CART ||
                         library_media(&app.library.games[game]) == LIBRARY_MD_32X);
#elif defined(STATION_STUB)
    return game >= 0 && stub_case_kind(&app.library.games[game]) != 0;
#else
    (void)game;
    return false;
#endif
}

static bool launch_animated(int game)
{
#if defined(STATION_ARCADE_SHELF)
    (void)game;
    return true; /* the poster gives way to its cabinet (draw_poster) */
#endif
    return launch_is_cart(game) ? app.global.cart_animation : app.global.disc_animation;
}

static bool launch_in_case(int game)
{
#if SwanStationPS5_STATION /* the Station apps: a disc or cartridge always comes out (the animation, or none) */
    (void)game;
    return false;
#else
    return launch_is_cart(game) ? app.global.cart_in_case : app.global.disc_in_tray;
#endif
}

static int selected_game(void);

static float launch_total(void)
{
#if defined(STATION_ARCADE_SHELF)
    return ZOOM_TIME;
#endif
    return launch_animated(selected_game()) ? disc_time() + LAUNCH_TIME : LAUNCH_TIME;
}

static struct
{
    int *view; /* library indices on the shelf, in order */
    int view_count, view_capacity;
    int cursor; /* position in view */
    float pos;  /* animated position */
    float tilt;  /* the selected case's turn, from the right stick (radians) */
    float round; /* Box backs: how far the selected case has turned round to its back (0..1), R3 held */
    float pitch; /* and its tilt up or down */
    float buzz_t;     /* seconds left of the little vibration of a press that can't move the cursor */
    bool buzz_locked; /* it buzzed already: not again until the direction is let go (holding it auto-repeats) */
    float nudge, nudge_v; /* a knock to the left or right, as if the right stick had been flicked: on a spring */
    bool details;
    float details_t, launch_t, quit_hold;
    bool flipped; /* the selected case turned round to its box back (L3, on the shelf or in Details) */
    float flip_dir; /* which way it turns round: -1 or 1, the way the right stick had it turned when it started */
    bool case_open;    /* Details: Triangle opened the selected case (its disc or cartridge in it) */
    float case_open_t; /* its lid's swing, 0..1 */
    bool starting; /* the launch is over: this frame shows "Loading", the next one loads */
    float chip_x, chip_w; /* animated category highlight (from the start of the row of chips) */
    float chips_scroll;   /* how far the row of chips has slid to the left to keep the chosen one in view */
    float tint[3];        /* animated background colour */
    float title_fade;     /* text fades in after a move */
    int last_cursor_game;
    /* "Continue or start over" when a game has a quick-resume save */
    bool dialog, resume;
    int dialog_choice;
    float dialog_t;
    long resume_age;
    PlatTexture *resume_thumb;
    char filter[48]; /* what the shelf is filtered by (R1): name, folder or serial of any game, whatever the category */
} S;

/* The small keyboard R1 opens: what is typed filters the shelf at once */
#define FILTER_MAX 47
static struct
{
    bool open;
    char text[FILTER_MAX + 1];
    char before[FILTER_MAX + 1]; /* the filter when it opened: Back goes back to it */
    int before_category;         /* and the category: opening the filter shows all the games */
    int before_sort;             /* and the order (R2 in the filter changes it) */
    int row, col; /* row FILTER_ROWS is Space (col 0) and Apply (col 1) */
    bool shift, symbols;
} F;

static const char *const CATEGORY_NAMES[CAT_COUNT] = {
    "All games", "Recently played", "Favorites", "Multi-disc", "USA", "Europe", "Japan", "2+ players",
    "SuperGrafx", "Cart", "Disc", "32X", "32X Disc", "Model 1", "Model 2", "Model 3", "System 32", "Real3D PRO-1000",
    "Sega", "Nintendo", "Arcade", "Naomi", "Naomi 2", "Atomiswave"};
/* the order the chips come in (a category with no games isn't shown) */
static const int CATEGORY_ORDER[CAT_COUNT] = {
#if defined(STATION_EMBEDDED)
    CAT_ALL, CAT_RECENT, CAT_FAVORITES, CAT_MODEL1, CAT_MODEL2, CAT_MODEL3, CAT_SYSTEM32, CAT_PRO1000, CAT_USA,
    CAT_EUROPE, CAT_JAPAN, CAT_MULTI_DISC, CAT_MULTIPLAYER, CAT_SUPERGRAFX, CAT_CART, CAT_DISC, CAT_32X, CAT_32X_DISC,
    CAT_SEGA, CAT_NINTENDO, CAT_ARCADE, CAT_NAOMI, CAT_NAOMI2, CAT_ATOMISWAVE,
#elif defined(STATION_NAOMI)
    CAT_ALL, CAT_RECENT, CAT_FAVORITES, CAT_NAOMI, CAT_NAOMI2, CAT_ATOMISWAVE, CAT_USA, CAT_EUROPE, CAT_JAPAN,
    CAT_MULTI_DISC, CAT_MULTIPLAYER, CAT_SUPERGRAFX, CAT_CART, CAT_DISC, CAT_32X, CAT_32X_DISC, CAT_MODEL1, CAT_MODEL2,
    CAT_MODEL3, CAT_SYSTEM32, CAT_PRO1000, CAT_SEGA, CAT_NINTENDO, CAT_ARCADE,
#elif defined(STATION_MD)
    CAT_ALL, CAT_RECENT, CAT_FAVORITES, CAT_USA, CAT_EUROPE, CAT_JAPAN, CAT_CART, CAT_DISC, CAT_32X, CAT_32X_DISC,
    CAT_MULTI_DISC, CAT_MULTIPLAYER, CAT_SUPERGRAFX, CAT_MODEL1, CAT_MODEL2, CAT_MODEL3, CAT_SYSTEM32, CAT_PRO1000,
    CAT_SEGA, CAT_NINTENDO, CAT_ARCADE, CAT_NAOMI, CAT_NAOMI2, CAT_ATOMISWAVE,
#elif defined(STATION_STEREO)
    CAT_ALL, CAT_RECENT, CAT_FAVORITES, CAT_SEGA, CAT_NINTENDO, CAT_ARCADE, CAT_USA, CAT_EUROPE, CAT_JAPAN,
    CAT_MULTI_DISC, CAT_MULTIPLAYER, CAT_SUPERGRAFX, CAT_CART, CAT_DISC, CAT_32X, CAT_32X_DISC, CAT_MODEL1, CAT_MODEL2,
    CAT_MODEL3, CAT_SYSTEM32, CAT_PRO1000, CAT_NAOMI, CAT_NAOMI2, CAT_ATOMISWAVE,
#else
    CAT_ALL, CAT_RECENT, CAT_FAVORITES, CAT_MULTI_DISC, CAT_USA, CAT_EUROPE, CAT_JAPAN, CAT_MULTIPLAYER,
    CAT_SUPERGRAFX, CAT_CART, CAT_DISC, CAT_32X, CAT_32X_DISC, CAT_MODEL1, CAT_MODEL2, CAT_MODEL3, CAT_SYSTEM32,
    CAT_PRO1000, CAT_SEGA, CAT_NINTENDO, CAT_ARCADE, CAT_NAOMI, CAT_NAOMI2, CAT_ATOMISWAVE,
#endif
};
static const char *const SORT_NAMES[SORT_COUNT] = {"Title", "Recently played", "Most played",
                                                   "Region"};

const char *shelf_sort_name(int sort)
{
    return tr(SORT_NAMES[sort >= 0 && sort < SORT_COUNT ? sort : 0]);
}

static int region_of(const Game *g)
{
    return library_game_region(g);
}

const char *shelf_region_name(const Game *g)
{
    static const char *const names[] = {"Unknown region", "USA", "Europe", "Japan"};
    return tr(names[region_of(g)]);
}

/* ---------------------------------------------------------------- the view */

/* Settings > Library > Hide unlicensed games: a game whose file name says (Unl), No-Intro's and GoodTools' tag, or names
 * a publisher that never had the console maker's licence (PC Engine homebrew and Games Express's Japanese CDs) */
static bool unlicensed_name(const char *name)
{
    static const char *const TAGS[] = {"(Unl", "(Aetherbyte)", "(Games Express)", "(cabbage)"};
    for (size_t t = 0; t < sizeof(TAGS) / sizeof(TAGS[0]); ++t)
    {
        const size_t n = strlen(TAGS[t]);
        for (const char *p = name; *p; ++p)
            if (!strncasecmp(p, TAGS[t], n))
                return true;
    }
    return false;
}

static bool hidden_game(const Game *g)
{
#if defined(STATION_ARCADE_SHELF)
    if (g->set_hidden)
        return true; /* another set of a game on the shelf: offered as it starts (V) */
#if defined(STATION_NON_GAMES)
    return app.global.hide_unlicensed && g->non_game; /* NaomiStation, ChihiroStation: Hide non-games (the same setting) */
#else
    return false;    /* (no Hide unlicensed games among arcade sets) */
#endif
#endif
    if (!app.global.hide_unlicensed)
        return false;
#if defined(STATION_PCE)
    /* TurboStation: a game whose name has no region (no "(USA)", "(Japan)"...) is a homebrew or unlicensed release */
    if (region_of(g) == 0)
        return true;
#endif
    return unlicensed_name(g->disc_name) || unlicensed_name(g->title);
}

static bool in_category(const Game *g, int category)
{
    if (hidden_game(g))
        return false;
    GameStats *st = stats_get(g->id);
    switch (category)
    {
    case CAT_RECENT: return st && st->last_played > 0;
    case CAT_FAVORITES: return st && st->favorite;
    case CAT_MULTI_DISC: return g->discs > 1;
    case CAT_USA: return region_of(g) == 1;
    case CAT_EUROPE: return region_of(g) == 2;
    case CAT_JAPAN: return region_of(g) == 3;
    case CAT_MULTIPLAYER:
    {
        const GameInfo *info = gamedb_get(g->serial);
        return info && info->max_players > 1;
    }
#if defined(STATION_PCE)
    case CAT_SUPERGRAFX: return library_media(g) == 2;
#else
    case CAT_SUPERGRAFX: return false;
#endif
#if defined(STATION_MD)
    case CAT_CART: return library_media(g) == LIBRARY_MD_CART;
    case CAT_DISC: return library_media(g) == LIBRARY_MD_CD;
    case CAT_32X: return library_media(g) == LIBRARY_MD_32X;
    case CAT_32X_DISC: return library_media(g) == LIBRARY_MD_32X_CD;
#else
    case CAT_CART: case CAT_DISC: case CAT_32X: case CAT_32X_DISC: return false;
#endif
#if defined(STATION_EMBEDDED)
    /* the board's family, whatever its stepping or variant ("Model 3 Step 2.1", "Model 2B", "System Multi 32") */
    case CAT_MODEL1: return !strncmp(g->board, "Model 1", 7);
    case CAT_MODEL2: return !strncmp(g->board, "Model 2", 7);
    case CAT_MODEL3: return !strncmp(g->board, "Model 3", 7);
    case CAT_SYSTEM32: return strstr(g->board, "System") && strstr(g->board, "32");
    case CAT_PRO1000: return strstr(g->board, "PRO-") != NULL;
#else
    case CAT_MODEL1: case CAT_MODEL2: case CAT_MODEL3: case CAT_SYSTEM32: case CAT_PRO1000: return false;
#endif
#if defined(STATION_STEREO)
    case CAT_SEGA: return stereo_case_kind(g) == 1;     /* the Master System's */
    case CAT_NINTENDO: { const int k = stereo_case_kind(g); return k >= 2 && k <= 4; } /* NES, Famicom, Disk System */
    case CAT_ARCADE: return stereo_case_kind(g) == 5;
#else
    case CAT_SEGA: case CAT_NINTENDO: case CAT_ARCADE: return false;
#endif
#if defined(STATION_NAOMI)
    case CAT_NAOMI: return !strcmp(g->board, "Naomi");
    case CAT_NAOMI2: return !strcmp(g->board, "Naomi 2");
    case CAT_ATOMISWAVE: return !strcmp(g->board, "Atomiswave");
#else
    case CAT_NAOMI: case CAT_NAOMI2: case CAT_ATOMISWAVE: return false;
#endif
    default: return true;
    }
}

static int category_size_now(int category)
{
    int n = 0;
    for (int i = 0; i < app.library.count; ++i)
        n += in_category(&app.library.games[i], category);
    return n;
}

/* The games in each category, counted again at most twice a second (or at once when the library changes): the chips
 * ask for every category each frame, and counting a shelf of a thousand games each time (their regions, play stats,
 * media) slowed the whole shelf down. */
static int category_size(int category)
{
    static int counts[CAT_COUNT];
    static int counted_games = -1;
    static const Game *counted_list;
    static uint64_t counted_at;
    const uint64_t now = plat_ticks_us();
    if (counted_games != app.library.count || counted_list != app.library.games || now - counted_at > 500000u)
    {
        for (int c = 0; c < CAT_COUNT; ++c)
            counts[c] = category_size_now(c);
        counted_games = app.library.count;
        counted_list = app.library.games;
        counted_at = now;
    }
    return category >= 0 && category < CAT_COUNT ? counts[category] : 0;
}

static int sort_mode;

static int compare(const void *pa, const void *pb)
{
    const Game *a = &app.library.games[*(const int *)pa], *b = &app.library.games[*(const int *)pb];
    GameStats *sa = stats_get(a->id), *sb = stats_get(b->id);
    switch (sort_mode)
    {
    case SORT_RECENT:
    {
        int64_t la = sa ? sa->last_played : 0, lb = sb ? sb->last_played : 0;
        if (la != lb)
            return la < lb ? 1 : -1;
        break;
    }
    case SORT_MOST_PLAYED:
    {
        uint32_t ta = sa ? sa->seconds : 0, tb = sb ? sb->seconds : 0;
        if (ta != tb)
            return ta < tb ? 1 : -1;
        break;
    }
    case SORT_REGION:
    {
        int ra = region_of(a), rb = region_of(b);
        if (ra != rb)
            return ra - rb;
        break;
    }
    default:
        break;
    }
    int t = str_icmp(a->title, b->title);
    return t ? t : (*(const int *)pa - *(const int *)pb);
}

static const char *display_title(const Game *g);

/* Case-insensitive "contains" */
static bool ci_contains(const char *hay, const char *needle)
{
    size_t n = strlen(needle);
    if (!n)
        return true;
    for (; *hay; ++hay)
    {
        size_t k = 0;
        while (k < n && hay[k] && tolower((unsigned char)hay[k]) == tolower((unsigned char)needle[k]))
            ++k;
        if (k == n)
            return true;
    }
    return false;
}

/* Does the game match every word of the filter? Each word is looked for in the game's name (DuckStation's or the
 * file's), in the name of the folder holding it, and in its serial (with or without the dash: SLUS00421). */
static bool matches_filter(const Game *g, const char *filter)
{
    const char *folder = strrchr(g->folder, '/');
    folder = folder ? folder + 1 : g->folder;
    char serial[sizeof(g->serial)];
    size_t n = 0;
    for (const char *c = g->serial; *c && n + 1 < sizeof(serial); ++c)
        if (*c != '-')
            serial[n++] = *c;
    serial[n] = '\0';
    char word[FILTER_MAX + 1];
    for (const char *p = filter; *p;)
    {
        while (*p == ' ')
            ++p;
        size_t w = 0;
        while (*p && *p != ' ' && w < FILTER_MAX)
            word[w++] = *p++;
        word[w] = '\0';
        if (!w)
            break;
        if (!ci_contains(display_title(g), word) && !ci_contains(g->title, word) && !ci_contains(folder, word) &&
            !ci_contains(g->serial, word) && !ci_contains(serial, word))
            return false;
    }
    return true;
}

static void build_view(int keep_game)
{
    Settings *g = &app.global;
    if (g->shelf_category != CAT_ALL && category_size(g->shelf_category) == 0)
        g->shelf_category = CAT_ALL;
    if (S.view_capacity < app.library.count)
    {
        int *grown = realloc(S.view, sizeof(int) * (size_t)(app.library.count + 16));
        if (!grown)
            return;
        S.view = grown;
        S.view_capacity = app.library.count + 16;
    }
    S.view_count = 0;
    for (int i = 0; i < app.library.count; ++i)
        if (S.filter[0] ? !hidden_game(&app.library.games[i]) && matches_filter(&app.library.games[i], S.filter) /* all the games, not the category's */
                        : in_category(&app.library.games[i], g->shelf_category))
            S.view[S.view_count++] = i;
    sort_mode = g->shelf_category == CAT_RECENT ? SORT_RECENT : g->sort_mode;
    qsort(S.view, (size_t)S.view_count, sizeof(int), compare);
    S.cursor = 0;
    for (int k = 0; k < S.view_count; ++k)
        if (S.view[k] == keep_game)
            S.cursor = k;
    S.pos = (float)S.cursor;
}

static int selected_game(void)
{
    return S.view_count ? S.view[S.cursor] : -1;
}

const Game *shelf_current_game(void)
{
    const int g = selected_game();
    return g >= 0 && g < app.library.count ? &app.library.games[g] : NULL;
}

/* Vertical centre of the chosen cover: the default layout is lowered, the others keep CENTER_Y */
static float flow_y(void)
{
    return theme.layout == LAYOUT_GRID || theme.layout == LAYOUT_SPINES ? CENTER_Y : CENTER_Y + FLOW_SHIFT;
}

/* DuckStation's name for the disc when its database knows it, else the file or folder name */
#if defined(STATION_STEREO)
/* StereoStation: a game's name without its file name's tags: No-Intro's and TOSEC's "(Japan)", "(En)", "(Rev 1)",
 * "(Famicom 3D System)", "(1987-10)(Nintendo)(US)", GoodTools' "[!]"... ("Highway Star (Japan) (En) (Famicom 3D System)":
 * "Highway Star"). The region is the pill under it */
static const char *tosec_title(const char *title)
{
    static char out[4][160];
    static int next;
    char *o = out[next];
    next = (next + 1) % 4;
    size_t n = 0;
    for (const char *p = title; *p && n + 1 < sizeof(out[0]);)
    {
        if (*p == '(' || *p == '[')
        {
            const char *end = strchr(p, *p == '(' ? ')' : ']');
            if (end)
            {
                p = end + 1; /* (the spaces round it kept: doubled ones closed below) */
                continue;
            }
        }
        o[n++] = *p++;
    }
    o[n] = '\0';
    /* doubled spaces made one, the ends trimmed (and a dash or comma left dangling at the end) */
    for (char *d = o; (d = strstr(d, "  ")) != NULL;)
        memmove(d, d + 1, strlen(d)), --n;
    while (n > 0 && (o[n - 1] == ' ' || o[n - 1] == '-' || o[n - 1] == ','))
        o[--n] = '\0';
    char *start = o;
    while (*start == ' ')
        ++start;
    return start[0] ? start : title;
}
#endif

static const char *display_title(const Game *g)
{
    const GameInfo *info = gamedb_get(g->serial);
#if defined(STATION_STEREO)
    return tosec_title(g->title);
#endif
    return info && info->name[0] ? info->name : g->title;
}

const char *shelf_game_title(const Game *g)
{
    return display_title(g);
}

#if defined(STATION_ARCADE_SHELF)
/* "Joystick, 3 buttons", "Light gun"...: the game's cabinet controls, as the host knows them; "" when unknown */
void shelf_controls_tag(const Game *g, char *out, size_t size)
{
    ArcadeGame info;
    memset(&info, 0, sizeof(info));
    out[0] = '\0';
    if (arcade_game_info(g->path, &info) && info.controls[0])
        snprintf(out, size, tr(info.controls), info.buttons);
}
#endif

/* "Folder: '/data'": where the game is loaded from ("/data", "/mnt/ext1", "/mnt/usb0"...); "" when unknown */
void shelf_folder_tag(const Game *g, char *out, size_t size)
{
    const char *p = g->path;
#if defined(STATION_EMBEDDED) || defined(STATION_ARCADE_SETS)
    /* Supermodel's shelf: the game's own folder, as Details shows it ('/data/supermodel/roms'), or its NFS server */
    if (!strncmp(p, "/nfs/", 5))
    {
        const char *server = p + 5, *end = strchr(server, '/');
        snprintf(out, size, "%s: '%.*s'", tr("NFS share"), end ? (int)(end - server) : (int)strlen(server), server);
    }
    else
        snprintf(out, size, "%s: '%s'", tr("Folder"), g->folder);
    return;
#endif
    int slashes = strncmp(p, "/mnt/", 5) == 0 ? 3 : 2; /* mounts: the first two parts, else the first */
    size_t n = 0;
    for (; p[n]; ++n)
        if (p[n] == '/' && --slashes == 0)
            break;
    out[0] = '\0';
    if (!strncmp(p, "/discplay/", 10))
        snprintf(out, size, "%s", tr("Play from disc"));
    else if (n > 0 && n < 24)
        snprintf(out, size, "%s: '%.*s'", tr("Folder"), (int)n, p);
}

void shelf_init(int last_game)
{
    S.last_cursor_game = last_game;
    app.global.shelf_category = CAT_ALL; /* always starts on All, not on the category it was closed on */
    app.settings.shelf_category = CAT_ALL;
    S.tint[0] = 0x3a / 255.0f;
    S.tint[1] = 0x50 / 255.0f;
    S.tint[2] = 0xc8 / 255.0f;
}

void shelf_library_changed(void)
{
    build_view(S.last_cursor_game);
}

void shelf_show_all(void)
{
    app.global.shelf_category = CAT_ALL;
    app.settings.shelf_category = CAT_ALL;
    S.filter[0] = '\0';
    build_view(S.last_cursor_game);
}

void shelf_select_game(int library_index)
{
    S.last_cursor_game = library_index;
    build_view(library_index);
}

/* ---------------------------------------------------------------- backdrop */

/* A neutral vertical gradient, built once and blitted tinted each frame:
 * a full-screen gradient mesh per frame would be costly here. */
/* The theme's background as a grey picture; plat_draw_backdrop colours it
 * (the cover's colour for Classic, the theme's otherwise). */
/* Granite's speckle: a hash of a pixel (0..1), and smooth value noise from it at a scale in pixels */
static float stone_hash(int x, int y)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffffffu) / 16777216.0f;
}

static float stone_noise(int x, int y, int scale)
{
    const int gx = x / scale, gy = y / scale;
    const float fx = (float)(x % scale) / scale, fy = (float)(y % scale) / scale;
    const float sx = fx * fx * (3.0f - 2.0f * fx), sy = fy * fy * (3.0f - 2.0f * fy);
    const float top = stone_hash(gx, gy) + (stone_hash(gx + 1, gy) - stone_hash(gx, gy)) * sx;
    const float bottom = stone_hash(gx, gy + 1) + (stone_hash(gx + 1, gy + 1) - stone_hash(gx, gy + 1)) * sx;
    return top + (bottom - top) * sy;
}

static void make_backdrop(uint8_t *grey, int W, int H, int style, bool light)
{
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            float t = (float)y / (H - 1), dx = (x - W * 0.5f) / (W * 0.5f), v;
            switch (style)
            {
            case BACKDROP_GRID:
            {
                /* a dark room, a glowing horizon and a grid floor running away */
                const float horizon = 0.50f;
                v = 0.05f + 0.05f * (1.0f - t);
                float d = (t - horizon) * H;
                v += 0.85f * expf(-d * d / 18.0f) + 0.18f * expf(-d * d / 900.0f);
                if (t > horizon + 0.004f)
                {
                    float depth = 60.0f / (t - horizon);          /* far rows bunch up */
                    float wx = dx * depth * 0.5f;                  /* columns converge */
                    float fz = depth / 12.0f - floorf(depth / 12.0f), fx = wx / 6.0f - floorf(wx / 6.0f);
                    float line = fminf(fminf(fz, 1.0f - fz) * 12.0f, fminf(fx, 1.0f - fx) * 40.0f / (1.0f + depth * 0.02f));
                    float glow = line < 1.0f ? (1.0f - line) : 0.0f;
                    v += glow * 0.75f * fminf(1.0f, (t - horizon) * 6.0f);
                }
                break;
            }
            case BACKDROP_FLAT:
                v = light ? 0.99f - t * 0.05f : 0.42f - t * 0.08f;
                v *= 1.0f - dx * dx * (light ? 0.02f : 0.12f);
                break;
            case BACKDROP_FLOOR:
            case BACKDROP_GRANITE:
            {
                /* dark, lighter, lighter, dark: the floor's fall (from the middle of the screen to the front) copied and
                 * turned over to the top, so the top half is the bottom half upside down. The fall begins where the
                 * farthest case of a full row touches the floor: the fifth beside the middle one is drawn at 0.39 of the
                 * middle one's size and its base is at 0.58 of the screen's height (0.42 from the top, by the copy). A
                 * band of 0.56 between, then no edge, down to a very dark grey (0.06) at the front and a dark grey (0.24) at the top */
                const float horizon = 0.58f;
                const float m = t < 0.5f ? 1.0f - t : t; /* the bottom half's position, for both halves */
                if (m < horizon)
                    v = 0.56f;
                else
                {
                    float u = (m - horizon) / (1.0f - horizon);
                    /* the floor goes down to 0.06; the top, the same fall but only to 0.24 (about what the tags stand on) */
                    const float fall = t < 0.5f ? 0.32f : 0.50f;
                    v = 0.56f - fall * (1.0f - powf(1.0f - u, 1.45f));
                }
                v *= 1.0f - dx * dx * 0.25f;
                if (style == BACKDROP_GRANITE)
                {
                    /* stone: broad mottling and a fine grain, then crystals a few pixels across (clumps of the
                     * coarse noise above a threshold): dark mica, light quartz and feldspar */
                    float s = 0.84f + 0.14f * stone_noise(x, y, 22) + 0.04f * (stone_hash(x, y) - 0.5f);
                    const float mica = stone_noise(x + 4111, y + 2333, 5), quartz = stone_noise(x + 1777, y + 919, 4);
                    if (mica > 0.80f)
                        s *= 0.62f - (fminf(mica, 0.86f) - 0.80f) * 2.0f; /* darkest in the middle of a crystal */
                    else if (quartz > 0.83f)
                        s *= 1.28f;
                    v *= s;
                }
                break;
            }
            case BACKDROP_LAMP:
            {
                /* a warm pool of light from a lamp above the shelf */
                float lx = (x - W * 0.5f) / 760.0f, ly = (y - H * 0.24f) / 470.0f;
                v = 0.12f + 0.62f * expf(-(lx * lx + ly * ly));
                break;
            }
            default:
            {
                /* dark top, brighter band behind the covers, dark floor, soft vignette */
                float l = t < 0.42f ? 0.30f + t / 0.42f * 0.42f
                                    : t < 0.64f ? 0.72f - (t - 0.42f) / 0.22f * 0.30f
                                                : 0.42f - (t - 0.64f) / 0.36f * 0.30f;
                v = l * (1.0f - dx * dx * 0.35f);
            }
            }
            grey[(size_t)y * W + x] = (uint8_t)(fminf(fmaxf(v, 0.0f), 1.0f) * 255.0f);
        }
}

#if defined(STATION_ARCADE_SHELF)
unsigned char *stbi_load(char const *filename, int *x, int *y, int *comp, int req_comp);
void stbi_image_free(void *retval_from_stbi_load);

/* a custom theme's own background picture (theme.wallpaper), loaded once for each theme that has one; NULL when it
 * won't load */
static PlatTexture *wallpaper_texture(void)
{
    static const char *loaded;
    static PlatTexture *tex;
    if (theme.wallpaper == loaded)
        return tex;
    if (tex)
        plat_texture_free(tex);
    tex = NULL;
    loaded = theme.wallpaper;
    if (!loaded)
        return NULL;
    int w = 0, h = 0, comp = 0;
    unsigned char *px = stbi_load(loaded, &w, &h, &comp, 4);
    if (px)
    {
        tex = plat_texture_create(px, w, h, true);
        stbi_image_free(px);
    }
    else
        SwanStationPS5_log("theme: its wallpaper %s won't load", loaded);
    return tex;
}
#endif

void shelf_backdrop(void)
{
#if defined(STATION_ARCADE_SHELF)
    PlatTexture *wall = app.global.background == 2 ? NULL : wallpaper_texture();
    if (wall)
    {
        /* filling the screen, its middle kept when its shape is not the screen's */
        int tw = 1, th = 1;
        plat_texture_size(wall, &tw, &th);
        const float sw = (float)plat_width(), sh = (float)plat_height();
        int cw = tw, ch = th;
        if ((float)tw / th > sw / sh)
            cw = (int)(th * sw / sh);
        else
            ch = (int)(tw * sh / sw);
        plat_draw_texture_region(wall, (tw - cw) / 2, (th - ch) / 2, cw, ch, 0, 0, sw, sh, 0xffffffffu);
        return;
    }
#endif
    enum { W = 1920, H = 1080 };
    static uint8_t *grey;
    static int made = -1; /* style * 2 + light */
    int key = theme.backdrop * 2 + (theme.light ? 1 : 0);
    if (!grey)
        grey = malloc((size_t)W * H);
    if (!grey)
    {
        draw_rect(0, 0, plat_width(), plat_height(), TH_BG);
        return;
    }
    if (made != key)
    {
        make_backdrop(grey, W, H, theme.backdrop, theme.light);
        plat_backdrop_changed(); /* the same buffer, new picture */
        made = key;
    }
#if SwanStationPS5_STATION
    const bool own = theme.backdrop_tint && app.global.background == 0; /* Original; Cover colour: S.tint */
#else
    const bool own = theme.backdrop_tint != 0;
#endif
    uint32_t tint = own ? theme.backdrop_tint
                        : 0xff000000u | (uint32_t)(S.tint[0] * 255) << 16 | (uint32_t)(S.tint[1] * 255) << 8 |
                              (uint32_t)(S.tint[2] * 255);
#if SwanStationPS5_STATION
    if (app.global.background == 2)
        tint = 0xff000000u; /* Background: Black, for OLED screens: nothing lit behind the shelf */
#endif
#if defined(STATION_VR_UI)
    /* the PS VR2 headset's 3D shelf: its eyes on black (Settings > PS VR2 > Background), the covers standing out in
     * the dark; the TV keeps the theme's */
    if (plat_draw_eyes() && !app.global.vr_theme_bg)
    {
        plat_draw_view(PLAT_VIEW_TV);
        plat_draw_backdrop(grey, W, H, tint);
        plat_draw_view(PLAT_VIEW_LEFT);
        draw_rect(0, 0, plat_width(), plat_height(), 0xff000000u);
        plat_draw_view(PLAT_VIEW_RIGHT);
        draw_rect(0, 0, plat_width(), plat_height(), 0xff000000u);
        plat_draw_view(PLAT_VIEW_ALL);
        return;
    }
#endif
    plat_draw_backdrop(grey, W, H, tint);
}

static void update_tint(int game)
{
    /* Dark: deep navy with a hint of the cover. Cover colour: the theme's blue
     * pulled most of the way towards the cover's own colour. */
#if SwanStationPS5_STATION
    if (theme.backdrop_tint)
    {
        /* Cover colour: the theme's own tint pulled most of the way to the cover's hue, as bright as the theme's (a
         * light theme stays light) */
        const uint32_t own = theme.backdrop_tint;
        float base[3] = {((own >> 16) & 0xff) / 255.0f, ((own >> 8) & 0xff) / 255.0f, (own & 0xff) / 255.0f};
        const float level = fmaxf(base[0], fmaxf(base[1], base[2]));
        const uint32_t c = game >= 0 ? covers_color(game) : 0;
        if (c)
        {
            const float cover[3] = {((c >> 16) & 0xff) / 255.0f, ((c >> 8) & 0xff) / 255.0f, (c & 0xff) / 255.0f};
            const float m = fmaxf(cover[0], fmaxf(cover[1], cover[2]));
            const float mix = theme.light ? 0.4f : 0.7f;
            for (int i = 0; i < 3; ++i)
            {
                const float v = m > 0.05f ? cover[i] / m * level : base[i];
                base[i] = base[i] * (1.0f - mix) + v * mix;
            }
        }
        for (int i = 0; i < 3; ++i)
            anim_approach(&S.tint[i], base[i], app.dt, 4.0f);
        return;
    }
#endif
    bool dark = app.global.background == 0;
    float target[3] = {0x3a / 255.0f, 0x50 / 255.0f, 0xc8 / 255.0f};
    if (dark)
    {
        target[0] = 0x1c / 255.0f;
        target[1] = 0x24 / 255.0f;
        target[2] = 0x5e / 255.0f;
    }
    uint32_t c = game >= 0 ? covers_color(game) : 0;
    if (c)
    {
        float cover[3] = {((c >> 16) & 0xff) / 255.0f, ((c >> 8) & 0xff) / 255.0f, (c & 0xff) / 255.0f};
        float m = fmaxf(cover[0], fmaxf(cover[1], cover[2]));
        float mix = dark ? 0.22f : 0.55f, level = dark ? 0.32f : 0.8f;
        for (int i = 0; i < 3; ++i)
        {
            float v = m > 0.05f ? cover[i] / m * level : level * 0.6f; /* keep it bright enough */
            target[i] = target[i] * (1.0f - mix) + v * mix;
        }
    }
    for (int i = 0; i < 3; ++i)
        anim_approach(&S.tint[i], target[i], app.dt, 4.0f);
}

/* ---------------------------------------------------------------- pieces */

/* RetroAchievements progress in a cover's bottom-right corner: gold once
 * mastered. Nothing for games without achievements or not played yet. */
static void draw_ach_badge(const Game *g, float right, float bottom, float size)
{
    GameStats *st = stats_get(g->id);
    if (!st || st->ach_total <= 0 || st->ach_unlocked < 0)
        return;
    bool done = st->ach_unlocked >= st->ach_total;
    char t[24];
    snprintf(t, sizeof(t), "%d/%d", st->ach_unlocked, st->ach_total);
    float h = size * 1.7f, tw = text_width(size, FONT_BOLD, t) + h + size * 0.9f;
    float x = right - tw - size * 0.4f, y = bottom - h - size * 0.4f;
    draw_rrect(x, y, tw, h, h * 0.5f, done ? 0xf0c8961eu : 0xd0101018u);
    icon_draw(ICON_TROPHY, x + h * 0.22f, y + h * 0.18f, h * 0.64f, done ? 0xffffffffu : 0xfff0b429u);
    text_draw(x + tw - size * 0.6f, y + (h - size) * 0.5f - 1, size, FONT_BOLD, 0xffffffffu, ALIGN_RIGHT, t);
}

/* The picture for games whose cover has not arrived or does not exist (assets/nocover.png), or the app's icon
 * (sce_sys/icon0.png) when it is missing. */
static PlatTexture *no_cover_icon(void)
{
    static PlatTexture *icon;
    static bool tried;
    if (!tried)
    {
        tried = true;
        char path[SwanStationPS5_PATH_MAX];
        plat_asset_path(path, sizeof(path), "nocover.png");
        int w, h, n;
        uint8_t *rgba = stbi_load(path, &w, &h, &n, 4);
        if (!rgba)
        {
            plat_asset_path(path, sizeof(path), "../sce_sys/icon0.png");
            rgba = stbi_load(path, &w, &h, &n, 4);
        }
        if (rgba)
        {
            icon = plat_texture_create(rgba, w, h, true);
            stbi_image_free(rgba);
        }
    }
    return icon;
}

/* The same picture for other screens (the install card of a disc with no cover). */
PlatTexture *shelf_no_cover(void)
{
    return no_cover_icon();
}

/* width / height of the picture for games without a cover */
static float no_cover_aspect(void)
{
    int w = 0, h = 0;
    plat_texture_size(no_cover_icon(), &w, &h);
    return w > 0 && h > 0 ? (float)w / h : 1.0f;
}

/* the picture for games without a cover, in the middle of a box, whole and keeping its proportions */
static void draw_no_cover_fit(float x, float y, float w, float h, uint32_t tint)
{
    const float aspect = no_cover_aspect();
    const float pw = fminf(w, h * aspect), ph = pw / aspect;
    plat_draw_texture(no_cover_icon(), x + (w - pw) * 0.5f, y + (h - ph) * 0.5f, pw, ph, tint, true);
}

/* the cover on the shelf: NULL for a generated title card, so the app icon shows instead */
static PlatTexture *shelf_cover(int index)
{
    return covers_is_placeholder(index) && no_cover_icon() ? NULL : covers_get(index);
}

/* The picture to show for a game wherever its cover is drawn outside the shelf: its cover, or assets/nocover.png when it has
 * none (or only a generated title card). */
PlatTexture *shelf_cover_or_none(int index)
{
    PlatTexture *t = shelf_cover(index);
    return t ? t : no_cover_icon();
}

/* The floor under a cover: its lower part mirrored, fading out downwards. Only with the GPU interface (Vulkan): it
 * draws it as one mirrored picture whose opacity fades out by itself; the CPU's renderer does without. */
/* Follows the switch in Settings, which changes the interface at once */
static bool reflections_on(void)
{
    return plat_gpu_ui_active();
}

static void draw_cover_reflection(PlatTexture *tex, float x, float y, float w, float h, uint32_t tint)
{
    const float reach = 0.40f, top = y + h + 4, bottom = top + h * reach;
    const uint32_t rgb = tint & 0x00ffffffu, near_a = (uint32_t)(((tint >> 24) & 0xffu) * 0.36f);
    const PlatVertex v[6] = {{x, top, 0.0f, 1.0f, rgb | near_a << 24},
                             {x + w, top, 1.0f, 1.0f, rgb | near_a << 24},
                             {x + w, bottom, 1.0f, 1.0f - reach, rgb},
                             {x, top, 0.0f, 1.0f, rgb | near_a << 24},
                             {x + w, bottom, 1.0f, 1.0f - reach, rgb},
                             {x, bottom, 0.0f, 1.0f - reach, rgb}};
    plat_draw_mesh(tex, v, 6, NULL, 0);
}

/* The default shelf shows 3D jewel cases (assets/case.obj) with the flat front art on them. Only with the GPU
 * interface (Vulkan): the CPU's renderer would crawl, so it keeps the flat covers. The pre-rendered 3D covers (cover
 * style "3D case") already are cases, and a missing model falls back to the flat covers too. */
static bool shelf_cases(void)
{
    return plat_gpu_ui_active() && theme.layout != LAYOUT_GRID && theme.layout != LAYOUT_SPINES &&
           app.global.jewel_cases && /* app.global.cover_style == COVER_FLAT && */ case3d_available();
}

/* the cases' kind: 0 jewel (and tall) cases, 1 DVD cases (STATION_DVD_ONLY, or Settings > Library > Case style), 2 by
 * the cover's shape (case3d_style) */
static int station_case_style(void)
{
#if defined(STATION_DVD_ONLY)
    return 1;
#else
    return app.global.case_style == 1 || app.global.case_style == 2 ? app.global.case_style : 0;
#endif
}

/* a square case's height on the shelf, over COVER_H (see TALL_CASE_H) */
static float case_base(void)
{
#if defined(STATION_ARCADE_SHELF)
    return 0.86f; /* (StereoStation's: its posters as tall as a snap case) */
#endif
#if defined(STATION_BOXES)
    /* CycleStation: cardboard boxes, a North American one BOX_SHELF_H * COVER_H high */
    case3d_boxes(true);
    return BOX_SHELF_H * case3d_box_base();
#endif
    case3d_style(station_case_style()); /* the sizes below are the kind's */
#if defined(STATION_STEREO)
    /* StereoStation: its tallest, an NES or Famicom box and a snap case, clear of the title and its tags (a square
     * case's height over COVER_H: 1 on the other apps' shelves of jewel cases) */
    return 0.86f;
#endif
    if (station_case_style() != 0)
        return TALL_CASE_H / case3d_max_stretch(); /* DVD cases: the tallest case as tall as a tall case */
#if defined(STATION_JEWEL_ONLY)
    return PCE_CASE_H; /* jewel cases only: larger, in the room tall cases would take */
#endif
    return app.global.case_size == 1 ? 1.0f : TALL_CASE_H / case3d_max_stretch();
}

/* Details: the selected case grows as the panel opens (draw_case, for the case drawn next): to TurboStation's jewel
 * cases' size (PCE_CASE_H), and a taller case (a snap case, a tall case) as far as the room above the table allows. Only
 * where cases are kept small on the shelf to leave room for tall ones (not TurboStation's, nor CycleStation's boxes) */
#define DETAILS_ROOM 1.36f /* the tallest a case grows to in Details, over COVER_H: clear of the header */
static float details_grow_next = 1.0f;
#if defined(STATION_ARCADE_SHELF)
/* the selected picture a tenth larger than the others, coming as it reaches the middle (it may overlap those
 * beside it: it is drawn last) */
#define POSTER_SELECTED_GROW 0.10f
static float poster_grow_next = 1.0f;
#endif

static float details_grow(const Game *g, PlatTexture *tex, float det)
{
#if defined(STATION_JEWEL_ONLY) || defined(STATION_BOXES)
    (void)g, (void)tex, (void)det;
    return 1.0f;
#else
    if (det <= 0.0f)
        return 1.0f;
    case3d_style(station_case_style());
    case3d_size_mode(app.global.case_size);
    float stretch = case3d_stretch(tex ? tex : no_cover_icon());
#if defined(STATION_MD)
    if (g && (library_media(g) == LIBRARY_MD_CART || library_media(g) == LIBRARY_MD_32X))
        stretch = case3d_snap_stretch(); /* a cartridge's snap case, whatever the cover's shape */
#elif defined(STATION_STEREO)
    stretch = case3d_snap_stretch(); /* snap cases, and boxes and Disk System cases no taller */
    (void)g;
#else
    (void)g;
#endif
    const float tall = case_base() * stretch; /* the case's height on the shelf, over COVER_H */
    const float grow = fmaxf(1.0f, fminf(DETAILS_ROOM / tall, fmaxf(PCE_CASE_H / tall, 1.2f)));
    return 1.0f + det * (grow - 1.0f);
#endif
}

/* The PS VR2 headset's 3D shelf (RedStation): how far behind the middle case one that has shrunk to nothing would stand,
 * as the eyes' pictures' difference in canvas pixels (the cases' own depth is case3d.c's) */
#define SHELF_DEPTH_PX 60.0f

#if defined(STATION_ARCADE_SHELF)
/* Supermodel's shelf, as StereoStation's arcade games: each game stands on the shelf as a poster in a thin black frame,
 * its flyer (the cover art: Skraper's box2dfront and the like), or, with none, one made from its name, maker and year.
 * Turned like the cases beside the selected one, in the same perspective. As it starts (or Triangle opens it in
 * Details), it fades out as the game's cabinet (its "support" art, ART_DISC) fades and grows in; with no cabinet
 * picture, it grows towards the screen instead. `table`: where its bottom stands; `h`: a square case's height there */
#define POSTER_STRIPS 32 /* columns: the texture's lines stay straight across a turned poster */
#define POSTER_ROWS 8    /* and rows: each cell's two triangles bend them less (no perspective-correct UVs) */
#define POSTER_SCALE 0.70f /* a picture's height, over a snap case's place: room around each */
#define POSTER_MAX_H 600.0f /* the tallest a picture grows (Details, starting): clear of the header and Details' panel */

static int split_two_lines(float size, int weight, float maxw, const char *s, char *a, char *b, size_t n);

/* the height poster_quad takes its perspective from (the whole picture's, so its parts turn as one); 0: the quad's */
static float poster_persp = 0.0f;

/* a colour darkened as the shelf's tint darkens a case beside the selected one */
static uint32_t poster_tinted(uint32_t argb, uint32_t tint)
{
    uint32_t out = 0;
    for (int shift = 0; shift < 32; shift += 8)
        out |= ((((argb >> shift) & 0xffu) * ((tint >> shift) & 0xffu)) / 255u) << shift;
    return out;
}

/* Details' Triangle: a poster has nothing to open but its cabinet's picture (the "support" art), which few have */
static bool poster_has_cabinet(const Game *g)
{
    return g && (art_get(g, ART_DISC) != NULL || art_pending(g, ART_DISC));
}

/* what Details (and the game starting) shows in the picture's place: the cabinet (ART_DISC), or with none the
 * game's logo (Skraper's wheel, ART_LOGO); -1 for neither */
static int poster_detail_kind(const Game *g)
{
    if (!g)
        return -1;
    if (poster_has_cabinet(g))
        return ART_DISC;
    if (art_get(g, ART_LOGO) != NULL || art_pending(g, ART_LOGO))
        return ART_LOGO;
    return -1;
}

/* a quad of the poster's plane, turned by `yaw` about its middle: x from x0 to x1 (pixels from its middle), y from top to
 * bottom (pixels), in strips so the picture's perspective holds; `mirror`: its reflection below the bottom edge */
static void poster_quad(PlatTexture *tex, float cx, float mid, float x0, float x1, float top, float bottom, float yaw,
                        uint32_t argb, bool mirror, float reach)
{
    const float c = cosf(yaw), sn = sinf(yaw), dist = (poster_persp > 0.0f ? poster_persp : bottom - top) * 1.05f;
    static PlatVertex v[POSTER_STRIPS * (POSTER_ROWS * 6 + 12)];
    int n = 0;
    const uint32_t rgb = argb & 0x00ffffffu, a = (argb >> 24) & 0xffu, near_a = (uint32_t)(a * 0.36f);
    for (int i = 0; i < POSTER_STRIPS; ++i)
    {
        float xs[2], ys0[2], ys1[2], us[2];
        for (int e = 0; e < 2; ++e)
        {
            const float f = (float)(i + e) / POSTER_STRIPS, x = x0 + (x1 - x0) * f;
            const float px = x * c, pz = -x * sn, persp = dist / (dist - pz);
            xs[e] = cx + px * persp;
            const float ht = (mid - top) * persp, hb = (bottom - mid) * persp;
            if (mirror)
            {
                ys0[e] = mid + hb + 4.0f;
                ys1[e] = ys0[e] + (ht + hb) * reach;
            }
            else
            {
                ys0[e] = mid - ht;
                ys1[e] = mid + hb;
            }
            us[e] = f;
        }
        const float vt = mirror ? 1.0f : 0.0f, vb = mirror ? 1.0f - reach : 1.0f;
        const uint32_t ct = mirror ? rgb | near_a << 24 : argb, cb = mirror ? rgb : argb;
        const int rows = tex && !mirror ? POSTER_ROWS : 1;
        for (int r = 0; r < rows; ++r)
        {
            /* a vertical line of the poster keeps its depth: down it, the screen's y and the texture's v are linear */
            const float f0 = (float)r / rows, f1 = (float)(r + 1) / rows;
            const float ya0 = ys0[0] + (ys1[0] - ys0[0]) * f0, ya1 = ys0[0] + (ys1[0] - ys0[0]) * f1;
            const float yb0 = ys0[1] + (ys1[1] - ys0[1]) * f0, yb1 = ys0[1] + (ys1[1] - ys0[1]) * f1;
            const float v0 = vt + (vb - vt) * f0, v1 = vt + (vb - vt) * f1;
            const uint32_t c0 = r == 0 ? ct : cb, c1 = cb;
            const PlatVertex q[6] = {{xs[0], ya0, us[0], v0, c0}, {xs[1], yb0, us[1], v0, c0},
                                     {xs[1], yb1, us[1], v1, c1}, {xs[0], ya0, us[0], v0, c0},
                                     {xs[1], yb1, us[1], v1, c1}, {xs[0], ya1, us[0], v1, c1}};
            memcpy(v + n, q, sizeof(q));
            n += 6;
        }
        if (!mirror)
        {
            /* the slanted top and bottom edges, smoothed: a pixel and a half more of the edge's own colour, fading out
             * (the screen has no multisampling, and a picture's edge is otherwise a staircase) */
            const float fe = 1.5f;
            const uint32_t clear = rgb;
            const PlatVertex t6[6] = {{xs[0], ys0[0] - fe, us[0], vt, clear}, {xs[1], ys0[1] - fe, us[1], vt, clear},
                                      {xs[1], ys0[1], us[1], vt, ct},         {xs[0], ys0[0] - fe, us[0], vt, clear},
                                      {xs[1], ys0[1], us[1], vt, ct},         {xs[0], ys0[0], us[0], vt, ct}};
            const PlatVertex b6[6] = {{xs[0], ys1[0], us[0], vb, cb},         {xs[1], ys1[1], us[1], vb, cb},
                                      {xs[1], ys1[1] + fe, us[1], vb, clear}, {xs[0], ys1[0], us[0], vb, cb},
                                      {xs[1], ys1[1] + fe, us[1], vb, clear}, {xs[0], ys1[0] + fe, us[0], vb, clear}};
            memcpy(v + n, t6, sizeof(t6));
            n += 6;
            memcpy(v + n, b6, sizeof(b6));
            n += 6;
        }
    }
    plat_draw_mesh(tex, v, n, NULL, 0);
}

/* the selected game starting (or opened in Details): how far its poster has given way to its cabinet, 0 to 1 */
static float poster_go(void)
{
    float go = 0.0f;
    /* (starting, the title screen stays: it comes forward as the rest fades out, see the end of shelf_screen) */
    /* Details: its cabinet or logo, unless Triangle asked for the title screen (case_open) */
    go = fmaxf(go, S.details_t * (1.0f - S.case_open_t));
    return go * go * (3.0f - 2.0f * go);
}

static void draw_poster(PlatTexture *tex, const Game *g, float cx, float table, float h, float yaw, uint32_t tint,
                        bool selected)
{
    case3d_skip(); /* (the case's launch or scan set for it: no case is drawn) */
    if (tex == no_cover_icon())
        tex = NULL;
    /* the selected game starting (or opened in Details): the poster goes, its cabinet comes */
    float go = 0.0f;
    const int sel = selected_game();
    if (g && sel >= 0 && g == &app.library.games[sel])
        go = poster_go();
    else if (sel >= 0)
    {
        /* the others fade out as the selected game's cabinet comes (its kind asked only then: see below) */
        const float others = poster_go();
        if (others > 0.0f && poster_detail_kind(&app.library.games[sel]) >= 0)
            tint = (tint & 0x00ffffffu) | (uint32_t)(((tint >> 24) & 0xffu) * (1.0f - others)) << 24;
        if (!(tint >> 24))
            return;
    }
    /* with no cabinet or logo to give way to, the poster itself comes forward instead */
    /* (asked only while it comes: art_get loads the picture, and every poster on the shelf asking for two would
     * churn the art cache's slots, loading pictures again each frame) */
    const int detail_kind = go > 0.0f ? poster_detail_kind(g) : -1;
    const bool cabinet = detail_kind >= 0;
    const float keep = cabinet ? 1.0f - go : 1.0f, zoom = cabinet ? 1.0f : 1.0f + 0.2f * go;
    const uint32_t ta = (uint32_t)(((tint >> 24) & 0xffu) * keep);
    const uint32_t ptint = (tint & 0x00ffffffu) | ta << 24;
    int tw = 0, th = 0;
    if (tex)
        plat_texture_size(tex, &tw, &th);
    /* every picture the same size: a 4:3 screen (the title screens), centred on the screen's middle as the
     * selected one is; one of another shape (picked by hand) fitted inside it */
    const float box = fminf(h * 0.94f * case3d_snap_stretch() * POSTER_SCALE * zoom, POSTER_MAX_H);
    const float box_w = box * (4.0f / 3.0f);
    const float aspect = tex && th > 0 && tw > 0 ? (float)tw / (float)th : 4.0f / 3.0f;
    const bool fill = aspect > 1.15f && aspect < 1.6f;
    /* a wide one (the Multi 32's two screens): the box's width, black above and below, the same size as the rest */
    const bool wide = tex && aspect >= 1.6f;
    const float pw = fill || wide ? box_w : fminf(box_w, box * aspect), ph = fill || wide ? box : pw / aspect;
    const float mid = plat_height() * 0.5f + POSTER_DROP;
    table = mid + ph * 0.5f;
    const float top = table - ph;
    if (ta > 0)
    {
        poster_persp = ph; /* (the shadow and the made-up poster's parts turn as the picture does) */
        /* a slight drop shadow: layers a little larger each, a little lower, fading out */
        const uint32_t sa = (ta * 22u) / 255u;
        for (int i = 6; i >= 1; --i)
        {
            const float grow = i * 3.0f, drop = 10.0f + i * 1.5f;
            poster_quad(NULL, cx, mid, -pw * 0.5f - grow, pw * 0.5f + grow, top - grow + drop, table + grow + drop,
                        yaw, (sa << 24) | 0x000000u, false, 0.0f);
        }
        if (tex && wide)
        {
            const float pic = pw / aspect;
            poster_quad(NULL, cx, mid, -pw * 0.5f, pw * 0.5f, top, table, yaw, poster_tinted(0xff000000u, ptint), false,
                        0.0f);
            poster_quad(tex, cx, mid, -pw * 0.5f, pw * 0.5f, mid - pic * 0.5f, mid + pic * 0.5f, yaw, ptint, false, 0.0f);
        }
        else if (tex)
            poster_quad(tex, cx, mid, -pw * 0.5f, pw * 0.5f, top, table, yaw, ptint, false, 0.0f);
        else
        {
            /* made from its name, turned like the pictures: a dark sheet in a darker edge, a band of the theme's
             * colour, ARCADE, the name, the maker and the year (the words flat, narrowed as it turns) */
            const float w = pw * fmaxf(0.3f, fabsf(cosf(yaw))), frame = fmaxf(3.0f, ph * 0.018f);
            poster_quad(NULL, cx, mid, -pw * 0.5f - frame, pw * 0.5f + frame, top - frame, table + frame, yaw,
                        poster_tinted(0xff0b0b0eu, ptint), false, 0.0f);
            poster_quad(NULL, cx, mid, -pw * 0.5f, pw * 0.5f, top, table, yaw, poster_tinted(0xff17151cu, ptint),
                        false, 0.0f);
            poster_quad(NULL, cx, mid, -pw * 0.5f, pw * 0.5f, top + ph * 0.10f, top + ph * 0.17f, yaw,
                        poster_tinted(TH_FOCUS | 0xff000000u, ptint), false, 0.0f);
            const float inner = w * 0.84f;
            if (inner > 40.0f)
            {
                text_draw_fit(cx, top + ph * 0.105f, ph * 0.045f, FONT_BOLD, poster_tinted(0xff0b0b0eu, ptint),
                              ALIGN_CENTER, inner, "ARCADE");
                char a[128], b[128];
                const float size = ph * 0.075f;
                const int lines = split_two_lines(size, FONT_BOLD, inner, g ? display_title(g) : "", a, b, sizeof(a));
                const float ty = top + ph * (lines == 2 ? 0.36f : 0.42f);
                text_draw_fit(cx, ty, size, FONT_BOLD, poster_tinted(0xfff4f1eau, ptint), ALIGN_CENTER, inner, a);
                if (lines == 2)
                    text_draw_fit(cx, ty + size * 1.2f, size, FONT_BOLD, poster_tinted(0xfff4f1eau, ptint),
                                  ALIGN_CENTER, inner, b);
                if (g && (g->maker[0] || g->year))
                {
                    char made[96];
                    if (g->maker[0] && g->year)
                        snprintf(made, sizeof(made), "%s  \xc2\xb7  %d", g->maker, g->year);
                    else if (g->maker[0])
                        str_copy(made, sizeof(made), g->maker);
                    else
                        snprintf(made, sizeof(made), "%d", g->year);
                    text_draw_fit(cx, top + ph * 0.84f, ph * 0.04f, FONT_REGULAR, poster_tinted(0xffb8b2c4u, ptint),
                                  ALIGN_CENTER, inner, made);
                }
            }
        }
    }
    poster_persp = 0.0f;
    if (cabinet)
    {
        /* its cabinet: from the poster's middle, growing from 60 % to 1.2 times the poster's height as it comes
         * (kept on the screen, under the title and over the hints) */
        PlatTexture *board = art_get(g, detail_kind);
        if (board)
        {
            int bw = 1, bh = 1;
            plat_texture_size(board, &bw, &bh);
            const float size = fminf(ph * (0.6f + 0.6f * go), plat_height() * 0.6f), sc = fminf(size / bh, size * 1.3f / bw);
            const float dw = bw * sc, dh = bh * sc;
            const uint32_t ba = (uint32_t)(((tint >> 24) & 0xffu) * go);
            plat_draw_texture(board, cx - dw * 0.5f, mid - dh * 0.5f, dw, dh, (tint & 0x00ffffffu) | ba << 24, true);
        }
    }
    if (selected && go < 0.5f)
        draw_ach_badge(g, cx + pw * 0.5f, table, 20);
}
#elif defined(STATION_STEREO)
/* a colour darkened as the shelf's tint darkens a case beside the selected one */
static uint32_t poster_tinted(uint32_t argb, uint32_t tint)
{
    uint32_t out = 0;
    for (int shift = 0; shift < 32; shift += 8)
        out |= ((((argb >> shift) & 0xffu) * ((tint >> shift) & 0xffu)) / 255u) << shift;
    return out;
}

static int split_two_lines(float size, int weight, float maxw, const char *s, char *a, char *b, size_t n);

/* StereoStation: an arcade game stands on the shelf as a poster in a thin black frame, as tall as a Master System snap
 * case: its flyer (the cover art), or, with none, one made from its name, maker and year. Turned like the cases beside the
 * selected one, in the same perspective (case3d.c's camera, 95 units from a case ~90 high). As it starts (or Triangle
 * opens it in Details), it fades out as the game's cabinet (its "support" art, ART_DISC) fades and grows in; with no
 * cabinet picture, it grows towards the screen instead.
 * `table`: where its bottom stands; `h`: a square case's height there */
#define POSTER_STRIPS 12

/* Details' Triangle: an arcade game has nothing to open but its cabinet's picture (the "support" art), which few have */
static bool poster_has_cabinet(const Game *g)
{
    return g && (art_get(g, ART_DISC) != NULL || art_pending(g, ART_DISC));
}

/* a quad of the poster's plane, turned by `yaw` about its middle: x from x0 to x1 (pixels from its middle), y from top to
 * bottom (pixels), in strips so the picture's perspective holds; `mirror`: its reflection below the bottom edge */
static void poster_quad(PlatTexture *tex, float cx, float mid, float x0, float x1, float top, float bottom, float yaw,
                        uint32_t argb, bool mirror, float reach)
{
    const float c = cosf(yaw), sn = sinf(yaw), dist = (bottom - top) * 1.05f;
    PlatVertex v[POSTER_STRIPS * 6];
    int n = 0;
    const uint32_t rgb = argb & 0x00ffffffu, a = (argb >> 24) & 0xffu, near_a = (uint32_t)(a * 0.36f);
    for (int i = 0; i < POSTER_STRIPS; ++i)
    {
        float xs[2], ys0[2], ys1[2], us[2];
        for (int e = 0; e < 2; ++e)
        {
            const float f = (float)(i + e) / POSTER_STRIPS, x = x0 + (x1 - x0) * f;
            const float px = x * c, pz = -x * sn, persp = dist / (dist - pz);
            xs[e] = cx + px * persp;
            const float ht = (mid - top) * persp, hb = (bottom - mid) * persp;
            if (mirror)
            {
                ys0[e] = mid + hb + 4.0f;
                ys1[e] = ys0[e] + (ht + hb) * reach;
            }
            else
            {
                ys0[e] = mid - ht;
                ys1[e] = mid + hb;
            }
            us[e] = f;
        }
        const float vt = mirror ? 1.0f : 0.0f, vb = mirror ? 1.0f - reach : 1.0f;
        const uint32_t ct = mirror ? rgb | near_a << 24 : argb, cb = mirror ? rgb : argb;
        const PlatVertex q[6] = {{xs[0], ys0[0], us[0], vt, ct}, {xs[1], ys0[1], us[1], vt, ct},
                                 {xs[1], ys1[1], us[1], vb, cb}, {xs[0], ys0[0], us[0], vt, ct},
                                 {xs[1], ys1[1], us[1], vb, cb}, {xs[0], ys1[0], us[0], vb, cb}};
        memcpy(v + n, q, sizeof(q));
        n += 6;
    }
    plat_draw_mesh(tex, v, n, NULL, 0);
}

static void draw_poster(PlatTexture *tex, const Game *g, float cx, float table, float h, float yaw, uint32_t tint,
                        bool selected)
{
    case3d_skip(); /* (the case's launch or scan set for it: no case is drawn) */
    if (tex == no_cover_icon())
        tex = NULL;
    /* the selected game starting (or opened in Details): the poster goes, its cabinet comes */
    float go = 0.0f;
    const int sel = selected_game();
    if (g && sel >= 0 && g == &app.library.games[sel])
    {
        if (S.launch_t > 0.0f)
            go = fminf(S.launch_t / 0.9f, 1.0f);
        go = fmaxf(go, S.case_open_t);
    }
    go = go * go * (3.0f - 2.0f * go);
    /* with no cabinet picture to give way to, the poster itself comes forward instead */
    const bool cabinet = go > 0.0f && poster_has_cabinet(g);
    const float keep = cabinet ? 1.0f - go : 1.0f, zoom = cabinet ? 1.0f : 1.0f + 0.45f * go;
    const uint32_t ta = (uint32_t)(((tint >> 24) & 0xffu) * keep);
    const uint32_t ptint = (tint & 0x00ffffffu) | ta << 24;
    int tw = 0, th = 0;
    if (tex)
        plat_texture_size(tex, &tw, &th);
    const float aspect = tex && th > 0 ? fminf(1.0f, fmaxf(0.55f, (float)tw / (float)th)) : 0.7f; /* a flyer's shape */
    const float mid = table - h * 0.94f * case3d_snap_stretch() * 0.5f; /* (where it stands; it grows from there) */
    const float ph = h * 0.94f * case3d_snap_stretch() * zoom, pw = ph * aspect;
    table = mid + ph * 0.5f;
    const float top = table - ph, frame = fmaxf(3.0f, ph * 0.018f);
    if (ta > 0)
    {
        if (tex)
        {
            poster_quad(NULL, cx, mid, -pw * 0.5f - frame, pw * 0.5f + frame, top - frame, table + frame, yaw,
                        poster_tinted(0xff0b0b0eu, ptint), false, 0.0f);
            poster_quad(tex, cx, mid, -pw * 0.5f, pw * 0.5f, top, table, yaw, ptint, false, 0.0f);
            if (reflections_on())
                poster_quad(tex, cx, mid, -pw * 0.5f, pw * 0.5f, top, table, yaw, ptint, true, 0.40f);
        }
        else
        {
            /* made from its name (flat, narrowed as it turns): a dark sheet, a band of the theme's colour, ARCADE, the
             * name, the maker and the year */
            const float w = pw * fmaxf(0.3f, fabsf(cosf(yaw))), x = cx - w * 0.5f;
            const StereoTitleInfo *info = g ? stereo_title_info(g->path) : NULL;
            draw_rrect(x - frame, top - frame, w + frame * 2, ph + frame * 2, 4, poster_tinted(0xff0b0b0eu, ptint));
            draw_rrect(x, top, w, ph, 2, poster_tinted(0xff17151cu, ptint));
            draw_rrect(x, top + ph * 0.10f, w, ph * 0.07f, 0, poster_tinted(TH_FOCUS | 0xff000000u, ptint));
            const float inner = w * 0.84f;
            if (inner > 40.0f)
            {
                text_draw_fit(cx, top + ph * 0.105f, ph * 0.045f, FONT_BOLD, poster_tinted(0xff0b0b0eu, ptint),
                              ALIGN_CENTER, inner, "ARCADE");
                char a[128], b[128];
                const float size = ph * 0.075f;
                const int lines = split_two_lines(size, FONT_BOLD, inner, g ? display_title(g) : "", a, b, sizeof(a));
                const float ty = top + ph * (lines == 2 ? 0.36f : 0.42f);
                text_draw_fit(cx, ty, size, FONT_BOLD, poster_tinted(0xfff4f1eau, ptint), ALIGN_CENTER, inner, a);
                if (lines == 2)
                    text_draw_fit(cx, ty + size * 1.2f, size, FONT_BOLD, poster_tinted(0xfff4f1eau, ptint),
                                  ALIGN_CENTER, inner, b);
                if (info)
                {
                    char made[96];
                    snprintf(made, sizeof(made), "%s  \xc2\xb7  %d", info->developer, info->year);
                    text_draw_fit(cx, top + ph * 0.84f, ph * 0.04f, FONT_REGULAR, poster_tinted(0xffb8b2c4u, ptint),
                                  ALIGN_CENTER, inner, made);
                }
            }
        }
    }
    if (cabinet)
    {
        /* its cabinet: from the poster's middle, growing from 60 % to the poster's height as it comes */
        PlatTexture *board = art_get(g, ART_DISC);
        if (board)
        {
            int bw = 1, bh = 1;
            plat_texture_size(board, &bw, &bh);
            const float size = ph * (0.6f + 0.4f * go), s = fminf(size / bh, size * 1.3f / bw);
            const float dw = bw * s, dh = bh * s;
            const uint32_t ba = (uint32_t)(((tint >> 24) & 0xffu) * go);
            plat_draw_texture(board, cx - dw * 0.5f, mid - dh * 0.5f, dw, dh, (tint & 0x00ffffffu) | ba << 24, true);
        }
    }
    if (selected && go < 0.5f)
        draw_ach_badge(g, cx + pw * 0.5f, table, 20);
}
#endif

/* `h`: the height of the case's place on the shelf (COVER_H at the front), `cy` its middle */
static void draw_case(PlatTexture *tex, const Game *g, float cx, float cy, float h, float yaw, float pitch,
                      uint32_t tint, bool selected)
{
    if (!tex && no_cover_icon())
        tex = no_cover_icon();
    const float place_h = h; /* (smaller: further along the shelf) */
    case3d_style(station_case_style());
    case3d_size_mode(app.global.case_size);
#if defined(STATION_BOXES)
    const float table = cy + h * (BOX_SHELF_H * 0.5f); /* a box (BOX_SHELF_H high) in the row's middle */
#else
    const float table = cy + h * 0.5f + CASE_DROP * h / COVER_H; /* where every case stands */
#endif
    h *= case_base();                                          /* a square case's height */
    h *= details_grow_next;                                    /* Details: the selected case larger (details_grow) */
    details_grow_next = 1.0f;
    cy = table - h * 0.5f;
    const float w = h * case3d_aspect();
    case3d_lighting(app.global.case_lighting);
    case3d_floor_shadow(theme.faint_floor_shadow ? 0.45f : 1.0f); /* Grayrat, Saturn: a fainter patch on the floor */
    case3d_matte(tex == no_cover_icon()); /* the picture of a game without a cover is lit like paper */
#if defined(STATION_ARCADE_SHELF)
    (void)w, (void)pitch;
    draw_poster(tex, g, cx, table, h * poster_grow_next, yaw, tint, selected);
    poster_grow_next = 1.0f;
    return;
#endif
#if defined(STATION_BOXES)
    /* CycleStation: its cardboard box, a Super Famicom cartridge coming out of a Japanese game's */
#if defined(STATION_VB)
    case3d_box(1); /* RedStation: a Virtual Boy box, its cartridge */
#else
    case3d_box(g && region_of(g) == 3 ? 2 : 1);
#endif
#endif
#if defined(STATION_MD)
    /* MegaStation: a cartridge in its black snap case, a cartridge coming out of it; a disc in its jewel (or tall) case */
    if (g)
    {
        const int media = library_media(g);
        case3d_cartridge(media == LIBRARY_MD_CART ? 1 : media == LIBRARY_MD_32X ? 2 : 0);
    }
#endif
#if defined(STATION_STEREO)
    /* StereoStation: a Master System game in its snap case; an NES or Famicom game in its box, a Disk System game in its
     * case, each at its real size beside the snap cases, on the same table line */
    {
        const int kind = stereo_case_kind(g);
        if (kind == 5)
        {
            draw_poster(tex, g, cx, table, h, yaw, tint, selected);
            return;
        }
        if (kind == 1)
        {
            case3d_cartridge(3);
            h *= 0.94f; /* a snap case, the tallest: its top clear of the title's tags when it's the selected one */
            cy = table - h * 0.5f;
        }
        else
        {
            case3d_box(kind == 2 ? 1 : kind == 3 ? 2 : 3);
            h *= case3d_box_fit();
            if (kind == 4)
                h *= 1.12f; /* a Disk System case, small beside the boxes: a little larger than its real size */
            cy = table - h * 0.5f;
        }
    }
#endif
#if defined(STATION_STUB)
    /* StubStation: the cartridge cases' tests. A snap case stands as a case does; a cardboard box, wider than a case, is
     * drawn as wide as one (the shelf spaces cases), on the same table line. */
    {
        const int kind = stub_case_kind(g);
        if (kind == 1 || kind == 2)
            case3d_cartridge(kind);
        else if (kind == 3 || kind == 4)
        {
            case3d_box(kind - 2);
            h *= case3d_box_fit();
            cy = table - h * 0.5f; /* its bottom where a case's is (both stand on the model's floor) */
        }
    }
#endif
    /* the selected game's disc or cartridge: its scan when another frontend's art beside the game has one (art.c,
     * ART_DISC: Skraper's "support"), else the drawn one; its box back and spine likewise, when Settings > Library asks */
    if (selected && g)
    {
        case3d_disc_art(art_get(g, ART_DISC));
        case3d_case_art(app.global.art_backs ? art_get(g, ART_BACK) : NULL,
                        app.global.art_spines ? art_get(g, ART_SPINE) : NULL);
#if defined(STATION_BOXES) && !defined(STATION_VB)
        /* CycleStation: the box's top end too, with the spines (RedStation's: the left side alone, the rest plain) */
        case3d_top_art(app.global.art_spines ? art_get(g, ART_TOP) : NULL);
#endif
        if (S.round > 0.001f)
        {
            /* Box backs: turned round (L3), the way the right stick had it turning */
            case3d_turn_round();
            yaw += S.flip_dir * 3.14159265f * S.round;
        }
    }
    /* in the PS VR2 headset's 3D shelf, the cases beside the middle one stand further back */
    case3d_stereo_push(SHELF_DEPTH_PX * fmaxf(0.0f, 1.0f - place_h / COVER_H));
    case3d_draw(tex, cx, cy, h, yaw, pitch, tint, reflections_on());
    if (selected)
    {
        if (!tex && fabsf(yaw) < 0.3f)
            text_draw_fit(cx, cy - 16, 24, FONT_BOLD, TH_TEXT_DIM, ALIGN_CENTER, w - 120, display_title(g));
        draw_ach_badge(g, cx + w * 0.5f, table, 20);
    }
}

static void draw_cover(PlatTexture *tex, const Game *g, float cx, float cy, float h, float squeeze,
                       uint32_t tint, bool selected)
{
    int tw = 1, th = 1;
    plat_texture_size(tex, &tw, &th);
    float aspect = tex ? (float)tw / th : no_cover_icon() ? no_cover_aspect() : 0.88f;
    float w = h * aspect * squeeze, x = cx - w * 0.5f, y = cy - h * 0.5f;
    if (selected)
    {
        /* Classic, Neon Arcade, Grayrat and Saturn: no shadow, glow or border around the selected cover (the other themes keep theirs) */
        if (!theme.plain_selection)
        {
            draw_rrect(x - 10, y + 14, w + 20, h + 6, 18, 0x60000000u); /* shadow */
            if (theme.backdrop == BACKDROP_GRID) /* a neon glow */
                draw_rrect_outline(x - 14, y - 14, w + 28, h + 28, 20, 6, (theme.cover_outline & 0xffffffu) | 0x50000000u);
            draw_rrect_outline(x - 7, y - 7, w + 14, h + 14, 14, 4, theme.cover_outline);
        }
    }
    if (tex) /* flat covers are opaque: a plain copy is much cheaper than blending */
    {
        plat_draw_texture(tex, x, y, w, h, tint, false /* app.global.cover_style == COVER_BOX3D */);
        if (reflections_on()) /* every cover, with the GPU interface only */
            draw_cover_reflection(tex, x, y, w, h, tint);
    }
    else if (no_cover_icon())
    {
        plat_draw_texture(no_cover_icon(), x, y, w, h, tint, false);
        if (reflections_on())
            draw_cover_reflection(no_cover_icon(), x, y, w, h, tint);
    }
    else
    {
        draw_rrect(x, y, w, h, 10, TH_CARD);
        text_draw_fit(cx, cy - 16, 24, FONT_BOLD, TH_TEXT_DIM, ALIGN_CENTER, w - 24, display_title(g));
    }
    if (selected)
        draw_ach_badge(g, x + w, y + h, 20);
}

/* One sentence in at most two lines of width `maxw`: broken at a space or after a Japanese full stop, as late as fits.
 * Returns how many lines (1 or 2); `b` is empty for one. */
static int split_two_lines(float size, int weight, float maxw, const char *s, char *a, char *b, size_t n)
{
    str_copy(a, n, s);
    b[0] = '\0';
    if (text_width(size, weight, s) <= maxw)
        return 1;
    size_t best = 0, len = strlen(s);
    char probe[256];
    for (size_t i = 1; i < len && i < sizeof(probe) - 1; ++i)
    {
        bool at_space = s[i] == ' ';
        bool after_stop = i >= 3 && (unsigned char)s[i - 3] == 0xe3 && (unsigned char)s[i - 2] == 0x80 &&
                          (unsigned char)s[i - 1] == 0x82; /* the Japanese full stop */
        if (!at_space && !after_stop)
            continue;
        memcpy(probe, s, i);
        probe[i] = '\0';
        if (text_width(size, weight, probe) <= maxw)
            best = i;
    }
    if (!best)
        return 1;
    memcpy(a, s, best);
    a[best] = '\0';
    str_copy(b, n, s + best + (s[best] == ' ' ? 1 : 0));
    return 2;
}

#define SPLASH_TIME 1.8f /* Supermodel: the name as the app opens, seconds */
#define SPLASH_FADE 0.6f /* the last of them, fading out */
#define DETAILS_TEXT_END 436 /* Details: where the line about the game stops, the screenshot under it */
static void draw_details(const Game *g, float t)
{
    if (t <= 0.0f)
        return;
    float ease = 1.0f - (1.0f - t) * (1.0f - t);
    float w = 620, x = plat_width() - (w + 48) * ease, y = 130, h = 830;
    draw_rrect(x, y, w, h, TH_RADIUS, argb_alpha(TH_CARD_A(theme.light ? 0xff : 0xf2), t));
    text_draw_fit(x + 40, y + 34, 32, FONT_BOLD, argb_alpha(TH_TEXT, t), ALIGN_LEFT, w - 80, display_title(g));
    GameStats *st = stats_get(g->id);
    char played[48] = "", when[48] = "", ach[48] = "", discs[16];
    if (st)
    {
        stats_format_time(st->seconds, played, sizeof(played));
        stats_format_when(st->last_played, when, sizeof(when));
        if (st->ach_unlocked >= 0 && st->ach_total > 0)
            snprintf(ach, sizeof(ach), "%d / %d", st->ach_unlocked, st->ach_total);
    }
    snprintf(discs, sizeof(discs), "%d", g->discs);
    /* where the game is read from: the games folder holding its own folder, e.g. /data/SwanStationPS5/games */
    char where[SwanStationPS5_PATH_MAX];
    str_copy(where, sizeof(where), g->folder);
#if !defined(STATION_ARCADE_SHELF) /* (Supermodel's: the ROMs folder itself, as the shelf's tag says) */
    {
        char *last = strrchr(where, '/');
        if (last && strcmp(last + 1, "games") != 0 && strcmp(last + 1, SwanStationPS5_TITLE) != 0 &&
            strcmp(last + 1, "PSXS5") != 0)
            *last = '\0'; /* a game's own folder: its parent is the games folder */
    }
#endif
    /* what DuckStation's database knows: genre, release, players */
    const GameInfo *info = gamedb_get(g->serial);
    char released[160] = "", players[48] = "";
    if (info && info->year)
        snprintf(released, sizeof(released), info->developer[0] ? "%d  \xc2\xb7  %s" : "%d", info->year, info->developer);
    if (info && info->max_players > 1)
        snprintf(players, sizeof(players), tr(info->flags & GDB_MULTITAP ? "1 to %d (multitap)" : "1 to %d"),
                 info->max_players);
    else if (info && info->max_players == 1)
        str_copy(players, sizeof(players), "1");
    /* where its cover came from: the player's pick, beside the game, scraped art on the share, or downloaded */
    static const char *const COVER_FROM[] = {"None yet", "Your pick", "Beside the game", "Scraped art (beside the game)",
                                             "The covers folder", "Downloaded (libretro-thumbnails)"};
    const int from = covers_source((int)(g - app.library.games));
    const char *cover_from = tr(COVER_FROM[from >= 0 && from <= COVER_FROM_DOWNLOAD ? from : 0]);
#if defined(STATION_EMBEDDED) || defined(STATION_ARCADE_SETS)
    /* an arcade game: its board, who made it and when, and how many versions (its sets) */
    char year[16] = "", versions[32] = "1";
    if (g->year > 0)
        snprintf(year, sizeof(year), "%d", g->year);
    {
        int sets = 0;
        for (int i = 0; g->set[0] && i < app.library.count; ++i)
            sets += !strcmp(app.library.games[i].set, g->set);
        if (sets > 1)
            snprintf(versions, sizeof(versions), "%d", sets);
    }
    (void)cover_from;
#endif
#if defined(STATION_STEREO)
    /* StereoStation: what the game is (src/core/stereo_titles.h): its maker and year, its system, its 3D */
    const StereoTitleInfo *about = stereo_title_info(g->path);
    char made[160] = "";
    if (about)
        snprintf(made, sizeof(made), "%d  \xc2\xb7  %s", about->year, about->developer);
#endif
    struct { const char *label; const char *value; int icon; } all_rows[] = {
#if defined(STATION_ARCADE_SHELF)
#if defined(STATION_NAOMI)
        {"System", g->board[0] ? g->board : tr("Unknown"), ICON_CPU},
#else
        {"Board", g->board[0] ? g->board : tr("Unknown"), ICON_CPU},
#endif
        {"Made by", g->maker[0] ? g->maker : tr("Unknown"), ICON_USER},
        {"Released", year[0] ? year : tr("Unknown"), ICON_CLOCK},
        {"Versions", versions, ICON_CARDS},
        {"Played", played[0] ? played : tr("Not yet"), ICON_HISTORY},
        {"Folder", where, ICON_FOLDER},
#else
        {"Serial", g->serial[0] ? g->serial : tr("Unknown"), ICON_CARDS},
#if defined(STATION_STEREO)
        {"Released", made[0] ? made : tr("Unknown"), ICON_CLOCK},
        {"Platform", tr(about ? about->platform : "Unknown"), ICON_DEVICE_GAMEPAD_2},
        {"3D", tr(about ? about->tech : "Unknown"), ICON_SPARKLES},
#endif
        {"Region", shelf_region_name(g), ICON_WORLD},
#if !SwanStationPS5_STATION /* the Saturn's game list has titles and product numbers only */
        {"Genre", info && info->genre[0] ? info->genre : tr("Unknown"), ICON_CATEGORY},
        {"Released", released[0] ? released : tr("Unknown"), ICON_CLOCK},
        {"Players", players[0] ? players : tr("Unknown"), ICON_USER},
#endif
        {"Played", played[0] ? played : tr("Not yet"), ICON_HISTORY},
#if SwanStationPS5_STATION /* achievements are off in this version */
        {"Discs", discs, ICON_DISC},
#else
        {"Achievements", ach[0] ? ach : tr("Unknown"), ICON_TROPHY},
#endif
        {"Folder", where, ICON_FOLDER},
        {"Cover", cover_from, ICON_PHOTO},
#endif
    };
    /* no Serial row for a system without serials (unless the game's name carried one), no Discs row for a cartridge */
    struct { const char *label; const char *value; int icon; } rows[sizeof(all_rows) / sizeof(all_rows[0])];
    int row_count = 0;
    for (size_t i = 0; i < sizeof(all_rows) / sizeof(all_rows[0]); ++i)
    {
        if (!strcmp(all_rows[i].label, "Serial") && !shows_serial(g))
            continue;
        if (!strcmp(all_rows[i].label, "Discs") && launch_is_cart((int)(g - app.library.games)))
            continue;
#if defined(STATION_STEREO)
        if (!strcmp(all_rows[i].label, "Discs"))
            continue; /* (cartridges and disks: the pill under its name says which) */
        if (!strcmp(all_rows[i].label, "Region") && library_media(g) == LIBRARY_STEREO_ARCADE)
            continue; /* (an arcade game: its sets are its regions) */
#endif
        rows[row_count].label = all_rows[i].label;
        rows[row_count].value = all_rows[i].value;
        rows[row_count++].icon = all_rows[i].icon;
    }
    (void)when;
    (void)released, (void)players;
#if defined(STATION_STEREO)
    /* more rows, and a few lines about the game under them, above the pictures */
    const float row_step = 40, value_x = 230;
#else
    const float row_step = 44, value_x = 310;
#endif
    for (int i = 0; i < row_count; ++i)
    {
        float ry = y + 92 + i * row_step;
        icon_draw(rows[i].icon, x + 40, ry + 1, 26, argb_alpha(TH_FOCUS, t));
        text_draw(x + 84, ry, 22, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, t), ALIGN_LEFT, tr(rows[i].label));
        text_draw_fit(x + value_x, ry, 22, FONT_BOLD, argb_alpha(TH_TEXT, t), ALIGN_LEFT, w - value_x - 40,
                      rows[i].value);
    }
#if defined(STATION_STEREO)
    if (about)
    {
        /* word-wrapped to the panel's width, three lines at most (the last squeezed to fit) */
        const float size = 19, line = 24, maxw = w - 80;
        float ly = y + 92 + row_count * row_step + 8;
        const char *rest = tr(about->about);
        for (int l = 0; l < 3 && *rest; ++l, ly += line)
        {
            while (*rest == ' ')
                ++rest; /* (a line starts at a word, not the space before it) */
            char piece[256];
            size_t fit = strlen(rest);
            str_copy(piece, sizeof(piece), rest);
            if (l < 2 && text_width(size, FONT_REGULAR, piece) > maxw)
            {
                /* the longest run of whole words that fits; in a language written without spaces (Japanese), the
                 * longest run of characters */
                size_t best = 0, best_char = 0;
                for (size_t k = 1; rest[k] && k < sizeof(piece) - 1; ++k)
                {
                    if (((unsigned char)rest[k] & 0xC0) == 0x80)
                        continue; /* (inside a character) */
                    memcpy(piece, rest, k);
                    piece[k] = '\0';
                    if (text_width(size, FONT_REGULAR, piece) > maxw)
                        break;
                    best_char = k;
                    if (rest[k] == ' ')
                        best = k;
                }
                if (!best || i18n_get() == LANG_JA)
                    best = best_char;
                fit = best ? best : strlen(rest);
                memcpy(piece, rest, fit < sizeof(piece) - 1 ? fit : sizeof(piece) - 1);
                piece[fit < sizeof(piece) - 1 ? fit : sizeof(piece) - 1] = '\0';
            }
            text_draw_fit(x + 40, ly, size, FONT_REGULAR, argb_alpha(TH_TEXT_SOFT, t), ALIGN_LEFT, maxw, piece);
            rest += fit;
            while (*rest == ' ')
                ++rest;
        }
    }
#endif
#if defined(STATION_EMBEDDED) || defined(STATION_ARCADE_SETS)
    /* a line about the game, under the rows (wrapped, as many lines as fit above the pictures) */
    if (g->about[0])
    {
        const char *s = g->about;
        float ly = y + 92 + row_count * 44 + 6;
        const float size = 21, lw = w - 80;
        ly += 8; /* (apart from the rows) */
        while (*s && ly + size * 1.4f <= y + DETAILS_TEXT_END)
        {
            /* the longest run of whole words that fits the width (a word too long for it is cut) */
            char line[240];
            size_t fit = strlen(s);
            for (;;)
            {
                str_copy(line, fit + 1 < sizeof(line) ? fit + 1 : sizeof(line), s);
                if (fit <= 1 || text_width(size, FONT_REGULAR, line) <= lw)
                    break;
                size_t sp = fit - 1;
                while (sp > 0 && s[sp] != ' ')
                    --sp;
                fit = sp ? sp : fit - 1;
            }
            text_draw(x + 40, ly, size, FONT_REGULAR, argb_alpha(TH_TEXT_SOFT, t), ALIGN_LEFT, line);
            ly += size * 1.4f;
            s += fit;
            while (*s == ' ')
                ++s;
        }
    }
#endif
#if defined(STATION_ARCADE_SHELF)
    /* a moment of play (Skraper's screenshot): the shelf already shows the title screen */
    {
        const float ph = 300.0f, pw = ph * (4.0f / 3.0f), py = y + DETAILS_TEXT_END + 14;
        const int kinds[1] = {ART_SNAP};
        for (int k = 0; k < 1; ++k)
        {
            float px = x + (w - pw) * 0.5f;
#else
    /* the title screen and a moment of play (downloaded with the covers) */
    {
#if defined(STATION_STEREO)
        /* (low, just above the buttons: the game's lines above them, and any tips between) */
        const float pw = (w - 80 - 16) * 0.5f, ph = pw * 0.75f, py = y + h - 84 - ph;
#else
        const float pw = (w - 80 - 16) * 0.5f, ph = pw * 0.75f, py = y + 452;
#endif
        const int kinds[2] = {ART_TITLE, ART_SNAP};
        for (int k = 0; k < 2; ++k)
        {
            float px = x + 40 + k * (pw + 16);
#endif
            PlatTexture *pic = art_get(g, kinds[k]);
            draw_rrect(px, py, pw, ph, TH_RADIUS_SMALL, argb_alpha(TH_BG_DEEP, t));
            if (pic)
            {
                int tw, th;
                plat_texture_size(pic, &tw, &th);
                float s = fminf(pw / tw, ph / th), dw = tw * s, dh = th * s;
                plat_draw_texture(pic, px + (pw - dw) * 0.5f, py + (ph - dh) * 0.5f, dw, dh,
                                  argb_alpha(0xffffffffu, t), true);
            }
            else
                icon_draw(art_pending(g, kinds[k]) ? ICON_DOWNLOAD : ICON_PHOTO, px + pw * 0.5f - 18,
                          py + ph * 0.5f - 18, 36, argb_alpha(TH_TEXT_DIM, t * 0.6f));
        }
    }
    /* tips: worked out once per game (they read files), with its own settings */
    static char tips[3][TIP_LEN];
    static int tip_count;
    static const Game *tips_game;
    if (g != tips_game)
    {
        tips_game = g;
        Settings s;
        char own[SwanStationPS5_PATH_MAX];
        app_game_config_path(own, sizeof(own), g);
        config_load_game(&s, &app.global, own);
        tip_count = tips_for(g, &s, tips, 3);
    }
#if defined(STATION_ARCADE_SHELF)
    tip_count = 0; /* (no room under the screenshot; and the tips are about discs and their settings) */
#endif
    for (int i = 0; i < tip_count; ++i)
    {
#if defined(STATION_STEREO)
        float ty = y + h - 84 - (w - 96) * 0.5f * 0.75f - 18 - (tip_count - i) * 34 - 10; /* over the pictures */
#else
        float ty = y + 668 + i * 34;
#endif
        icon_draw(ICON_INFO_CIRCLE, x + 40, ty + 2, 24, argb_alpha(TH_GOLD, t));
        text_draw_fit(x + 76, ty, 19, FONT_REGULAR, argb_alpha(TH_TEXT_SOFT, t), ALIGN_LEFT, w - 116, tips[i]);
    }
#if defined(STATION_ARCADE_SHELF)
    const char *pick = tr("Choose a picture");
#else
    const char *pick = tr("Choose a cover");
#endif
    if (t > 0.5f)
        draw_pad_glyph(GLYPH_SQUARE, x + 54, y + h - 46, 28);
    text_draw(x + 78, y + h - 58, 22, FONT_REGULAR, argb_alpha(TH_TEXT, t), ALIGN_LEFT, pick);
    /* beside it, on its right: Triangle opens or closes the case */
    if (!shelf_cases())
        return;
#if defined(STATION_ARCADE_SHELF)
    if (poster_detail_kind(g) < 0)
        return; /* (no cabinet or logo to show) */
#elif defined(STATION_STEREO)
    if (library_media(g) == LIBRARY_STEREO_ARCADE && !poster_has_cabinet(g))
        return; /* (no cabinet picture to show) */
#endif
    const float next = x + 78 + text_width(22, FONT_REGULAR, pick) + 56; /* where the next button's glyph goes */
    if (t > 0.5f)
        draw_pad_glyph(GLYPH_TRIANGLE, next + 14, y + h - 46, 28);
    text_draw_fit(next + 38, y + h - 58, 22, FONT_REGULAR, argb_alpha(TH_TEXT, t), ALIGN_LEFT,
                  x + w - 24 - (next + 38), tr(
#if defined(STATION_ARCADE_SHELF)
                       !S.case_open ? "Show title screen"
                       : poster_detail_kind(g) == ART_DISC ? "Show cabinet" : "Show logo"
#else
#if defined(STATION_STEREO)
                       /* an arcade game's poster: its cabinet (its "support" art: draw_poster) instead of a case */
                       library_media(g) == LIBRARY_STEREO_ARCADE ? (S.case_open ? "Hide cabinet" : "Show cabinet") :
#endif
                       (S.case_open ? "Close case" : "Open case")
#endif
                       ));
}

/* Category chips along the top; the highlight slides between them. */
static void draw_header(void)
{
    const float title_x = TH_MARGIN - 20; /* the name and version sit 20 px further left, as the chips do */
    text_draw(title_x, 40, 44, FONT_BOLD, TH_TEXT, ALIGN_LEFT, SwanStationPS5_TITLE);
    const float title_w = text_width(44, FONT_BOLD, SwanStationPS5_TITLE);
    text_draw(title_x + title_w + 14, 56, 22, FONT_REGULAR, TH_TEXT_DIM, ALIGN_LEFT, "v" SwanStationPS5_VERSION);
    const float x0 = title_x + title_w + 14 + text_width(22, FONT_REGULAR, "v" SwanStationPS5_VERSION) + 40, y = 46,
                h = 46;
    /* the chips have the row to the right edge (the filter, L2, is in the hints at the bottom) */
    const float view_w = plat_width() - TH_MARGIN - x0;

    /* the chips laid out from 0; when they do not fit, the row slides like a carousel to keep the chosen one in view */
    float cx[CAT_COUNT], cw[CAT_COUNT], pos = 0, sel_x = 0, sel_w = 0;
    char labels[CAT_COUNT][64];
    bool shown[CAT_COUNT];
    for (int i = 0; i < CAT_COUNT; ++i)
    {
        const int c = CATEGORY_ORDER[i];
        int n = category_size(c);
        shown[c] = c == CAT_ALL || n > 0;
        if (!shown[c])
            continue;
        /* the chosen tab says how many games it holds (the others only their names) */
        if (c == app.global.shelf_category)
            snprintf(labels[c], sizeof(labels[c]), "%s  %d", tr(CATEGORY_NAMES[c]), n);
        else
            str_copy(labels[c], sizeof(labels[c]), tr(CATEGORY_NAMES[c]));
        cw[c] = text_width(22, FONT_REGULAR, labels[c]) + 40;
        cx[c] = pos;
        if (c == app.global.shelf_category)
            sel_x = cx[c], sel_w = cw[c];
        pos += cw[c] + 6;
    }
    char filter_label[64] = "";
    float filter_x = 0, filter_chip_w = 0;
    if (S.filter[0])
    {
        /* the filter in force, after the categories */
        snprintf(filter_label, sizeof(filter_label), "\"%.40s\"", S.filter);
        filter_chip_w = text_width(22, FONT_REGULAR, filter_label) + 40 + 34;
        filter_x = pos + 8;
        pos = filter_x + filter_chip_w;
    }
    const float want_x = S.filter[0] ? filter_x : sel_x, want_w = S.filter[0] ? filter_chip_w : sel_w;
    float scroll_to = want_x + want_w > view_w ? want_x + want_w - view_w : 0.0f;
    const float scroll_max = pos > view_w ? pos - view_w : 0.0f;
    scroll_to = scroll_to > scroll_max ? scroll_max : scroll_to;
    anim_approach(&S.chips_scroll, scroll_to, app.dt, TH_SNAP);
    const float off = x0 - S.chips_scroll;

    plat_set_clip((int)x0 - 4, 0, (int)view_w + 8, 140);
    for (int c = 0; c < CAT_COUNT; ++c)
    {
        if (!shown[c])
            continue;
        bool on = c == app.global.shelf_category;
        if (on)
        {
            if (S.chip_w == 0)
                S.chip_x = cx[c], S.chip_w = cw[c];
            anim_approach(&S.chip_x, cx[c], app.dt, TH_SNAP);
            anim_approach(&S.chip_w, cw[c], app.dt, TH_SNAP);
            draw_rrect(off + S.chip_x, y, S.chip_w, h, h * 0.5f, TH_TEXT);
        }
        text_draw(off + cx[c] + 20, y + 11, 22, FONT_REGULAR, on ? TH_BG : TH_HINT, ALIGN_LEFT, labels[c]);
    }
    if (S.filter[0])
    {
        draw_rrect_outline(off + filter_x, y, filter_chip_w, h, h * 0.5f, 3, TH_FOCUS);
        icon_draw(ICON_SEARCH, off + filter_x + 18, y + 11, 24, TH_FOCUS);
        text_draw(off + filter_x + 54, y + 11, 22, FONT_REGULAR, TH_TEXT, ALIGN_LEFT, filter_label);
    }
    plat_set_clip(0, 0, 0, 0);

    /* account and clock, bottom right, just above the divider line over the hints */
    const float dy = TH_HINT_Y - 126;
    char clock_text[16];
    plat_clock(clock_text, sizeof(clock_text)); /* the console's time zone and 12/24 h */
    float rx = plat_width() - TH_MARGIN;
    text_draw(rx, 53 + dy, 24, FONT_REGULAR, TH_TEXT_SOFT, ALIGN_RIGHT, clock_text);
    rx -= text_width(24, FONT_REGULAR, clock_text) + 32;
    if (update_state() == UPDATE_AVAILABLE || update_state() == UPDATE_INSTALLED)
    {
        char up[64];
        snprintf(up, sizeof(up), tr(update_state() == UPDATE_INSTALLED ? "Restart for %s" : "Update %s"),
                 update_version());
        float uw = text_width(20, FONT_BOLD, up) + 64;
        draw_rrect(rx - uw, 44 + dy, uw, 46, 23, 0xff2a2410u);
        icon_draw(ICON_DOWNLOAD, rx - uw + 14, 52 + dy, 30, TH_GOLD);
        text_draw(rx - uw + 50, 56 + dy, 20, FONT_BOLD, TH_GOLD, ALIGN_LEFT, up);
        rx -= uw + 24;
    }
    if (profiles_count() > 1)
    {
        const char *name = profiles_name(profiles_current());
        float pw = text_width(22, FONT_BOLD, name) + 66;
        draw_rrect(rx - pw, 44 + dy, pw, 46, 23, TH_PILL);
        icon_draw(ICON_USER, rx - pw + 14, 52 + dy, 28, TH_FOCUS);
        text_draw(rx - pw + 50, 56 + dy, 22, FONT_BOLD, TH_TEXT, ALIGN_LEFT, name);
        rx -= pw + 24;
    }
    if (ra_user()[0])
    {
        char who[96];
        snprintf(who, sizeof(who), "%s  \xc2\xb7  %u", ra_user(), ra_user_score());
        text_draw(rx, 53 + dy, 24, FONT_REGULAR, TH_TEXT_SOFT, ALIGN_RIGHT, who);
        rx -= text_width(24, FONT_REGULAR, who) + 38;
        icon_draw(ICON_TROPHY, rx, 52 + dy, 30, TH_GOLD);
    }
}

/* How many players the game takes, from assets/<prefix>-players-index.txt (tools/make-players-index.py: libretro's
 * lists, "<name>.<players>", matched like the picture lists), or an arcade game's list; 0 when unknown (no list for
 * the system, or no match).
 * Worked out once a game, as the shelf first shows it. */
static int players_of(const Game *g)
{
#if defined(STATION_ARCADE_SHELF) || defined(STATION_ARCADE)
    /* an arcade game: its cabinet's, from the game list (as its controls) */
    ArcadeGame info;
    memset(&info, 0, sizeof(info));
    return arcade_game_info(g->path, &info) ? info.players : 0;
#else
#if defined(STATION_PCE)
    static const char *const LISTS[LIBRARY_MEDIA_COUNT] = {"pce", "pcecd", "sgx"};
#elif defined(STATION_MD)
    static const char *const LISTS[LIBRARY_MEDIA_COUNT] = {"md", NULL, "32x", NULL}; /* (none for the Sega CD's) */
#elif defined(STATION_STEREO)
    static const char *const LISTS[LIBRARY_MEDIA_COUNT] = {"sms", "nes", "fds", NULL}; /* (none for the arcade's) */
#elif defined(STATION_ART_PREFIX) && !defined(STATION_ARCADE_SHELF)
    static const char *const LISTS[LIBRARY_MEDIA_COUNT] = {STATION_ART_PREFIX}; /* CycleStation, RedStation */
#else
    static const char *const LISTS[LIBRARY_MEDIA_COUNT] = {NULL}; /* the Saturn's: no list */
#endif
    static signed char *known; /* by game: -1 not looked up yet */
    static const Game *games;
    static int count;
    const int i = (int)(g - app.library.games);
    if (games != app.library.games || count != app.library.count)
    {
        free(known);
        count = app.library.count;
        games = app.library.games;
        known = count > 0 ? malloc((size_t)count) : NULL;
        if (known)
            memset(known, -1, (size_t)count);
    }
    if (!known || i < 0 || i >= count)
        return 0;
    if (known[i] < 0)
    {
        known[i] = 0;
        const int media = library_media(g);
        const char *list = media >= 0 && media < LIBRARY_MEDIA_COUNT ? LISTS[media] : NULL;
        char asset[64], name[256];
        if (list)
        {
            snprintf(asset, sizeof(asset), "%s-players-index.txt", list);
            if (cheats_best_in_index(g, asset, name, sizeof(name)))
            {
                const char *dot = strrchr(name, '.');
                const int n = dot ? atoi(dot + 1) : 0;
                known[i] = (signed char)(n > 0 && n < 100 ? n : 0);
            }
        }
    }
    return known[i];
#endif
}

static void draw_info(const Game *g, float alpha)
{
    GameStats *st = stats_get(g->id);
    /* default layout: the title, then the tags, both above the cover (its reflection below stays clear);
     * Record Shelf: both below */
    const bool spines = theme.layout == LAYOUT_SPINES;
    /* YmirStation: higher over the shelf's cases, for the tall ones */
    const float lift = !spines && shelf_cases() && !STATION_BOX_CASES &&
                               (app.global.case_size != 1 || STATION_SQUARE_CASES || station_case_style() != 0)
                           ? CASE_LIFT
                           : 0.0f;
    const float title_y = spines ? 730 : flow_y() - COVER_H * 0.5f - 120 - lift - TITLE_SHIFT;
    const float tags_y = spines ? 814 : flow_y() - COVER_H * 0.5f - 62 - lift - TITLE_SHIFT;
    float tw = text_width(52, FONT_BOLD, display_title(g));
    if (st && st->favorite)
        icon_draw(ICON_STAR, CENTER_X - fminf(tw, 1500) * 0.5f - 52, title_y + 10, 40,
                  argb_alpha(TH_GOLD, alpha));
    text_draw_fit(CENTER_X, title_y, 52, FONT_BOLD, argb_alpha(TH_TEXT, alpha), ALIGN_CENTER, 1500,
                  display_title(g));

    /* tags: region, discs and players; play time and last played on Recently played only (Details has all of them: the serial,
     * the play time, when it was last played and where it's loaded from) */
    char discs[32], played[48] = "", played_tag[64] = "", when[48] = "";
    snprintf(discs, sizeof(discs), tr(g->discs == 1 ? "%d disc" : "%d discs"), g->discs);
#if defined(STATION_PCE)
    /* TurboStation: a card says so */
    if (library_media(g) != 1)
        str_copy(discs, sizeof(discs), tr(library_media(g) == 2 ? "SuperGrafx card" : "HuCard"));
#elif defined(STATION_STEREO)
    {
        /* StereoStation: what the game comes on */
        static const char *const MEDIA[] = {"", "Master System cartridge", "NES cartridge", "Famicom cartridge",
                                            "Disk System disk", "Arcade board"};
        str_copy(discs, sizeof(discs), tr(MEDIA[stereo_case_kind(g)]));
    }
#elif defined(STATION_BOXES)
    str_copy(discs, sizeof(discs), tr("Cartridge")); /* CycleStation: every game */
#elif defined(STATION_MD)
    /* MegaStation: a cartridge says so */
    if (library_media(g) == LIBRARY_MD_CART || library_media(g) == LIBRARY_MD_32X)
        str_copy(discs, sizeof(discs), tr(library_media(g) == LIBRARY_MD_32X ? "32X cartridge" : "Cartridge"));
#elif defined(STATION_ARCADE_SHELF)
    {
        /* an arcade game: how many versions (its sets), not discs */
        int sets = 0;
        for (int i = 0; g->set[0] && i < app.library.count; ++i)
            sets += !strcmp(app.library.games[i].set, g->set);
        if (sets > 1)
            snprintf(discs, sizeof(discs), tr("%d versions"), sets);
        else
            str_copy(discs, sizeof(discs), tr("1 version"));
    }
#endif
    if (st && app.global.shelf_category == CAT_RECENT && !S.filter[0])
    {
        stats_format_time(st->seconds, played, sizeof(played));
        if (played[0])
            snprintf(played_tag, sizeof(played_tag), tr("Played %s"), played);
#if !defined(STATION_STEREO) /* StereoStation: no "Yesterday" pill (the details panel says when it was played) */
        stats_format_when(st->last_played, when, sizeof(when));
#endif
    }
    char source[64] = "", players[32] = "";
    const int player_count = players_of(g);
    if (player_count > 0)
        snprintf(players, sizeof(players), tr("Players: %d"), player_count);
    const char *tags[6] = {shelf_region_name(g), discs, players, played_tag, when, source};
#if defined(STATION_ARCADE_SHELF)
    /* an arcade game: its board, not a region (its sets are its regions: the version menu), and no serial; its
     * cabinet's controls in place of where it's loaded from (Details says that) */
    tags[0] = g->board;
    tags[1] = g->media; /* NaomiStation: Cartridge or GD-ROM; "" for Supermodel's (the board says it) */
    tags[2] = discs;    /* its versions */
    tags[3] = players;    /* after its versions */
    tags[4] = played_tag; /* no "last played" pill (Today, Yesterday...): the play time in its place */
    shelf_controls_tag(g, source, sizeof(source));
#elif defined(STATION_STEREO)
    if (library_media(g) == LIBRARY_STEREO_ARCADE)
        tags[0] = ""; /* an arcade game: no region (its sets are its regions: the version menu) */
#endif
    float widths[6], total = 0;
    for (int i = 0; i < 6; ++i)
        if (tags[i][0])
        {
            widths[i] = text_width(22, FONT_REGULAR, tags[i]) + 36;
            total += widths[i] + 10;
        }
        else
            widths[i] = 0;
    float x = CENTER_X - (total - 10) * 0.5f, ty = tags_y;
    for (int i = 0; i < 6; ++i)
        if (widths[i] > 0)
            x += draw_pill(x, ty, 40, 22, argb_alpha(TH_PILL_A(0xc0), alpha),
                           argb_alpha(TH_TEXT_SOFT, alpha), tags[i]) + 10;

    /* Settings > Library > Game logos: the game's logo from another frontend's art (Skraper's wheel), in the room
     * right of the name and the tags, set in from the screen's edge; none when there's too little room */
#if defined(STATION_ARCADE_SHELF)
    PlatTexture *logo = NULL; /* (the title screens below have it) */
#else
    PlatTexture *logo = app.global.art_logos && app.global.local_art ? art_get(g, ART_LOGO) : NULL;
#endif
    if (logo)
    {
        const float used = fmaxf(CENTER_X + fminf(tw, 1500) * 0.5f, CENTER_X + (total - 10) * 0.5f);
        const float x0 = used + 48.0f, x1 = plat_width() - TH_MARGIN - 48.0f;
        const float top = title_y - 16.0f, bottom = tags_y + 40.0f;
        int lw = 1, lh = 1;
        plat_texture_size(logo, &lw, &lh);
        const float box_w = fminf(x1 - x0, 440.0f), box_h = bottom - top;
        if (box_w >= 140.0f && lw > 0 && lh > 0)
        {
            const float s = fminf(box_w / lw, box_h / lh), dw = lw * s, dh = lh * s;
            plat_draw_texture(logo, x1 - box_w * 0.5f - dw * 0.5f, top + (box_h - dh) * 0.5f, dw, dh,
                              argb_alpha(0xffffffffu, alpha), true);
        }
    }

    /* achievement progress, when known */
    if (st && st->ach_unlocked >= 0 && st->ach_total > 0)
    {
        float bw = 340, bx = CENTER_X - bw * 0.5f + 20, by = spines ? ty + 70 : title_y - 28;
        icon_draw(ICON_TROPHY, bx - 46, by - 12, 30, argb_alpha(TH_GOLD, alpha));
        draw_rrect(bx, by, bw, 8, 4, argb_alpha(TH_PILL, alpha));
        float f = (float)st->ach_unlocked / st->ach_total;
        draw_rrect(bx, by, bw * (f > 1 ? 1 : f), 8, 4, argb_alpha(TH_GOLD, alpha));
        char a[32];
        snprintf(a, sizeof(a), "%d / %d", st->ach_unlocked, st->ach_total);
        text_draw(bx + bw + 16, by - 13, 22, FONT_REGULAR, argb_alpha(TH_TEXT_SOFT, alpha), ALIGN_LEFT, a);
    }
}

/* ---------------------------------------------------------------- screen */

static void storage_screen(uint32_t pressed)
{
    shelf_backdrop();
    text_draw(TH_MARGIN, 40, 44, FONT_BOLD, TH_TEXT, ALIGN_LEFT, SwanStationPS5_TITLE);
    float w = 1200, h = 300, x = CENTER_X - w * 0.5f, y = 330;
    draw_rrect(x, y, w, h, TH_RADIUS, TH_CARD_SOFT);
    icon_draw(ICON_ALERT_TRIANGLE, CENTER_X - 32, y + 40, 64, TH_GOLD);
    text_draw(CENTER_X, y + 124, 36, FONT_BOLD, TH_TEXT, ALIGN_CENTER, tr(SwanStationPS5_TITLE " can't open " SwanStationPS5_DATA_ROOT));
    text_draw_fit(CENTER_X, y + 190, 24, FONT_REGULAR, TH_TEXT_DIM, ALIGN_CENTER, w - 80,
                  app.storage_error);
    static const int glyphs[] = {GLYPH_SQUARE};
    static const char *const labels[] = {"Settings"};
    app_draw_hints(glyphs, labels, 1, NULL);
    if (pressed & BIT(BTN_SQUARE))
        app_open_settings(SCREEN_LIBRARY);
    app_draw_toast();
}

static void change_category(int step)
{
    const bool was_filtered = S.filter[0] != '\0';
    S.filter[0] = '\0'; /* choosing a category leaves the filter */
    int c = app.global.shelf_category, at = 0;
    for (int i = 0; i < CAT_COUNT; ++i)
        if (CATEGORY_ORDER[i] == c)
            at = i;
    for (int i = 0; i < CAT_COUNT; ++i)
    {
        at = (at + step + CAT_COUNT) % CAT_COUNT; /* in the chips' order */
        c = CATEGORY_ORDER[at];
        if (c == CAT_ALL || category_size(c) > 0)
            break;
    }
    if (c == app.global.shelf_category && !was_filtered)
        return;
    int keep = selected_game();
    app.global.shelf_category = c;
    build_view(keep);
    S.title_fade = 0;
    sfx_play(SFX_CLICK);
}

/* ---------------------------------------------------------------- cover picker */

/* Choose a game's cover from the images in covers/ and in the game's folder
 * (GitHub issue #1). The pick is copied to covers/custom/<key>.<ext> (library_cover_key), which
 * the cover lookup tries first; "Automatic" removes it.
 * Station: also the box art libretro-thumbnails has under names like the game's (covers_candidates), fetched into
 * covers/online/ when one is selected, to look at; and "Search online", the words typed. */
#define PICK_MAX 400
#define PICK_ROWS 11
#define PICK_ONLINE 30

static struct
{
    bool open;
    float t;
    int game;
    int count, cursor; /* entry 0 is "Automatic" (and 1 "Search online", when online_row) */
    float scroll;
    char (*files)[SwanStationPS5_PATH_MAX];
    bool unlisted; /* covers/ could not be listed (sandboxed) */
    PlatTexture *preview;
    int preview_for;
    /* online: the entries from online_from on are box art names, fetched on a thread when selected */
    bool online_row;
    int online_from;
    char online[PICK_ONLINE][200];
    char query[96];
    int found; /* box art names listed for it (-1: no list to search) */
    int confirm; /* the row Triangle was pressed on once (-1: none): pressed again there, it deletes */
    uint8_t *origin; /* each file's PICK_* (where the picture came from, beside its storage) */
} P;

enum
{
    PICK_FILE,       /* a picture as it is: in the covers folder or the game's folder */
    PICK_DOWNLOADED, /* a cover the app downloaded (covers/default, 3d, boxart) */
    PICK_SCRAPED     /* another frontend's art beside the game (covers_local_art) */
};

/* where a file is kept: a network share (/nfs/...), a USB or extended drive, or the console */
static const char *pick_storage(const char *path)
{
    if (strncmp(path, "/nfs/", 5) == 0)
        return tr("Network share");
    if (strncmp(path, "/mnt/usb", 8) == 0 || strncmp(path, "/mnt/ext", 8) == 0)
        return tr("USB drive");
    return tr("Console");
}

/* the row's tag: where its picture comes from (for "Automatic", where the cover in use came from) */
static void pick_where(int i, char *out, size_t size)
{
    out[0] = '\0';
    if (i == 0)
    {
        const Game *g = &app.library.games[P.game];
        char now[96];
        switch (covers_source(P.game))
        {
        case COVER_FROM_PICKED: str_copy(now, sizeof(now), tr("Your pick")); break;
        case COVER_FROM_BESIDE: str_copy(now, sizeof(now), pick_storage(g->folder)); break;
        case COVER_FROM_SCRAPED:
            snprintf(now, sizeof(now), "%s \xc2\xb7 %s", tr("Scraped art"), pick_storage(g->folder));
            break;
        case COVER_FROM_FOLDER: str_copy(now, sizeof(now), pick_storage(app.paths.covers)); break;
        case COVER_FROM_DOWNLOAD: str_copy(now, sizeof(now), tr("Internet")); break;
        default: str_copy(now, sizeof(now), tr("None yet")); break;
        }
        snprintf(out, size, tr("Now: %s"), now);
    }
    else if (P.files[i][0] == '\x02')
        str_copy(out, size, tr("Internet"));
    else if (P.files[i][0] == '\x01')
        str_copy(out, size, tr("Internet"));
    else if (P.origin[i] == PICK_DOWNLOADED)
        snprintf(out, size, "%s \xc2\xb7 %s", tr("Downloaded"), pick_storage(P.files[i]));
    else if (P.origin[i] == PICK_SCRAPED)
    {
#if defined(STATION_ARCADE_SHELF)
        /* which of Skraper's kinds: its folder's name (box2dfront, mixrbv2, screenshot...) */
        char kind[64] = "";
        const char *end = strrchr(P.files[i], '/'), *start = end;
        while (start && start > P.files[i] && start[-1] != '/')
            --start;
        if (end && start && end - start < (long)sizeof(kind))
            snprintf(kind, sizeof(kind), "%.*s", (int)(end - start), start);
        snprintf(out, size, "%s \xc2\xb7 %s \xc2\xb7 %s", tr("Scraped art"), kind, pick_storage(P.files[i]));
#else
        snprintf(out, size, "%s \xc2\xb7 %s", tr("Scraped art"), pick_storage(P.files[i]));
#endif
    }
    else
        str_copy(out, size, pick_storage(P.files[i]));
}

static struct
{
    SDL_atomic_t state; /* 0 idle, 1 fetching, 2 done (ok), 3 done (failed) */
    int game;
    char name[200];
    char path[SwanStationPS5_PATH_MAX];
} PF;

static int pick_fetch_main(void *unused)
{
    (void)unused;
    const bool ok = covers_fetch_candidate(PF.game, PF.name, PF.path, sizeof(PF.path));
    SDL_AtomicSet(&PF.state, ok ? 2 : 3);
    return 0;
}

/* the online entry at the cursor: its picture when it's here, else fetched (NULL meanwhile) */
static const char *pick_online_file(int i)
{
    const char *name = P.online[i - P.online_from];
    if (SDL_AtomicGet(&PF.state) == 1)
        return NULL;
    if (PF.game == P.game && strcmp(PF.name, name) == 0 && SDL_AtomicGet(&PF.state) == 2)
        return PF.path;
    if (PF.game == P.game && strcmp(PF.name, name) == 0 && SDL_AtomicGet(&PF.state) == 3)
        return "";
    PF.game = P.game;
    str_copy(PF.name, sizeof(PF.name), name);
    SDL_AtomicSet(&PF.state, 1);
    SDL_Thread *t = SDL_CreateThread(pick_fetch_main, "cover-pick", NULL);
    if (t)
        SDL_DetachThread(t);
    else
        SDL_AtomicSet(&PF.state, 3);
    return NULL;
}

static void pick_online_list(void)
{
    P.count = P.online_from;
    char names[PICK_ONLINE][200];
    const int n = covers_candidates(P.game, P.query[0] ? P.query : NULL, names, PICK_ONLINE);
    P.found = n;
    for (int i = 0; i < n && P.count < PICK_MAX; ++i)
    {
        str_copy(P.online[i], sizeof(P.online[0]), names[i]);
        P.files[P.count][0] = '\x01'; /* an online entry (its name in P.online) */
        P.files[P.count][1] = '\0';
        P.origin[P.count] = PICK_FILE;
        ++P.count;
    }
}

static void pick_search_done(const char *text)
{
    str_copy(P.query, sizeof(P.query), text);
    pick_online_list();
    P.cursor = P.count > P.online_from ? P.online_from : 1;
    P.preview_for = -1;
}

static bool pick_scan(const char *dir)
{
    DIR *d = opendir(dir);
    if (!d)
        return false;
    struct dirent *e;
    while ((e = readdir(d)) && P.count < PICK_MAX)
        if (e->d_name[0] != '.' && covers_is_image(e->d_name))
        {
            P.origin[P.count] = PICK_FILE;
            path_join(P.files[P.count++], SwanStationPS5_PATH_MAX, dir, e->d_name);
        }
    closedir(d);
    return true;
}

static int pick_compare(const void *a, const void *b)
{
    const char *x = strrchr((const char *)a, '/'), *y = strrchr((const char *)b, '/');
    return str_icmp(x ? x + 1 : (const char *)a, y ? y + 1 : (const char *)b);
}

static void picker_open(int game)
{
    if (!P.files && !(P.files = malloc(sizeof(*P.files) * (PICK_MAX + 1))))
        return;
    if (!P.origin && !(P.origin = calloc(PICK_MAX + 1, 1)))
        return;
    P.open = true;
    P.game = game;
    P.count = 1; /* "Automatic" */
    P.cursor = 0;
    P.scroll = 0;
    P.preview_for = -1;
    P.files[0][0] = '\0';
    P.query[0] = '\0';
    P.confirm = -1;
    P.online_row = net_available();
    if (P.online_row)
    {
        P.files[1][0] = '\x02'; /* "Search online" */
        P.files[1][1] = '\0';
        P.count = 2;
    }
    pick_scan(app.library.games[game].folder);
    /* another frontend's cover of it (Skraper's media folders...), when Use scraped art beside games is on */
    {
        const Game *sg = &app.library.games[game];
        char file_name[160];
        covers_file_name(sg, file_name, sizeof(file_name));
#if defined(STATION_ARCADE_SHELF)
        /* Supermodel's shelf: every picture Skraper has of it, whatever its kind (flyer, mix, screenshot, marquee...) */
        const int found = covers_local_all(sg->folder, file_name, sg->disc_name, P.files + P.count, PICK_MAX - P.count);
        for (int i = 0; i < found; ++i)
            P.origin[P.count++] = PICK_SCRAPED;
#else
        if (P.count < PICK_MAX && covers_local_art(sg->folder, file_name, sg->disc_name, LOCAL_ART_COVER,
                                                   P.files[P.count], SwanStationPS5_PATH_MAX))
            P.origin[P.count++] = PICK_SCRAPED;
#endif
    }
    /* the covers SwanStationPS5 downloaded for it (flat, 3D, by name) */
    const char *serial = app.library.games[game].serial;
    char key[80];
    library_cover_key(&app.library.games[game], key, sizeof(key));
    for (int k = 0; k < 3 && P.count < PICK_MAX; ++k)
    {
        if (k < 2 && !serial[0])
            continue;
        char file[140];
        if (k == 2)
            snprintf(file, sizeof(file), "boxart/%.100s.png", key);
        else
            snprintf(file, sizeof(file), k ? "3d/%s.png" : "default/%s.jpg", serial);
        path_join(P.files[P.count], SwanStationPS5_PATH_MAX, app.paths.covers, file);
        FILE *f = fopen(P.files[P.count], "rb");
        if (f)
        {
            fclose(f);
            P.origin[P.count++] = PICK_DOWNLOADED;
        }
    }
    /* the pictures kept for it on the console: its title screen and in-game picture (downloaded, an art pack's or
     * the game menu's Use in Details), and its screenshots saved with Just save it */
    {
        const Game *sg = &app.library.games[game];
        char path[SwanStationPS5_PATH_MAX];
#if defined(STATION_ARCADE_ART)
        char set[160], file[200];
        covers_file_name(sg, set, sizeof(set));
        snprintf(file, sizeof(file), "titles/%.150s.png", set);
        path_join(path, sizeof(path), app.paths.covers, file);
        if (P.count < PICK_MAX && path_exists(path))
        {
            str_copy(P.files[P.count], SwanStationPS5_PATH_MAX, path);
            P.origin[P.count++] = PICK_DOWNLOADED;
        }
#endif
        static const int KEPT[] = {ART_TITLE, ART_SNAP};
        for (int k = 0; k < 2 && P.count < PICK_MAX; ++k)
        {
            art_path(sg, KEPT[k], path, sizeof(path));
            if (!path_exists(path))
                continue;
            str_copy(P.files[P.count], SwanStationPS5_PATH_MAX, path);
            P.origin[P.count++] = PICK_DOWNLOADED;
        }
        char dir[SwanStationPS5_PATH_MAX], base[100];
#if defined(STATION_EMBEDDED)
        str_copy(base, sizeof(base), sg->set[0] ? sg->set : sg->id);
#else
        str_copy(base, sizeof(base), sg->id);
#endif
        path_join(dir, sizeof(dir), app.paths.root, STATION_SCREENSHOTS);
        DIR *d = opendir(dir);
        const size_t n = strlen(base);
        const int shots_from = P.count;
        for (struct dirent *e; d && (e = readdir(d)) && P.count < PICK_MAX;)
            if (!strncmp(e->d_name, base, n) && e->d_name[n] == '-' && covers_is_image(e->d_name))
            {
                path_join(P.files[P.count], SwanStationPS5_PATH_MAX, dir, e->d_name);
                P.origin[P.count++] = PICK_FILE;
            }
        if (d)
            closedir(d);
        qsort(P.files + shots_from, (size_t)(P.count - shots_from), sizeof(*P.files), pick_compare);
    }
    int from = P.count;
    P.unlisted = !pick_scan(app.paths.covers);
    qsort(P.files + from, (size_t)(P.count - from), sizeof(*P.files), pick_compare);
    P.online_from = P.count;
    if (P.online_row)
        pick_online_list();
}

static void picker_close(void)
{
    P.open = false;
    plat_texture_free(P.preview);
    P.preview = NULL;
}

static void picker_choose(void)
{
    if (P.files[P.cursor][0] == '\x02')
    {
        sfx_play(SFX_SELECT);
        textinput_open(SCREEN_LIBRARY, "Search online",
                       "Words of the game's name: libretro-thumbnails' box art with names like it are listed",
                       P.query[0] ? P.query : app.library.games[P.game].title, pick_search_done);
        return;
    }
    if (P.files[P.cursor][0] == '\x01')
    {
        const char *file = pick_online_file(P.cursor);
        if (!file || !file[0])
        {
            app_toast(file ? "Couldn't download this cover" : "Still downloading...");
            sfx_play(SFX_BACK);
            return;
        }
        str_copy(P.files[P.cursor], sizeof(P.files[0]), file); /* now a file like the others */
    }
    const Game *g = &app.library.games[P.game];
    char dir[SwanStationPS5_PATH_MAX], path[SwanStationPS5_PATH_MAX], name[96], key[80], legacy[64];
    covers_custom_dir(dir, sizeof(dir));
    library_cover_key(g, key, sizeof(key));
    if (g->serial[0])
        str_copy(legacy, sizeof(legacy), g->id);
    else
        library_title_id(g, legacy, sizeof(legacy));
    /* the pick's copy, when it's this game's alone (another region's release keeps its own): the old one under the
     * title of every region's release (covers before 0.9.0) too, when no other game of the library has that title */
    bool shared = false;
    for (int k = 0; k < app.library.count && !shared && strcmp(key, legacy); ++k)
    {
        char other[64];
        library_title_id(&app.library.games[k], other, sizeof(other));
        shared = &app.library.games[k] != g && !app.library.games[k].serial[0] && !strcmp(other, legacy);
    }
    static const char *const exts[] = {"png", "jpg", "jpeg"};
    for (int i = 0; i < 6; ++i) /* only the copies SwanStationPS5 made itself */
    {
        if (i >= 3 && (shared || !strcmp(key, legacy)))
            break;
        snprintf(name, sizeof(name), "%s.%s", i < 3 ? key : legacy, exts[i % 3]);
        path_join(path, sizeof(path), dir, name);
        remove(path);
    }
    if (P.cursor > 0)
    {
        char ext[8];
        str_copy(ext, sizeof(ext), path_ext(P.files[P.cursor]));
        for (char *c = ext; *c; ++c)
            *c = (char)(*c | 0x20);
        snprintf(name, sizeof(name), "%s.%s", key, ext);
        path_join(path, sizeof(path), dir, name);
        if (!make_dirs(dir) || !file_copy(P.files[P.cursor], path))
        {
            app_toast("Could not save the cover");
            sfx_play(SFX_BACK);
            return;
        }
    }
    covers_reload(P.game);
    app_toast(P.cursor > 0 ? "Cover changed" : "Cover set to automatic");
    sfx_play(SFX_SELECT);
    picker_close();
}

/* a file the picker may delete: one kept on the console (never a picture beside the game on a share or a drive) */
static bool pick_deletable(int i)
{
    if (i <= 0 || i >= P.online_from || P.files[i][0] == '\x01' || P.files[i][0] == '\x02')
        return false;
    const size_t n = strlen(app.paths.root);
    return n && !strncmp(P.files[i], app.paths.root, n) && P.files[i][n] == '/' && P.origin[i] != PICK_SCRAPED;
}

/* every set of the game that shows the same picture: its cover again */
static void pick_reload(void)
{
    char key[80], other[80];
    library_cover_key(&app.library.games[P.game], key, sizeof(key));
    for (int i = 0; i < app.library.count; ++i)
    {
        library_cover_key(&app.library.games[i], other, sizeof(other));
        if (!strcmp(key, other))
            covers_reload(i);
    }
}

/* Triangle, twice: on a picture kept on the console, that file goes; on Automatic, every picture downloaded or copied
 * for the game (fetched again as it's next shown; the screenshots you saved and your own covers stay) */
static void picker_delete(void)
{
    const Game *g = &app.library.games[P.game];
    if (P.cursor != 0 && !pick_deletable(P.cursor))
    {
        app_toast("Only pictures kept on the console can be deleted here");
        sfx_play(SFX_BACK);
        return;
    }
    if (P.confirm != P.cursor)
    {
        P.confirm = P.cursor;
        sfx_play(SFX_CLICK);
        return;
    }
    P.confirm = -1;
    int removed = 0;
    if (P.cursor == 0)
    {
        if (art_clear_game(g) < 0)
        {
            app_toast("A picture is downloading: try again in a moment");
            sfx_play(SFX_BACK);
            return;
        }
        char file[200], key[80], path[SwanStationPS5_PATH_MAX];
        library_cover_key(g, key, sizeof(key));
        const char *const names[] = {"boxart/%.100s.png", "default/%.100s.jpg", "3d/%.100s.png", "titles/%.100s.png"};
        for (int k = 0; k < 4; ++k)
        {
            char set[160] = "";
            const char *arg = k == 0 ? key : k < 3 ? g->serial : set;
            if (k == 3)
                covers_file_name(g, set, sizeof(set));
            if (!arg[0])
                continue;
            snprintf(file, sizeof(file), names[k], arg);
            path_join(path, sizeof(path), app.paths.covers, file);
            removed += remove(path) == 0;
        }
        /* the downloaded rows are gone from the list */
        int w = 1;
        for (int i = 1; i < P.count; ++i)
            if (P.origin[i] != PICK_DOWNLOADED || path_exists(P.files[i]))
            {
                if (w != i)
                {
                    str_copy(P.files[w], SwanStationPS5_PATH_MAX, P.files[i]);
                    P.origin[w] = P.origin[i];
                }
                ++w;
            }
        P.online_from -= P.count - w;
        P.count = w;
        SwanStationPS5_log("covers: cleared %s's downloaded pictures (%d files)", g->title, removed);
        app_toast("Downloaded pictures cleared");
    }
    else
    {
        char src[SwanStationPS5_PATH_MAX + 8];
        snprintf(src, sizeof(src), "%s.src", P.files[P.cursor]);
        if (remove(P.files[P.cursor]) != 0)
        {
            app_toast("Could not delete the picture");
            sfx_play(SFX_BACK);
            return;
        }
        remove(src);
        art_clear_game(g); /* (shown no more where it was the game's picture) */
        SwanStationPS5_log("covers: deleted %s", P.files[P.cursor]);
        for (int i = P.cursor; i + 1 < P.count; ++i)
        {
            str_copy(P.files[i], SwanStationPS5_PATH_MAX, P.files[i + 1]);
            P.origin[i] = P.origin[i + 1];
        }
        --P.count;
        --P.online_from;
        app_toast("Picture deleted");
    }
    if (P.cursor >= P.count)
        P.cursor = P.count - 1;
    P.preview_for = -1;
    pick_reload();
    sfx_play(SFX_SELECT);
}

static void picker_input(uint32_t pressed)
{
    int before = P.cursor;
    if (pressed & BIT(BTN_UP))
        --P.cursor;
    if (pressed & BIT(BTN_DOWN))
        ++P.cursor;
    if (pressed & (BIT(BTN_LEFT) | BIT(BTN_L1) | BIT(BTN_L2)))
        P.cursor -= PICK_ROWS;
    if (pressed & (BIT(BTN_RIGHT) | BIT(BTN_R1) | BIT(BTN_R2)))
        P.cursor += PICK_ROWS;
    P.cursor = P.cursor < 0 ? 0 : P.cursor >= P.count ? P.count - 1 : P.cursor;
    if (P.cursor != before)
    {
        sfx_play(SFX_CLICK);
        P.confirm = -1;
    }
    if (pressed & BIT(BTN_CROSS))
        picker_choose();
    else if (pressed & BIT(BTN_TRIANGLE))
        picker_delete();
    else if (pressed & (BIT(BTN_CIRCLE) | BIT(BTN_SQUARE)))
    {
        picker_close();
        sfx_play(SFX_BACK);
    }
}

static void picker_draw(void)
{
    P.t = fminf(fmaxf(P.t + (P.open ? app.dt : -app.dt) * 8.0f, 0.0f), 1.0f);
    if (P.t <= 0.0f || !P.files)
        return;
    float t = P.t, e = 1.0f - (1.0f - t) * (1.0f - t);
    draw_rect(0, 0, plat_width(), plat_height(), argb_alpha(0xc0000000u, t));
    const float w = 1400, h = 800, x = CENTER_X - w * 0.5f, y = 130 + (1.0f - e) * 40;
    draw_rrect(x, y, w, h, TH_RADIUS, argb_alpha(TH_CARD, t));
    text_draw(x + 40, y + 30, 32, FONT_BOLD, argb_alpha(TH_TEXT, t), ALIGN_LEFT, tr("Choose a cover"));
    text_draw_fit(x + 40, y + 76, 22, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, t), ALIGN_LEFT, 760,
                  shelf_game_title(&app.library.games[P.game]));

    /* the list */
    const float lx = x + 40, ly = y + 130, lw = 760, rh = 50;
    float target = fminf((float)(P.cursor - PICK_ROWS / 2), (float)(P.count - PICK_ROWS));
    anim_approach(&P.scroll, fmaxf(target, 0.0f), app.dt, TH_SNAP);
    int first = (int)P.scroll;
    for (int i = first; i < P.count && i <= first + PICK_ROWS; ++i)
    {
        float ry = ly + (i - P.scroll) * rh;
        if (ry < ly - rh * 0.5f || ry > ly + rh * (PICK_ROWS - 0.5f))
            continue;
        bool on = i == P.cursor;
        if (on)
            draw_rrect(lx, ry, lw, rh - 6, TH_RADIUS_SMALL, argb_alpha(TH_ROW_SELECTED, t));
        const char *label = tr("Automatic (by serial or name)");
        int icon = ICON_REFRESH;
        if (i > 0 && P.files[i][0] == '\x02')
        {
            label = P.query[0] ? P.query : tr("Search online...");
            icon = ICON_SEARCH;
        }
        else if (i > 0 && P.files[i][0] == '\x01')
        {
            label = P.online[i - P.online_from];
            icon = ICON_DOWNLOAD;
        }
        else if (i > 0)
        {
            const char *slash = strrchr(P.files[i], '/');
            label = slash ? slash + 1 : P.files[i];
            icon = strncmp(P.files[i], app.paths.covers, strlen(app.paths.covers)) == 0 ? ICON_CARDS
                                                                                        : ICON_FOLDER;
        }
        icon_draw(icon, lx + 14, ry + 8, 28, argb_alpha(on ? TH_FOCUS : TH_TEXT_DIM, t));
        /* where it comes from, on the right: the console, a network share, a USB drive or the internet */
        char where[128];
        pick_where(i, where, sizeof(where));
        const float tag_w = 250;
        text_draw_fit(lx + lw - 14, ry + 13, 18, FONT_REGULAR, argb_alpha(on ? TH_TEXT_SOFT : TH_TEXT_DIM, t),
                      ALIGN_RIGHT, tag_w, where);
        text_draw_fit(lx + 56, ry + 10, 22, on ? FONT_BOLD : FONT_REGULAR,
                      argb_alpha(on ? TH_TEXT : TH_TEXT_SOFT, t), ALIGN_LEFT, lw - 72 - tag_w - 16, label);
    }
    /* the search found nothing: say so where its names would be */
    if (P.online_row && P.count == P.online_from && (P.query[0] || P.found < 0))
    {
        char note[200];
        if (P.found < 0)
            str_copy(note, sizeof(note), tr("This build has no list of box art to search: build it again with the network up"));
        else
            snprintf(note, sizeof(note), tr("No box art named like \"%s\""), P.query);
        text_draw_fit(lx, ly + (P.count - P.scroll) * rh + 10, 22, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, t), ALIGN_LEFT,
                      lw, note);
    }
    else if (P.count == (P.online_row ? 2 : 1))
        /* below the rows there are (Automatic, and Search online when there is one) */
        text_draw_fit(lx, ly + (P.count - P.scroll) * rh + 10, 22, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, t), ALIGN_LEFT, lw,
                      tr(P.unlisted ? "Can't list the covers folder: unlock /data in Settings, System"
                                    : "No images yet: put .png or .jpg files in " SwanStationPS5_DATA_ROOT "/covers/"));

    /* the preview, decoded once per selected file */
    const float px = x + 860, py = y + 130, pw = 500, ph = 560;
    draw_rrect(px, py, pw, ph, TH_RADIUS_SMALL, argb_alpha(TH_PILL, t));
    const bool online = P.cursor > 0 && P.files[P.cursor][0] == '\x01';
    const char *online_file = online ? pick_online_file(P.cursor) : NULL;
    if (P.open && P.preview_for != P.cursor && (!online || online_file))
    {
        plat_texture_free(P.preview);
        P.preview = NULL;
        P.preview_for = P.cursor;
        int iw, ih;
        const char *file = online ? online_file : P.files[P.cursor];
        uint8_t *rgba = P.cursor > 0 && file[0] && file[0] != '\x02' ? covers_decode(file, &iw, &ih) : NULL;
        if (rgba)
        {
            P.preview = plat_texture_create_mips(rgba, iw, ih);
            free(rgba);
        }
    }
    if (online && !online_file)
        text_draw(px + pw * 0.5f, py + ph * 0.5f - 12, 22, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, t), ALIGN_CENTER,
                  tr("Downloading..."));
    const bool search_row = P.cursor > 0 && P.files[P.cursor][0] == '\x02';
    PlatTexture *shown = P.cursor > 0 && !search_row ? (P.preview_for == P.cursor ? P.preview : NULL)
                                                     : shelf_cover_or_none(P.game);
    if (shown)
    {
        int iw, ih;
        plat_texture_size(shown, &iw, &ih);
        float k = fminf((pw - 40) / iw, (ph - 40) / ih);
        plat_draw_texture(shown, px + (pw - iw * k) * 0.5f, py + (ph - ih * k) * 0.5f, iw * k, ih * k,
                          argb_alpha(0xffffffffu, t), true);
    }
    else if (P.cursor > 0 && !search_row && !(online && !online_file))
        text_draw(px + pw * 0.5f, py + ph * 0.5f - 12, 22, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, t),
                  ALIGN_CENTER, tr(online ? "Couldn't download this cover" : "Can't read this image"));
    /* Triangle: delete the picture (kept on the console), or on Automatic clear the downloaded ones */
    const float hint_w = 380;
    if (P.cursor == 0 || pick_deletable(P.cursor))
    {
        const char *hint = P.confirm == P.cursor ? tr("Press again to delete")
                           : P.cursor == 0       ? tr("Clear downloaded pictures")
                                                 : tr("Delete this picture");
        draw_pad_glyph(GLYPH_TRIANGLE, x + w - hint_w + 14, y + h - 46, 26);
        text_draw_fit(x + w - hint_w + 36, y + h - 58, 20, P.confirm == P.cursor ? FONT_BOLD : FONT_REGULAR,
                      argb_alpha(P.confirm == P.cursor ? TH_GOLD : TH_TEXT, t), ALIGN_LEFT, hint_w - 76, hint);
    }
    text_draw_fit(x + 40, y + h - 56, 20, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, t), ALIGN_LEFT, w - 80 - hint_w,
                  tr(P.online_row ? "Images from " SwanStationPS5_DATA_ROOT "/covers/ and the game's folder, then libretro-thumbnails' box art with names like the game's (Search online for others)."
                                  : "Images from " SwanStationPS5_DATA_ROOT "/covers/ and the game's folder. Named like the game, they are used without picking."));
}

#if defined(STATION_ARCADE_SHELF) || defined(STATION_SPLASH)
/* the splash as the app opens: every arcade app's, and any other whose profile defines STATION_SPLASH (RedStation) */
#if !defined(STATION_ARCADE_SYSTEMS)
#define STATION_ARCADE_SYSTEMS "Sega Model 1, Model 2, Model 3 and System 32" /* (the profile's, under the logo) */
#endif
#if !defined(STATION_SPLASH_LINE)
#define STATION_SPLASH_LINE STATION_ARCADE_SYSTEMS
#endif
/* The app's wide logo (assets/logo.png) and the line of its systems under it, on the splash: centred on the screen
 * (NaomiStation: its wordmark, where its launch screen, sce_sys/pic1.dds, has it). false when the app has no
 * logo. rise: the splash's lift as it comes in (0 to 1). */
static bool draw_app_logo(float alpha, float rise)
{
    static PlatTexture *logo;
    static bool logo_tried;
    if (!logo_tried)
    {
        logo_tried = true;
        char path[SwanStationPS5_PATH_MAX];
        plat_asset_path(path, sizeof(path), "logo.png");
        int lw, lh, ln;
        uint8_t *rgba = stbi_load(path, &lw, &lh, &ln, 4);
        if (rgba)
        {
            logo = plat_texture_create(rgba, lw, lh, true);
            stbi_image_free(rgba);
        }
    }
    if (!logo)
        return false;
    int lw = 1, lh = 1;
    plat_texture_size(logo, &lw, &lh);
#if defined(STATION_NAOMI)
    const float w = fminf(1100.0f, plat_width() * 0.6f), h = w * lh / lw;
    const float top = plat_height() * 0.5f - (h + 54.0f) * 0.5f + 12.0f * rise; /* the logo and its line, centred */
#else
    const float h = fminf(fminf(plat_height() * 0.6f, 680.0f), plat_width() * 0.7f * lh / lw), w = h * lw / lh;
    const float top = plat_height() * 0.5f - h * 0.5f - 40.0f + 12.0f * rise;
#endif
    plat_draw_texture(logo, CENTER_X - w * 0.5f, top, w, h, argb_alpha(0xffffffffu, alpha), true);
    text_draw(CENTER_X, top + h + 28, 26, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, alpha), ALIGN_CENTER,
              tr(STATION_SPLASH_LINE));
    return true;
}
#endif

#if defined(STATION_ARCADE_SHELF)
/* The arcade Stations' loading screen, LindberghStation's (its src/lindbergh_ui.c, lbh_ui_loading), the same in every
 * arcade app: what is happening, small, over the game's name; a bar across the middle of the screen; under it how far it
 * is, with a small spinner left of that line that turns as long as the app draws. Over what is on the screen (the
 * game's title screen as the launch left it), darkened to 60%. progress < 0: not known (a short piece going to and fro
 * on the bar). line: after the percentage, or by itself when it isn't known (NULL: none); warning (amber) and hint
 * (dim) under it (NULL: none). alpha fades it all in, as the launch's zoom does. moving: the screen is drawn again
 * each frame while it waits; false where it is the last frame before a load that keeps the app busy (the game started
 * on the main thread): no spinner then, and no piece on the bar, as neither would move. */
void shelf_draw_loading_screen(const char *heading, float progress, const char *line, const char *warning,
                               const char *hint, float alpha, bool moving)
{
    const float w = (float)plat_width(), h = (float)plat_height();
    const uint32_t now = SDL_GetTicks();
    draw_rect(0, 0, w, h, argb_alpha(0xff000000u, 0.6f * alpha));
    const int game = selected_game();
    const float bw = w * 0.5f, bx = (w - bw) * 0.5f, by = h * 0.5f, bh = 14.0f;
    if (heading && heading[0])
        text_draw(w * 0.5f, by - 150, 26, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, alpha), ALIGN_CENTER, heading);
    if (game >= 0)
        text_draw_fit(w * 0.5f, by - 100, 40, FONT_BOLD, argb_alpha(0xffffffffu, alpha), ALIGN_CENTER, w * 0.8f,
                      shelf_game_title(&app.library.games[game]));
    draw_rrect(bx, by, bw, bh, bh * 0.5f, argb_alpha(0xff3a3f4au, alpha));
    char text[400];
    if (progress >= 0.0f)
    {
        const float f = fminf(progress, 1.0f);
        if (f > 0.0f)
            draw_rrect(bx, by, fmaxf(bw * f, bh), bh, bh * 0.5f, argb_alpha(theme.focus, alpha));
        if (line && line[0])
            snprintf(text, sizeof(text), "%d%%  \xc2\xb7  %s", (int)(f * 100.0f + 0.5f), line);
        else
            snprintf(text, sizeof(text), "%d%%", (int)(f * 100.0f + 0.5f));
    }
    else if (moving)
    {
        /* not known: a short piece going to and fro */
        const float seg = bw * 0.2f, x = bx + (bw - seg) * (0.5f + 0.5f * sinf((float)(now % 600000u) / 1000.0f * 2.5f));
        draw_rrect(x, by, seg, bh, bh * 0.5f, argb_alpha(theme.focus, alpha));
    }
    if (progress < 0.0f)
        str_copy(text, sizeof(text), line ? line : "");
    text_draw(w * 0.5f, by + 40, 26, FONT_REGULAR, argb_alpha(0xffd0d4dcu, alpha), ALIGN_CENTER, text);
    /* the spinner: eight dots round a ring, the brightest going round, ten steps a second */
    const float cx = w * 0.5f - text_width(26, FONT_REGULAR, text) * 0.5f - 30.0f, cy = by + 40 + 15, r = 10.0f;
    const int dots = 8, lead = (int)(now / 100u) % dots;
    for (int i = 0; moving && i < dots; ++i)
    {
        const float a = 6.2831853f * (float)i / dots;
        const int age = (lead - i + dots) % dots;
        draw_rrect(cx + r * sinf(a) - 2.5f, cy - r * cosf(a) - 2.5f, 5, 5, 2.5f,
                   argb_alpha(0xffd0d4dcu, alpha * (1.0f - age * 28.0f / 255.0f)));
    }
    if (warning && warning[0])
        text_draw(w * 0.5f, by + 84, 26, FONT_REGULAR, argb_alpha(0xffffc060u, alpha), ALIGN_CENTER, warning);
    if (hint && hint[0])
        text_draw(w * 0.5f, by + 128, 24, FONT_REGULAR, argb_alpha(0xff9098a8u, alpha), ALIGN_CENTER, hint);
}

/* The game's title screen as the launch left it, on black; and with the loading screen over it, while a game's ROMs
 * load (host_load, on a thread of its own: NaomiStation) */
void shelf_draw_launch_backdrop(void)
{
    const int game = selected_game();
    draw_rect(0, 0, plat_width(), plat_height(), 0xff000000u);
    if (game >= 0)
    {
        poster_grow_next = 1.0f + POSTER_SELECTED_GROW;
        draw_case(shelf_cover(game), &app.library.games[game], CENTER_X, flow_y(), COVER_H * 1.06f * (1.0f + ZOOM_GROW),
                  0.0f, 0.0f, 0xffffffffu, false);
    }
}

void shelf_draw_loading(float progress)
{
    shelf_draw_launch_backdrop();
    shelf_draw_loading_screen(tr("Loading"), progress, NULL, NULL, NULL, 1.0f, true);
}
#endif

/* ---------------------------------------------------------------- grid layout */

#define GRID_COLS 5
#define GRID_ROWS 3

/* Memory Card: covers in a grid on the left, the chosen game's card on the right */
static void draw_grid(int game, float launch)
{
    const float x0 = TH_MARGIN + 8, y0 = 170, tile = 212, gap = 22, title_h = 40;
    const float cell_h = tile + title_h + gap;
    /* scroll by rows, keeping the cursor's row in view */
    static float scroll;
    int row = S.cursor / GRID_COLS;
    static int top_row;
    if (row < top_row)
        top_row = row;
    if (row >= top_row + GRID_ROWS)
        top_row = row - GRID_ROWS + 1;
    anim_approach(&scroll, (float)top_row, app.dt, TH_SNAP);
    plat_set_clip(0, (int)y0 - 16, (int)(x0 + GRID_COLS * (tile + gap)), (int)(GRID_ROWS * cell_h + 8));
    int first = (int)floorf(scroll) * GRID_COLS, last = first + (GRID_ROWS + 1) * GRID_COLS;
    for (int k = first; k < last && k < S.view_count; ++k)
    {
        int c = k % GRID_COLS, r = k / GRID_COLS;
        float x = x0 + c * (tile + gap), y = y0 + (r - scroll) * cell_h;
        bool on = k == S.cursor;
        int index = S.view[k];
        const Game *g = &app.library.games[index];
        draw_rrect(x, y, tile, tile, TH_RADIUS_SMALL, TH_CARD);
        PlatTexture *t = shelf_cover(index);
        if (t)
        {
            int tw, th;
            plat_texture_size(t, &tw, &th);
            float k2 = fminf((tile - 20) / tw, (tile - 20) / th), w = tw * k2, h = th * k2;
            plat_draw_texture(t, x + (tile - w) * 0.5f, y + (tile - h) * 0.5f, w, h, 0xffffffffu, true);
        }
        else if (no_cover_icon())
            draw_no_cover_fit(x + 10, y + 10, tile - 20, tile - 20, 0xffffffffu);
        else
            icon_draw(ICON_DISC, x + tile * 0.5f - 32, y + tile * 0.5f - 32, 64, TH_TEXT_DIM);
        draw_ach_badge(g, x + tile, y + tile, 15);
        if (on)
            draw_rrect_outline(x - 5, y - 5, tile + 10, tile + 10, TH_RADIUS_SMALL + 4, 4, theme.cover_outline);
        text_draw_fit(x + 4, y + tile + 8, 18, on ? FONT_BOLD : FONT_REGULAR, on ? TH_TEXT : TH_TEXT_DIM, ALIGN_LEFT,
                      tile - 8, display_title(g));
    }
    plat_set_clip(0, 0, 0, 0);

    /* the chosen game's card */
    const Game *g = &app.library.games[game];
    const float cx = x0 + GRID_COLS * (tile + gap) + 40, cw = plat_width() - TH_MARGIN - cx, cy = y0, ch = 760;
    draw_rrect(cx, cy, cw, ch, TH_RADIUS, TH_CARD);
    PlatTexture *t = shelf_cover(game);
    const float art = 340;
    if (t)
    {
        int tw, th;
        plat_texture_size(t, &tw, &th);
        float k2 = fminf((cw - 64) / tw, art / th), w = tw * k2, h = th * k2;
        plat_draw_texture(t, cx + (cw - w) * 0.5f, cy + 32, w, h, 0xffffffffu, true);
    }
    else if (no_cover_icon())
        draw_no_cover_fit(cx + (cw - art) * 0.5f, cy + 32, art, art, 0xffffffffu);
    float ty = cy + 32 + art + 28;
    float a = 1.0f - launch;
    text_draw_fit(cx + 32, ty, 36, FONT_BOLD, argb_alpha(TH_TEXT, a), ALIGN_LEFT, cw - 64, display_title(g));
    GameStats *st = stats_get(g->id);
    char played[48] = "", ach[48] = "";
    if (st && st->seconds)
        stats_format_time(st->seconds, played, sizeof(played));
    if (st && st->ach_total > 0 && st->ach_unlocked >= 0)
        snprintf(ach, sizeof(ach), "%d / %d", st->ach_unlocked, st->ach_total);
#if SwanStationPS5_STATION /* achievements are off in this version: the discs instead */
    char discs[16];
    snprintf(discs, sizeof(discs), "%d", g->discs);
    const char *labels[4], *values[4];
    int n = 0;
    if (shows_serial(g))
    {
        labels[n] = "Serial";
        values[n++] = g->serial[0] ? g->serial : tr("Unknown");
    }
    labels[n] = "Region";
    values[n++] = shelf_region_name(g);
    labels[n] = "Played";
    values[n++] = played[0] ? played : tr("Not yet");
    if (!launch_is_cart((int)(g - app.library.games)))
    {
        labels[n] = "Discs";
        values[n++] = discs;
    }
    (void)ach;
#else
    const char *labels[4] = {"Serial", "Region", "Played", "Achievements"};
    const char *values[4] = {g->serial[0] ? g->serial : tr("Unknown"), shelf_region_name(g),
                             played[0] ? played : tr("Not yet"), ach[0] ? ach : tr("Unknown")};
    const int n = 4;
#endif
    for (int i = 0; i < n; ++i)
    {
        float ry = ty + 64 + i * 46;
        text_draw(cx + 32, ry, 22, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, a), ALIGN_LEFT, tr(labels[i]));
        text_draw_fit(cx + cw * 0.45f, ry, 22, FONT_BOLD, argb_alpha(TH_TEXT, a), ALIGN_LEFT, cw * 0.55f - 32, values[i]);
    }
    if (st && st->favorite)
        icon_draw(ICON_STAR, cx + cw - 64, cy + ch - 64, 36, TH_GOLD);
}

/* ---------------------------------------------------------------- spines layout */

/* Record Shelf: each game a spine (a slice of its cover's art), the chosen one
 * pulled out face-on above the shelf */
static void draw_spines(float launch)
{
    const float spine_w = 52, gap = 8, spine_h = 330, base = CENTER_Y + COVER_H * 0.5f + 8;
    const float face_h = COVER_H * 0.9f;
    PlatTexture *sel = shelf_cover(S.view[S.cursor]);
    float face_w = face_h * 0.88f;
    if (sel)
    {
        int tw, th;
        plat_texture_size(sel, &tw, &th);
        face_w = face_h * tw / th;
    }
    else if (no_cover_icon())
        face_w = face_h; /* the app icon is square */
    /* positions relative to the selection, which slides (S.pos) */
    for (int side = -1; side <= 1; side += 2)
        for (int d = 1; d <= 14; ++d)
        {
            int k = S.cursor + d * side;
            if (k < 0 || k >= S.view_count)
                continue;
            float off = (k - S.pos);
            float x = CENTER_X + side * (face_w * 0.5f + 24) + (off - side) * (spine_w + gap) - (side < 0 ? spine_w : 0);
            if (x + spine_w < 0 || x > plat_width())
                continue;
            int index = S.view[k];
            PlatTexture *t = shelf_cover(index);
            float y = base - spine_h;
            uint32_t shade = d > 8 ? 0xff9a9a9au : 0xffd8d8d8u;
            if (t)
            {
                /* a slice from the middle of the art, as a spine */
                int tw, th;
                plat_texture_size(t, &tw, &th);
                int sw = tw / 9 > 1 ? tw / 9 : 1;
                plat_draw_texture_region(t, tw / 2 - sw / 2, 0, sw, th, x, y, spine_w, spine_h, shade);
            }
            else if (no_cover_icon())
            {
                int tw, th;
                plat_texture_size(no_cover_icon(), &tw, &th);
                int sw = tw / 9 > 1 ? tw / 9 : 1;
                plat_draw_texture_region(no_cover_icon(), tw / 2 - sw / 2, 0, sw, th, x, y, spine_w, spine_h, shade);
            }
            else
                draw_rrect(x, y, spine_w, spine_h, 3, TH_CARD);
            draw_rect(x + spine_w - 3, y, 3, spine_h, 0x40000000u); /* the spine's edge */
        }
    /* the chosen game, face-on and lifted */
    float lift = 18.0f + launch * 20.0f;
    float fx = CENTER_X - face_w * 0.5f, fy = base - face_h - lift;
    draw_rrect(fx + 10, fy + 24, face_w, face_h, 8, 0x70000000u); /* shadow */
    if (sel)
        plat_draw_texture(sel, fx, fy, face_w, face_h, 0xffffffffu, true);
    else if (no_cover_icon())
        draw_no_cover_fit(fx, fy, face_w, face_h, 0xffffffffu);
    else
        draw_rrect(fx, fy, face_w, face_h, 8, TH_CARD);
    draw_rrect_outline(fx - 5, fy - 5, face_w + 10, face_h + 10, 10, 3, theme.cover_outline);
    draw_ach_badge(&app.library.games[S.view[S.cursor]], fx + face_w, fy + face_h, 20);
}

/* ---------------------------------------------------------------- disc animation */

/* A PS1 disc: black rim, the cover's art as its printed label (turning with
 * `spin`), the clear inner ring and the hole. */
static void draw_disc(int game, float cx, float cy, float r, float spin)
{
    draw_circle(cx + r * 0.05f, cy + r * 0.08f, r, 0x70000000u); /* shadow */
    draw_circle(cx, cy, r, 0xff16161cu);
    float lr = r * 0.95f;
    PlatTexture *t = shelf_cover_or_none(game);
    if (t)
    {
        enum { SEG = 72 };
        PlatVertex v[SEG + 2];
        int idx[SEG * 3];
        int tw = 1, th = 1;
        plat_texture_size(t, &tw, &th);
        /* the middle square of the art */
        float ux = tw > th ? (float)th / tw : 1.0f, uy = th > tw ? (float)tw / th : 1.0f;
        v[0] = (PlatVertex){cx, cy, 0.5f, 0.5f, 0xffffffffu};
        for (int i = 0; i <= SEG; ++i)
        {
            float a = 6.2831853f * i / SEG;
            v[i + 1] = (PlatVertex){cx + cosf(a) * lr, cy + sinf(a) * lr, 0.5f + cosf(a - spin) * 0.5f * ux,
                                    0.5f + sinf(a - spin) * 0.5f * uy, 0xffffffffu};
        }
        for (int i = 0; i < SEG; ++i)
        {
            idx[i * 3] = 0;
            idx[i * 3 + 1] = i + 1;
            idx[i * 3 + 2] = i + 2;
        }
        plat_draw_mesh(t, v, SEG + 2, idx, SEG * 3);
    }
    else
        draw_circle(cx, cy, lr, 0xff000000u | (covers_color(game) & 0xffffffu));
    draw_ring(cx, cy, r * 0.97f, 3, 0x50ffffffu);
    draw_circle(cx, cy, r * 0.32f, 0xffc9ced8u); /* the clear plastic ring */
    draw_ring(cx, cy, r * 0.32f, 2, 0x80ffffffu);
    draw_circle(cx, cy, r * 0.12f, 0xff0b0b10u); /* the hole */
}

/* The chosen game's disc slides out of its case (to the right of the cover)
 * and spins up, before the screen fades to the game. */
static void draw_launch_disc(int game, float d, float t)
{
    float ease = 1.0f - (1.0f - d) * (1.0f - d) * (1.0f - d);
    float spin = t * t * 26.0f; /* speeds up */
    if (theme.layout == LAYOUT_GRID)
    {
        /* the grid has no cover in the middle: the disc grows there */
        float r = COVER_H * 0.42f * ease;
        if (r > 2.0f)
            draw_disc(game, CENTER_X, CENTER_Y + 60, r, spin);
        return;
    }
    float r = COVER_H * 0.42f;
    PlatTexture *cover = shelf_cover_or_none(game);
    float aspect = 0.88f;
    if (shelf_cases())
    {
        aspect = case3d_aspect() * case_base(); /* over COVER_H: the case's width (any case's) */
    }
    else if (cover)
    {
        int tw = 1, th = 1;
        plat_texture_size(cover, &tw, &th);
        aspect = (float)tw / th;
    }
    float h = theme.layout == LAYOUT_SPINES ? COVER_H * 0.9f : COVER_H;
    float right = CENTER_X + h * aspect * 0.5f;
    float cx = CENTER_X + (right + r * 0.25f - CENTER_X) * ease;
    /* only the part out of the case shows */
    plat_set_clip((int)right, 0, plat_width() - (int)right, plat_height());
    draw_disc(game, cx, flow_y(), r, spin);
    plat_set_clip(0, 0, 0, 0);
}

static bool start_black; /* the frame in which the game starts: all black, with the loading text */

#if defined(STATION_EMBEDDED) || defined(STATION_STEREO) || defined(STATION_ARCADE_SETS)
#if defined(STATION_EMBEDDED) || defined(STATION_ARCADE_SETS)
/* Inside another app (Supermodel), and OdinStation's MAME sets: a game's sets (its releases and revisions: one game on the shelf, library.c's
 * host_titles), a menu of them as it starts, on the best one or the one picked last time, as StereoStation's arcade
 * games' */
#define MAX_SETS 10
#else
/* StereoStation: an arcade game's ROM sets beside it (its World, USA, Japanese... releases: one game on the shelf), a
 * menu of them as it starts, on the best one (the World's, else the USA's) or the one picked last time */
#define MAX_SETS 8
#endif
static struct
{
    bool open;
    float t;
    int game, count, choice;
    int picked_game, picked; /* the last pick: the game's index + 1 (0 none), the set's place */
#if defined(STATION_ARCADE_SETS)
    int start;               /* the set picked + 1, started in its game's place (S.starting); 0 none */
#endif
#if defined(STATION_EMBEDDED) || defined(STATION_ARCADE_SETS)
    int index[MAX_SETS];     /* the sets' library indices, best first */
#else
    char path[MAX_SETS][SwanStationPS5_PATH_MAX];
    const char *label[MAX_SETS];
#endif
} V;

#if defined(STATION_EMBEDDED) || defined(STATION_ARCADE_SETS)
/* the game's sets, best first; how many */
static int game_sets_of(int game)
{
    const Game *g = &app.library.games[game];
    V.count = 0;
    if (!g->set[0])
        return 0;
    for (int i = 0; i < app.library.count && V.count < MAX_SETS; ++i)
    {
        const Game *o = &app.library.games[i];
        if (strcmp(o->set, g->set))
            continue;
        int at = V.count++; /* in order of rank */
        while (at > 0 && app.library.games[V.index[at - 1]].set_rank > o->set_rank)
        {
            V.index[at] = V.index[at - 1];
            --at;
        }
        V.index[at] = i;
    }
#else
/* the game's sets in its folder, best first; how many */
static int arcade_sets_of(const Game *g)
{
    const StereoArcadeSet *own = stereo_arcade_set(g->path);
    V.count = 0;
    if (!own)
        return 0;
    char dir[SwanStationPS5_PATH_MAX];
    str_copy(dir, sizeof(dir), g->path);
    char *slash = strrchr(dir, '/');
    if (!slash)
        return 0;
    *slash = '\0';
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    const StereoArcadeSet *found[MAX_SETS];
    struct dirent *e;
    while ((e = readdir(d)) && V.count < MAX_SETS)
    {
        const StereoArcadeSet *set = stereo_arcade_set(e->d_name);
        if (!set || strcmp(set->key, own->key))
            continue;
        int at = V.count++; /* in order of rank */
        while (at > 0 && found[at - 1]->rank > set->rank)
        {
            found[at] = found[at - 1];
            str_copy(V.path[at], sizeof(V.path[at]), V.path[at - 1]);
            --at;
        }
        found[at] = set;
        snprintf(V.path[at], sizeof(V.path[at]), "%s/%s", dir, e->d_name);
    }
    closedir(d);
    for (int i = 0; i < V.count; ++i)
        V.label[i] = found[i]->label;
#endif
    return V.count;
}
#endif

/* X on a game: offers Continue when it has a quick-resume save, else starts it. `ask` false: it starts from the
 * beginning, with no Continue box. `silent`: without the click of the button press. */
static void play_game(int game, bool ask, bool silent)
{
    if (ask && app_disc_pending(game))
        return;
    const Game *g = &app.library.games[game];
    S.details = false;
#if defined(STATION_EMBEDDED) || defined(STATION_STEREO) || defined(STATION_ARCADE_SETS)
#if defined(STATION_EMBEDDED) || defined(STATION_ARCADE_SETS)
#if defined(STATION_ARCADE_SETS)
    V.start = 0;
#else
    app_embedded_set(NULL);
#endif
    if (ask && game_sets_of(game) >= 2)
    {
        /* which version: the one picked last time for this game, else the best */
#else
    host_set_arcade_set(NULL);
    if (ask && arcade_sets_of(g) >= 2)
    {
        /* which release: the one picked last time for this game, else the best (its quick resume isn't offered: a
         * state of one set doesn't fit another) */
#endif
        V.choice = V.picked_game == game + 1 && V.picked < V.count ? V.picked : 0;
        V.game = game;
        V.open = true;
        if (!silent)
            sfx_play(SFX_SELECT);
        return;
    }
#endif
    if (ask && app.global.quick_resume && !ra_hardcore() && play_has_resume(g, &S.resume_age))
    {
        /* offer to continue */
        char path[SwanStationPS5_PATH_MAX];
        static uint8_t rgba[THUMB_W * THUMB_H * 4];
        play_resume_path(g, path, sizeof(path));
        plat_texture_free(S.resume_thumb);
        S.resume_thumb = play_load_thumb(path, rgba)
                             ? plat_texture_create(rgba, THUMB_W, THUMB_H, true)
                             : NULL;
        S.dialog = true;
        S.dialog_choice = 0;
        return;
    }
    S.resume = false;
    S.launch_t = 0.0001f;
    if (!silent)
        sfx_play(SFX_SELECT);
}

/* ---------------------------------------------------------------- the filter keyboard (R1) */

#define FILTER_ROWS 4
static const char *const FILTER_LETTERS[FILTER_ROWS] = {"1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm._/"};
static const char *const FILTER_SYMBOLS[FILTER_ROWS] = {"!@#$%^&*()", "-_=+[]{};:", "'\",.<>/?\\|", "~`"};

static int filter_row_length(int row)
{
    return row == FILTER_ROWS ? 2 : (int)strlen((F.symbols ? FILTER_SYMBOLS : FILTER_LETTERS)[row]);
}

/* The text in the field is the filter: the shelf follows it letter by letter */
static void filter_changed(void)
{
    int keep = selected_game();
    str_copy(S.filter, sizeof(S.filter), F.text);
    build_view(keep);
    S.title_fade = 0.35f;
}

static void filter_open(void)
{
    F.open = true;
    str_copy(F.before, sizeof(F.before), S.filter);
    F.before_category = app.global.shelf_category;
    F.before_sort = app.global.sort_mode;
    str_copy(F.text, sizeof(F.text), S.filter);
    F.row = 1;
    F.col = 0;
    F.symbols = false;
    sfx_play(SFX_SELECT);
    if (app.global.shelf_category != CAT_ALL)
    {
        /* it always looks through all the games */
        int keep = selected_game();
        app.global.shelf_category = CAT_ALL;
        app.settings.shelf_category = CAT_ALL;
        build_view(keep);
    }
}

static void filter_input(uint32_t pressed)
{
    int row = F.row, col = F.col;
    if (pressed & BIT(BTN_UP))
        F.row = (F.row + FILTER_ROWS) % (FILTER_ROWS + 1);
    if (pressed & BIT(BTN_DOWN))
        F.row = (F.row + 1) % (FILTER_ROWS + 1);
    if (pressed & BIT(BTN_LEFT))
        --F.col;
    if (pressed & BIT(BTN_RIGHT))
        ++F.col;
    int len = filter_row_length(F.row);
    if (F.col < 0)
        F.col = len - 1;
    if (F.col >= len)
        F.col = (pressed & BIT(BTN_RIGHT)) ? 0 : len - 1;
    if (F.row != row || F.col != col)
        sfx_play(SFX_CLICK);
    if (pressed & BIT(BTN_R2))
    {
        /* the shelf's order: Title, Recently played, Most played, Region */
        int keep = selected_game();
        app.global.sort_mode = (app.global.sort_mode + 1) % SORT_COUNT;
        build_view(keep);
        sfx_play(SFX_CLICK);
    }
    if (pressed & BIT(BTN_L2))
    {
        F.symbols = !F.symbols;
        if (F.col >= filter_row_length(F.row))
            F.col = filter_row_length(F.row) - 1;
        sfx_play(SFX_CLICK);
    }
    size_t n = strlen(F.text);
    if ((pressed & BIT(BTN_SQUARE)) && n)
    {
        F.text[n - 1] = '\0';
        sfx_play(SFX_CLICK);
        filter_changed();
    }
    if ((pressed & BIT(BTN_TRIANGLE)) && n)
    {
        F.text[0] = '\0';
        sfx_play(SFX_CLICK);
        filter_changed();
    }
    if (pressed & (BIT(BTN_START) | BIT(BTN_CROSS)))
    {
        char typed = 0;
        if (F.row < FILTER_ROWS && (pressed & BIT(BTN_CROSS)))
            typed = (F.symbols ? FILTER_SYMBOLS : FILTER_LETTERS)[F.row][F.col];
        else if (F.row == FILTER_ROWS && F.col == 0 && (pressed & BIT(BTN_CROSS)))
            typed = ' ';
        if (typed)
        {
            n = strlen(F.text);
            if (n < FILTER_MAX)
            {
                F.text[n] = typed;
                F.text[n + 1] = '\0';
                sfx_play(SFX_CLICK);
                filter_changed();
            }
        }
        else
        {
            F.open = false; /* Apply (or Start): the filter stays */
            sfx_play(SFX_SELECT);
        }
    }
    else if (pressed & BIT(BTN_CIRCLE))
    {
        F.open = false; /* Back: as it was, the category and the order too */
        app.global.shelf_category = F.before_category;
        app.settings.shelf_category = F.before_category;
        app.global.sort_mode = F.before_sort;
        str_copy(F.text, sizeof(F.text), F.before);
        filter_changed();
        sfx_play(SFX_BACK);
    }
}

static void filter_draw(void)
{
    if (!F.open)
        return;
    draw_rect(0, 0, plat_width(), plat_height(), 0xc0000000u);
    const float mw = 760, key = 62, gap = 8, kh = 54;
    const float mh = 76 + 48 + 62 + 22 + (FILTER_ROWS + 1) * (kh + gap) + 14;
    const float mx = CENTER_X - mw * 0.5f, my = (plat_height() - mh) * 0.5f - 30;
    draw_rrect(mx, my, mw, mh, TH_RADIUS, TH_CARD);
    text_draw(mx + 32, my + 24, 30, FONT_BOLD, TH_TEXT, ALIGN_LEFT, tr("Filter and sort"));
    char count[48];
    snprintf(count, sizeof(count), tr("%d games"), S.view_count);
    text_draw(mx + mw - 32, my + 32, 22, FONT_REGULAR, TH_TEXT_DIM, ALIGN_RIGHT, count);
    {
        /* the order, under the title: R2 changes it */
        char sort[64];
        snprintf(sort, sizeof(sort), "%s: %s", tr("Sort"), shelf_sort_name(app.global.sort_mode));
        const int r2[1] = {GLYPH_R2};
        draw_hint_combo(mx + 32, my + 74, r2, 1, '+', sort, 24, TH_TEXT_SOFT);
    }

    const float fy = my + 76 + 48;
    draw_rrect(mx + 32, fy, mw - 64, 62, TH_RADIUS_SMALL, TH_ROW_SELECTED);
    draw_rrect_outline(mx + 32, fy, mw - 64, 62, TH_RADIUS_SMALL, 3, TH_FOCUS);
    if (F.text[0])
    {
        char shown[FILTER_MAX + 2];
        snprintf(shown, sizeof(shown), "%s_", F.text);
        text_draw_fit(mx + 52, fy + 14, 30, FONT_BOLD, TH_TEXT, ALIGN_LEFT, mw - 104, shown);
    }
    else
        text_draw_fit(mx + 52, fy + 18, 24, FONT_REGULAR, TH_TEXT_DIM, ALIGN_LEFT, mw - 104,
                      tr("Filter by name, folder or serial..."));

    float ky = fy + 62 + 22;
    for (int r = 0; r < FILTER_ROWS; ++r)
    {
        int rl = filter_row_length(r);
        float x = CENTER_X - (rl * (key + gap) - gap) * 0.5f;
        for (int c = 0; c < rl; ++c)
        {
            bool on = r == F.row && c == F.col;
            float kx = x + c * (key + gap);
            draw_rrect(kx, ky, key, kh, TH_RADIUS_SMALL, on ? TH_ROW_SELECTED : TH_PILL);
            if (on)
                draw_rrect_outline(kx, ky, key, kh, TH_RADIUS_SMALL, 3, TH_FOCUS);
            char label[2] = {(F.symbols ? FILTER_SYMBOLS : FILTER_LETTERS)[r][c], '\0'};
            text_draw(kx + key * 0.5f, ky + 11, 28, FONT_BOLD, TH_TEXT, ALIGN_CENTER, label);
        }
        ky += kh + gap;
    }
    const float sw = 10 * (key + gap) - gap, space_w = sw * 0.62f, go_w = sw - space_w - gap, sx = CENTER_X - sw * 0.5f;
    for (int c = 0; c < 2; ++c)
    {
        bool on = F.row == FILTER_ROWS && F.col == c;
        float kx = c == 0 ? sx : sx + space_w + gap, kw = c == 0 ? space_w : go_w;
        draw_rrect(kx, ky, kw, kh, TH_RADIUS_SMALL, on ? TH_ROW_SELECTED : TH_PILL);
        if (on)
            draw_rrect_outline(kx, ky, kw, kh, TH_RADIUS_SMALL, 3, TH_FOCUS);
        text_draw(kx + kw * 0.5f, ky + 13, 24, FONT_BOLD, c ? TH_FOCUS : TH_TEXT_DIM, ALIGN_CENTER,
                  c ? tr("Apply") : tr("Space"));
    }
}

bool shelf_idle(void)
{
#if defined(STATION_EMBEDDED) || defined(STATION_STEREO) || defined(STATION_ARCADE_SETS)
    if (V.open)
        return false;
#endif
    return !S.dialog && S.launch_t <= 0.0f && !S.starting && !P.open && !F.open;
}

bool shelf_show_game(int library_index)
{
    if (library_index < 0 || library_index >= app.library.count || !shelf_idle())
        return false;
    /* a disc put in is a request for its game: if it is not in the category on screen, the shelf shows all */
    if (!in_category(&app.library.games[library_index], app.global.shelf_category))
    {
        app.global.shelf_category = CAT_ALL;
        app.settings.shelf_category = CAT_ALL;
    }
    if (S.filter[0] && !matches_filter(&app.library.games[library_index], S.filter))
    {
        S.filter[0] = '\0'; /* the filter hides it: off */
        build_view(selected_game());
    }
    shelf_select_game(library_index);
    if (selected_game() != library_index)
    {
        SwanStationPS5_log("shelf: game %d cannot be shown in category %d", library_index, app.global.shelf_category);
        return false;
    }
    return true;
}

bool shelf_play_game(int library_index, bool direct)
{
    if (!shelf_show_game(library_index))
        return false;
    play_game(library_index, true, true);
    if (direct && !S.dialog)
    {
        /* the disc daemon opened the app: nobody is watching the case open, so the animation is skipped and only its
         * last frame is shown while the game loads */
        S.launch_t = fmaxf(S.launch_t, launch_total() - 0.001f);
    }
    return true;
}

bool shelf_start_game(int library_index)
{
    if (!shelf_show_game(library_index))
        return false;
    play_game(library_index, true, false);
    return true;
}

void shelf_screen(uint32_t pressed)
{
    if (app.storage_error[0])
    {
        storage_screen(pressed);
        return;
    }
    /* Unlicensed games shown or hidden since the shelf was laid out: again */
    {
        static int hide_was = -1;
        if (hide_was != (int)app.global.hide_unlicensed)
        {
            if (hide_was >= 0)
                build_view(S.view_count ? S.view[S.cursor] : -1);
            hide_was = app.global.hide_unlicensed;
        }
    }
    /* O pressed with the shelf free: only such a press can start the hold-to-exit */
    const bool circle_on_shelf =
        (pressed & BIT(BTN_CIRCLE)) && !(S.dialog || S.details || P.open || F.open || S.launch_t > 0.0f
#if defined(STATION_EMBEDDED) || defined(STATION_STEREO) || defined(STATION_ARCADE_SETS)
                                         || V.open
#endif
                                        );

    /* ------------------------------------------------ input */
    if (P.open)
    {
        picker_input(pressed);
        pressed = 0;
    }
    if (F.open)
    {
        filter_input(pressed);
        pressed = 0;
    }
#if defined(STATION_EMBEDDED) || defined(STATION_STEREO) || defined(STATION_ARCADE_SETS)
    if (V.open)
    {
        if (pressed & (BIT(BTN_UP) | BIT(BTN_DOWN)))
        {
            V.choice = (V.choice + ((pressed & BIT(BTN_DOWN)) ? 1 : V.count - 1)) % V.count;
            sfx_play(SFX_CLICK);
        }
        if (pressed & BIT(BTN_CROSS))
        {
            V.open = false;
            V.picked_game = V.game + 1;
            V.picked = V.choice;
#if defined(STATION_EMBEDDED)
            play_game(V.game, false, true); /* (clears the set: it's given after) */
            app_embedded_set(app.library.games[V.index[V.choice]].path);
#elif defined(STATION_ARCADE_SETS)
            play_game(V.game, false, true); /* (clears the set: it's given after) */
            V.start = V.index[V.choice] + 1;
#else
            const int game = V.game;
            play_game(game, false, true); /* (clears the set: it's given after) */
            host_set_arcade_set(V.choice > 0 ? V.path[V.choice] : NULL);
#endif
            sfx_play(SFX_SELECT);
        }
        if (pressed & BIT(BTN_CIRCLE))
        {
            V.open = false;
            sfx_play(SFX_BACK);
        }
        pressed = 0;
    }
#endif
    if (S.dialog)
    {
        if (pressed & (BIT(BTN_LEFT) | BIT(BTN_RIGHT) | BIT(BTN_UP) | BIT(BTN_DOWN)))
        {
            S.dialog_choice ^= 1;
            sfx_play(SFX_CLICK);
        }
        if (pressed & BIT(BTN_CROSS))
        {
            S.dialog = false;
            S.resume = S.dialog_choice == 0;
            S.launch_t = 0.0001f;
        }
        if (pressed & BIT(BTN_CIRCLE))
        {
            S.dialog = false;
            host_set_initial_disc(-1);
            sfx_play(SFX_BACK);
        }
        pressed = 0;
    }
    if (S.launch_t <= 0.0f)
    {
        int before = S.cursor;
        int row = theme.layout == LAYOUT_GRID ? GRID_COLS : 1;
        if (pressed & BIT(BTN_LEFT))
            --S.cursor;
        if (pressed & BIT(BTN_RIGHT))
            ++S.cursor;
        if (pressed & BIT(BTN_UP))
            S.cursor = S.cursor - row >= 0 ? S.cursor - row : (row > 1 ? S.cursor : S.cursor - 1);
        if (pressed & BIT(BTN_DOWN))
            S.cursor = S.cursor + row < S.view_count ? S.cursor + row : (row > 1 ? S.cursor : S.cursor + 1);
        if (pressed & BIT(BTN_L2))
            S.cursor -= 8; /* a few games at once */
        if (pressed & BIT(BTN_R2))
            S.cursor += 8;
        S.cursor = S.cursor < 0 ? 0 : S.cursor >= S.view_count ? (S.view_count ? S.view_count - 1 : 0)
                                                                : S.cursor;
        if (S.cursor != before)
        {
            sfx_play(SFX_CLICK);
            S.title_fade = 0.35f;
        }
        /* Left or right pressed and the cursor moved: the case gets a knock that way, as if the right stick had been flicked
         * that way. With nowhere to go (the first or last game, or a single one) there is no knock, only the buzz below. */
        if (shelf_cases() && !S.dialog && S.cursor != before)
        {
            if (pressed & BIT(BTN_LEFT))
                S.nudge_v -= NUDGE_SPEED;
            if (pressed & BIT(BTN_RIGHT))
                S.nudge_v += NUDGE_SPEED;
        }
        /* Left or right pressed with nowhere to go (the first or last game, or a single one): a small vibration */
        if (S.cursor == before && (pressed & (BIT(BTN_LEFT) | BIT(BTN_RIGHT))) && !S.dialog && app.global.vibration > 0 &&
            !S.buzz_locked)
        {
            const float level = app.global.vibration * 0.25f; /* Settings > Controls > Vibration */
            plat_rumble(app_nav_pad(), 0, (uint16_t)(26000.0f * level)); /* the controller that pressed: the navigating one */
            S.buzz_t = BUZZ_TIME;
            S.buzz_locked = true; /* once: holding the direction (it auto-repeats) doesn't buzz again */
        }
        /* L1 / R1: the category tab to the left / right; Options: the filter and the order */
        if (pressed & BIT(BTN_L1))
            change_category(-1);
        if (pressed & BIT(BTN_R1))
            change_category(1);
        if (pressed & BIT(BTN_START))
            filter_open();
        int game = selected_game();
        /* L3 turns the case round, R3 marks a favourite: both stick clicks at once (the in-game menu's buttons, pressed
         * on the shelf by habit) do neither */
        const uint32_t sticks = BIT(BTN_L3) | BIT(BTN_R3);
        if ((pressed & sticks) == sticks)
            pressed &= ~sticks;
        const bool favourite = (pressed & BIT(BTN_R3)) != 0;
        if (favourite && game >= 0)
        {
            GameStats *st = stats_get(app.library.games[game].id);
            if (st)
            {
                st->favorite = !st->favorite;
                stats_save();
                app_toast(st->favorite ? "Added to favorites" : "Removed from favorites");
                sfx_play(SFX_SELECT);
                if (app.global.shelf_category == CAT_FAVORITES)
                    build_view(game);
            }
        }
        if ((pressed & BIT(BTN_L3)) && S.view_count && !S.dialog)
        {
            /* the shelf and Details: L3 turns the selected case round to its box back and to its front again, when the
             * game has one (the order is chosen in the filter, Options) */
            if (game >= 0 && has_back(&app.library.games[game]))
            {
                S.flipped = !S.flipped;
                if (S.round < 0.001f)
                    S.flip_dir = S.tilt < 0.0f ? -1.0f : 1.0f;
                sfx_play(SFX_CLICK);
            }
        }
        else if ((pressed & BIT(BTN_L3)) && !S.details && !S.filter[0])
        {
            /* an empty shelf: nothing to order, so L3 looks for games, as Settings > Rescan library does */
            app_rescan();
            sfx_play(SFX_SELECT);
            if (!app.library.count)
                app_toast("No new games found...");
            game = selected_game();
        }
#if !defined(STATION_NO_SAVES_SCREEN)
        if ((pressed & BIT(BTN_MENU)) && !S.details && !STATION_SUPERMODEL_SHELF) /* YmirStation: the Saturn's Saves screen (saturn_saves.inc) */
        {
            sfx_play(SFX_SELECT);
            memcards_open(SCREEN_LIBRARY);
            return;
        }
#endif
        const bool details_was_open = S.details;
        if ((pressed & BIT(BTN_TRIANGLE)) && game >= 0 && !S.details)
        {
            S.details = true;
            sfx_play(SFX_SELECT);
        }
        /* Details: Triangle opens or closes the case; O closes Details */
        if (details_was_open && S.details && game >= 0 && (pressed & BIT(BTN_TRIANGLE)) && !S.dialog && shelf_cases()
#if defined(STATION_ARCADE_SHELF)
            && poster_detail_kind(&app.library.games[game]) >= 0
#elif defined(STATION_STEREO)
            && (library_media(&app.library.games[game]) != LIBRARY_STEREO_ARCADE ||
                poster_has_cabinet(&app.library.games[game]))
#endif
        )
        {
            S.case_open = !S.case_open;
            sfx_play(S.case_open ? SFX_SELECT : SFX_BACK);
        }
        if ((pressed & BIT(BTN_CIRCLE)) && S.details)
        {
            S.details = false;
            sfx_play(SFX_BACK);
        }
        {
            /* the case Triangle opened closes with Details, and when another game is chosen */
            static int open_game = -1;
            if (!S.details || game != open_game)
                S.case_open = false;
            /* a case turned round to its back turns to its front again when another game is chosen */
            if (game != open_game)
            {
                S.flipped = false;
                S.round = 0.0f; /* the next case isn't seen turning */
            }
            open_game = game;
        }
        if ((pressed & BIT(BTN_CROSS)) && game >= 0)
            play_game(game, true, false);
        if ((pressed & BIT(BTN_SQUARE)) && S.details && game >= 0)
        {
            sfx_play(SFX_SELECT);
            picker_open(game);
        }
        else if (pressed & BIT(BTN_SQUARE))
        {
            sfx_play(SFX_SELECT);
            config_save(&app.global, app.paths.config);
            /* with the game under the cursor, so Settings can be for "This game" or "All games" */
            app_open_shelf_settings(game >= 0 ? &app.library.games[game] : NULL);
        }
    }

    /* holding O on the shelf closes the app */
    {
        const bool circle = (app.pads[app_nav_pad()].buttons & BIT(BTN_CIRCLE)) != 0;
        static float hold;
        static bool armed; /* O was pressed on the free shelf: not carried over from a menu, details or a dialog */
        if (!circle)
        {
            if (armed && hold > 0.0f && hold < QUIT_HOLD) /* a tap, not a hold */
                app_toast("Hold to exit " SwanStationPS5_TITLE "...");
            hold = 0.0f, armed = false;
        }
        else if (hold == 0.0f && !armed)
            armed = circle_on_shelf;
        if (circle && armed && !S.dialog && !P.open && S.launch_t <= 0.0f)
        {
            hold += app.dt;
            if (hold >= QUIT_HOLD)
                app.quit_requested = true;
        }
        else if (!circle)
            hold = 0.0f;
        S.quit_hold = hold;
    }

    /* ------------------------------------------------ animation */
    anim_approach(&S.pos, (float)S.cursor, app.dt, 16.0f);
    {
        /* the buzz can come again once left or right has been let go */
        const PadState *nav = &app.pads[app_nav_pad()];
        if (!(nav->buttons & (BIT(BTN_LEFT) | BIT(BTN_RIGHT))) && abs(nav->lx) < 20000)
            S.buzz_locked = false;
    }
    if (S.buzz_t > 0.0f)
    {
        S.buzz_t -= app.dt;
        if (S.buzz_t <= 0.0f)
            plat_rumble(app_nav_pad(), 0, 0);
    }
    {
        /* the knock: a damped spring, so the case swings that way, a touch past, and settles */
        const float dt = fminf(app.dt, 0.05f), k = 110.0f, c = 9.0f;
        S.nudge_v += (-k * S.nudge - c * S.nudge_v) * dt;
        S.nudge += S.nudge_v * dt;
        if (!shelf_cases() || (fabsf(S.nudge) < 0.0005f && fabsf(S.nudge_v) < 0.005f))
            S.nudge = S.nudge_v = 0.0f;
        S.nudge = fmaxf(fminf(S.nudge, 0.5f), -0.5f);
    }
    {
        /* the right stick turns the selected case (sideways) and tilts it (up or down), only as far as its back stays
         * out of view */
        float push = 0.0f, lift = 0.0f;
        bool moving = false; /* the left stick or the d-pad is in use: it moves through the shelf, and nothing else turns the case */
        {
            const PadState *nav = &app.pads[app_nav_pad()];
            if (nav->connected)
            {
                push = nav->rx / 32767.0f;
                lift = nav->ry / 32767.0f;
                moving = (nav->buttons & (BIT(BTN_LEFT) | BIT(BTN_RIGHT) | BIT(BTN_UP) | BIT(BTN_DOWN))) != 0 ||
                         abs(nav->lx) > 20000 || abs(nav->ly) > 20000;
            }
        }
        const float dead = 0.25f;
        push = fabsf(push) < dead ? 0.0f : (push - (push > 0 ? dead : -dead)) / (1.0f - dead);
        lift = fabsf(lift) < dead ? 0.0f : (lift - (lift > 0 ? dead : -dead)) / (1.0f - dead);
        /* only the four ways, never a diagonal: the axis pushed further wins */
        if (fabsf(push) >= fabsf(lift))
            lift = 0.0f;
        else
            push = 0.0f;
        const bool case_launch = S.launch_t > 0.0f && !S.starting && shelf_cases() && launch_animated(selected_game());
        if (case_launch)
            moving = false;
        if (S.dialog || P.open || (S.launch_t > 0.0f && !case_launch) || !shelf_cases() || moving)
            push = lift = 0.0f;
#if defined(STATION_ARCADE_SHELF)
        push = lift = 0.0f; /* Supermodel's shelf: the right stick doesn't turn the pictures */
#endif
        if (case_launch)
        {
            push *= LAUNCH_STICK;
            lift *= LAUNCH_STICK;
        }
        /* with the left stick in use the right one is ignored, and what it had turned goes back fast: the knock of a press
         * is a way of its own, never mixed with a tilt */
        const float follow = moving ? 24.0f : 12.0f;
        anim_approach(&S.pitch, -lift * case3d_max_pitch(), app.dt, follow); /* stick up: the top goes away */
        anim_approach(&S.tilt, push * case3d_max_yaw(), app.dt, follow);
        anim_approach(&S.round, S.flipped ? 1.0f : 0.0f, app.dt, 6.0f); /* Box backs: L3 */
    }
    S.details_t = fminf(fmaxf(S.details_t + (S.details ? app.dt : -app.dt) * 8.0f, 0.0f), 1.0f);
    S.case_open_t = fminf(fmaxf(S.case_open_t + (S.case_open ? app.dt : -app.dt) * 2.5f, 0.0f), 1.0f);
    if (S.title_fade > 0)
        S.title_fade = fmaxf(S.title_fade - app.dt, 0.0f);
    int game = selected_game();
    if (game >= 0)
        S.last_cursor_game = game;
    if (S.starting)
    {
        /* the last frame (disc and "Loading") stays on screen while the game loads */
        S.starting = false;
        S.launch_t = 0.0f;
        start_black = true; /* this frame is still drawn: black, not the shelf for a moment */
        config_save(&app.global, app.paths.config);
#if defined(STATION_ARCADE_SETS)
        if (V.start > 0 && V.start <= app.library.count)
            game = V.start - 1; /* the version picked in the menu */
        V.start = 0;
#endif
        app_start_game(game, S.resume);
    }
    else if (S.launch_t > 0.0f)
    {
        const float before = S.launch_t;
        S.launch_t = fminf(S.launch_t + app.dt, launch_total());
        if (shelf_cases() && launch_animated(game) && before < CASE_SPIN_START && S.launch_t >= CASE_SPIN_START
#if defined(STATION_ARCADE_SHELF)
            && false /* a poster: no disc spins up */
#elif defined(STATION_PCE)
            && (game < 0 || library_media(&app.library.games[game]) == 1) /* a HuCard doesn't spin up */
#elif defined(STATION_MD)
            && (game < 0 || library_media(&app.library.games[game]) == LIBRARY_MD_CD ||
                library_media(&app.library.games[game]) == LIBRARY_MD_32X_CD) /* nor does a cartridge */
#elif defined(STATION_BOXES)
            && false /* a cartridge doesn't spin up */
#endif
        )
            sfx_play_disc();
        if (S.launch_t >= launch_total())
            S.starting = true;
    }
    plat_profile("start");
    covers_update_view(S.view, S.view_count, S.cursor);
    update_tint(game);
    plat_profile("covers-upload");

    /* ------------------------------------------------ shelf */
    shelf_backdrop();
    if (theme.shelf_plank)
    {
        const float py = CENTER_Y + COVER_H * 0.5f + 8;
        draw_rect(180, py + 30, plat_width() - 360, 22, 0x60000000u);  /* its shadow */
        draw_rrect(160, py, plat_width() - 320, 34, 4, 0xff7a4e2eu);
        draw_rect(160, py + 22, plat_width() - 320, 12, 0xff5e3a22u);
    }
    plat_profile("backdrop");
    /* the fade to black is the last LAUNCH_TIME; the disc animation comes first */
    float launch = S.launch_t > 0.0f ? fmaxf(S.launch_t - (launch_total() - LAUNCH_TIME), 0.0f) / LAUNCH_TIME : 0.0f;
    if (S.view_count > 0 && theme.layout == LAYOUT_GRID)
    {
        draw_grid(game, launch);
        draw_details(&app.library.games[game], S.details_t);
        plat_profile("covers");
    }
    else if (S.view_count > 0 && theme.layout == LAYOUT_SPINES)
    {
        draw_spines(launch);
        plat_profile("covers");
        float text_a = (1.0f - launch) * (1.0f - S.title_fade / 0.35f * 0.8f);
        draw_info(&app.library.games[game], text_a);
        draw_details(&app.library.games[game], S.details_t);
        plat_profile("info");
    }
    else if (S.view_count > 0)
    {
        int first = (int)floorf(S.pos) - 6, last = (int)ceilf(S.pos) + 6;
        const int base = (int)floorf(S.pos + 0.5f);
        const bool cases_ = shelf_cases();
        /* with the details panel open the other covers fade away and the chosen one slides to the left, clear of the panel */
        const float det = 1.0f - (1.0f - S.details_t) * (1.0f - S.details_t);
        const float det_shift = det * ((plat_width() - 668.0f) * 0.5f - CENTER_X);
        /* where the cover at (ring, side) stands: its centre, scale, width and the shade it is drawn with */
        struct Place
        {
            int k;
            float ox, scale, squeeze, width, ad, yaw, pitch;
            uint32_t tint;
        };
        #define PLACE(out, ring_, side_)                                                                           \
            do                                                                                                    \
            {                                                                                                     \
                struct Place *pl = &(out);                                                                        \
                pl->k = base + (ring_) * (side_);                                                                 \
                float d_ = pl->k - S.pos, ad_ = fabsf(d_), near_ = ad_ < 1.0f ? ad_ : 1.0f;                       \
                /* a light perspective: the selected cover comes forward, the others step back, each a little */  \
                /* further than the one before (as in the PS5X360 shelf) */                                       \
                float depth_ = 1.0f / (1.0f + (cases_ ? 0.22f : 0.06f) * (ad_ > 1.0f ? ad_ - 1.0f : 0.0f));         \
                const float gap_ = cases_ ? CASE_SIDE_GAP : SIDE_GAP, stack_ = cases_ ? CASE_STACK_GAP : STACK_GAP; \
                pl->ox = ad_ < 1.0f ? d_ * gap_                                                                   \
                                    : (d_ > 0 ? 1.0f : -1.0f) * (gap_ + (ad_ - 1.0f) * stack_ * depth_);          \
                pl->scale = (1.0f - near_ * (1.0f - SIDE_SCALE)) * depth_ * (1.0f + 0.06f * (1.0f - near_));      \
                pl->squeeze = 1.0f - near_ * (1.0f - SIDE_SQUEEZE);                                               \
                if (pl->k == S.cursor && !cases_) /* the 3D cases stay where they are: only their disc comes near */ \
                    pl->scale *= 1.0f + launch * 0.12f;                                                           \
                pl->ad = ad_;                                                                                     \
                float fade_ = ad_ > 4.0f ? fmaxf(0.0f, 1.0f - (ad_ - 4.0f) / 2.0f) : 1.0f;                       \
                float shade_ = (1.0f - near_ * 0.4f) * fade_ * (pl->k == S.cursor || cases_ ? 1.0f : 1.0f - launch)    \
                              * (cases_ && ad_ > 1.0f ? 1.0f / (1.0f + 0.2f * (ad_ - 1.0f)) : 1.0f);    \
                uint8_t s8_ = (uint8_t)(255 * shade_);                                                            \
                pl->tint = 0xff000000u | (uint32_t)s8_ << 16 | (uint32_t)s8_ << 8 | s8_;                          \
                PlatTexture *tx_ = pl->k >= 0 && pl->k < S.view_count ? shelf_cover(S.view[pl->k]) : NULL;      \
                int tw_ = 1, th_ = 1;                                                                             \
                plat_texture_size(tx_, &tw_, &th_);                                                               \
                float aspect_ = tx_ ? (float)tw_ / th_ : no_cover_icon() ? no_cover_aspect() : 0.88f;                \
                pl->width = COVER_H * pl->scale * aspect_ * pl->squeeze;                                          \
                pl->yaw = pl->pitch = 0.0f;                                                                       \
                if (cases_)                                                                                       \
                {                                                                                                 \
                    pl->yaw = (d_ > 1.0f ? 1.0f : d_ < -1.0f ? -1.0f : d_) * SIDE_YAW + fmaxf(fminf(S.tilt + S.nudge, case3d_max_yaw()), -case3d_max_yaw()) * (1.0f - near_);   \
                    pl->pitch = S.pitch * (1.0f - near_);                                                         \
                    pl->width = COVER_H * case_base() * pl->scale * (case3d_aspect() * cosf(pl->yaw) +            \
                                                       case3d_depth() * fabsf(sinf(pl->yaw)));                    \
                }                                                                                                 \
            } while (0)
        /* far to near, so the selected cover is drawn last. A cover beside the middle is mostly hidden by the
         * nearer one: only the part that shows is drawn (a clip, so the software renderer skips the rest) */
        for (int ring = 6; ring >= 0; --ring)
            for (int side = -1; side <= 1; side += 2)
            {
                if (ring == 0 && side == 1)
                    continue;
                struct Place me;
                PLACE(me, ring, side);
                int k = me.k;
                if (k < first || k > last || k < 0 || k >= S.view_count)
                    continue;
                bool selected = k == S.cursor;
                bool clipped = false;
                if (!selected && det > 0.0f)
                {
                    const uint32_t a = (uint32_t)(255.0f * (1.0f - det));
                    if (a == 0)
                        continue;
                    me.tint = (me.tint & 0x00ffffffu) | (a << 24);
                }
                if (ring > 0)
                {
                    struct Place nearer;
                    PLACE(nearer, ring - 1, side);
                    float edge = CENTER_X + nearer.ox + side * nearer.width * 0.5f;
                    if (side > 0 ? edge >= plat_width() : edge <= 0)
                        continue; /* wholly behind the nearer one */
                    if (!cases_) /* the cases (GPU only) don't need it, and it would cut off the side of the next one */
                    {
                        if (side > 0)
                            plat_set_clip((int)edge, 0, plat_width() - (int)edge, plat_height());
                        else
                            plat_set_clip(0, 0, (int)edge, plat_height());
                        clipped = true;
                    }
                }
                int index = S.view[k];
                if (cases_ && selected && S.case_open_t > 0.0f && !(S.launch_t > 0.0f && launch_animated(S.view[k])))
                {
                    /* Details, Triangle: the case open, its disc or cartridge lying in it */
                    const float o = S.case_open_t, eased = o * o * (3.0f - 2.0f * o);
                    case3d_launch(eased, 0.0f, true);
#if defined(STATION_PCE)
                    case3d_hucard(library_media(&app.library.games[index]) != 1);
#endif
                    const Game *og = &app.library.games[index];
                    case3d_disc_art(art_get(og, ART_DISC));
                    case3d_disc_art_pending(art_pending(og, ART_DISC));
                }
                if (cases_ && selected && S.launch_t > 0.0f && launch_animated(S.view[k]))
                {
                    /* the chosen case: the lid opens and the CD spins up on its tray while the game loads */
                    const float t = S.launch_t, o = fminf(t / 0.95f, 1.0f);
                    const float u = fmaxf(t - CASE_SPIN_START, 0.0f);
                    case3d_launch(o * o * (3.0f - 2.0f * o), 7.0f * u * u, launch_in_case(index));
#if defined(STATION_PCE)
                    case3d_hucard(library_media(&app.library.games[index]) != 1); /* a HuCard comes out, not a CD */
#endif
                    /* its disc or cartridge scan all the way through (draw_case passes it only while the case is
                     * selected, which it stops being half way), and none drawn while the scan is still on its way */
                    const Game *lg = &app.library.games[index];
                    case3d_disc_art(art_get(lg, ART_DISC));
                    case3d_disc_art_pending(art_pending(lg, ART_DISC));
                }
                if (cases_ && selected)
                    details_grow_next = details_grow(&app.library.games[index], shelf_cover(index), det);
#if defined(STATION_ARCADE_SHELF)
                poster_grow_next = 1.0f + POSTER_SELECTED_GROW * fmaxf(0.0f, 1.0f - me.ad);
#endif
                if (cases_)
                    draw_case(shelf_cover(index), &app.library.games[index], CENTER_X + me.ox + (selected ? det_shift : 0.0f), flow_y(),
                              COVER_H * me.scale, me.yaw, me.pitch, me.tint, selected && me.ad < 0.25f && launch < 0.5f);
                else
                    draw_cover(shelf_cover(index), &app.library.games[index], CENTER_X + me.ox + (selected ? det_shift : 0.0f), flow_y(),
                               COVER_H * me.scale, me.squeeze, me.tint, selected && me.ad < 0.25f && launch < 0.5f);
                if (clipped)
                    plat_set_clip(0, 0, 0, 0);
            }
        #undef PLACE
        plat_profile("covers");
        float text_a = (1.0f - launch) * (1.0f - S.title_fade / 0.35f * 0.8f) * (1.0f - det);
        if (text_a > 0.0f) /* the title and the tags go while the details panel is open */
            draw_info(&app.library.games[game], text_a);
        draw_details(&app.library.games[game], S.details_t);
        plat_profile("info");
    }
    else if (S.filter[0])
    {
        /* the filter finds nothing: not the empty shelf's instructions, only that */
        const float w = 760, h = 230, x = CENTER_X - w * 0.5f, y = 360;
        draw_rrect(x, y, w, h, TH_RADIUS, TH_CARD_SOFT);
        icon_draw(ICON_SEARCH, CENTER_X - 32, y + 28, 64, TH_TEXT_DIM);
        text_draw_fit(CENTER_X, y + 112, 30, FONT_BOLD, TH_TEXT, ALIGN_CENTER, w - 60, tr("No game matches the filter."));
        char shown[64];
        snprintf(shown, sizeof(shown), "\"%.40s\"", S.filter);
        text_draw_fit(CENTER_X, y + 164, 24, FONT_REGULAR, TH_TEXT_DIM, ALIGN_CENTER, w - 60, shown);
    }
    else if (app_library_loading())
    {
        /* NFS shares are still being mounted or listed: the games are on their way, the shelf isn't empty */
        const float w = 900, h = 230, x = CENTER_X - w * 0.5f, y = 360;
        const float pulse = 0.55f + 0.45f * sinf((float)(plat_ticks_us() % 6283185u) / 1e6f * 4.0f);
        draw_rrect(x, y, w, h, TH_RADIUS, TH_CARD_SOFT);
        icon_draw(ICON_WIFI, CENTER_X - 32, y + 28, 64, argb_alpha(TH_FOCUS, pulse));
        text_draw_fit(CENTER_X, y + 112, 30, FONT_BOLD, TH_TEXT, ALIGN_CENTER, w - 60,
                      tr("Getting your games from the network share..."));
        text_draw_fit(CENTER_X, y + 164, 24, FONT_REGULAR, TH_TEXT_DIM, ALIGN_CENTER, w - 60,
                      tr("Your shelf fills in as soon as the list arrives."));
    }
    else
    {
        float w = 1200, x = CENTER_X - w * 0.5f, y = 300;
        /* the line about discs closes the card, a little bigger than the rest; two lines if it does not fit in one */
        char tip1[256], tip2[256];
#if defined(SwanStationPS5_CORE_YMIR)
        /* YmirStation: games come over FTP or the network (discs from a USB drive are the PS1's only) */
        const int tip_lines = split_two_lines(28, FONT_REGULAR, w - 100,
                                              tr("Copy your disc images (.chd, .cue, .iso) over FTP, or add NFS shares in Settings > System."),
                                              tip1, tip2, sizeof(tip1));
#elif defined(STATION_PCE)
        const int tip_lines = split_two_lines(28, FONT_REGULAR, w - 100,
                                              tr("Copy your HuCards (.pce, .sgx) and CD images (.chd, .cue) over FTP, or add NFS shares in Settings > System."),
                                              tip1, tip2, sizeof(tip1));
#elif defined(STATION_SHELF_TIP)
        /* another system's: its profile's line */
        const int tip_lines = split_two_lines(28, FONT_REGULAR, w - 100, tr(STATION_SHELF_TIP), tip1, tip2, sizeof(tip1));
#else
        const int tip_lines = split_two_lines(28, FONT_REGULAR, w - 100,
                                              tr("You can also plug in a USB disc drive and put in your own PS1 discs: they are copied to your shelf."),
                                              tip1, tip2, sizeof(tip1));
#endif
        float h = (app.sandboxed ? 396 : 374) + (tip_lines - 1) * 38 + 44;
        draw_rrect(x, y, w, h, TH_RADIUS, TH_CARD_SOFT);
        icon_draw(ICON_DISC, CENTER_X - 32, y + 30, 64, TH_FOCUS);
        text_draw(CENTER_X, y + 108, 36, FONT_BOLD, TH_TEXT, ALIGN_CENTER, tr("Your shelf is empty"));
        char line[SwanStationPS5_PATH_MAX + 64];
        snprintf(line, sizeof(line), tr("Games: %s/"), app.paths.games);
        text_draw(CENTER_X, y + 156, 24, FONT_REGULAR, TH_TEXT, ALIGN_CENTER, line);
#if defined(STATION_PCE)
        text_draw(CENTER_X, y + 190, 22, FONT_REGULAR, TH_TEXT_DIM, ALIGN_CENTER,
                  tr("Also: TurboStation or pce folders in /mnt/usb0, /mnt/ext1"));
        snprintf(line, sizeof(line), tr("System Card BIOS (CD games only): %s/"), app.paths.bios);
#elif defined(STATION_DRIVES_TIP)
        text_draw(CENTER_X, y + 190, 22, FONT_REGULAR, TH_TEXT_DIM, ALIGN_CENTER, tr(STATION_DRIVES_TIP));
        snprintf(line, sizeof(line), tr(STATION_BIOS_TIP), app.paths.bios);
#else
        text_draw(CENTER_X, y + 190, 22, FONT_REGULAR, TH_TEXT_DIM, ALIGN_CENTER,
                  tr("Also: /data/YmirPS5/games/ and YmirStation or YmirPS5 folders in /mnt/usb0, /mnt/ext1"));
        snprintf(line, sizeof(line), tr("Saturn BIOS (required): %s/"), app.paths.bios);
        if (strcmp(app.paths.bios, "/data/YmirPS5/bios") != 0)
            strncat(line, " | /data/YmirPS5/bios/", sizeof(line) - strlen(line) - 1);
#endif
        text_draw(CENTER_X, y + 226, 24, FONT_REGULAR, TH_TEXT, ALIGN_CENTER, line);
        if (app.sandboxed)
        {
            /* games copied another way can't be found without listing /data */
            text_draw(CENTER_X, y + 262, 22, FONT_REGULAR, TH_GOLD, ALIGN_CENTER,
                      tr("Nothing unlocked /data (LegacyJB, etaHEN...), so " SwanStationPS5_TITLE " can't look into the games folder."));
#if !defined(SwanStationPS5_STATION)
            text_draw(CENTER_X, y + 294, 22, FONT_REGULAR, TH_TEXT_DIM, ALIGN_CENTER,
                      tr("On your PC:  python tools/SwanStationPS5_sync.py index --host <PS5 IP>"));
#endif
        }
#if !defined(SwanStationPS5_STATION)
        else
            text_draw(CENTER_X, y + 274, 22, FONT_REGULAR, TH_TEXT_DIM, ALIGN_CENTER,
                      tr("On your PC:  python tools/SwanStationPS5_sync.py upload --host <PS5 IP>"));
#endif
        /* and the other way, last: your own discs */
        const float tip_y = y + (app.sandboxed ? 330 : 310);
        text_draw_fit(CENTER_X, tip_y, 28, FONT_REGULAR, TH_TEXT, ALIGN_CENTER, w - 80, tip1);
        if (tip_lines > 1)
            text_draw_fit(CENTER_X, tip_y + 38, 28, FONT_REGULAR, TH_TEXT, ALIGN_CENTER, w - 80, tip2);
        /* the setup's Your games page has the drives' folder and the NFS shares in one place */
        text_draw_fit(CENTER_X, tip_y + 38 * tip_lines + 10, 22, FONT_REGULAR, TH_TEXT_DIM, ALIGN_CENTER, w - 80,
                      tr("Settings > About > Run setup again: your games' folders, NFS shares and BIOS, page by page"));
    }

    draw_header();
    plat_profile("header");
    /* L3 only when the selected game has a box back to turn the case round to */
    const bool flip = game >= 0 && has_back(&app.library.games[game]);
    int glyphs[6] = {GLYPH_CROSS, GLYPH_TRIANGLE, GLYPH_SQUARE};
    const char *labels[6] = {"Play", "Details", "Settings"};
    int count = 3;
    if (flip)
    {
        glyphs[count] = GLYPH_L3;
        labels[count++] = S.flipped ? "Flip to front" : "Flip to back";
    }
    glyphs[count] = GLYPH_R3;
    labels[count++] = "Favorite";
#if defined(STATION_ARCADE_SHELF)
    (void)0; /* (no Saves screen: Supermodel keeps its own save states and NVRAM, from a game's menu) */
#elif defined(STATION_NO_SAVES_SCREEN)
    /* (StereoStation: no Saves screen) */
#elif defined(SwanStationPS5_STATION)
    glyphs[count] = GLYPH_TOUCHPAD;
    labels[count++] = "Saves";
#else
    glyphs[count] = GLYPH_TOUCHPAD;
    labels[count++] = "M.Card";
#endif
    /* in Details: Play, the flip (L3, when the game has a box back) and Favorite (R3) down here; Choose a cover and the
     * case (Triangle) are in the panel itself */
    int details_glyphs[3] = {GLYPH_CROSS};
    const char *details_labels[3] = {"Play"};
    int details_count = 1;
    if (game >= 0 && has_back(&app.library.games[game]))
    {
        details_glyphs[details_count] = GLYPH_L3;
        details_labels[details_count++] = S.flipped ? "Flip to front" : "Flip to back";
    }
    details_glyphs[details_count] = GLYPH_R3;
    details_labels[details_count++] = "Favorite";
    if (F.open)
    {
        static const int fglyphs[] = {GLYPH_CROSS, GLYPH_SQUARE, GLYPH_TRIANGLE, GLYPH_START, GLYPH_CIRCLE};
        static const char *const flabels[] = {"Type", "Delete", "Clear", "Apply", "Back"};
        app_draw_hints(fglyphs, flabels, 5, NULL);
        const HintCombo fright[2] = {{{GLYPH_L2}, 1, '+', "Symbols"}, {{GLYPH_R2}, 1, '+', "Sort"}};
        app_draw_hints_right(fright, 2);
    }
    else
    {
        /* on the right: L1 / R1 the category tabs, Options the filter (R2 there also changes the order) */
        const HintCombo right[2] = {{{GLYPH_L1, GLYPH_R1}, 2, '/', "Category"}, {{GLYPH_START}, 1, '+', "Filter"}};
        if (S.details && S.view_count)
            app_draw_hints_both(details_glyphs, details_labels, details_count, right, 2);
        else if (S.view_count)
            app_draw_hints_both(glyphs, labels, count, right, 2);
        else
        {
            static const int empty_glyphs[] = {GLYPH_L3};
            static const char *const empty_labels[] = {"Reload"};
            app_draw_hints_both(empty_glyphs, empty_labels, S.filter[0] ? 0 : 1, right, 2);
        }
    }
    plat_profile("hints");

    /* the continue dialog */
    S.dialog_t = fminf(fmaxf(S.dialog_t + (S.dialog ? app.dt : -app.dt) * 8.0f, 0.0f), 1.0f);
    if (S.dialog_t > 0.0f && game >= 0)
    {
        float t = S.dialog_t, e = 1.0f - (1.0f - t) * (1.0f - t);
        draw_rect(0, 0, plat_width(), plat_height(), argb_alpha(0xc0000000u, t));
        const float w = 1000, h = 420, x = CENTER_X - w * 0.5f, y = 330 + (1.0f - e) * 40;
        draw_rrect(x, y, w, h, TH_RADIUS, argb_alpha(TH_CARD, t));
        text_draw_fit(x + 40, y + 30, 32, FONT_BOLD, argb_alpha(TH_TEXT, t), ALIGN_LEFT, w - 80,
                      shelf_game_title(&app.library.games[game]));
        const char *labels[2] = {tr("Continue"), tr("Start over")};
        char age[64], ago[48];
        long a = S.resume_age;
        if (a < 120)
            str_copy(ago, sizeof(ago), "");
        else if (a < 3600)
            snprintf(ago, sizeof(ago), tr("%ld min ago"), a / 60);
        else if (a < 86400)
            snprintf(ago, sizeof(ago), tr("%ld h ago"), a / 3600);
        else
            snprintf(ago, sizeof(ago), tr("%ld days ago"), a / 86400);
        if (ago[0])
            snprintf(age, sizeof(age), tr("Saved %s"), ago);
        else
            str_copy(age, sizeof(age), tr("Saved just now"));
        for (int i = 0; i < 2; ++i)
        {
            float bx = x + 40 + i * (w - 80) * 0.5f, bw = (w - 80) * 0.5f - 12, by = y + 100, bh = 280;
            bool on = i == S.dialog_choice;
            draw_rrect(bx, by, bw, bh, TH_RADIUS_SMALL, argb_alpha(on ? TH_ROW_SELECTED : TH_PILL, t));
            if (on)
                draw_rrect_outline(bx, by, bw, bh, TH_RADIUS_SMALL, 3, argb_alpha(TH_FOCUS, t));
            if (i == 0 && S.resume_thumb)
                plat_draw_texture(S.resume_thumb, bx + (bw - 256) * 0.5f, by + 24, 256, 192,
                                  argb_alpha(0xffffffffu, t), false);
            else
                icon_draw(i == 0 ? ICON_PLAYER_PLAY : ICON_REFRESH, bx + bw * 0.5f - 48, by + 70, 96,
                          argb_alpha(TH_FOCUS, t));
            text_draw(bx + bw * 0.5f, by + 226, 28, FONT_BOLD, argb_alpha(TH_TEXT, t), ALIGN_CENTER,
                      labels[i]);
            if (i == 0)
                text_draw(bx + bw * 0.5f, by + bh + 14, 20, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, t),
                          ALIGN_CENTER, age);
        }
    }

#if defined(STATION_EMBEDDED) || defined(STATION_STEREO) || defined(STATION_ARCADE_SETS)
#if defined(STATION_EMBEDDED) || defined(STATION_ARCADE_SETS)
    /* a game's versions (V) */
#else
    /* an arcade game's releases (V) */
#endif
    V.t = fminf(fmaxf(V.t + (V.open ? app.dt : -app.dt) * 8.0f, 0.0f), 1.0f);
    if (V.t > 0.0f && V.count > 0 && V.game >= 0 && V.game < app.library.count)
    {
        const float t = V.t, e = 1.0f - (1.0f - t) * (1.0f - t);
        draw_rect(0, 0, plat_width(), plat_height(), argb_alpha(0xc0000000u, t));
#if defined(STATION_EMBEDDED) || defined(STATION_ARCADE_SETS)
        const float w = 860, row = 64, h = 130 + V.count * row + 30, x = CENTER_X - w * 0.5f,
#else
        const float w = 760, row = 64, h = 130 + V.count * row + 30, x = CENTER_X - w * 0.5f,
#endif
                    y = plat_height() * 0.5f - h * 0.5f + (1.0f - e) * 40;
        draw_rrect(x, y, w, h, TH_RADIUS, argb_alpha(TH_CARD, t));
        text_draw_fit(x + 40, y + 30, 32, FONT_BOLD, argb_alpha(TH_TEXT, t), ALIGN_LEFT, w - 80,
                      shelf_game_title(&app.library.games[V.game]));
        text_draw(x + 40, y + 78, 22, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, t), ALIGN_LEFT, tr("Which version?"));
        for (int i = 0; i < V.count; ++i)
        {
#if defined(STATION_EMBEDDED) || defined(STATION_ARCADE_SETS)
            const Game *set = &app.library.games[V.index[i]];
#endif
            const float ry = y + 120 + i * row;
            const bool on = i == V.choice;
            draw_rrect(x + 30, ry, w - 60, row - 10, TH_RADIUS_SMALL, argb_alpha(on ? TH_ROW_SELECTED : TH_PILL, t));
            if (on)
                draw_rrect_outline(x + 30, ry, w - 60, row - 10, TH_RADIUS_SMALL, 3, argb_alpha(TH_FOCUS, t));
#if defined(STATION_EMBEDDED) || defined(STATION_ARCADE_SETS)
            const char *slash = strrchr(set->path, '/');
            char file[160];
            snprintf(file, sizeof(file), "%s%s", strncmp(set->path, "/nfs/", 5) ? "" : "NFS  \xc2\xb7  ",
                     slash ? slash + 1 : set->path);
            const float file_w = text_width(20, FONT_REGULAR, file);
            text_draw_fit(x + 56, ry + 13, 26, FONT_BOLD, argb_alpha(TH_TEXT, t), ALIGN_LEFT, w - 140 - file_w,
                          set->version[0] ? set->version : tr("Original"));
            text_draw(x + w - 56, ry + 16, 20, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, t), ALIGN_RIGHT, file);
#else
            text_draw(x + 56, ry + 13, 26, FONT_BOLD, argb_alpha(TH_TEXT, t), ALIGN_LEFT, tr(V.label[i]));
            const char *slash = strrchr(V.path[i], '/');
            text_draw(x + w - 56, ry + 16, 20, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, t), ALIGN_RIGHT,
                      slash ? slash + 1 : V.path[i]);
#endif
        }
    }
#endif
    picker_draw();
    filter_draw();
    if (start_black)
    {
        start_black = false;
        draw_rect(0, 0, plat_width(), plat_height(), 0xff000000u);
    }
#if defined(STATION_ARCADE_SHELF)
    /* a game starting: everything but its title screen fades to black as the picture comes forward; it stays there
     * while the game loads, with the arcade apps' loading screen over it (shelf_draw_loading_screen: the NFS copy draws
     * its own, with its progress) */
    if (game >= 0 && (S.launch_t > 0.0f || start_black || app_game_loading()))
    {
        float e = S.launch_t > 0.0f ? fminf(S.launch_t / ZOOM_TIME, 1.0f) : 1.0f;
        e = e * e * (3.0f - 2.0f * e);
        start_black = false;
        draw_rect(0, 0, plat_width(), plat_height(), argb_alpha(0xff000000u, e));
        poster_grow_next = 1.0f + POSTER_SELECTED_GROW;
        draw_case(shelf_cover(game), &app.library.games[game], CENTER_X, flow_y(), COVER_H * 1.06f * (1.0f + ZOOM_GROW * e),
                  0.0f, 0.0f, 0xffffffffu, false);
        /* no spinner: the game then starts on this thread, and it would stand still */
        if (!app_game_loading())
            shelf_draw_loading_screen(tr("Loading"), -1.0f, tr("Starting the game"), NULL, NULL, e, false);
    }
    else
#endif
    if (S.launch_t > 0.0f)
    {
        bool disc = game >= 0 && launch_animated(game);
        /* with the disc, the shelf darkens behind it and the disc keeps spinning
         * while the game loads (no black gap); without it, a fade to black */
        /* the 3D cases keep the light on while the CD spins, then the whole screen fades to black before the game starts */
        draw_rect(0, 0, plat_width(), plat_height(),
                  argb_alpha(0xff000000u, disc && !shelf_cases() ? launch * 0.85f : launch));
        if (disc && !shelf_cases()) /* the 3D cases bring their own CD out */
            draw_launch_disc(game, fminf(S.launch_t / DISC_TIME, 1.0f), S.launch_t);
    }
    if (S.quit_hold > 0.5f)
    {
        /* O held for a while: a bar fills up to the close */
        const char *msg = tr("Keep holding to close " SwanStationPS5_TITLE "...");
        float w = text_width(26, FONT_REGULAR, msg) + 96, h = 84;
        float x = (plat_width() - w) * 0.5f, y = plat_height() - 300;
        draw_rrect(x, y, w, h, TH_RADIUS_SMALL, 0xf0000000u | (TH_PILL & 0xffffffu));
        text_draw(CENTER_X, y + 12, 26, FONT_REGULAR, TH_TEXT, ALIGN_CENTER, msg);
        draw_rrect(x + 32, y + 56, w - 64, 12, 6, TH_DIVIDER);
        draw_rrect(x + 32, y + 56, fmaxf(12.0f, (w - 64) * fminf(S.quit_hold / QUIT_HOLD, 1.0f)), 12, 6, TH_DANGER);
    }
#if defined(STATION_ARCADE_SHELF) || defined(STATION_SPLASH)
    /* once, as the app opens: the name in the theme's colours over its background, fading out onto the shelf */
    {
        static float splash = SPLASH_TIME;
        if (splash > 0.0f)
        {
            const float fade = fminf(splash / SPLASH_FADE, 1.0f), rise = 1.0f - fminf((SPLASH_TIME - splash) / 0.5f, 1.0f);
            const float a = fade * fade * (3.0f - 2.0f * fade);
            /* over the app's background picture (assets/splash_bg.jpg, darkened), else the theme's colour */
            static PlatTexture *backdrop;
            static bool backdrop_tried;
            if (!backdrop_tried)
            {
                backdrop_tried = true;
                char path[SwanStationPS5_PATH_MAX];
                plat_asset_path(path, sizeof(path), "splash_bg.jpg");
                int bw, bh, bn;
                uint8_t *rgba = stbi_load(path, &bw, &bh, &bn, 4);
                if (rgba)
                {
                    backdrop = plat_texture_create(rgba, bw, bh, true);
                    stbi_image_free(rgba);
                }
            }
            if (backdrop)
                plat_draw_texture(backdrop, 0, 0, plat_width(), plat_height(), argb_alpha(0xffffffffu, a), true);
            else
                draw_rect(0, 0, plat_width(), plat_height(), argb_alpha(TH_BG | 0xff000000u, a));
            /* the app's wide logo (assets/logo.png: Supermodel's build's, NaomiStation's and RedStation's wordmarks), else its name */
            if (!draw_app_logo(a, rise))
            {
                const float cy = plat_height() * 0.5f - 60.0f + 12.0f * rise;
                text_draw(CENTER_X, cy, 96, FONT_BOLD, argb_alpha(TH_TEXT, a), ALIGN_CENTER, SwanStationPS5_TITLE);
                draw_rrect(CENTER_X - 90, cy + 128, 180, 6, 3, argb_alpha(TH_FOCUS, a));
                text_draw(CENTER_X, cy + 156, 26, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, a), ALIGN_CENTER,
                          tr(STATION_SPLASH_LINE));
            }
            splash -= fminf(app.dt, 0.05f); /* (a long first frame doesn't skip it) */
        }
    }
#endif
    app_draw_toast();
}
