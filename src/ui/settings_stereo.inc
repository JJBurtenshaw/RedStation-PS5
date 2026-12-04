/*
 * StereoStation - Settings' rows, included by settings_screen.c (STATION_SETTINGS_INC in the profile): the 3D view of
 * the Master System's and the Famicom's 3D games, a pad, one or two players.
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

#include "../core/stereo_rgb.h" /* STEREO_RGB_MAX_SHIFT */

static const Row STEREO_PADS[] = {
    {NULL, "Left stick as D-pad", "The left stick moves the D-pad too.",
     K_TOGGLE, APPLY_NOW, SP_NONE, false, INT_FIELD(stick_dpad), STATION_STICK, 2, 0, STATION_STICK_ORDER},
};

static const char *const STEREO_GUNS[] = {"Automatic", "Light Phaser", "Off"};
static const Row STEREO_GUN[] = {
    {"Accessories", "Light gun", "Sega's Light Phaser in the Master System's port 1, aimed by tilting the controller (its motion sensor; {R3} centres it); {R2} fires; hold {L2} or {Square} to aim off the screen. Automatic: for the games made for it (Missile Defense 3-D, Marksman Shooting, Safari Hunt, Shooting Gallery, Gangster Town, Rambo III, Wanted, Rescue Mission, Space Gun). Its crosshair is drawn into the game's picture, so it shows in the headset too.",
     K_CHOICE, APPLY_NEXT_GAME, SP_NONE, false, INT_FIELD(md_gun), STEREO_GUNS, 3, 0, NULL},
    {NULL, "Crosshair", "With the Light Phaser: a mark where the controller aims. Off: aim by the game's own sights, as with the real gun.",
     K_CHOICE, APPLY_NOW, SP_NONE, false, INT_FIELD(crosshair), CROSSHAIR_STYLES, 6, 0, NULL},
    {NULL, "Crosshair colour", "The crosshair's colour.",
     K_CHOICE, APPLY_NOW, SP_NONE, false, INT_FIELD(crosshair_colour), CROSSHAIR_COLOURS, 6, 0, NULL},
};

static const char *const STEREO_SHIFT[] = {"%+d px"}; /* the slider's label: pixels */
static const char *const STEREO_VIEWS[] = {"2D", "Red/cyan glasses", "Red/blue glasses", "3D TV", "Cross-eyed"};

static const Row STEREO_DISPLAY[] = {
    {"3D", "3D view", "The 3D games show each eye its own picture: the Master System's made for the SegaScope 3-D Glasses, the Famicom's for the Famicom 3D System. 2D: the left eye's picture, for any TV. Red/cyan or red/blue glasses: both eyes at once, in 3D (anaglyph). 3D TV: both side by side, for a 3D TV or monitor in its side-by-side mode. Cross-eyed: both side by side, the right eye's on the left, to see in 3D by crossing your eyes; not recommended, as it strains the eyes. In a PS VR2 headset each eye always gets its own: with Use PS VR2 on, this is locked and the TV shows 2D.",
     K_CHOICE, APPLY_NOW, SP_NONE, false, INT_FIELD(vb_view), STEREO_VIEWS, 5, 0, NULL},
    {NULL, "Eye alignment", "Moves the two eyes' pictures apart (+) or together (-), a pixel at a time, in the headset and on the TV. When a game's background looks doubled, move it until the background lines up. Set it in the game: each game keeps its own.",
     K_SLIDER, APPLY_NOW, SP_NONE, false, INT_FIELD(stereo_shift), STEREO_SHIFT, 2 * STEREO_RGB_MAX_SHIFT + 1, -STEREO_RGB_MAX_SHIFT, NULL},
};

static const Row STEREO_FDS[] = {
    {NULL, "Fast disk loading", "Disk System games load, and change disk sides, ten times as fast: their loading screens go by in a moment.",
     K_TOGGLE, APPLY_NOW, SP_NONE, false, BOOL_FIELD(fds_fast_load), OFF_ON, 2, 0, NULL},
};

static const Row STEREO_LAUNCH[] = {
    {NULL, "Cartridge animation", "When a game starts, its cartridge comes out towards you.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(cart_animation), OFF_ON, 2, 0, NULL},
};

static const Row STEREO_SAVES[] = {
    {NULL, "Saves", "Each game's battery-backed save RAM: see them, export them, delete them, or import a .sav file. Also on the shelf with {Touchpad}.",
     K_ACTION, APPLY_NOW, SP_MEMCARDS, true, NO_FIELD, NULL, 0, 0, NULL},
};


static const Row STEREO_VERSION[] = {
    {SwanStationPS5_TITLE, "Version", SwanStationPS5_TITLE "-PS5 by JJBurtenshaw: the 3D games of the Master System and the Famicom in 3D, on the TV or in a PS VR2 headset, with Gearsystem (by Ignacio Sanchez) and Mesen (by Sour).",
     K_INFO, APPLY_NOW, SP_VERSION, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const Row STEREO_CREDITS[] = {
    /* About's credits: who made the app, the interface and the emulator (everyone else: Credits and licences) */
    {NULL, "Made by", SwanStationPS5_TITLE "-PS5, by JJBurtenshaw.", K_INFO, APPLY_NOW, SP_CREDIT, true, NO_FIELD,
     (const char *const[]){"JJBurtenshaw"}, 1, 0, NULL},
    {NULL, "Interface", "The interface, SwanStationPS5's, by AngelXex.", K_INFO, APPLY_NOW, SP_CREDIT, true, NO_FIELD,
     (const char *const[]){"AngelXex"}, 1, 0, NULL},
    {NULL, "Emulators", "Gearsystem, the Master System emulator, by Ignacio Sanchez, and Mesen, the NES emulator, by Sour; each as a libretro core.", K_INFO, APPLY_NOW, SP_CREDIT, true, NO_FIELD,
     (const char *const[]){"Ignacio Sanchez, Sour"}, 1, 0, NULL},
};

static const Row STEREO_PEOPLE[] = {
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
    SWAP(CONTROLS, "Left stick as D-pad", STEREO_PADS),
    DROP(CONTROLS, "Vibration"),
    SWAP(CONTROLS, "Light bar", STATION_LIGHTBAR),
    DROP(CONTROLS, "Players"),
    DROP(CONTROLS, "Rumble feel"),
    DROP(CONTROLS, "Trigger effects"),
    DROP(CONTROLS, "Swap {R2} / {L2} with {Cross} / {Square}"),
    DROP(CONTROLS, "NeGcon in compatible games"),
    DROP(CONTROLS, "Touchpad as a mouse"),
    SWAP(CONTROLS, "Light gun", STEREO_GUN),
    DROP(CONTROLS, "Stick response"),
    SWAP(CONTROLS, "Touchpad shortcuts", STATION_HOTKEYS),
    SWAP(LIBRARY, "Memory cards", STEREO_SAVES),
    SWAP(LIBRARY, "Disc animation", STEREO_LAUNCH), /* cartridges only */
    DROP(LIBRARY, "Case size"), /* snap cases, boxes and Disk System cases, each its own size */
    DROP(SYSTEM, "Start BIOS"),
    DROP(SYSTEM, "Region"), /* a new system's emulation rows go in its place: SWAP(SYSTEM, "Region", ...) */
    SWAP(SYSTEM, "Fast CD loading", STEREO_FDS),
    DROP(SYSTEM, "PS1 startup intro"),
    DROP(SYSTEM, "Known game fixes"),
    DROP(SYSTEM, "Rewind"),
    DROP(SYSTEM, "Run-ahead"),
    DROP(SYSTEM, "Ask when a disc is put in"),
    DROP(SYSTEM, "Install to external memory"),
    DROP(SYSTEM, "Load whole disc into memory"), /* cartridges only: no disc to read ahead */
    DROP(SYSTEM, "Keep disc copies on the console"),
    SWAP(SYSTEM, "Who's playing", STEREO_PEOPLE),
    SWAP(ABOUT, "Version", STEREO_VERSION),
    DROP(ABOUT, "BIOS"),
    SWAP(ABOUT, "Created by", STEREO_CREDITS),
    DROP(ABOUT, "Check for updates"),
    DROP(ABOUT, "Check when " SwanStationPS5_TITLE " starts"),
};

static const StationAdd STATION_ADDS[] = {
    ADD(ABOUT, true, STATION_CREDITS_FIRST),
    ADD(DISPLAY, true, STATION_PICTURE),
    ADD(DISPLAY, false, STEREO_DISPLAY),
    ADD(CONTROLS, false, STATION_GAME_MENU),
};
