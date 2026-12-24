/*
 * OdinStation - Settings' rows (from StubStation's), included by settings_screen.c (STATION_SETTINGS_INC in the profile):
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

static const Row ODIN_PADS[] = {
    {NULL, "Left stick as D-pad", "The left stick moves the D-pad too.",
     K_TOGGLE, APPLY_NOW, SP_NONE, false, INT_FIELD(stick_dpad), STATION_STICK, 2, 0, STATION_STICK_ORDER},
};

static const char *const ODIN_GYRO[] = {"Automatic", "Off", "On"};

static const Row ODIN_AIM[] = {
    {NULL, "Gyro aiming", "Brave Firefighters' nozzle aimed by tilting the controller (its motion sensor) instead of the left stick; {L3} centres it where you point. Automatic and On: Brave Firefighters only, the one game with a gun's sight.",
     K_CHOICE, APPLY_NEXT_GAME, SP_NONE, false, INT_FIELD(lightgun), ODIN_GYRO, 3, 0, NULL},
    STATION_CROSSHAIR_ROWS,
};

static const Row ODIN_PLAYERS[] = {
    {NULL, "Multitap", "Up to 4 players, each with a PS5 controller: the test core shows every player's buttons.",
     K_TOGGLE, APPLY_NEXT_GAME, SP_NONE, false, BOOL_FIELD(multitap), OFF_ON, 2, 0, NULL},
};

/* the launch: a disc's (SwanStationPS5's rows) and a cartridge's (the snap case and box tests), each on its own */
static const Row ODIN_LAUNCH[] = {
    {NULL, "Disc animation", "When a game starts, its disc slides out of the case and spins.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(disc_animation), OFF_ON, 2, 0, NULL},
    {NULL, "Cartridge animation", "When a cartridge test game starts (a snap case or a box), its cartridge comes out towards you.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(cart_animation), OFF_ON, 2, 0, NULL},
};

static const char *const ODIN_HELP_TIMES[] = {"Off", "3 seconds", "5 seconds", "10 seconds", "15 seconds"};

static const Row ODIN_HELP[] = {
    {NULL, "Help when a game starts", "The buttons, shown at the bottom left as each game starts: the game menu's combination, the {Touchpad} for a coin, {Options} for Start, {Up} held for the test menu (there {Down} moves to the next item) and {R3} for service. How long it stays, or Off.",
     K_CHOICE, APPLY_NOW, SP_NONE, true, INT_FIELD(game_help), ODIN_HELP_TIMES, 5, 0, NULL},
};

static const Row ODIN_COVERS_ALL[] = {
    {NULL, "Look for missing covers", "Goes through the whole library now, in the background, looking again for each game's title screen on the console and your NFS shares (Skraper's screenshottitle beside the sets, or its screenshot when there's none). Another picture (a flyer, a logo) can be picked by hand: on the shelf, Details, then {Square}.", K_ACTION,
     APPLY_NOW, SP_COVERS_ALL, true, NO_FIELD, NULL, 0, 0, NULL},
    {NULL, "Export pictures", "Puts every game's pictures kept on the console in one zip in " SwanStationPS5_DATA_ROOT ": the title screens and the shelf's pictures you picked (media/screenshottitle), gameplay pictures (media/screenshot), cabinets (media/support), named as the shelf finds them. Unzip it into the folder that holds your sets, on your NFS share or another console, and the shelf there shows them.", K_ACTION,
     APPLY_NOW, SP_EXPORT_ART, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const Row ODIN_SAVES[] = {
    {NULL, "Saves", "Each game's save RAM (the test core counts {Circle} presses in it): see them, export them, delete them, or import a .sav file. Also on the shelf with {Touchpad}.",
     K_ACTION, APPLY_NOW, SP_MEMCARDS, true, NO_FIELD, NULL, 0, 0, NULL},
};

#if defined(STATION_CASE_CHOICE)
static const char *const ODIN_CASE_STYLES[] = {"Jewel case", "DVD case", "By cover"};

static const Row ODIN_CASES[] = {
    {NULL, "Case style", "The cases on the shelf: CD jewel cases (and tall ones, as Case size says), DVD cases (Amaray keep cases, as PS2, GameCube and Wii games came in, the CD on the hub inside), or by cover: a DVD-shaped cover gets a DVD case, a tall one a tall case, a square one a jewel case. A system of its own picks one in its profile (STATION_DVD_ONLY).",
     K_CHOICE, APPLY_NOW, SP_NONE, true, INT_FIELD(case_style), ODIN_CASE_STYLES, 3, 0, NULL},
};
#endif

static const Row ODIN_NOTICE[] = {
    {NULL, "Startup notice", "\"This is not an emulator\" when " SwanStationPS5_TITLE " starts: it is a test app, its games testing the console, the screen and the interface.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(test_notice), OFF_ON, 2, 0, NULL},
};

static const Row ODIN_VERSION[] = {
    {SwanStationPS5_TITLE, "Version", SwanStationPS5_TITLE "-PS5 by JJBurtenshaw: the Station interface with a built-in test core, the starting point of a new system.",
     K_INFO, APPLY_NOW, SP_VERSION, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const Row ODIN_PEOPLE[] = {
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
    SWAP(CONTROLS, "Left stick as D-pad", ODIN_PADS),
    DROP(CONTROLS, "Vibration"),
    SWAP(CONTROLS, "Light bar", STATION_LIGHTBAR),
    SWAP(CONTROLS, "Players", ODIN_PLAYERS),
    DROP(CONTROLS, "Rumble feel"),
    DROP(CONTROLS, "Trigger effects"),
    DROP(CONTROLS, "Swap {R2} / {L2} with {Cross} / {Square}"),
    DROP(CONTROLS, "NeGcon in compatible games"),
    DROP(CONTROLS, "Touchpad as a mouse"),
    SWAP(CONTROLS, "Light gun", ODIN_AIM),
    DROP(CONTROLS, "Stick response"),
    DROP(CONTROLS, "Touchpad shortcuts"),
    SWAP(LIBRARY, "Memory cards", ODIN_SAVES),
    /* the arcade shelf (Supermodel-PS5's): title screens as posters, no discs or cases */
    DROP(LIBRARY, "Disc animation"),
    DROP(LIBRARY, "Disc in tray"),
    DROP(LIBRARY, "Jewel cases"),
    DROP(LIBRARY, "Case size"),
    DROP(LIBRARY, "Box backs"),
    DROP(LIBRARY, "Game logos"), /* (the title screens have the logo) */
    DROP(LIBRARY, "Spines"),
    DROP(LIBRARY, "Cover lighting"),
    DROP(LIBRARY, "Download missing covers"),
    SWAP(LIBRARY, "Look for every missing cover", ODIN_COVERS_ALL),
    DROP(SYSTEM, "Start BIOS"),
    DROP(SYSTEM, "Region"), /* a new system's emulation rows go in its place: SWAP(SYSTEM, "Region", ...) */
    DROP(SYSTEM, "Fast CD loading"),
    DROP(SYSTEM, "PS1 startup intro"),
    DROP(SYSTEM, "Known game fixes"),
    DROP(SYSTEM, "Rewind"),
    DROP(SYSTEM, "Run-ahead"),
    DROP(SYSTEM, "Ask when a disc is put in"),
    DROP(SYSTEM, "Install to external memory"),
    SWAP(SYSTEM, "Who's playing", ODIN_PEOPLE),
    SWAP(ABOUT, "Version", ODIN_VERSION),
    DROP(ABOUT, "BIOS"),
    DROP(ABOUT, "Created by"),
    DROP(ABOUT, "Check for updates"),
    DROP(ABOUT, "Check when " SwanStationPS5_TITLE " starts"),
};

static const StationAdd STATION_ADDS[] = {
    ADD(ABOUT, true, STATION_CREDITS_FIRST),
    ADD(ABOUT, false, ODIN_NOTICE),
    ADD(DISPLAY, true, STATION_PICTURE),
    ADD(CONTROLS, false, STATION_GAME_MENU),
    ADD(CONTROLS, false, ODIN_HELP),
#if defined(STATION_CASE_CHOICE)
    ADD(LIBRARY, false, ODIN_CASES),
#endif
};
