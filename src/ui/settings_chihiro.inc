/*
 * ChihiroStation - Settings' rows (OdinStation's, the arcade shelf's: Supermodel-PS5's way), included by settings_screen.c
 * (STATION_SETTINGS_INC in the profile).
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

static const Row CHIHIRO_PADS[] = {
    {NULL, "Left stick as D-pad", "The left stick moves the D-pad too.",
     K_TOGGLE, APPLY_NOW, SP_NONE, false, INT_FIELD(stick_dpad), STATION_STICK, 2, 0, STATION_STICK_ORDER},
};

static const char *const CHIHIRO_GYRO[] = {"Automatic", "Off", "On"};

static const Row CHIHIRO_TRIGGERS[] = {
    {NULL, "Trigger effects", "The adaptive triggers. Automatic: {L2} and {R2} firm up like a brake and a gas pedal in the driving games, and click like a gun's trigger in the light gun games. Off: no effect. The others give {L2} and {R2} that feel in every game.",
     K_CHOICE, APPLY_NOW, SP_NONE, false, INT_FIELD(trigger_effects), TRIGGER_FEELS, 6, 0, NULL},
};

static const Row CHIHIRO_AIM[] = {
    {NULL, "Gyro aiming", "The light gun games (The House of the Dead III, Virtua Cop 3, Ghost Squad) aimed by tilting the controller (its motion sensor) instead of the left stick; {L3} centres the sight where you point. Automatic and On: the gun games only, as the game list says.",
     K_CHOICE, APPLY_NEXT_GAME, SP_NONE, false, INT_FIELD(lightgun), CHIHIRO_GYRO, 3, 0, NULL},
    STATION_CROSSHAIR_ROWS,
};

/* the launch: a disc's (SwanStationPS5's rows) and a cartridge's (the snap case and box tests), each on its own */
static const Row CHIHIRO_LAUNCH[] = {
    {NULL, "Disc animation", "When a game starts, its disc slides out of the case and spins.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(disc_animation), OFF_ON, 2, 0, NULL},
    {NULL, "Cartridge animation", "When a cartridge test game starts (a snap case or a box), its cartridge comes out towards you.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(cart_animation), OFF_ON, 2, 0, NULL},
};

static const char *const CHIHIRO_RES_NAMES[] = {"Auto (by screen)", "Native (640x480)", "2x (1280x960)", "3x (1920x1440)", "4x (2560x1920)"};

static const Row CHIHIRO_RES[] = {
    {NULL, "Internal resolution", "How sharply xbased draws the game's 3D: its own 640x480, or 2, 3 or 4 times that, for a sharper picture on a 4K screen. Auto picks by the screen: 4x on 4K, 3x on 1440p, 2x on 1080p. Higher takes more of the GPU: if a game slows down, step it down. Takes effect when the game starts; each game keeps its own.",
     K_CHOICE, APPLY_NEXT_GAME, SP_NONE, false, INT_FIELD(xbased_res), CHIHIRO_RES_NAMES, 5, 0, NULL},
};

static const Row CHIHIRO_COINS[] = {
    {NULL, "Free play", "Off: a game asks for coins as on a cabinet, and the {Touchpad} (or Insert coin in the game menu) puts one in before {Options} starts. On: every game plays without coins. Takes effect when a game starts.",
     K_TOGGLE, APPLY_NEXT_GAME, SP_NONE, true, BOOL_FIELD(free_play), OFF_ON, 2, 0, NULL},
};

static const char *const CHIHIRO_HELP_TIMES[] = {"Off", "3 seconds", "5 seconds", "10 seconds", "15 seconds"};

static const Row CHIHIRO_HELP[] = {
    {NULL, "Help when a game starts", "The buttons, shown at the bottom left as each game starts: the game menu's combination, the {Touchpad} for a coin, {Options} for Start, and with Enable Test Menu on in the game menu {Up} for Test and {Down} for Service. The sticks never press Test, Service or a coin. How long it stays, or Off.",
     K_CHOICE, APPLY_NOW, SP_NONE, true, INT_FIELD(game_help), CHIHIRO_HELP_TIMES, 5, 0, NULL},
};

static const Row CHIHIRO_COVERS_ALL[] = {
    {NULL, "Look for missing covers", "Goes through the whole library now, in the background, looking again for each game's title screen on the console and your NFS shares (Skraper's screenshottitle beside the sets, or its screenshot when there's none). Another picture (a flyer, a logo) can be picked by hand: on the shelf, Details, then {Square}.", K_ACTION,
     APPLY_NOW, SP_COVERS_ALL, true, NO_FIELD, NULL, 0, 0, NULL},
    {NULL, "Export pictures", "Puts every game's pictures kept on the console in one zip in " SwanStationPS5_DATA_ROOT ": the title screens and the shelf's pictures you picked (media/screenshottitle), gameplay pictures (media/screenshot), cabinets (media/support), named as the shelf finds them. Unzip it into the folder that holds your sets, on your NFS share or another console, and the shelf there shows them.", K_ACTION,
     APPLY_NOW, SP_EXPORT_ART, true, NO_FIELD, NULL, 0, 0, NULL},
};

#if defined(STATION_CASE_CHOICE)
static const char *const CHIHIRO_CASE_STYLES[] = {"Jewel case", "DVD case", "By cover"};

static const Row CHIHIRO_CASES[] = {
    {NULL, "Case style", "The cases on the shelf: CD jewel cases (and tall ones, as Case size says), DVD cases (Amaray keep cases, as PS2, GameCube and Wii games came in, the CD on the hub inside), or by cover: a DVD-shaped cover gets a DVD case, a tall one a tall case, a square one a jewel case. A system of its own picks one in its profile (STATION_DVD_ONLY).",
     K_CHOICE, APPLY_NOW, SP_NONE, true, INT_FIELD(case_style), CHIHIRO_CASE_STYLES, 3, 0, NULL},
};
#endif

static const Row CHIHIRO_VERSION[] = {
    {SwanStationPS5_TITLE, "Version", SwanStationPS5_TITLE "-PS5 by JJBurtenshaw: Sega Chihiro arcade games with xbased's Chihiro emulation, on the Station interface.",
     K_INFO, APPLY_NOW, SP_VERSION, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const Row CHIHIRO_PEOPLE[] = {
    {"People", "Who's playing", "Profiles: each person keeps their own saves, save states, settings, play time and favourites. Games and covers are shared.",
     K_ACTION, APPLY_NOW, SP_WHO, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const StationSwap STATION_SWAPS[] = {
    DROP(DISPLAY, "Load HD textures"),
    /* xbased draws through Vulkan, so the CPU prescalers never see its picture: Internal resolution is the sharpness
     * control. A value saved for them is left unused (the GPU path ignores it). */
    DROP(DISPLAY, "Upscale filter"),
    DROP(DISPLAY, "Black frame insertion"), /* no black frame insertion until a fixed 120 Hz is known to work */
    DROP(DISPLAY, "BFI intensity"),
    /* Graphics: SwanStation's renderer and its enhancements, and the CPU Upscale (see Upscale filter above) */
    DROP(GRAPHICS, "Renderer"),
    SWAP(GRAPHICS, "Internal resolution", CHIHIRO_RES),
    DROP(GRAPHICS, "Precise geometry (PGXP)"),
    DROP(GRAPHICS, "True colour"),
    DROP(GRAPHICS, "Supersampling"),
    DROP(GRAPHICS, "Upscale"),
    /* Controls: Vibration and Rumble feel stay (the racers' motor boards and wheels shake the controller) */
    DROP(CONTROLS, "Controller"),
    SWAP(CONTROLS, "Left stick as D-pad", CHIHIRO_PADS),
    SWAP(CONTROLS, "Light bar", STATION_LIGHTBAR),
    DROP(CONTROLS, "Players"), /* two players at most on a Chihiro cabinet */
    SWAP(CONTROLS, "Trigger effects", CHIHIRO_TRIGGERS),
    DROP(CONTROLS, "Swap {R2} / {L2} with {Cross} / {Square}"),
    DROP(CONTROLS, "NeGcon in compatible games"),
    DROP(CONTROLS, "Touchpad as a mouse"),
    SWAP(CONTROLS, "Light gun", CHIHIRO_AIM),
    DROP(CONTROLS, "Stick response"),
    DROP(CONTROLS, "Touchpad shortcuts"),
    DROP(LIBRARY, "Memory cards"), /* no Saves screen (STATION_NO_SAVES_SCREEN): xbased keeps its own */
    /* the arcade shelf (Supermodel-PS5's): title screens as posters, no discs or cases */
    DROP(LIBRARY, "Disc animation"),
    DROP(LIBRARY, "Disc in tray"),
    DROP(LIBRARY, "Jewel cases"),
    DROP(LIBRARY, "Case size"),
    DROP(LIBRARY, "Box backs"),
    DROP(LIBRARY, "Game logos"), /* (the title screens have the logo) */
    DROP(LIBRARY, "Spines"),
    DROP(LIBRARY, "Cover lighting"),
    DROP(LIBRARY, "Download missing covers"), /* nothing online has the Chihiro sets' pictures: the shares' own only */
    SWAP(LIBRARY, "Look for every missing cover", CHIHIRO_COVERS_ALL),
    DROP(SYSTEM, "Start BIOS"),
    DROP(SYSTEM, "Region"), /* a new system's emulation rows go in its place: SWAP(SYSTEM, "Region", ...) */
    DROP(SYSTEM, "Fast CD loading"),
    DROP(SYSTEM, "PS1 startup intro"),
    DROP(SYSTEM, "Known game fixes"),
    DROP(SYSTEM, "Rewind"),
    DROP(SYSTEM, "Run-ahead"),
    DROP(SYSTEM, "Ask when a disc is put in"),
    DROP(SYSTEM, "Install to external memory"),
    SWAP(SYSTEM, "Who's playing", CHIHIRO_PEOPLE),
    SWAP(ABOUT, "Version", CHIHIRO_VERSION),
    DROP(ABOUT, "BIOS"),
    DROP(ABOUT, "Created by"),
    DROP(ABOUT, "Check for updates"),
    DROP(ABOUT, "Check when " SwanStationPS5_TITLE " starts"),
};

static const StationAdd STATION_ADDS[] = {
    ADD(ABOUT, true, STATION_CREDITS_FIRST),
    ADD(DISPLAY, true, STATION_PICTURE),
    ADD(CONTROLS, false, STATION_GAME_MENU),
    ADD(CONTROLS, false, CHIHIRO_COINS),
    ADD(CONTROLS, false, CHIHIRO_HELP),
#if defined(STATION_CASE_CHOICE)
    ADD(LIBRARY, false, CHIHIRO_CASES),
#endif
};
