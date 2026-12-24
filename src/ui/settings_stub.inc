/*
 * StubStation - Settings' rows for the test core, included by settings_screen.c (STATION_SETTINGS_INC in the profile):
 * the starting point of a new system's (tools/new-station.py copies it as settings_<system>.inc).
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * A system's rows: STATION_SWAPS (SwanStationPS5's rows taken out, and the ones put in their places) and STATION_ADDS
 * (rows added at the start or the end of a tab), which station_rows (settings_screen.c) applies to each tab. A row:
 *   {section (a heading above it, or NULL), name, help, kind (K_TOGGLE, K_CHOICE, K_SLIDER, K_INFO, K_ACTION),
 *    when it applies (APPLY_NOW, APPLY_NEXT_GAME), special (SP_NONE, or a screen it opens), per-game (false) or
 *    global (true), the Settings field (BOOL_FIELD(x), INT_FIELD(x): src/SwanStationPS5.h, read and written by
 *    src/config.c), the choices' names and their count, a slider's base, and an order for the choices (or NULL)}
 * A system's settings reach its core as libretro options in src/core/host.c (apply_pce_options is TurboStation's).
 * settings_pce.inc and settings_saturn.inc are the two full examples.
 */

static const Row STUB_PADS[] = {
    {NULL, "Left stick as D-pad", "The left stick moves the D-pad too.",
     K_TOGGLE, APPLY_NOW, SP_NONE, false, INT_FIELD(stick_dpad), STATION_STICK, 2, 0, STATION_STICK_ORDER},
};

static const Row STUB_PLAYERS[] = {
    {NULL, "Multitap", "Up to 4 players, each with a PS5 controller: the test core shows every player's buttons.",
     K_TOGGLE, APPLY_NEXT_GAME, SP_NONE, false, BOOL_FIELD(multitap), OFF_ON, 2, 0, NULL},
};

/* the launch: a disc's (SwanStationPS5's rows) and a cartridge's (the snap case and box tests), each on its own */
static const Row STUB_LAUNCH[] = {
    {NULL, "Disc animation", "When a game starts, its disc slides out of the case and spins.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(disc_animation), OFF_ON, 2, 0, NULL},
    {NULL, "Cartridge animation", "When a cartridge test game starts (a snap case or a box), its cartridge comes out towards you.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(cart_animation), OFF_ON, 2, 0, NULL},
};

static const Row STUB_SAVES[] = {
    {NULL, "Saves", "Each game's save RAM (the test core counts {Circle} presses in it): see them, export them, delete them, or import a .sav file. Also on the shelf with {Touchpad}.",
     K_ACTION, APPLY_NOW, SP_MEMCARDS, true, NO_FIELD, NULL, 0, 0, NULL},
};

#if defined(STATION_CASE_CHOICE)
static const char *const STUB_CASE_STYLES[] = {"Jewel case", "DVD case", "By cover"};

static const Row STUB_CASES[] = {
    {NULL, "Case style", "The cases on the shelf: CD jewel cases (and tall ones, as Case size says), DVD cases (Amaray keep cases, as PS2, GameCube and Wii games came in, the CD on the hub inside), or by cover: a DVD-shaped cover gets a DVD case, a tall one a tall case, a square one a jewel case. A system of its own picks one in its profile (STATION_DVD_ONLY).",
     K_CHOICE, APPLY_NOW, SP_NONE, true, INT_FIELD(case_style), STUB_CASE_STYLES, 3, 0, NULL},
};
#endif

static const Row STUB_NOTICE[] = {
    {NULL, "Startup notice", "\"This is not an emulator\" when " SwanStationPS5_TITLE " starts: it is a test app, its games testing the console, the screen and the interface.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(test_notice), OFF_ON, 2, 0, NULL},
};

static const Row STUB_VERSION[] = {
    {SwanStationPS5_TITLE, "Version", SwanStationPS5_TITLE "-PS5 by JJBurtenshaw: the Station interface with a built-in test core, the starting point of a new system.",
     K_INFO, APPLY_NOW, SP_VERSION, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const Row STUB_PEOPLE[] = {
    {"People", "Who's playing", "Profiles: each person keeps their own saves, save states, settings, play time and favourites. Games and covers are shared.",
     K_ACTION, APPLY_NOW, SP_WHO, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const StationSwap STATION_SWAPS[] = {
    DROP(DISPLAY, "Load HD textures"),
    DROP(DISPLAY, "Black frame insertion"), /* no black frame insertion until a fixed 120 Hz is known to work */
    DROP(DISPLAY, "BFI intensity"),
    /* Graphics: SwanStation's renderer and its enhancements; Upscale (CPU) stays */
    DROP(GRAPHICS, "Renderer"),
    DROP(GRAPHICS, "Internal resolution"),
    DROP(GRAPHICS, "Precise geometry (PGXP)"),
    DROP(GRAPHICS, "True colour"),
    DROP(GRAPHICS, "Supersampling"),
    /* Controls: a digital pad without rumble (a new system with an analog pad or rumble keeps those rows) */
    DROP(CONTROLS, "Controller"),
    SWAP(CONTROLS, "Left stick as D-pad", STUB_PADS),
    DROP(CONTROLS, "Vibration"),
    SWAP(CONTROLS, "Light bar", STATION_LIGHTBAR),
    SWAP(CONTROLS, "Players", STUB_PLAYERS),
    DROP(CONTROLS, "Rumble feel"),
    DROP(CONTROLS, "Trigger effects"),
    DROP(CONTROLS, "Swap {R2} / {L2} with {Cross} / {Square}"),
    DROP(CONTROLS, "NeGcon in compatible games"),
    DROP(CONTROLS, "Touchpad as a mouse"),
    DROP(CONTROLS, "Light gun"),
    DROP(CONTROLS, "Stick response"),
    DROP(CONTROLS, "Touchpad shortcuts"),
    SWAP(LIBRARY, "Memory cards", STUB_SAVES),
    SWAP(LIBRARY, "Disc animation", STUB_LAUNCH), /* discs and cartridges, each on its own */
#if defined(STATION_JEWEL_ONLY) || defined(STATION_DVD_ONLY)
    DROP(LIBRARY, "Case size"), /* every game in one kind of case: no tall ones */
#endif
    DROP(SYSTEM, "Start BIOS"),
    DROP(SYSTEM, "Region"), /* a new system's emulation rows go in its place: SWAP(SYSTEM, "Region", ...) */
    DROP(SYSTEM, "Fast CD loading"),
    DROP(SYSTEM, "PS1 startup intro"),
    DROP(SYSTEM, "Known game fixes"),
    DROP(SYSTEM, "Rewind"),
    DROP(SYSTEM, "Run-ahead"),
    DROP(SYSTEM, "Ask when a disc is put in"),
    DROP(SYSTEM, "Install to external memory"),
    SWAP(SYSTEM, "Who's playing", STUB_PEOPLE),
    SWAP(ABOUT, "Version", STUB_VERSION),
    DROP(ABOUT, "BIOS"),
    DROP(ABOUT, "Created by"),
    DROP(ABOUT, "Check for updates"),
    DROP(ABOUT, "Check when " SwanStationPS5_TITLE " starts"),
};

static const StationAdd STATION_ADDS[] = {
    ADD(ABOUT, true, STATION_CREDITS_FIRST),
    ADD(ABOUT, false, STUB_NOTICE),
    ADD(DISPLAY, true, STATION_PICTURE),
    ADD(CONTROLS, false, STATION_GAME_MENU),
#if defined(STATION_CASE_CHOICE)
    ADD(LIBRARY, false, STUB_CASES),
#endif
};
