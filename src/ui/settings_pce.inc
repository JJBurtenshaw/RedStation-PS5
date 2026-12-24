/*
 * TurboStation - Settings' PC Engine rows, included by settings_screen.c (STATION_PCE).
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * A system's rows: STATION_SWAPS (SwanStationPS5's rows taken out, and the ones put in their places) and STATION_ADDS
 * (rows added at the start or the end of a tab), which station_rows (settings_screen.c) applies to each tab. The PC
 * Engine's settings are Geargrafx's options (apply_pce_options in src/core/host.c).
 */
static const char *const PCE_CONSOLES[] = {"Automatic", "PC Engine (Japan)", "SuperGrafx", "TurboGrafx-16 (USA)"};
static const char *const PCE_CDROMS[] = {"Automatic", "CD-ROM²", "Super CD-ROM²", "Arcade CD-ROM²"};
static const char *const PCE_SYSCARDS[] = {"Automatic", "System Card 3", "System Card 2", "System Card 1"};

static const Row PCE_EMULATION[] = {
    {"Emulation", "Console", "The console the game runs on. Automatic: the one the game is made for (a SuperGrafx game gets the SuperGrafx). Force one if a game misbehaves; the TurboGrafx-16 is the American console, the PC Engine the Japanese one.",
     K_CHOICE, APPLY_NEXT_GAME, SP_NONE, false, INT_FIELD(pce_console), PCE_CONSOLES, 4, 0, NULL},
    {NULL, "CD-ROM system", "The CD unit for CD games. Automatic: the one the disc needs; Super CD-ROM² games need more memory than the first CD-ROM², and Arcade CD-ROM² games the Arcade Card.",
     K_CHOICE, APPLY_NEXT_GAME, SP_NONE, false, INT_FIELD(pce_cdrom), PCE_CDROMS, 4, 0, NULL},
    {NULL, "System Card", "The BIOS card CD games start from: put the dumps of your own in the BIOS folder, under any name (they are told apart by their contents). Automatic: the newest there, the American one for American games if both are there; Super CD-ROM² and Arcade CD-ROM² games need System Card 3, and the Games Express card (gexpress.pce) is put in for its games. Or one card for a game that wants an older one (set it for that game with {L2} / {R2} at the top). HuCards need none.",
     K_CHOICE, APPLY_NEXT_GAME, SP_NONE, false, INT_FIELD(pce_syscard), PCE_SYSCARDS, 4, 0, NULL},
    {NULL, "No sprite limit", "The PC Engine shows only so many sprites on a line, and makes the rest flicker. On: all of them, without flicker. A few games use the limit on purpose.",
     K_TOGGLE, APPLY_NOW, SP_NONE, false, BOOL_FIELD(pce_sprite_limit), OFF_ON, 2, 0, NULL},
};

static const Row PCE_PADS[] = {
    {NULL, "Six-button pad", "The Avenue Pad 6, for the games made for it (Street Fighter II' Champion Edition and a few more): III to VI on {Square}, {Triangle}, {L1} and {R1}. Off: the two-button pad every game knows.",
     K_TOGGLE, APPLY_NOW, SP_NONE, false, BOOL_FIELD(pce_six_button), OFF_ON, 2, 0, NULL},
    {NULL, "Left stick as D-pad", "The left stick moves the D-pad too.",
     K_TOGGLE, APPLY_NOW, SP_NONE, false, INT_FIELD(stick_dpad), STATION_STICK, 2, 0, STATION_STICK_ORDER},
};

static const Row PCE_PLAYERS[] = {
    {NULL, "Turbo Tap", "The Turbo Tap (the multitap) goes in by itself when a second controller is connected: up to 4 players, each with a PS5 controller (Bomberman, Dungeon Explorer...). On: in with one controller too.",
     K_TOGGLE, APPLY_NEXT_GAME, SP_NONE, false, BOOL_FIELD(multitap), OFF_ON, 2, 0, NULL},
};

static const Row PCE_SAVES[] = {
    {NULL, "Saves", "Each game's backup memory (its saves, as the CD-ROM² and the Tennokoe kept them): see them, export them, delete them, or import a .sav file. Also on the shelf with {Touchpad}.",
     K_ACTION, APPLY_NOW, SP_MEMCARDS, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const Row PCE_VERSION[] = {
    {"TurboStation", "Version", "TurboStation-PS5 by JJBurtenshaw: PC Engine / TurboGrafx-16 emulation for jailbroken PS5, with Geargrafx by Ignacio Sanchez.",
     K_INFO, APPLY_NOW, SP_VERSION, true, NO_FIELD, NULL, 0, 0, NULL},
};

/* System's first row: the System Cards in the BIOS folder */
static const Row PCE_BIOS[] = {
    {"BIOS", "BIOS", "TurboStation never includes a BIOS. HuCards need none; for CD games, put a dump of your own System Card (syscard3.pce) in the BIOS folder.",
     K_INFO, APPLY_NOW, SP_BIOS, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const Row PCE_PEOPLE[] = {
    {"People", "Who's playing", "Profiles: each person keeps their own saves, save states, settings, play time and favourites. Games and covers are shared.",
     K_ACTION, APPLY_NOW, SP_WHO, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const Row PCE_LAUNCH[] = {
    {NULL, "Disc animation", "When a CD game starts, its case opens and the CD slides out and spins.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(disc_animation), OFF_ON, 2, 0, NULL},
    {NULL, "HuCard animation", "When a HuCard game starts, its case opens and the HuCard comes out of its tray.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(cart_animation), OFF_ON, 2, 0, NULL},
};

static const char *const PCE_TURBO_RATE[] = {"%d a second"}; /* the slider's label: presses a second */

static const Row PCE_TURBO[] = {
    {NULL, "Turbo buttons", "With the two-button pad: {Square} is a turbo II (a turbo {Cross}) and {Triangle} a turbo I (a turbo {Circle}): held, they press over and over, as the turbo switches on the real pad do.",
     K_TOGGLE, APPLY_NOW, SP_NONE, false, BOOL_FIELD(pce_turbo), OFF_ON, 2, 0, NULL},
    {NULL, "Turbo rate", "How many times a second the turbo buttons press. Adjust with Left / Right.",
     K_SLIDER, APPLY_NOW, SP_NONE, false, INT_FIELD(pce_turbo_rate), PCE_TURBO_RATE, 27, 4, NULL},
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
    /* Controls: the PC Engine's pad is digital, without rumble */
    DROP(CONTROLS, "Controller"),
    SWAP(CONTROLS, "Left stick as D-pad", PCE_PADS),
    DROP(CONTROLS, "Vibration"),
    SWAP(CONTROLS, "Light bar", STATION_LIGHTBAR),
    SWAP(CONTROLS, "Players", PCE_PLAYERS),
    SWAP(CONTROLS, "Rumble feel", PCE_TURBO),
    DROP(CONTROLS, "Trigger effects"),
    DROP(CONTROLS, "Swap {R2} / {L2} with {Cross} / {Square}"),
    DROP(CONTROLS, "NeGcon in compatible games"),
    DROP(CONTROLS, "Touchpad as a mouse"),
    DROP(CONTROLS, "Light gun"),
    DROP(CONTROLS, "Stick response"), /* the pad is digital: the stick is only a D-pad here */
    DROP(CONTROLS, "Touchpad shortcuts"),
    SWAP(LIBRARY, "Memory cards", PCE_SAVES),
    DROP(LIBRARY, "Case size"), /* every game in a CD jewel case */
    SWAP(LIBRARY, "Disc animation", PCE_LAUNCH), /* CDs and HuCards */
    DROP(SYSTEM, "Start BIOS"),
    SWAP(SYSTEM, "Region", PCE_EMULATION),
    DROP(SYSTEM, "Fast CD loading"),
    DROP(SYSTEM, "PS1 startup intro"),
    DROP(SYSTEM, "Known game fixes"),
    DROP(SYSTEM, "Rewind"),
    DROP(SYSTEM, "Run-ahead"),
    DROP(SYSTEM, "Ask when a disc is put in"),
    DROP(SYSTEM, "Install to external memory"),
    SWAP(SYSTEM, "Who's playing", PCE_PEOPLE),
    SWAP(ABOUT, "Version", PCE_VERSION),
    DROP(ABOUT, "BIOS"),
    DROP(ABOUT, "Created by"),
    DROP(ABOUT, "Check for updates"),
    DROP(ABOUT, "Check when " SwanStationPS5_TITLE " starts"),
};

static const StationAdd STATION_ADDS[] = {
    ADD(SYSTEM, true, PCE_BIOS),
    ADD(ABOUT, true, STATION_CREDITS_FIRST),
    ADD(DISPLAY, true, STATION_PICTURE),
    ADD(CONTROLS, false, STATION_GAME_MENU),
};
