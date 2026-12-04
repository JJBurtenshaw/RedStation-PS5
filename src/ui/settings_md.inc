/*
 * MegaStation - Settings' rows, included by settings_screen.c (STATION_SETTINGS_INC in the profile): started from
 * StubStation's (tools/new-station.py).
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

static const Row MD_PADS[] = {
    {NULL, "Left stick as D-pad", "The left stick moves the D-pad too.",
     K_TOGGLE, APPLY_NOW, SP_NONE, false, INT_FIELD(stick_dpad), STATION_STICK, 2, 0, STATION_STICK_ORDER},
};

static const char *const MD_GUNS[] = {"Automatic", "Menacer", "Justifier", "Off"};
static const unsigned char MD_GUN_ORDER[] = {0, 1, 3, 2}; /* (the setting's values: 2 Off, 3 Justifier) */

static const Row MD_GUN[] = {
    {"Accessories", "Light gun", "A light gun in port 2 in place of the second pad, aimed by tilting the controller (its motion sensor; {R3} centres it), {R2} fires; hold {L2} or {Square} to aim off the screen. Sega's Menacer also has {Cross} A, {Circle} B and {Options} Start; Konami's Justifier, Lethal Enforcers' (I and II), has {Options} Start, and its menus are worked from the pad in port 1. A game's Gun Adjust screen fits the aim to you. Automatic: each to the games made for it (Menacer 6-Game Cartridge, T2: The Arcade Game, Body Count...; Lethal Enforcers, Snatcher).",
     K_CHOICE, APPLY_NEXT_GAME, SP_NONE, false, INT_FIELD(md_gun), MD_GUNS, 4, 0, MD_GUN_ORDER},
    STATION_CROSSHAIR_ROWS,
};

static const char *const MD_TRIGGER_FEELS[] = {"Off", "On"};
static const Row MD_TRIGGERS[] = {
    {NULL, "Adaptive triggers", "The DualSense's adaptive triggers. On: with a light gun (the Menacer or the Justifier), {R2} resists, then gives way, like a gun's trigger. Off: the triggers always move freely.",
     K_TOGGLE, APPLY_NOW, SP_NONE, false, INT_FIELD(trigger_effects), MD_TRIGGER_FEELS, 2, 0, NULL},
};

/* the launch: a disc's (SwanStationPS5's two rows) and a cartridge's, each on its own */
static const Row MD_LAUNCH[] = {
    {NULL, "Disc animation", "When a Sega CD game starts, its case opens and the disc slides out and spins.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(disc_animation), OFF_ON, 2, 0, NULL},
    {NULL, "Cartridge animation", "When a cartridge game (Mega Drive or 32X) starts, its snap case opens and the cartridge comes out towards you.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(cart_animation), OFF_ON, 2, 0, NULL},
};

static const Row MD_SAVES[] = {
    {NULL, "Saves", "Each cartridge's battery save (.sav): see them, export them, delete them, or import a .sav file. Also on the shelf with {Touchpad}. The Sega CD's backup RAM is kept in the saves folder too, one for each region (scd_U.brm, scd_E.brm, scd_J.brm).",
     K_ACTION, APPLY_NOW, SP_MEMCARDS, true, NO_FIELD, NULL, 0, 0, NULL},
};

#if defined(STATION_CASE_CHOICE)
static const char *const MD_CASE_STYLES[] = {"Jewel case", "DVD case", "By cover"};

static const Row MD_CASES[] = {
    {NULL, "Case style", "The cases on the shelf: CD jewel cases (and tall ones, as Case size says), DVD cases (Amaray keep cases, as PS2, GameCube and Wii games came in, the CD on the hub inside), or by cover: a DVD-shaped cover gets a DVD case, a tall one a tall case, a square one a jewel case. A system of its own picks one in its profile (STATION_DVD_ONLY).",
     K_CHOICE, APPLY_NOW, SP_NONE, true, INT_FIELD(case_style), MD_CASE_STYLES, 3, 0, NULL},
};
#endif

static const Row MD_VERSION[] = {
    {SwanStationPS5_TITLE, "Version", SwanStationPS5_TITLE "-PS5 by JJBurtenshaw: Mega Drive / Genesis, Sega CD / Mega-CD and 32X emulation for jailbroken PS5, with BlastEm by Michael Pavone.",
     K_INFO, APPLY_NOW, SP_VERSION, true, NO_FIELD, NULL, 0, 0, NULL},
};

/* each BIOS, whether the BIOS folder has it and as which file (app_describe_firmware: the row's name says which) */
#define MD_BIOS_HELP(what) "Put a dump of your own " what " in the BIOS folder, any name: MegaStation knows it by its contents."
static const Row MD_BIOS_PAGE[] = {
    {"Sega CD / Mega-CD", "Sega CD (USA)", MD_BIOS_HELP("American Sega CD BIOS (128 KB)") " American Sega CD games need it. A change takes effect when the game starts again (Console reset does that). With more than one, Left / Right chooses: Automatic takes the newest good dump of a plain Sega CD BIOS (Model 2 before Model 1) before an X'EYE, LaserActive, CDX or Wondermega one.",
     K_INFO, APPLY_NOW, SP_FIRMWARE, true, NO_FIELD, NULL, 0, 0, NULL},
    {NULL, "Mega-CD (Europe)", MD_BIOS_HELP("European Mega-CD BIOS (128 KB)") " European Mega-CD games need it. A change takes effect when the game starts again (Console reset does that). With more than one, Left / Right chooses: Automatic takes the newest good dump of a plain Mega-CD BIOS (Model 2 before Model 1) before a LaserActive, Multi-Mega or Wondermega one.",
     K_INFO, APPLY_NOW, SP_FIRMWARE, true, NO_FIELD, NULL, 0, 0, NULL},
    {NULL, "Mega-CD (Japan)", MD_BIOS_HELP("Japanese Mega-CD BIOS (128 KB)") " Japanese Mega-CD games need it. A change takes effect when the game starts again (Console reset does that). With more than one, Left / Right chooses: Automatic takes the newest good dump of a plain Mega-CD BIOS (Model 2 before Model 1) before a Wondermega, LaserActive or Aiwa one.",
     K_INFO, APPLY_NOW, SP_FIRMWARE, true, NO_FIELD, NULL, 0, 0, NULL},
    {"32X", "32X Master SH-2", MD_BIOS_HELP("32X Master SH-2 BIOS (2 KB)") " 32X games need it.",
     K_INFO, APPLY_NOW, SP_FIRMWARE, true, NO_FIELD, NULL, 0, 0, NULL},
    {NULL, "32X Slave SH-2", MD_BIOS_HELP("32X Slave SH-2 BIOS (1 KB)") " 32X games need it.",
     K_INFO, APPLY_NOW, SP_FIRMWARE, true, NO_FIELD, NULL, 0, 0, NULL},
    {NULL, "32X 68000", MD_BIOS_HELP("32X 68000 BIOS (256 bytes)") " Without it the 32X starts on BlastEm's own.",
     K_INFO, APPLY_NOW, SP_FIRMWARE, true, NO_FIELD, NULL, 0, 0, NULL},
};
#define STATION_PAGE MD_BIOS_PAGE /* System > BIOS opens it (SP_PAGE) */

static const Row MD_BIOS_ROW[] = {
    {"BIOS", "BIOS", "MegaStation never includes a BIOS. Mega Drive cartridges need none; Sega CD and 32X games need dumps of your own, any names (they are told apart by their contents). {Cross}: each one and whether it's in the BIOS folder.",
     K_ACTION, APPLY_NOW, SP_PAGE, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const Row MD_CREDITS[] = {
    /* About's credits: who made the app, the interface and the emulator (everyone else: Credits and licences) */
    {NULL, "Made by", SwanStationPS5_TITLE "-PS5, by JJBurtenshaw.", K_INFO, APPLY_NOW, SP_CREDIT, true, NO_FIELD,
     (const char *const[]){"JJBurtenshaw"}, 1, 0, NULL},
    {NULL, "Interface", "The interface, SwanStationPS5's, by AngelXex.", K_INFO, APPLY_NOW, SP_CREDIT, true, NO_FIELD,
     (const char *const[]){"AngelXex"}, 1, 0, NULL},
    {NULL, "Emulator", "BlastEm, the Mega Drive emulator, by Michael Pavone.", K_INFO, APPLY_NOW, SP_CREDIT, true, NO_FIELD,
     (const char *const[]){"Michael Pavone"}, 1, 0, NULL},
};

static const Row MD_PEOPLE[] = {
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
    SWAP(CONTROLS, "Left stick as D-pad", MD_PADS),
    DROP(CONTROLS, "Vibration"),
    SWAP(CONTROLS, "Light bar", STATION_LIGHTBAR),
    DROP(CONTROLS, "Players"), /* two pads, no multitap */
    DROP(CONTROLS, "Rumble feel"),
    SWAP(CONTROLS, "Trigger effects", MD_TRIGGERS), /* On / Off: the light guns' click is the only effect */
    DROP(CONTROLS, "Swap {R2} / {L2} with {Cross} / {Square}"),
    DROP(CONTROLS, "NeGcon in compatible games"),
    DROP(CONTROLS, "Touchpad as a mouse"),
    SWAP(CONTROLS, "Light gun", MD_GUN),
    DROP(CONTROLS, "Stick response"),
    SWAP(CONTROLS, "Touchpad shortcuts", STATION_HOTKEYS),
    SWAP(LIBRARY, "Memory cards", MD_SAVES),
    SWAP(LIBRARY, "Disc animation", MD_LAUNCH), /* discs and cartridges, each on its own */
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
    SWAP(SYSTEM, "Who's playing", MD_PEOPLE),
    SWAP(ABOUT, "Version", MD_VERSION),
    DROP(ABOUT, "BIOS"), /* on System, first: MD_BIOS_ROW */
    SWAP(ABOUT, "Created by", MD_CREDITS),
    DROP(ABOUT, "Check for updates"),
    DROP(ABOUT, "Check when " SwanStationPS5_TITLE " starts"),
};

#if defined(STATION_VR)
static const char *const MD_SEGAVR_SHIFT[] = {"%+d px"}; /* the slider's label: pixels */
static const Row MD_SEGAVR[] = {
    {"Sega VR", "Eye alignment", "Nuclear Rush only, in the headset: moves the two eyes' pictures apart (+) or together (-), a pixel at a time. When the background looks doubled, move it until it lines up. Set it from the game menu while Nuclear Rush is running.",
     K_SLIDER, APPLY_NOW, SP_NONE, false, INT_FIELD(stereo_shift), MD_SEGAVR_SHIFT, 49, -24, NULL},
};
#endif

static const StationAdd STATION_ADDS[] = {
#if defined(STATION_VR)
    ADD(VR_ROWS, false, MD_SEGAVR),
#endif
    ADD(SYSTEM, true, MD_BIOS_ROW),
    ADD(ABOUT, true, STATION_CREDITS_FIRST),
    ADD(DISPLAY, true, STATION_PICTURE),
    ADD(CONTROLS, false, STATION_GAME_MENU),
#if defined(STATION_CASE_CHOICE)
    ADD(LIBRARY, false, MD_CASES),
#endif
};
