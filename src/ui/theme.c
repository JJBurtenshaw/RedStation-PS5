/*
 * SwanStationPS5 - the themes: Classic, Neon Arcade, Memory Card (light and dark), Record Shelf and
 * Grayrat. Settings > Library > Theme.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "theme.h"

#include "text.h"

#include <string.h>

Theme theme;
static int current = -1;

/* The themes every Station app has after its own four: Arcade (synthwave), Bubblegum (the fun one: candy colours),
 * Midnight (true black, for OLED screens) and Terminal (green phosphor). Fonts from assets/fonts, every app's. */
#if SwanStationPS5_STATION
#define STATION_SHARED_THEME_NAMES "Arcade", "Bubblegum", "Midnight", "Terminal"
#define STATION_SHARED_THEME_ABOUT                                                                                     \
    "Synthwave: a glowing magenta grid floor, cyan lights, the cover flow.",                                          \
        "The fun one: candy pink, mint and butter yellow, light and bright.",                                          \
        "True black for OLED screens, with white accents. With Background set to Black, the whole screen too.",       \
        "Green phosphor on black, like an old computer: a monospaced font and the covers in a grid."
#define STATION_SHARED_THEMES                                                                                          \
    [THEME_ARCADE] = {                                                                                                 \
        .bg = 0xff0a0614u, .bg_deep = 0xff05030bu, .card = 0xff170f2eu, .card_soft = 0xe0170f2eu,                      \
        .row_selected = 0xff3b1a5cu, .focus = 0xff00e5ffu, .pill = 0xff1f1640u, .switch_on = 0xffff3fa4u,              \
        .switch_off = 0xff3a2f6bu, .text = 0xfff4eeffu, .text_dim = 0xffb3a6ddu, .text_soft = 0xffdcd2ffu,             \
        .hint = 0xffb3a6ddu, .gold = 0xffffd23fu, .danger = 0xffff7a9cu, .good = 0xff3ff2a0u,                         \
        .divider = 0xff2a1f55u, .cover_outline = 0xff00e5ffu, .backdrop_tint = 0xffff3fa4u, .backdrop = BACKDROP_GRID, \
        .plain_selection = true,                                                                                       \
        .font_regular = "fonts/ChakraPetch-500.ttf", .font_bold = "fonts/ChakraPetch-700.ttf"},                       \
    [THEME_BUBBLEGUM] = {                                                                                              \
        .bg = 0xffffe4f1u, .bg_deep = 0xffffd2e8u, .card = 0xffffffffu, .card_soft = 0xf0ffffffu,                      \
        .row_selected = 0xffd8f5ecu, .focus = 0xffff4fa3u, .pill = 0xfffff0b3u, .switch_on = 0xff2ec4a6u,              \
        .switch_off = 0xffe7bfd3u, .text = 0xff3b2350u, .text_dim = 0xff7a5d8fu, .text_soft = 0xff553a6au,             \
        .hint = 0xff7a5d8fu, .gold = 0xffe0a100u, .danger = 0xffe0365au, .good = 0xff1f9e7eu,                         \
        .divider = 0xfff5c6dcu, .cover_outline = 0xffff4fa3u, .backdrop_tint = 0xffffe4f1u, .backdrop = BACKDROP_FLAT, \
        .light = true,                                                                                                 \
        .font_regular = "fonts/DMSans-400.ttf", .font_bold = "fonts/DMSans-700.ttf"},                                 \
    [THEME_MIDNIGHT] = {                                                                                               \
        .bg = 0xff000000u, .bg_deep = 0xff000000u, .card = 0xff0c0c0eu, .card_soft = 0xe00c0c0eu,                      \
        .row_selected = 0xff1c1c22u, .focus = 0xffffffffu, .pill = 0xff141418u, .switch_on = 0xffffffffu,              \
        .switch_off = 0xff333338u, .text = 0xfff2f2f2u, .text_dim = 0xff8a8a90u, .text_soft = 0xffcfcfd4u,             \
        .hint = 0xff8a8a90u, .gold = 0xffe6c35cu, .danger = 0xffff6b6bu, .good = 0xff6fd38au,                         \
        .divider = 0xff1e1e22u, .cover_outline = 0xffffffffu, .backdrop_tint = 0xff0e0e10u, .backdrop = BACKDROP_FLAT, \
        .plain_selection = true,                                                                                       \
        .font_regular = "fonts/Inter-400.ttf", .font_bold = "fonts/Inter-600.ttf"},                                   \
    [THEME_TERMINAL] = {                                                                                               \
        .bg = 0xff020a04u, .bg_deep = 0xff010502u, .card = 0xff071a0cu, .card_soft = 0xe0071a0cu,                      \
        .row_selected = 0xff0d3a1au, .focus = 0xff39ff7au, .pill = 0xff0a2412u, .switch_on = 0xff39ff7au,              \
        .switch_off = 0xff1d4a2au, .text = 0xffb8ffccu, .text_dim = 0xff5fae78u, .text_soft = 0xff8fe0a6u,             \
        .hint = 0xff5fae78u, .gold = 0xffffd23fu, .danger = 0xffff6b5au, .good = 0xff39ff7au,                         \
        .divider = 0xff0f2f18u, .cover_outline = 0xff39ff7au, .backdrop_tint = 0xff39ff7au, .backdrop = BACKDROP_GRID, \
        .layout = LAYOUT_GRID, .plain_selection = true,                                                                \
        .font_regular = "fonts/IBMPlexMono-400.ttf", .font_bold = "fonts/IBMPlexMono-400.ttf"},
#endif

#if defined(STATION_PCE)
const char *const THEME_NAMES[THEME_COUNT] = {STATION_THEME_MAIN, STATION_THEME_LIGHT, "Dawn", "Slate", STATION_SHARED_THEME_NAMES};
const char *const THEME_ABOUT[THEME_COUNT] = {
    "Black and a hot orange, from the TurboGrafx-16's boxes: the cover flow on a wall and a dark floor.",
    "The PC Engine's white box, its red and navy: light, the covers in a grid.",
    "An indigo sky turning peach: the cases' spines on a shelf under a lamp.",
    "Blue-grey stone: the cover flow on a stone wall and floor.", STATION_SHARED_THEME_ABOUT};

/* TurboStation's: TurboGrafx (the TurboGrafx-16 and TurboGrafx-CD boxes: black, a hot orange, a yellow), PC Engine
 * (the PC Engine's white box, its red and navy), Dawn (an indigo sky going peach: the spines under a lamp) and Slate
 * (blue-grey stone). Fonts: Archivo ExtraBold narrowed (tools/make-station-fonts.py) and Source Sans 3, TeX Gyre Adventor, Poppins, Bitter (cut by
 * tools/make-turbostation-fonts.py into systems/pce/assets/fonts, with their licences) */
static const Theme THEMES[THEME_COUNT] = {
    [THEME_SATURN] = { /* TurboGrafx */
        .bg = 0xff0a0a0cu, .bg_deep = 0xff050506u, .card = 0xff17171bu, .card_soft = 0xe017171bu,
        .row_selected = 0xff40200fu, .focus = 0xffff6b1fu, .pill = 0xff202026u, .switch_on = 0xffff5a14u,
        .switch_off = 0xff3a3a42u, .text = 0xfff6f4f0u, .text_dim = 0xff9a968fu, .text_soft = 0xffdcd8d0u,
        .hint = 0xffa29e97u, .gold = 0xffffc21au, .danger = 0xffff6b6bu, .good = 0xff6fd38au,
        .divider = 0xff26262cu, .cover_outline = 0xffff6b1fu, .backdrop_tint = 0xffe0a27au, .backdrop = BACKDROP_FLOOR,
        .plain_selection = true, .faint_floor_shadow = true,
        .font_regular = "fonts/TurboSans-500.ttf", .font_bold = "fonts/TurboTitle-800.ttf"},
    [THEME_SATURN_GREY] = { /* PC Engine */
        .bg = 0xfff3f2eeu, .bg_deep = 0xffe6e4deu, .card = 0xffffffffu, .card_soft = 0xf0ffffffu,
        .row_selected = 0xfff8dcd8u, .focus = 0xffd7261eu, .pill = 0xffe7e5dfu, .switch_on = 0xffd7261eu,
        .switch_off = 0xffc2c0bau, .text = 0xff1d1e24u, .text_dim = 0xff5c5e66u, .text_soft = 0xff383a42u,
        .hint = 0xff595b63u, .gold = 0xffb88300u, .danger = 0xffc4302bu, .good = 0xff1f8a52u,
        .divider = 0xffd6d4ceu, .cover_outline = 0xff1e3a8au, .backdrop_tint = 0xfff3f2eeu, .backdrop = BACKDROP_FLAT,
        .layout = LAYOUT_GRID, .light = true,
        .font_regular = "fonts/PceSans-400.ttf", .font_bold = "fonts/PceSans-700.ttf"},
    [THEME_DUSK] = { /* Dawn */
        .bg = 0xff1a1630u, .bg_deep = 0xff120f22u, .card = 0xff262043u, .card_soft = 0xe0262043u,
        .row_selected = 0xff4a3358u, .focus = 0xffffb38au, .pill = 0xff2f2850u, .switch_on = 0xffff9a76u,
        .switch_off = 0xff4a4268u, .text = 0xfffff3eau, .text_dim = 0xffb8a9c6u, .text_soft = 0xffeedfe0u,
        .hint = 0xffb8a9c6u, .gold = 0xffffd27au, .danger = 0xffff8a8au, .good = 0xff9fdca0u,
        .divider = 0xff3a3258u, .cover_outline = 0xffffb38au, .backdrop_tint = 0xffffb89au, .backdrop = BACKDROP_LAMP,
        .shelf_plank = true, .layout = LAYOUT_SPINES,
        .font_regular = "fonts/Poppins-500.ttf", .font_bold = "fonts/Poppins-700.ttf"},
    [THEME_GRANITE] = { /* Slate */
        .bg = 0xff15191eu, .bg_deep = 0xff0e1115u, .card = 0xff1f252cu, .card_soft = 0xe01f252cu,
        .row_selected = 0xff2c3a48u, .focus = 0xff8fb8d8u, .pill = 0xff252c34u, .switch_on = 0xff5f93bfu,
        .switch_off = 0xff3f4852u, .text = 0xffe9eef2u, .text_dim = 0xff8f9aa5u, .text_soft = 0xffcfd8dfu,
        .hint = 0xff97a2adu, .gold = 0xffe6bf5cu, .danger = 0xffff8a80u, .good = 0xff86cf9au,
        .divider = 0xff2e353du, .cover_outline = 0xff8fb8d8u, .backdrop_tint = 0xffb4c2d0u, .backdrop = BACKDROP_GRANITE,
        .plain_selection = true, .faint_floor_shadow = true,
        .font_regular = "fonts/SlateSerif-400.ttf", .font_bold = "fonts/SlateSerif-700.ttf"},
    STATION_SHARED_THEMES
};
#elif defined(STATION_MD)
const char *const THEME_NAMES[THEME_COUNT] = {STATION_THEME_MAIN, STATION_THEME_LIGHT, "Sega CD", "32X", STATION_SHARED_THEME_NAMES};
const char *const THEME_ABOUT[THEME_COUNT] = {
    "The Genesis boxes' black grid and their red: the cover flow on a wall and a dark floor.",
    "The European Mega Drive boxes' white grid, blue and red: light, the covers in a grid.",
    "The Sega CD's black and its blue stripes: the cases' spines on a shelf under a lamp.",
    "The 32X's yellow, black and red: the cover flow on stone.", STATION_SHARED_THEME_ABOUT};

/* MegaStation's: Genesis (the Genesis boxes' black grid and their red), Mega Drive (the European boxes' white grid,
 * blue and red), Sega CD (the Sega CD's black and its blue stripes, under a lamp on the shelf) and 32X (the 32X's
 * yellow, black and red, on stone). Fonts: Exo 2, Titillium Web, Rajdhani and Saira SemiCondensed (cut by
 * tools/make-station-fonts.py into systems/md/assets/fonts, with their licences) */
static const Theme THEMES[THEME_COUNT] = {
    [THEME_SATURN] = { /* Genesis */
        .bg = 0xff0b0b0du, .bg_deep = 0xff060607u, .card = 0xff17171au, .card_soft = 0xe017171au,
        .row_selected = 0xff3f1414u, .focus = 0xffff3b3bu, .pill = 0xff202024u, .switch_on = 0xffe0201fu,
        .switch_off = 0xff3a3a40u, .text = 0xfff3f3f5u, .text_dim = 0xff97979fu, .text_soft = 0xffd8d8deu,
        .hint = 0xffa0a0a8u, .gold = 0xffffc93cu, .danger = 0xffff7272u, .good = 0xff6fd38au,
        .divider = 0xff27272cu, .cover_outline = 0xffff3b3bu, .backdrop_tint = 0xffd9a0a0u, .backdrop = BACKDROP_FLOOR,
        .plain_selection = true, .faint_floor_shadow = true,
        .font_regular = "fonts/GenesisSans-500.ttf", .font_bold = "fonts/GenesisSans-800.ttf"},
    [THEME_SATURN_GREY] = { /* Mega Drive */
        .bg = 0xfff1f2f4u, .bg_deep = 0xffe3e5e9u, .card = 0xffffffffu, .card_soft = 0xf0ffffffu,
        .row_selected = 0xffdbe4f6u, .focus = 0xff1f4fb8u, .pill = 0xffe4e6eau, .switch_on = 0xff1f4fb8u,
        .switch_off = 0xffbfc3cbu, .text = 0xff1b1d23u, .text_dim = 0xff595e69u, .text_soft = 0xff363a43u,
        .hint = 0xff565b66u, .gold = 0xffb88300u, .danger = 0xffd0201eu, .good = 0xff1f8a52u,
        .divider = 0xffd2d5dbu, .cover_outline = 0xffd0201eu, .backdrop_tint = 0xfff1f2f4u, .backdrop = BACKDROP_FLAT,
        .layout = LAYOUT_GRID, .light = true,
        .font_regular = "fonts/MegaDriveSans-400.ttf", .font_bold = "fonts/MegaDriveSans-700.ttf"},
    [THEME_DUSK] = { /* Sega CD */
        .bg = 0xff0c1124u, .bg_deep = 0xff070a17u, .card = 0xff151d3au, .card_soft = 0xe0151d3au,
        .row_selected = 0xff1f3570u, .focus = 0xff5fb2ffu, .pill = 0xff1a2346u, .switch_on = 0xff2f86f0u,
        .switch_off = 0xff34406au, .text = 0xffedf3ffu, .text_dim = 0xff8e9cc2u, .text_soft = 0xffcdd9f5u,
        .hint = 0xff97a5cau, .gold = 0xffffd35cu, .danger = 0xffff8a8au, .good = 0xff7fd8a0u,
        .divider = 0xff24305au, .cover_outline = 0xff5fb2ffu, .backdrop_tint = 0xff9fc4ffu, .backdrop = BACKDROP_LAMP,
        .shelf_plank = true, .layout = LAYOUT_SPINES,
        .font_regular = "fonts/SegaCdSans-500.ttf", .font_bold = "fonts/SegaCdSans-700.ttf"},
    [THEME_GRANITE] = { /* 32X */
        .bg = 0xff141310u, .bg_deep = 0xff0d0c0au, .card = 0xff201e19u, .card_soft = 0xe0201e19u,
        .row_selected = 0xff40361au, .focus = 0xffffd23au, .pill = 0xff29261fu, .switch_on = 0xffe8b416u,
        .switch_off = 0xff48443au, .text = 0xfff5f1e4u, .text_dim = 0xffa39d8bu, .text_soft = 0xffdcd5c2u,
        .hint = 0xffa9a391u, .gold = 0xffffd23au, .danger = 0xffff6a5au, .good = 0xff8fcf8au,
        .divider = 0xff33302au, .cover_outline = 0xffffd23au, .backdrop_tint = 0xffded4b4u, .backdrop = BACKDROP_GRANITE,
        .plain_selection = true, .faint_floor_shadow = true,
        .font_regular = "fonts/ThirtyTwoXSans-500.ttf", .font_bold = "fonts/ThirtyTwoXSans-700.ttf"},
    STATION_SHARED_THEMES
};
#elif defined(STATION_SNES)
const char *const THEME_NAMES[THEME_COUNT] = {STATION_THEME_MAIN, STATION_THEME_LIGHT, "Mode 7", "Satellaview", STATION_SHARED_THEME_NAMES};
const char *const THEME_ABOUT[THEME_COUNT] = {
    "The American console's purple and lavender: the cover flow on a wall and a dark floor.",
    "The Super Famicom's light grey and its four buttons' colours: light, the covers in a grid.",
    "A racing sky at dusk: the boxes' spines on a shelf under a lamp.",
    "A broadcast's teal: the cover flow on stone.", STATION_SHARED_THEME_ABOUT};

/* CycleStation's: Super Nintendo (the American console's purple and lavender, on the dark floor), Super Famicom (the
 * console's light grey and its four buttons' red, yellow, green and blue), Mode 7 (a racing sky at dusk, the spines
 * under a lamp) and Satellaview (a broadcast's teal, on stone). Fonts: Rubik, Nunito, Lexend and Barlow (cut by
 * tools/make-station-fonts.py into systems/snes/assets/fonts, with their licences) */
static const Theme THEMES[THEME_COUNT] = {
    [THEME_SATURN] = { /* Super Nintendo */
        .bg = 0xff100d1au, .bg_deep = 0xff0a0812u, .card = 0xff1c1730u, .card_soft = 0xe01c1730u,
        .row_selected = 0xff3a2a66u, .focus = 0xffb59cffu, .pill = 0xff241e3cu, .switch_on = 0xff7b5cd6u,
        .switch_off = 0xff3e3658u, .text = 0xfff1eeffu, .text_dim = 0xff9a93b8u, .text_soft = 0xffd8d2f0u,
        .hint = 0xffa29bc0u, .gold = 0xfff2c14eu, .danger = 0xffff8a8au, .good = 0xff6fd39au,
        .divider = 0xff2a2444u, .cover_outline = 0xffb59cffu, .backdrop_tint = 0xffb7a8e8u, .backdrop = BACKDROP_FLOOR,
        .plain_selection = true, .faint_floor_shadow = true,
        .font_regular = "fonts/SnesSans-500.ttf", .font_bold = "fonts/SnesSans-700.ttf"},
    [THEME_SATURN_GREY] = { /* Super Famicom */
        .bg = 0xffe9e8e6u, .bg_deep = 0xffdcdbd8u, .card = 0xfffbfbfau, .card_soft = 0xf0fbfbfau,
        .row_selected = 0xfff5ddd6u, .focus = 0xffcf2e2eu, .pill = 0xffdedcd9u, .switch_on = 0xff2a8a3cu,
        .switch_off = 0xffbebcb8u, .text = 0xff26252au, .text_dim = 0xff5f5e66u, .text_soft = 0xff3d3c43u,
        .hint = 0xff5b5a62u, .gold = 0xffc79a00u, .danger = 0xffcf2e2eu, .good = 0xff2a8a3cu,
        .divider = 0xffcfcdc9u, .cover_outline = 0xff2a55c4u, .backdrop_tint = 0xffe9e8e6u, .backdrop = BACKDROP_FLAT,
        .layout = LAYOUT_GRID, .light = true,
        .font_regular = "fonts/SfcSans-500.ttf", .font_bold = "fonts/SfcSans-800.ttf"},
    [THEME_DUSK] = { /* Mode 7 */
        .bg = 0xff1d1030u, .bg_deep = 0xff130a21u, .card = 0xff2b1a45u, .card_soft = 0xe02b1a45u,
        .row_selected = 0xff522a5eu, .focus = 0xffff9ec8u, .pill = 0xff35224fu, .switch_on = 0xffff6faeu,
        .switch_off = 0xff55406eu, .text = 0xfffff0f6u, .text_dim = 0xffc3a6c9u, .text_soft = 0xffeed6e4u,
        .hint = 0xffc3a6c9u, .gold = 0xffffd166u, .danger = 0xffff8a8au, .good = 0xff8fe0b0u,
        .divider = 0xff40295cu, .cover_outline = 0xffff9ec8u, .backdrop_tint = 0xffffb0d0u, .backdrop = BACKDROP_LAMP,
        .shelf_plank = true, .layout = LAYOUT_SPINES,
        .font_regular = "fonts/ModeSevenSans-400.ttf", .font_bold = "fonts/ModeSevenSans-700.ttf"},
    [THEME_GRANITE] = { /* Satellaview */
        .bg = 0xff111819u, .bg_deep = 0xff0b1011u, .card = 0xff1b2527u, .card_soft = 0xe01b2527u,
        .row_selected = 0xff1d4446u, .focus = 0xff5fe0d2u, .pill = 0xff222d30u, .switch_on = 0xff26b3a5u,
        .switch_off = 0xff3c4a4du, .text = 0xffe8f4f2u, .text_dim = 0xff8fa5a3u, .text_soft = 0xffcce0ddu,
        .hint = 0xff96aba9u, .gold = 0xffeac15cu, .danger = 0xffff8a80u, .good = 0xff8fd8a0u,
        .divider = 0xff2a3638u, .cover_outline = 0xff5fe0d2u, .backdrop_tint = 0xffb8d8d4u, .backdrop = BACKDROP_GRANITE,
        .plain_selection = true, .faint_floor_shadow = true,
        .font_regular = "fonts/SatellaSans-500.ttf", .font_bold = "fonts/SatellaSans-700.ttf"},
    STATION_SHARED_THEMES
};
#elif defined(STATION_CHIHIRO)
/* ChihiroStation's own set, after the Chihiro board's Xbox heart and its cabinets, so that it can't be taken for
 * another Station app: the ids are the arcade shelf's (ui/theme.h), the default first */
const char *const THEME_NAMES[THEME_COUNT] = {"Xbox", "Chihiro", "Debug Kit", "GD-ROM", "Midnight", "Crystal"};
const char *const THEME_ABOUT[THEME_COUNT] = {
    "The Xbox's green glow on black: the title screens under a green light.",
    "The Chihiro cabinets' Sega blue on deep navy: the title screens on a lit stage.",
    "A developer's kit: emerald on graphite over a glowing grid floor.",
    "A GD-ROM's gold: warm amber on a dark wall and floor.",
    "True black for OLED screens, with white accents. With Background set to Black, the whole screen too.",
    "Light: clear ice and the Xbox's green."};

/* Fonts: Chakra Petch, Montserrat, IBM Plex Sans, DM Sans, Inter, Roboto (assets/fonts, SIL Open Font License) */
static const Theme THEMES[THEME_COUNT] = {
    [THEME_MODEL3] = { /* Xbox, the default: the Subtle Emerald X Nebula (systems/chihiro/assets/xbox_bg.jpg, from art/chihirostation-shelf-source.png) */
        .bg = 0xff050805u, .bg_deep = 0xff020402u, .card = 0xff0c140cu, .card_soft = 0xe00c140cu,
        .row_selected = 0xff1c3a10u, .focus = 0xff9bf00bu, .pill = 0xff111c10u, .switch_on = 0xff6cc417u,
        .switch_off = 0xff2b3a28u, .text = 0xffeef6e8u, .text_dim = 0xff8ea086u, .text_soft = 0xffd2e2c8u,
        .hint = 0xff93a68bu, .gold = 0xffe6d35cu, .danger = 0xffff7a6bu, .good = 0xff9bf00bu,
        .divider = 0xff182615u, .cover_outline = 0xff9bf00bu, .backdrop_tint = 0xff5fbf1au, .backdrop = BACKDROP_LAMP,
        .plain_selection = true, .wallpaper = "xbox_bg.jpg",
        .font_regular = "fonts/ChakraPetch-500.ttf", .font_bold = "fonts/ChakraPetch-700.ttf"},
    [THEME_REAL3D] = { /* Chihiro: the cabinets' Sega blue */
        .bg = 0xff070d1au, .bg_deep = 0xff040812u, .card = 0xff0f1a33u, .card_soft = 0xe00f1a33u,
        .row_selected = 0xff16345eu, .focus = 0xff3da9ffu, .pill = 0xff13203du, .switch_on = 0xff1f7fe0u,
        .switch_off = 0xff2c3a5cu, .text = 0xffeef4ffu, .text_dim = 0xff8c9ab8u, .text_soft = 0xffd0dcf2u,
        .hint = 0xff95a3c2u, .gold = 0xffffcf4au, .danger = 0xffff8a80u, .good = 0xff6fd3b0u,
        .divider = 0xff1a2848u, .cover_outline = 0xff3da9ffu, .backdrop_tint = 0xff4f8fe8u, .backdrop = BACKDROP_STAGE,
        .plain_selection = true,
        .font_regular = "fonts/Montserrat-500.ttf", .font_bold = "fonts/Montserrat-700.ttf"},
    [THEME_NEON] = { /* Debug Kit: emerald on graphite */
        .bg = 0xff0a1210u, .bg_deep = 0xff060b09u, .card = 0xff12201bu, .card_soft = 0xe012201bu,
        .row_selected = 0xff1d4436u, .focus = 0xff3ee8a0u, .pill = 0xff15261fu, .switch_on = 0xff2fc98au,
        .switch_off = 0xff2f4a40u, .text = 0xffe8f7f0u, .text_dim = 0xff86a89au, .text_soft = 0xffcde6dau,
        .hint = 0xff8faea0u, .gold = 0xffe6c35cu, .danger = 0xffff7a80u, .good = 0xff3ee8a0u,
        .divider = 0xff1b2f27u, .cover_outline = 0xff3ee8a0u, .backdrop_tint = 0xff2fc98au, .backdrop = BACKDROP_GRID,
        .plain_selection = true,
        .font_regular = "fonts/IBMPlexSans-400.ttf", .font_bold = "fonts/IBMPlexSans-600.ttf"},
    [THEME_SUNSET] = { /* GD-ROM: the disc's gold */
        .bg = 0xff15100au, .bg_deep = 0xff0d0a06u, .card = 0xff221a10u, .card_soft = 0xe0221a10u,
        .row_selected = 0xff4a3412u, .focus = 0xffffb52eu, .pill = 0xff2a2014u, .switch_on = 0xffe89a1cu,
        .switch_off = 0xff4c3d2au, .text = 0xfffff6e8u, .text_dim = 0xffbfa888u, .text_soft = 0xfff0dfc4u,
        .hint = 0xffc2ab8cu, .gold = 0xffffd45cu, .danger = 0xffff8070u, .good = 0xff9fd68au,
        .divider = 0xff3a2c1au, .cover_outline = 0xffffb52eu, .backdrop_tint = 0xffffa640u, .backdrop = BACKDROP_FLOOR,
        .plain_selection = true,
        .font_regular = "fonts/DMSans-400.ttf", .font_bold = "fonts/DMSans-700.ttf"},
    [THEME_MIDNIGHT] = {
        .bg = 0xff000000u, .bg_deep = 0xff000000u, .card = 0xff0c0c0eu, .card_soft = 0xe00c0c0eu,
        .row_selected = 0xff1c1c22u, .focus = 0xffffffffu, .pill = 0xff141418u, .switch_on = 0xffffffffu,
        .switch_off = 0xff333338u, .text = 0xfff2f2f2u, .text_dim = 0xff8a8a90u, .text_soft = 0xffcfcfd4u,
        .hint = 0xff8a8a90u, .gold = 0xffe6c35cu, .danger = 0xffff6b6bu, .good = 0xff6fd38au,
        .divider = 0xff1e1e22u, .cover_outline = 0xffffffffu, .backdrop_tint = 0xff0e0e10u, .backdrop = BACKDROP_FLAT,
        .plain_selection = true,
        .font_regular = "fonts/Inter-400.ttf", .font_bold = "fonts/Inter-600.ttf"},
    [THEME_SILVER] = { /* Crystal: clear ice and green, light */
        .bg = 0xffe9efecu, .bg_deep = 0xffdbe3dfu, .card = 0xfff8fbf9u, .card_soft = 0xf0f8fbf9u,
        .row_selected = 0xffd8efd0u, .focus = 0xff2e8b12u, .pill = 0xffdde5e0u, .switch_on = 0xff3a9a16u,
        .switch_off = 0xffb7c2bcu, .text = 0xff1d2620u, .text_dim = 0xff56635bu, .text_soft = 0xff36423au,
        .hint = 0xff55625au, .gold = 0xffc28a00u, .danger = 0xffc8352eu, .good = 0xff23864eu,
        .divider = 0xffc8d2ccu, .cover_outline = 0xff2e8b12u, .backdrop_tint = 0xffe9efecu, .backdrop = BACKDROP_FLAT,
        .light = true,
        .font_regular = "fonts/Roboto-400.ttf", .font_bold = "fonts/Roboto-600.ttf"},
};
#elif defined(STATION_ARCADE_SHELF) && defined(STATION_NAOMI)
/* NaomiStation's own: Naomi Orange (the default, the board's logo), Naomi 2 (its blue and silver), Atomiswave (Sammy's
 * board: aqua on a grid), GD-ROM (the disc's gold on black), Midnight (true black) and Cabinet (light: a white
 * cabinet's panel with orange buttons). The slots are the arcade shelf's (theme.h). */
const char *const THEME_NAMES[THEME_COUNT] = {"Naomi Orange", "Naomi 2", "Atomiswave", "GD-ROM", "Midnight", "Cabinet"};
const char *const THEME_ABOUT[THEME_COUNT] = {
    "The Naomi logo's orange on warm charcoal, under a lamp.",
    "Naomi 2's deep blue and silver: the title screens on a lit stage.",
    "Sammy's board: aqua light on a dark grid floor.",
    "A GD-ROM's gold on black, with a serif for the titles.",
    "True black for OLED screens, with white accents. With Background set to Black, the whole screen too.",
    "Light: a white cabinet panel with orange buttons."};

static const Theme THEMES[THEME_COUNT] = {
    [THEME_MODEL3] = { /* Naomi Orange */
        .bg = 0xff15110eu, .bg_deep = 0xff0c0907u, .card = 0xff231b15u, .card_soft = 0xe0231b15u,
        .row_selected = 0xff4a2a12u, .focus = 0xffff7a1au, .pill = 0xff2c221au, .switch_on = 0xffff7a1au,
        .switch_off = 0xff4a3e34u, .text = 0xfffff3e8u, .text_dim = 0xffb9a493u, .text_soft = 0xffeedccbu,
        .hint = 0xffbfa996u, .gold = 0xffffc24au, .danger = 0xffff7a7au, .good = 0xff8fd68au,
        .divider = 0xff33281fu, .cover_outline = 0xffff7a1au, .backdrop_tint = 0xffff8c33u, .backdrop = BACKDROP_LAMP,
        .plain_selection = true, .wallpaper = "shelf_bg.jpg", /* its galaxy (systems/naomi/assets/shelf_bg.jpg) */
        .font_regular = "fonts/Montserrat-500.ttf", .font_bold = "fonts/Montserrat-700.ttf"},
    [THEME_REAL3D] = { /* Naomi 2 */
        .bg = 0xff0a1222u, .bg_deep = 0xff060b16u, .card = 0xff122038u, .card_soft = 0xe0122038u,
        .row_selected = 0xff1d3a66u, .focus = 0xff4fa8ffu, .pill = 0xff17284au, .switch_on = 0xff4fa8ffu,
        .switch_off = 0xff34466au, .text = 0xffeef4ffu, .text_dim = 0xff93a6c6u, .text_soft = 0xffcdd9eeu,
        .hint = 0xff9aadcdu, .gold = 0xffe9c86au, .danger = 0xffff8a80u, .good = 0xff7fd3a8u,
        .divider = 0xff1c2c4au, .cover_outline = 0xffc8d4e6u, .backdrop_tint = 0xff8fb4e8u, .backdrop = BACKDROP_STAGE,
        .plain_selection = true,
        .font_regular = "fonts/IBMPlexSans-400.ttf", .font_bold = "fonts/IBMPlexSans-600.ttf"},
    [THEME_NEON] = { /* Atomiswave */
        .bg = 0xff031417u, .bg_deep = 0xff020b0du, .card = 0xff082428u, .card_soft = 0xe0082428u,
        .row_selected = 0xff0f4a4fu, .focus = 0xff2ff3e0u, .pill = 0xff0a2e33u, .switch_on = 0xff2ff3e0u,
        .switch_off = 0xff2a4c50u, .text = 0xffe8fffcu, .text_dim = 0xff86bdb7u, .text_soft = 0xffc4ece7u,
        .hint = 0xff8cc4beu, .gold = 0xffffd23fu, .danger = 0xffff6f8au, .good = 0xff5ff2a0u,
        .divider = 0xff0f3539u, .cover_outline = 0xff2ff3e0u, .backdrop_tint = 0xff2ff3e0u, .backdrop = BACKDROP_GRID,
        .plain_selection = true,
        .font_regular = "fonts/ChakraPetch-500.ttf", .font_bold = "fonts/ChakraPetch-700.ttf"},
    [THEME_SUNSET] = { /* GD-ROM */
        .bg = 0xff0c0b09u, .bg_deep = 0xff060504u, .card = 0xff1a1712u, .card_soft = 0xe01a1712u,
        .row_selected = 0xff3d3218u, .focus = 0xffe8bf5au, .pill = 0xff221e16u, .switch_on = 0xffe8bf5au,
        .switch_off = 0xff433b2cu, .text = 0xfff8f1e0u, .text_dim = 0xffaa9d80u, .text_soft = 0xffe6dcc4u,
        .hint = 0xffb0a386u, .gold = 0xffe8bf5au, .danger = 0xffff8a80u, .good = 0xff9fd68au,
        .divider = 0xff2c2619u, .cover_outline = 0xffe8bf5au, .backdrop_tint = 0xffd9b25au, .backdrop = BACKDROP_FLOOR,
        .plain_selection = true,
        .font_regular = "fonts/WorkSans-400.ttf", .font_bold = "fonts/Fraunces-600.ttf"},
    [THEME_MIDNIGHT] = {
        .bg = 0xff000000u, .bg_deep = 0xff000000u, .card = 0xff0c0c0eu, .card_soft = 0xe00c0c0eu,
        .row_selected = 0xff1c1c22u, .focus = 0xffffffffu, .pill = 0xff141418u, .switch_on = 0xffffffffu,
        .switch_off = 0xff333338u, .text = 0xfff2f2f2u, .text_dim = 0xff8a8a90u, .text_soft = 0xffcfcfd4u,
        .hint = 0xff8a8a90u, .gold = 0xffe6c35cu, .danger = 0xffff6b6bu, .good = 0xff6fd38au,
        .divider = 0xff1e1e22u, .cover_outline = 0xffffffffu, .backdrop_tint = 0xff0e0e10u, .backdrop = BACKDROP_FLAT,
        .plain_selection = true,
        .font_regular = "fonts/Inter-400.ttf", .font_bold = "fonts/Inter-600.ttf"},
    [THEME_SILVER] = { /* Cabinet */
        .bg = 0xfff4f1ecu, .bg_deep = 0xffe8e3dbu, .card = 0xffffffffu, .card_soft = 0xf0ffffffu,
        .row_selected = 0xffffe3ccu, .focus = 0xffe8630au, .pill = 0xffece6ddu, .switch_on = 0xffe8630au,
        .switch_off = 0xffc9c1b5u, .text = 0xff221c16u, .text_dim = 0xff6a5f53u, .text_soft = 0xff3e352cu,
        .hint = 0xff665b50u, .gold = 0xffb87a00u, .danger = 0xffc8352eu, .good = 0xff23864eu,
        .divider = 0xffd9d1c5u, .cover_outline = 0xffe8630au, .backdrop_tint = 0xfff4f1ecu, .backdrop = BACKDROP_FLAT,
        .light = true,
        .font_regular = "fonts/DMSans-400.ttf", .font_bold = "fonts/DMSans-700.ttf"},
};
#elif defined(STATION_ARCADE_SHELF)
#if defined(STATION_SUPERMODEL)
const char *const THEME_NAMES[THEME_COUNT] = {"Model 3", "Real3D", "Neon Arcade", "Sunset", "Midnight", "Silver"};
#else
const char *const THEME_NAMES[THEME_COUNT] = {"Asgard", "Graphite", "Neon Arcade", "Sunset", "Midnight", "Silver"};
#endif
const char *const THEME_ABOUT[THEME_COUNT] = {
#if defined(STATION_SUPERMODEL)
    "A synthwave dusk after Supermodel's logo: a striped sun setting over the sea, its orange and gold.",
#else
    "OdinStation's own: the nebula of its home screen, deep blue and gold, with a carved serif for the titles.",
#endif
    "Graphite and silver, cool and clean: the title screens on a lit stage.",
    "Synthwave: a glowing magenta grid floor and cyan lights.",
    "A racing dusk: warm red and orange under a lamp.",
    "True black for OLED screens, with white accents. With Background set to Black, the whole screen too.",
    "Light: a pale silver ground with Sega's blue."};

/* Fonts: Kanit (Supermodel's build adds it) or Cinzel and Philosopher (systems/odin/assets/fonts), Inter, Chakra Petch,
 * Fira Sans (SIL Open Font License, their licences beside them and in assets/fonts/OFL-theme-fonts.txt) */
static const Theme THEMES[THEME_COUNT] = {
#if defined(STATION_SUPERMODEL)
    [THEME_MODEL3] = { /* Supermodel's own: the logo's sunset (assets/station/shelf_bg.jpg, from Supermodel's build) */
        .bg = 0xff0d0a22u, .bg_deep = 0xff07051au, .card = 0xff1d1238u, .card_soft = 0xe01d1238u,
        .row_selected = 0xff5a1f3cu, .focus = 0xffffa41fu, .pill = 0xff2a1a48u, .switch_on = 0xffff5a2bu,
        .switch_off = 0xff3e2f5eu, .text = 0xfffff4e6u, .text_dim = 0xffc4a6b8u, .text_soft = 0xfff2dccau,
        .hint = 0xffc9aabcu, .gold = 0xffffd23fu, .danger = 0xffff7a8au, .good = 0xff5fd3a0u,
        .divider = 0xff33204fu, .cover_outline = 0xffffa41fu, .backdrop_tint = 0xffff8a5cu, .backdrop = BACKDROP_LAMP,
        .plain_selection = true, .wallpaper = "shelf_bg.jpg",
        .font_regular = "fonts/Kanit-500.ttf", .font_bold = "fonts/Kanit-600.ttf"},
#else
    [THEME_MODEL3] = { /* Asgard, OdinStation's own: its nebula (systems/odin/assets/shelf_bg.jpg), deep blue and gold */
        .bg = 0xff060a18u, .bg_deep = 0xff03050eu, .card = 0xff0e1630u, .card_soft = 0xe00e1630u,
        .row_selected = 0xff3a2c12u, .focus = 0xfff2b23cu, .pill = 0xff131d3cu, .switch_on = 0xffe8a52au,
        .switch_off = 0xff2c3658u, .text = 0xfff2f4fau, .text_dim = 0xff8f9bbcu, .text_soft = 0xffd2dbf0u,
        .hint = 0xff97a3c4u, .gold = 0xfff2c14eu, .danger = 0xffff8a80u, .good = 0xff6fd3b0u,
        .divider = 0xff1a2446u, .cover_outline = 0xfff2b23cu, .backdrop_tint = 0xff6f9be8u, .backdrop = BACKDROP_LAMP,
        .plain_selection = true, .wallpaper = "shelf_bg.jpg",
        .font_regular = "fonts/Philosopher-400.ttf", .font_bold = "fonts/Cinzel-700.ttf"},
#endif
    [THEME_REAL3D] = {
        .bg = 0xff16181cu, .bg_deep = 0xff0f1013u, .card = 0xff212429u, .card_soft = 0xe0212429u,
        .row_selected = 0xff3a3f48u, .focus = 0xffdfe4ecu, .pill = 0xff2a2d33u, .switch_on = 0xffc9d1dcu,
        .switch_off = 0xff464a53u, .text = 0xfff1f3f6u, .text_dim = 0xff9aa0aau, .text_soft = 0xffd5d9e0u,
        .hint = 0xff9aa0aau, .gold = 0xffe6c35cu, .danger = 0xffff8a80u, .good = 0xff7fd39au,
        .divider = 0xff30333au, .cover_outline = 0xffdfe4ecu, .backdrop_tint = 0xffc8ced8u, .backdrop = BACKDROP_STAGE,
        .plain_selection = true,
        .font_regular = "fonts/Inter-400.ttf", .font_bold = "fonts/Inter-600.ttf"},
    [THEME_NEON] = {
        .bg = 0xff0a0614u, .bg_deep = 0xff05030bu, .card = 0xff170f2eu, .card_soft = 0xe0170f2eu,
        .row_selected = 0xff3b1a5cu, .focus = 0xff00e5ffu, .pill = 0xff1f1640u, .switch_on = 0xffff3fa4u,
        .switch_off = 0xff3a2f6bu, .text = 0xfff4eeffu, .text_dim = 0xffb3a6ddu, .text_soft = 0xffdcd2ffu,
        .hint = 0xffb3a6ddu, .gold = 0xffffd23fu, .danger = 0xffff7a9cu, .good = 0xff3ff2a0u,
        .divider = 0xff2a1f55u, .cover_outline = 0xff00e5ffu, .backdrop_tint = 0xffff3fa4u, .backdrop = BACKDROP_GRID,
        .plain_selection = true,
        .font_regular = "fonts/ChakraPetch-500.ttf", .font_bold = "fonts/ChakraPetch-700.ttf"},
    [THEME_SUNSET] = {
        .bg = 0xff1e0f0cu, .bg_deep = 0xff140a08u, .card = 0xff2c1712u, .card_soft = 0xe02c1712u,
        .row_selected = 0xff5a2418u, .focus = 0xffff8a3du, .pill = 0xff38201au, .switch_on = 0xffff6a2bu,
        .switch_off = 0xff5c3a30u, .text = 0xfffff0e6u, .text_dim = 0xffc8a092u, .text_soft = 0xfff0d6c8u,
        .hint = 0xffc8a092u, .gold = 0xffffc65cu, .danger = 0xffff8080u, .good = 0xff9fd68au,
        .divider = 0xff482a22u, .cover_outline = 0xffff8a3du, .backdrop_tint = 0xffff9a6au, .backdrop = BACKDROP_LAMP,
        .plain_selection = true,
        .font_regular = "fonts/ChakraPetch-500.ttf", .font_bold = "fonts/ChakraPetch-700.ttf"},
    [THEME_MIDNIGHT] = {
        .bg = 0xff000000u, .bg_deep = 0xff000000u, .card = 0xff0c0c0eu, .card_soft = 0xe00c0c0eu,
        .row_selected = 0xff1c1c22u, .focus = 0xffffffffu, .pill = 0xff141418u, .switch_on = 0xffffffffu,
        .switch_off = 0xff333338u, .text = 0xfff2f2f2u, .text_dim = 0xff8a8a90u, .text_soft = 0xffcfcfd4u,
        .hint = 0xff8a8a90u, .gold = 0xffe6c35cu, .danger = 0xffff6b6bu, .good = 0xff6fd38au,
        .divider = 0xff1e1e22u, .cover_outline = 0xffffffffu, .backdrop_tint = 0xff0e0e10u, .backdrop = BACKDROP_FLAT,
        .plain_selection = true,
        .font_regular = "fonts/Inter-400.ttf", .font_bold = "fonts/Inter-600.ttf"},
    [THEME_SILVER] = {
        .bg = 0xffe6e8ecu, .bg_deep = 0xffd7dae0u, .card = 0xfff8f9fau, .card_soft = 0xf0f8f9fau,
        .row_selected = 0xffdbe5f7u, .focus = 0xff1f5fd6u, .pill = 0xffdcdfe5u, .switch_on = 0xff1f5fd6u,
        .switch_off = 0xffb8bdc7u, .text = 0xff1f2229u, .text_dim = 0xff59606cu, .text_soft = 0xff383d47u,
        .hint = 0xff565d69u, .gold = 0xffc28a00u, .danger = 0xffc8352eu, .good = 0xff23864eu,
        .divider = 0xffc9cdd5u, .cover_outline = 0xff1f5fd6u, .backdrop_tint = 0xffe6e8ecu, .backdrop = BACKDROP_FLAT,
        .light = true,
        .font_regular = "fonts/FiraSans-400.ttf", .font_bold = "fonts/FiraSans-600.ttf"},
};
#elif defined(STATION_VB)
const char *const THEME_NAMES[THEME_COUNT] = {STATION_THEME_MAIN, STATION_THEME_LIGHT, "Mirror Scan", "Tripod", STATION_SHARED_THEME_NAMES};
const char *const THEME_ABOUT[THEME_COUNT] = {
    "The console's black and its LEDs' red: the cover flow on a dark floor.",
    "An instruction booklet's white paper, printed in red and black: light, the covers in a grid.",
    "The red glow of the scanning mirrors: the boxes' spines on a shelf under a lamp.",
    "The stand's matte black and grey: the cover flow on stone.", STATION_SHARED_THEME_ABOUT};

/* RedStation's: Virtual Boy (the console's black and its LEDs' red, on the dark floor), Booklet (an instruction
 * booklet's paper, red and black print), Mirror Scan (the scanning mirrors' red glow, the spines under a lamp) and Tripod
 * (the stand's matte black and grey, on stone). Fonts: Chakra Petch, Sora, Oxanium and Red Hat Display (cut by
 * tools/make-station-fonts.py into systems/vb/assets/fonts, with their licences) */
static const Theme THEMES[THEME_COUNT] = {
    [THEME_SATURN] = { /* Virtual Boy */
        .bg = 0xff0b0607u, .bg_deep = 0xff060304u, .card = 0xff1a0d0eu, .card_soft = 0xe01a0d0eu,
        .row_selected = 0xff4a1214u, .focus = 0xffff2a1fu, .pill = 0xff22100fu, .switch_on = 0xffe0201cu,
        .switch_off = 0xff3e2626u, .text = 0xfff6eceau, .text_dim = 0xffb08f8cu, .text_soft = 0xffe6d2cfu,
        .hint = 0xffb39591u, .gold = 0xfff2c14eu, .danger = 0xffffb36au, .good = 0xff6fd39au,
        .divider = 0xff2e1718u, .cover_outline = 0xffff2a1fu, .backdrop_tint = 0xffe07070u, .backdrop = BACKDROP_FLOOR,
        .plain_selection = true, .faint_floor_shadow = true,
        .font_regular = "fonts/VirtualBoySans-500.ttf", .font_bold = "fonts/VirtualBoySans-700.ttf"},
    [THEME_SATURN_GREY] = { /* Booklet */
        .bg = 0xfff3f1eeu, .bg_deep = 0xffe6e3deu, .card = 0xffffffffu, .card_soft = 0xf0ffffffu,
        .row_selected = 0xfff8d9d6u, .focus = 0xffc8102eu, .pill = 0xffe4e0dbu, .switch_on = 0xffc8102eu,
        .switch_off = 0xffbdb8b2u, .text = 0xff1a1718u, .text_dim = 0xff5e5a5bu, .text_soft = 0xff383435u,
        .hint = 0xff5b5758u, .gold = 0xffb98500u, .danger = 0xffc8102eu, .good = 0xff23864eu,
        .divider = 0xffd4cfc9u, .cover_outline = 0xff1a1718u, .backdrop_tint = 0xfff3f1eeu, .backdrop = BACKDROP_FLAT,
        .layout = LAYOUT_GRID, .light = true,
        .font_regular = "fonts/BookletSans-400.ttf", .font_bold = "fonts/BookletSans-700.ttf"},
    [THEME_DUSK] = { /* Mirror Scan */
        .bg = 0xff140708u, .bg_deep = 0xff0c0405u, .card = 0xff240c0eu, .card_soft = 0xe0240c0eu,
        .row_selected = 0xff5a1418u, .focus = 0xffff4d3du, .pill = 0xff2c1012u, .switch_on = 0xffe8352au,
        .switch_off = 0xff4d2a2cu, .text = 0xffffe8e4u, .text_dim = 0xffc4908au, .text_soft = 0xffeecbc6u,
        .hint = 0xffc4908au, .gold = 0xffffc65cu, .danger = 0xffffb36au, .good = 0xff9fd68au,
        .divider = 0xff3a1618u, .cover_outline = 0xffff4d3du, .backdrop_tint = 0xffff6050u, .backdrop = BACKDROP_LAMP,
        .shelf_plank = true, .layout = LAYOUT_SPINES,
        .font_regular = "fonts/MirrorScanSans-500.ttf", .font_bold = "fonts/MirrorScanSans-700.ttf"},
    [THEME_GRANITE] = { /* Tripod */
        .bg = 0xff151516u, .bg_deep = 0xff0e0e0fu, .card = 0xff212123u, .card_soft = 0xe0212123u,
        .row_selected = 0xff3b2425u, .focus = 0xffe5483cu, .pill = 0xff2a2a2du, .switch_on = 0xffd23a30u,
        .switch_off = 0xff48484du, .text = 0xffeeeeefu, .text_dim = 0xff9d9da3u, .text_soft = 0xffd6d6dau,
        .hint = 0xffa3a3a9u, .gold = 0xffe8b85au, .danger = 0xffff8a80u, .good = 0xff8fcf9au,
        .divider = 0xff333336u, .cover_outline = 0xffe5483cu, .backdrop_tint = 0xffd8d8dcu, .backdrop = BACKDROP_GRANITE,
        .plain_selection = true, .faint_floor_shadow = true,
        .font_regular = "fonts/TripodSans-500.ttf", .font_bold = "fonts/TripodSans-700.ttf"},
    STATION_SHARED_THEMES
};
#elif defined(STATION_STEREO)
const char *const THEME_NAMES[THEME_COUNT] = {STATION_THEME_MAIN, STATION_THEME_LIGHT, "SegaScope", "Famicom 3D", STATION_SHARED_THEME_NAMES};
const char *const THEME_ABOUT[THEME_COUNT] = {
    "Deep space and the logo's blue: the cases on a dark floor.",
    "White paper and the glasses' red and cyan: light, the covers in a grid.",
    "The SegaScope glasses' black and the Master System's red: the cases on a glowing red grid.",
    "The Famicom's deep red and gold: the cases on stone.", STATION_SHARED_THEME_ABOUT};

/* StereoStation's: Stereo (deep space and the logo's blue, on the dark floor), Anaglyph (white paper, the glasses' red
 * and cyan), SegaScope (the glasses' black and the Master System's red, on a red grid) and Famicom 3D (the Famicom's
 * deep red and gold, on stone). Fonts: Space Grotesk, Outfit, Tomorrow and Jura (cut by tools/make-station-fonts.py into
 * systems/stereo/assets/fonts, with their licences) */
static const Theme THEMES[THEME_COUNT] = {
    [THEME_SATURN] = { /* Stereo */
        .bg = 0xff060a16u, .bg_deep = 0xff03060eu, .card = 0xff0f1730u, .card_soft = 0xe00f1730u,
        .row_selected = 0xff16336au, .focus = 0xff3d9bffu, .pill = 0xff121c3au, .switch_on = 0xff2a8cffu,
        .switch_off = 0xff2a3556u, .text = 0xffeef4ffu, .text_dim = 0xff8e9cc0u, .text_soft = 0xffd0dcf6u,
        .hint = 0xff97a5c8u, .gold = 0xfff2c14eu, .danger = 0xffff8a8au, .good = 0xff5fd38au,
        .divider = 0xff1c2644u, .cover_outline = 0xff3d9bffu, .backdrop_tint = 0xff7fa8f0u, .backdrop = BACKDROP_FLOOR,
        .plain_selection = true, .faint_floor_shadow = true,
        .font_regular = "fonts/StereoSans-500.ttf", .font_bold = "fonts/StereoSans-700.ttf"},
    [THEME_SATURN_GREY] = { /* Anaglyph */
        .bg = 0xfff2f4f5u, .bg_deep = 0xffe4e8eau, .card = 0xffffffffu, .card_soft = 0xf0ffffffu,
        .row_selected = 0xffd6eff5u, .focus = 0xffd21f2bu, .pill = 0xffe0e5e8u, .switch_on = 0xff0088a8u,
        .switch_off = 0xffb7bec3u, .text = 0xff16191cu, .text_dim = 0xff596168u, .text_soft = 0xff343a40u,
        .hint = 0xff565e65u, .gold = 0xffb98500u, .danger = 0xffc8102eu, .good = 0xff23864eu,
        .divider = 0xffd0d6dau, .cover_outline = 0xffd21f2bu, .backdrop_tint = 0xfff2f4f5u, .backdrop = BACKDROP_FLAT,
        .layout = LAYOUT_GRID, .light = true,
        .font_regular = "fonts/AnaglyphSans-400.ttf", .font_bold = "fonts/AnaglyphSans-600.ttf"},
    [THEME_DUSK] = { /* SegaScope */
        .bg = 0xff09090cu, .bg_deep = 0xff040406u, .card = 0xff16161bu, .card_soft = 0xe016161bu,
        .row_selected = 0xff3a1418u, .focus = 0xffff3b30u, .pill = 0xff1d1d23u, .switch_on = 0xffe0241cu,
        .switch_off = 0xff3a3a42u, .text = 0xfff3f3f5u, .text_dim = 0xff9c9ca6u, .text_soft = 0xffd8d8deu,
        .hint = 0xffa2a2acu, .gold = 0xfff2c14eu, .danger = 0xffffb36au, .good = 0xff6fd39au,
        .divider = 0xff26262cu, .cover_outline = 0xffff3b30u, .backdrop_tint = 0xffff3b30u, .backdrop = BACKDROP_GRID,
        .plain_selection = true,
        .font_regular = "fonts/SegaScopeSans-500.ttf", .font_bold = "fonts/SegaScopeSans-600.ttf"},
    [THEME_GRANITE] = { /* Famicom 3D */
        .bg = 0xff181212u, .bg_deep = 0xff100b0bu, .card = 0xff251b1au, .card_soft = 0xe0251b1au,
        .row_selected = 0xff4a2420u, .focus = 0xffe8c27au, .pill = 0xff2e2322u, .switch_on = 0xffc0392bu,
        .switch_off = 0xff4c3c3au, .text = 0xfff4ece2u, .text_dim = 0xffa8968cu, .text_soft = 0xffe0d3c6u,
        .hint = 0xffad9c92u, .gold = 0xffe8c27au, .danger = 0xffff8a80u, .good = 0xff8fcf9au,
        .divider = 0xff362a28u, .cover_outline = 0xffe8c27au, .backdrop_tint = 0xffd8c8bcu, .backdrop = BACKDROP_GRANITE,
        .plain_selection = true, .faint_floor_shadow = true,
        .font_regular = "fonts/Famicom3dSans-600.ttf", .font_bold = "fonts/Famicom3dSans-700.ttf"},
    STATION_SHARED_THEMES
};
#elif SwanStationPS5_STATION
const char *const THEME_NAMES[THEME_COUNT] = {STATION_THEME_MAIN, STATION_THEME_LIGHT, "Dusk", "Granite", STATION_SHARED_THEME_NAMES};
const char *const THEME_ABOUT[THEME_COUNT] = {
    "Near-black and navy with a bright blue: the cover flow on a wall and a dark floor.",
    "Light grey with the face buttons' colours: light, the covers in a grid.",
    "Warm plum and orange under a lamp: the cases' spines on a shelf.",
    "Charcoal stone with a feldspar pink: the cover flow on a granite wall and floor.", STATION_SHARED_THEME_ABOUT};

/* Fonts: Montserrat, Fira Sans, DM Sans and Roboto (SIL Open Font License, assets/fonts/OFL-theme-fonts.txt) */
static const Theme THEMES[THEME_COUNT] = {
    [THEME_SATURN] = {
        .bg = 0xff0b0e1au, .bg_deep = 0xff070912u, .card = 0xff141a2eu, .card_soft = 0xe0141a2eu,
        .row_selected = 0xff1d3766u, .focus = 0xff4da3ffu, .pill = 0xff1a2140u, .switch_on = 0xff2f7df6u,
        .switch_off = 0xff2e3858u, .text = 0xffeef2ffu, .text_dim = 0xff8d98b8u, .text_soft = 0xffcfd8f2u,
        .hint = 0xff97a3c6u, .gold = 0xfff2c14eu, .danger = 0xffff8a8au, .good = 0xff5fd38au,
        .divider = 0xff232b45u, .cover_outline = 0xff4da3ffu, .backdrop_tint = 0xff9db4e8u, .backdrop = BACKDROP_FLOOR,
        .plain_selection = true, .faint_floor_shadow = true,
        .font_regular = "fonts/Montserrat-500.ttf", .font_bold = "fonts/Montserrat-700.ttf"},
    [THEME_SATURN_GREY] = {
        .bg = 0xffe4e5e8u, .bg_deep = 0xffd6d8dcu, .card = 0xfff7f7f8u, .card_soft = 0xf0f7f7f8u,
        .row_selected = 0xffdfe6f4u, .focus = 0xff2c5cc5u, .pill = 0xffdcdee3u, .switch_on = 0xff2c5cc5u,
        .switch_off = 0xffb9bdc6u, .text = 0xff23252bu, .text_dim = 0xff5b606bu, .text_soft = 0xff3a3e47u,
        .hint = 0xff575c67u, .gold = 0xffc28a00u, .danger = 0xffc8352eu, .good = 0xff23864eu,
        .divider = 0xffcbced5u, .cover_outline = 0xff2c5cc5u, .backdrop_tint = 0xffe4e5e8u, .backdrop = BACKDROP_FLAT,
        .layout = LAYOUT_GRID, .light = true,
        .font_regular = "fonts/FiraSans-400.ttf", .font_bold = "fonts/FiraSans-600.ttf"},
    [THEME_DUSK] = {
        .bg = 0xff1c1219u, .bg_deep = 0xff130b11u, .card = 0xff2a1a24u, .card_soft = 0xe02a1a24u,
        .row_selected = 0xff4c2638u, .focus = 0xffff8f4au, .pill = 0xff36212eu, .switch_on = 0xffff7a3du,
        .switch_off = 0xff5a3a4au, .text = 0xfffaece6u, .text_dim = 0xffc39ca4u, .text_soft = 0xffead2d0u,
        .hint = 0xffc39ca4u, .gold = 0xffffc65cu, .danger = 0xffff8080u, .good = 0xff9fd68au,
        .divider = 0xff452b3au, .cover_outline = 0xffff8f4au, .backdrop_tint = 0xffffa588u, .backdrop = BACKDROP_LAMP,
        .shelf_plank = true, .layout = LAYOUT_SPINES,
        .font_regular = "fonts/DMSans-400.ttf", .font_bold = "fonts/DMSans-700.ttf"},
    [THEME_GRANITE] = {
        .bg = 0xff17181au, .bg_deep = 0xff101112u, .card = 0xff222427u, .card_soft = 0xe0222427u,
        .row_selected = 0xff3d3531u, .focus = 0xffe8a98du, .pill = 0xff2b2d31u, .switch_on = 0xffd9876au,
        .switch_off = 0xff474a50u, .text = 0xffeeeceau, .text_dim = 0xff9d9996u, .text_soft = 0xffd8d3cfu,
        .hint = 0xffa39f9bu, .gold = 0xffe8b85au, .danger = 0xffff8a80u, .good = 0xff8fcf9au,
        .divider = 0xff34363au, .cover_outline = 0xffe8a98du, .backdrop_tint = 0xffdcd8d4u, .backdrop = BACKDROP_GRANITE,
        .plain_selection = true, .faint_floor_shadow = true,
        .font_regular = "fonts/Roboto-400.ttf", .font_bold = "fonts/Roboto-600.ttf"},
    STATION_SHARED_THEMES
};
#else
const char *const THEME_NAMES[THEME_COUNT] = {"Classic", "Neon Arcade", "Memory Card", "Memory Card Dark",
                                              "Record Shelf", "Grayrat"};

static const Theme THEMES[THEME_COUNT] = {
    [THEME_CLASSIC] = {
        .bg = 0xff0f1330u, .bg_deep = 0xff0a0d24u, .card = 0xff151a3du, .card_soft = 0xd8151a3du,
        .row_selected = 0xff2a3370u, .focus = 0xff8fb0ffu, .pill = 0xff1c2250u, .switch_on = 0xff5b7cffu,
        .switch_off = 0xff3a4280u, .text = 0xffe8ebffu, .text_dim = 0xff8f97c8u, .text_soft = 0xffcfd6ffu,
        .hint = 0xff9aa3d6u, .gold = 0xfff0b429u, .danger = 0xffff9c9cu, .good = 0xff5fd38au,
        .divider = 0xff222a5cu, .cover_outline = 0xffe8ebffu, .backdrop_tint = 0, .backdrop = BACKDROP_STAGE,
        .plain_selection = true,
        .font_regular = "fonts/Inter-400.ttf", .font_bold = "fonts/Inter-600.ttf"},
    [THEME_NEON] = {
        .bg = 0xff07060fu, .bg_deep = 0xff040309u, .card = 0xff151033u, .card_soft = 0xd8151033u,
        .row_selected = 0xff3b1f5eu, .focus = 0xff00e5ffu, .pill = 0xff1d1640u, .switch_on = 0xffff3fa4u,
        .switch_off = 0xff3a2f6bu, .text = 0xfff2ecffu, .text_dim = 0xffb7a9e0u, .text_soft = 0xffddd2ffu,
        .hint = 0xffb7a9e0u, .gold = 0xffffd23fu, .danger = 0xffff7a9cu, .good = 0xff3ff2a0u,
        .divider = 0xff2a1f55u, .cover_outline = 0xff00e5ffu, .backdrop_tint = 0xffff3fa4u, .backdrop = BACKDROP_GRID,
        .plain_selection = true,
        .font_regular = "fonts/ChakraPetch-500.ttf", .font_bold = "fonts/ChakraPetch-700.ttf"},
    [THEME_MEMORY] = {
        .bg = 0xfff4f4f6u, .bg_deep = 0xffe9eaeeu, .card = 0xffffffffu, .card_soft = 0xf0ffffffu,
        .row_selected = 0xffdde5f5u, .focus = 0xff2f5fb3u, .pill = 0xffe3e5eau, .switch_on = 0xff2f5fb3u,
        .switch_off = 0xffc4c7cfu, .text = 0xff2b2d33u, .text_dim = 0xff5f636eu, .text_soft = 0xff3d4048u,
        .hint = 0xff5a5e69u, .gold = 0xffb07d0fu, .danger = 0xffc4302bu, .good = 0xff1f8a52u,
        .divider = 0xffd4d6dcu, .cover_outline = 0xff2f5fb3u, .backdrop_tint = 0xfff4f4f6u, .backdrop = BACKDROP_FLAT,
        .layout = LAYOUT_GRID, .light = true, .font_regular = "fonts/IBMPlexSans-400.ttf", .font_bold = "fonts/IBMPlexSans-600.ttf"},
    [THEME_MEMORY_DARK] = {
        .bg = 0xff1f2128u, .bg_deep = 0xff17181eu, .card = 0xff2a2d36u, .card_soft = 0xe02a2d36u,
        .row_selected = 0xff35425eu, .focus = 0xff7fa6ecu, .pill = 0xff33363fu, .switch_on = 0xff4a7bd0u,
        .switch_off = 0xff4a4d58u, .text = 0xffe8e9edu, .text_dim = 0xff9a9eaau, .text_soft = 0xffcfd1d8u,
        .hint = 0xff9a9eaau, .gold = 0xffe9b52au, .danger = 0xffff8a80u, .good = 0xff5fc98au,
        .divider = 0xff3a3d47u, .cover_outline = 0xff7fa6ecu, .backdrop_tint = 0xff8a90a6u, .backdrop = BACKDROP_FLAT,
        .layout = LAYOUT_GRID,
        .font_regular = "fonts/IBMPlexSans-400.ttf", .font_bold = "fonts/IBMPlexSans-600.ttf"},
    [THEME_RECORD] = {
        .bg = 0xff22160fu, .bg_deep = 0xff170f0au, .card = 0xff2e2018u, .card_soft = 0xe02e2018u,
        .row_selected = 0xff4a3324u, .focus = 0xffe8a35au, .pill = 0xff3a281cu, .switch_on = 0xffe8a35au,
        .switch_off = 0xff5a4434u, .text = 0xfff4e7d6u, .text_dim = 0xffb89a7du, .text_soft = 0xffe2cfb8u,
        .hint = 0xffb89a7du, .gold = 0xffe8b85au, .danger = 0xffe88a7au, .good = 0xff9fcf8au,
        .divider = 0xff4a3628u, .cover_outline = 0xffe8a35au, .backdrop_tint = 0xffffc98au, .backdrop = BACKDROP_LAMP,
        .shelf_plank = true, .layout = LAYOUT_SPINES, .font_regular = "fonts/WorkSans-400.ttf", .font_bold = "fonts/Fraunces-600.ttf"},
    /* Classic (the cover-flow shelf) in the colours of Memory Card Dark, on a wall and a dark floor, with Neon Arcade's font */
    [THEME_GRAYRAT] = {
        .bg = 0xff1f2128u, .bg_deep = 0xff17181eu, .card = 0xff2a2d36u, .card_soft = 0xe02a2d36u,
        .row_selected = 0xff35425eu, .focus = 0xff7fa6ecu, .pill = 0xff33363fu, .switch_on = 0xff4a7bd0u,
        .switch_off = 0xff4a4d58u, .text = 0xffe8e9edu, .text_dim = 0xff9a9eaau, .text_soft = 0xffcfd1d8u,
        .hint = 0xff9a9eaau, .gold = 0xffe9b52au, .danger = 0xffff8a80u, .good = 0xff5fc98au,
        /* a fixed grey, not the cover's colour: the brightest band (0.56, in the middle of the screen) comes out at 138 */
        .divider = 0xff3a3d47u, .cover_outline = 0xff7fa6ecu, .backdrop_tint = 0xfff6f7f7u, .backdrop = BACKDROP_FLOOR,
        .plain_selection = true, .faint_floor_shadow = true,
        .font_regular = "fonts/ChakraPetch-500.ttf", .font_bold = "fonts/ChakraPetch-700.ttf"},
};
#endif

#if defined(STATION_ARCADE_SHELF)
/* ---------------------------------------------------------------- custom themes */

#include "../nfs/nfs.h"
#include "../platform/platform.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>

static Theme custom[THEME_CUSTOM_MAX];
static const char *custom_about[THEME_CUSTOM_MAX];
static int custom_count;
const char *THEME_LABELS[THEME_MAX];

/* The fonts the app comes with, by the name a theme file gives them */
static const struct
{
    const char *name, *regular, *bold;
} FONTS[] = {
    {"Montserrat", "fonts/Montserrat-500.ttf", "fonts/Montserrat-700.ttf"},
    {"Inter", "fonts/Inter-400.ttf", "fonts/Inter-600.ttf"},
    {"Chakra Petch", "fonts/ChakraPetch-500.ttf", "fonts/ChakraPetch-700.ttf"},
    {"Fira Sans", "fonts/FiraSans-400.ttf", "fonts/FiraSans-600.ttf"},
    {"DM Sans", "fonts/DMSans-400.ttf", "fonts/DMSans-700.ttf"},
    {"Roboto", "fonts/Roboto-400.ttf", "fonts/Roboto-600.ttf"},
    {"IBM Plex Sans", "fonts/IBMPlexSans-400.ttf", "fonts/IBMPlexSans-600.ttf"},
    {"IBM Plex Mono", "fonts/IBMPlexMono-400.ttf", "fonts/IBMPlexMono-400.ttf"},
    {"Work Sans", "fonts/WorkSans-400.ttf", "fonts/Fraunces-600.ttf"},
};

static const char *const BACKDROPS[] = {"stage", "grid", "flat", "lamp", "floor", "granite"};

#if defined(STATION_CHIHIRO)
#define EXAMPLE_SHELF "ChihiroStation's"
#define EXAMPLE_BASES "Xbox, Chihiro, Debug Kit, GD-ROM, Midnight or Crystal"
#define EXAMPLE_BASE "Xbox"
#else
#define EXAMPLE_SHELF "Supermodel's"
#define EXAMPLE_BASES "Model 3, Real3D, Neon Arcade, Sunset, Midnight or Silver"
#define EXAMPLE_BASE "Model 3"
#endif
static const char EXAMPLE[] =
    "; A custom theme for " EXAMPLE_SHELF " shelf. Copy this file to a name of your own ending in .ini (in this folder,\n"
    "; or in a folder named themes at the top of an NFS share), change what you like, then pick it in\n"
    "; Settings > Library > Theme. Every line is optional: what a file leaves out comes from its base theme.\n"
    ";\n"
    "; Colours are #rrggbb. Pictures and fonts are files beside this one (or whole paths).\n"
    "\n"
    "name = My theme\n"
    "about = A line about it, shown under its name in Settings.\n"
    "\n"
    "; The built-in theme it starts from: " EXAMPLE_BASES "\n"
    "base = " EXAMPLE_BASE "\n"
    "\n"
    "; Colours\n"
    "accent = #3d8bff         ; the selection, switches and highlights\n"
    "background = #080b14     ; menus' and pages' ground\n"
    "card = #111829           ; panels: Details, Settings' cards\n"
    "text = #eef3ff\n"
    "text_dim = #8a96b4       ; less important text and hints\n"
    "; backdrop_colour = #8fb2f0  ; the shelf's background light\n"
    "\n"
    "; The shelf's background: stage, grid, flat, lamp, floor or granite; or a picture of your own (1920 x 1080 is best)\n"
    "backdrop = floor\n"
    "; wallpaper = my-background.jpg\n"
    "\n"
    "; light = yes            ; dark text on a light ground\n"
    "\n"
    "; Fonts: Montserrat, Inter, Chakra Petch, Fira Sans, DM Sans, Roboto, IBM Plex Sans, IBM Plex Mono, Work Sans;\n"
    "; or your own .ttf files beside this one\n"
    "font = Montserrat\n"
    "; font_regular = MyFont-Regular.ttf\n"
    "; font_bold = MyFont-Bold.ttf\n";

static char *trim(char *s)
{
    while (isspace((unsigned char)*s))
        ++s;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1]))
        --e;
    *e = '\0';
    return s;
}

static bool parse_colour(const char *v, uint32_t *out)
{
    if (*v == '#')
        ++v;
    char *end;
    unsigned long c = strtoul(v, &end, 16);
    const size_t n = (size_t)(end - v);
    if (n == 6)
        *out = 0xff000000u | (uint32_t)c;
    else if (n == 8)
        *out = (uint32_t)c;
    else
        return false;
    return true;
}

/* a file named in a theme: beside it, unless a whole path */
static const char *beside(const char *dir, const char *name)
{
    char path[SwanStationPS5_PATH_MAX];
    if (name[0] == '/')
        snprintf(path, sizeof(path), "%s", name);
    else
        path_join(path, sizeof(path), dir, name);
    return strdup(path);
}

static bool load_theme_file(const char *dir, const char *file, Theme *t, const char **about)
{
    char path[SwanStationPS5_PATH_MAX];
    path_join(path, sizeof(path), dir, file);
    FILE *f = fopen(path, "r");
    if (!f)
        return false;
    *t = THEMES[THEME_DEFAULT];
    *about = "A custom theme.";
    char name[96] = "";
    char line[512];
    /* its base first, wherever the line is: the rest changes it */
    while (fgets(line, sizeof(line), f))
    {
        char *eq = strchr(line, '='), *semi = strchr(line, ';');
        if (semi)
            *semi = '\0';
        if (!eq || (semi && semi < eq))
            continue;
        *eq = '\0';
        if (strcasecmp(trim(line), "base"))
            continue;
        const char *value = trim(eq + 1);
        for (int i = 0; i < THEME_COUNT; ++i)
            if (!strcasecmp(value, THEME_NAMES[i]))
                *t = THEMES[i];
    }
    rewind(f);
    while (fgets(line, sizeof(line), f))
    {
        char *semi = strchr(line, ';');
        if (semi)
            *semi = '\0';
        char *eq = strchr(line, '=');
        if (!eq)
            continue;
        *eq = '\0';
        char *key = trim(line), *value = trim(eq + 1);
        for (char *k = key; *k; ++k)
            *k = (char)tolower((unsigned char)*k);
        uint32_t c;
        if (!strcmp(key, "name"))
            snprintf(name, sizeof(name), "%s", value);
        else if (!strcmp(key, "about"))
            *about = strdup(value);
        else if (!strcmp(key, "base"))
            ; /* (read first, below) */
        else if (!strcmp(key, "light"))
            t->light = !strcasecmp(value, "yes") || !strcasecmp(value, "on") || !strcmp(value, "1") ||
                       !strcasecmp(value, "true");
        else if (!strcmp(key, "backdrop"))
        {
            for (size_t i = 0; i < sizeof(BACKDROPS) / sizeof(BACKDROPS[0]); ++i)
                if (!strcasecmp(value, BACKDROPS[i]))
                    t->backdrop = (int)i;
        }
        else if (!strcmp(key, "wallpaper") && value[0])
            t->wallpaper = beside(dir, value);
        else if (!strcmp(key, "font"))
        {
            for (size_t i = 0; i < sizeof(FONTS) / sizeof(FONTS[0]); ++i)
                if (!strcasecmp(value, FONTS[i].name))
                {
                    t->font_regular = FONTS[i].regular;
                    t->font_bold = FONTS[i].bold;
                }
        }
        else if (!strcmp(key, "font_regular") && value[0])
            t->font_regular = beside(dir, value);
        else if (!strcmp(key, "font_bold") && value[0])
            t->font_bold = beside(dir, value);
        else if (parse_colour(value, &c))
        {
            if (!strcmp(key, "accent"))
                t->focus = t->cover_outline = t->switch_on = c;
            else if (!strcmp(key, "background"))
                t->bg = c;
            else if (!strcmp(key, "background_deep"))
                t->bg_deep = c;
            else if (!strcmp(key, "card"))
            {
                t->card = c;
                t->card_soft = (c & 0x00ffffffu) | 0xe0000000u;
            }
            else if (!strcmp(key, "text"))
                t->text = t->text_soft = c;
            else if (!strcmp(key, "text_dim"))
                t->text_dim = t->hint = c;
            else if (!strcmp(key, "text_soft"))
                t->text_soft = c;
            else if (!strcmp(key, "hint"))
                t->hint = c;
            else if (!strcmp(key, "selected_row"))
                t->row_selected = c;
            else if (!strcmp(key, "pill"))
                t->pill = c;
            else if (!strcmp(key, "divider"))
                t->divider = c;
            else if (!strcmp(key, "switch_on"))
                t->switch_on = c;
            else if (!strcmp(key, "switch_off"))
                t->switch_off = c;
            else if (!strcmp(key, "backdrop_colour") || !strcmp(key, "backdrop_color"))
                t->backdrop_tint = c;
            else if (!strcmp(key, "gold"))
                t->gold = c;
            else if (!strcmp(key, "danger"))
                t->danger = c;
            else if (!strcmp(key, "good"))
                t->good = c;
        }
    }
    fclose(f);
    t->layout = LAYOUT_FLOW; /* (the shelf of title screens: its only layout) */
    t->shelf_plank = false;
    if (!name[0])
    {
        snprintf(name, sizeof(name), "%s", file);
        char *dot = strrchr(name, '.');
        if (dot)
            *dot = '\0';
    }
    THEME_LABELS[THEME_COUNT + custom_count] = strdup(name);
    return true;
}

static int name_order(const void *a, const void *b)
{
    return strcasecmp(*(const char *const *)a, *(const char *const *)b);
}

static void scan_dir(const char *dir)
{
    DIR *d = opendir(dir);
    if (!d)
        return;
    char *names[64];
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL && n < 64)
    {
        const size_t len = strlen(e->d_name);
        if (len > 4 && e->d_name[0] != '.' && !strcasecmp(e->d_name + len - 4, ".ini"))
            names[n++] = strdup(e->d_name);
    }
    closedir(d);
    qsort(names, (size_t)n, sizeof(names[0]), name_order);
    for (int i = 0; i < n; ++i)
    {
        if (custom_count < THEME_CUSTOM_MAX &&
            load_theme_file(dir, names[i], &custom[custom_count], &custom_about[custom_count]))
        {
            SwanStationPS5_log("theme: %s/%s as \"%s\"", dir, names[i], THEME_LABELS[THEME_COUNT + custom_count]);
            ++custom_count;
        }
        free(names[i]);
    }
}

void theme_scan_custom(const char *root)
{
    for (int i = 0; i < THEME_COUNT; ++i)
        THEME_LABELS[i] = THEME_NAMES[i];
    custom_count = 0; /* (the strings of the last scan are kept: the theme in use may point at them) */
    char dir[SwanStationPS5_PATH_MAX], example[SwanStationPS5_PATH_MAX];
    path_join(dir, sizeof(dir), root, "themes");
    path_join(example, sizeof(example), dir, "example.ini.txt");
    if (!path_exists(example) && make_dirs(dir))
    {
        FILE *f = fopen(example, "w");
        if (f)
        {
            fputs(EXAMPLE, f);
            fclose(f);
        }
    }
    scan_dir(dir);
    char shares[NFS_MAX_SHARES][NFS_PATH_MAX];
    const int n = nfs_mount_points(shares, NFS_MAX_SHARES);
    for (int i = 0; i < n; ++i)
    {
        path_join(dir, sizeof(dir), shares[i], "themes");
        scan_dir(dir);
    }
    for (int i = THEME_COUNT + custom_count; i < THEME_MAX; ++i)
        THEME_LABELS[i] = NULL;
}

int theme_count(void)
{
    return THEME_COUNT + custom_count;
}

const char *theme_label(int id)
{
    return id >= 0 && id < theme_count() ? THEME_LABELS[id] ? THEME_LABELS[id] : THEME_NAMES[0] : THEME_NAMES[0];
}

const char *theme_about_line(int id)
{
    if (id >= THEME_COUNT && id < theme_count())
        return custom_about[id - THEME_COUNT];
    return id >= 0 && id < THEME_COUNT ? THEME_ABOUT[id] : THEME_ABOUT[0];
}
#endif

void theme_apply(int id)
{
#if defined(STATION_ARCADE_SHELF)
    if (!THEME_LABELS[0])
        for (int i = 0; i < THEME_COUNT; ++i)
            THEME_LABELS[i] = THEME_NAMES[i];
    const char *old_regular = current >= 0 ? theme.font_regular : NULL;
    const char *old_bold = current >= 0 ? theme.font_bold : NULL;
    if (id >= THEME_COUNT && id < theme_count())
        theme = custom[id - THEME_COUNT];
    else
    {
        if (id < 0 || id >= THEME_COUNT)
            id = id >= THEME_COUNT && id < THEME_MAX ? id : THEME_DEFAULT; /* (a custom one not read yet: kept) */
        theme = THEMES[id < THEME_COUNT ? id : THEME_DEFAULT];
    }
    current = id;
    /* a built-in theme's wallpaper is an asset's name (a custom theme's, a whole path already) */
    if (theme.wallpaper && theme.wallpaper[0] != '/')
    {
        static char wallpaper[SwanStationPS5_PATH_MAX];
        plat_asset_path(wallpaper, sizeof(wallpaper), theme.wallpaper);
        theme.wallpaper = wallpaper;
    }
    if (!old_regular || !old_bold || strcmp(old_regular, theme.font_regular) || strcmp(old_bold, theme.font_bold))
        text_set_fonts(theme.font_regular, theme.font_bold);
#else
    if (id < 0 || id >= THEME_COUNT)
        id = THEME_DEFAULT;
    const char *old_regular = current >= 0 ? theme.font_regular : NULL;
    const char *old_bold = current >= 0 ? theme.font_bold : NULL;
    theme = THEMES[id];
    current = id;
    if (old_regular != theme.font_regular || old_bold != theme.font_bold)
        text_set_fonts(theme.font_regular, theme.font_bold);
#endif
}

int theme_current(void)
{
    return current;
}
