/*
 * SwanStationPS5 - the interface's colours, sizes and timings, and its themes.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The TH_* colours come from the active theme (theme.c), so a theme change
 * shows on the next frame everywhere.
 */
#ifndef SwanStationPS5_THEME_H
#define SwanStationPS5_THEME_H

#include "../SwanStationPS5.h"

#include <stdbool.h>
#include <stdint.h>

#if defined(STATION_ARCADE_SHELF)
/* Supermodel's shelf: its own themes, every one the cover flow of title screens (theme.c) */
enum ThemeId
{
    THEME_MODEL3,   /* near-black with Sega's blue, on a wall and a dark floor */
    THEME_REAL3D,   /* graphite and silver, a lit stage */
    THEME_NEON,     /* synthwave: magenta grid floor, cyan accents */
    THEME_SUNSET,   /* a racing dusk: warm red and orange under a lamp */
    THEME_MIDNIGHT, /* true black for OLED screens, white accents */
    THEME_SILVER,   /* light: a pale silver ground, Sega blue accents */
    THEME_COUNT
};
#define THEME_DEFAULT THEME_MODEL3
#elif SwanStationPS5_STATION
/* YmirStation's own themes, one per shelf layout */
enum ThemeId
{
    /* (TurboStation's are in the same places: TurboGrafx, PC Engine, Dawn and Slate; theme.c) */
    THEME_SATURN,      /* near-black and navy, a bright blue: the cover flow on a wall and a floor */
    THEME_SATURN_GREY, /* light grey, the face buttons' colours as accents: the grid */
    THEME_DUSK,        /* warm plum and orange under a lamp: the spines on a shelf */
    THEME_GRANITE,     /* charcoal stone with a feldspar pink: the cover flow on a granite wall and floor */
    /* every Station app's, after its own four (STATION_SHARED_THEMES in theme.c) */
    THEME_ARCADE,      /* synthwave: a glowing magenta grid floor, cyan accents */
    THEME_BUBBLEGUM,   /* the fun one: candy pink, mint and butter yellow, light */
    THEME_MIDNIGHT,    /* true black for OLED screens, white accents */
    THEME_TERMINAL,    /* green phosphor on black, a monospaced font, the covers in a grid */
    THEME_COUNT
};
#define THEME_DEFAULT THEME_SATURN
#else
enum ThemeId
{
    THEME_CLASSIC,     /* deep navy, the 1.1 look */
    THEME_NEON,        /* Neon Arcade */
    THEME_MEMORY,      /* Memory Card, light */
    THEME_MEMORY_DARK, /* Memory Card, dark */
    THEME_RECORD,      /* Record Shelf */
    THEME_GRAYRAT,    /* Grayrat: Classic's look with the colours of Memory Card Dark */
    THEME_COUNT
};
#define THEME_DEFAULT THEME_GRAYRAT
#endif

enum ThemeLayout
{
    LAYOUT_FLOW,   /* the cover flow */
    LAYOUT_GRID,   /* a grid of covers and a detail card */
    LAYOUT_SPINES  /* spines on a shelf, the chosen one pulled out */
};

enum ThemeBackdrop
{
    BACKDROP_STAGE, /* a lit band behind the covers, the 1.1 backdrop */
    BACKDROP_GRID,  /* a dark room and a glowing grid floor */
    BACKDROP_FLAT,  /* an even ground, lighter at the top */
    BACKDROP_LAMP,  /* a warm pool of light from above */
    BACKDROP_FLOOR,  /* a wall that lightens to the middle and, from there, a much darker floor */
    BACKDROP_GRANITE /* BACKDROP_FLOOR in speckled stone: grain, mottling, light and dark flecks */
};

typedef struct
{
    uint32_t bg, bg_deep, card, card_soft, row_selected, focus, pill, switch_on, switch_off;
    uint32_t text, text_dim, text_soft, hint, gold, danger, good, divider;
    uint32_t cover_outline; /* around the selected cover */
    uint32_t backdrop_tint; /* 0: the cover's colour (Classic) */
    int backdrop;           /* enum ThemeBackdrop */
    bool shelf_plank;       /* a wooden shelf under the covers */
    int layout;             /* enum ThemeLayout */
    bool light;             /* dark text on a light ground */
    bool plain_selection;   /* no shadow, glow or border around the selected cover */
    bool faint_floor_shadow; /* a fainter patch under the 3D cases, for a lit floor */
    const char *font_regular, *font_bold; /* assets/fonts/..., or a whole path (a custom theme's own font) */
    const char *wallpaper;  /* a custom theme's background picture (a whole path), NULL for the drawn backdrop */
} Theme;

extern Theme theme;
extern const char *const THEME_NAMES[THEME_COUNT];
#if SwanStationPS5_STATION
extern const char *const THEME_ABOUT[THEME_COUNT]; /* a line about each, for the setup and Settings */
#endif
/* Colours, fonts and backdrop of a theme; reloads the fonts when they change. */
void theme_apply(int id);
int theme_current(void);
#if defined(STATION_ARCADE_SHELF)
/* Custom themes: <root>/themes/<name>.ini on the console and themes/<name>.ini on each NFS share, after the built-in ones
 * (ids from THEME_COUNT up to THEME_MAX - 1). theme_scan_custom reads them again (and writes the example file
 * into the console's folder the first time); theme_count is how many themes there are, built-in and custom. */
#define THEME_CUSTOM_MAX 16
#define THEME_MAX (THEME_COUNT + THEME_CUSTOM_MAX)
extern const char *THEME_LABELS[THEME_MAX];
void theme_scan_custom(const char *root);
int theme_count(void);
const char *theme_label(int id);
const char *theme_about_line(int id);
#endif

/* colours, ARGB */
#define TH_BG (theme.bg)                 /* screen background */
#define TH_BG_DEEP (theme.bg_deep)
#define TH_CARD (theme.card)             /* grouped settings, panels */
#define TH_CARD_SOFT (theme.card_soft)   /* panels over the game */
#define TH_ROW_SELECTED (theme.row_selected)
#define TH_FOCUS (theme.focus)           /* focus outline, accents */
#define TH_PILL (theme.pill)
#define TH_SWITCH_ON (theme.switch_on)
#define TH_SWITCH_OFF (theme.switch_off)
#define TH_TEXT (theme.text)
#define TH_TEXT_DIM (theme.text_dim)
#define TH_TEXT_SOFT (theme.text_soft)
#define TH_HINT (theme.hint)
#define TH_GOLD (theme.gold)
#define TH_DANGER (theme.danger)
#define TH_GOOD (theme.good)
#define TH_DIVIDER (theme.divider)
/* the card or pill colour with another alpha (0..255) */
#define TH_CARD_A(a) (((uint32_t)(a) << 24) | (theme.card & 0xffffffu))
#define TH_PILL_A(a) (((uint32_t)(a) << 24) | (theme.pill & 0xffffffu))
#define TH_BG_A(a) (((uint32_t)(a) << 24) | (theme.bg & 0xffffffu))
/* what dims the game behind the in-game screens: dark, or light for light themes */
#define TH_SCRIM (theme.light ? TH_BG_A(0xd8) : (0x90000000u | (theme.bg_deep & 0xffffffu)))

/* sizes, in 1920x1080 screen pixels */
#define TH_RADIUS 16.0f
#define TH_RADIUS_SMALL 12.0f
#define TH_MARGIN 64.0f
#define TH_HINT_Y 1012.0f

/* animation: how quickly highlights and panels catch up (per second) */
#define TH_SNAP 22.0f

#endif
