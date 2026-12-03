/*
 * RedStation - Settings' rows, included by settings_screen.c (STATION_SETTINGS_INC in the profile). Emulation has no
 * rows: Beetle VB always runs its accurate CPU (src/core/host.c, apply_vb_options). The 3D view and the colour are the
 * app's own (src/core/stereo.c): they change what's shown, never the emulator, so they apply at once.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * A system's rows: STATION_SWAPS (SwanStationPS5's rows taken out, and the ones put in their places) and STATION_ADDS
 * (rows added at the start or the end of a tab), which station_rows (settings_screen.c) applies to each tab. A row:
 *   {section (a heading above it, or NULL), name, help, kind (K_TOGGLE, K_CHOICE, K_SLIDER, K_INFO, K_ACTION),
 *    when it applies (APPLY_NOW, APPLY_NEXT_GAME), special (SP_NONE, or a screen it opens), per-game (false) or
 *    global (true), the Settings field (BOOL_FIELD(x), INT_FIELD(x): src/SwanStationPS5.h, read and written by
 *    src/config.c), the choices' names and their count, a slider's base, and an order for the choices (or NULL)}
 */

static const char *const VB_RIGHT_DPADS[] = {"Right stick", "Face buttons"};
static const char *const VB_SHOULDERS[] = {"A R2, B L2 (L L1, R R1)", "A R1, B L1 (L L2, R R2)", "A R1, B R2 (L L1, R L2)"};

static const Row VB_PADS[] = {
    {NULL, "Left stick as D-pad", "The left stick moves the left D-pad too.",
     K_TOGGLE, APPLY_NOW, SP_NONE, false, INT_FIELD(stick_dpad), STATION_STICK, 2, 0, STATION_STICK_ORDER},
    {NULL, "Right D-pad", "The Virtual Boy's controller has a second D-pad, on the right. Right stick: {Cross} is B, {Circle} A, {L1} and {R1} the triggers on the controller's back. Face buttons: {Triangle} up, {Cross} down, {Square} left, {Circle} right, and A, B and the triggers on the shoulder buttons (A and B, below). The right stick works as the right D-pad either way.",
     K_CHOICE, APPLY_NOW, SP_NONE, false, INT_FIELD(vb_right_dpad), VB_RIGHT_DPADS, 2, 0, NULL},
    {NULL, "A and B", "With the face buttons as the right D-pad: where A and B go, and the Virtual Boy's L and R triggers with them.",
     K_CHOICE, APPLY_NOW, SP_NONE, false, INT_FIELD(vb_ab), VB_SHOULDERS, 3, 0, NULL},
};

static const char *const VB_VIEWS[] = {"2D", "Red/cyan glasses", "Red/blue glasses", "3D TV", "Cross-eyed"};
static const char *const VB_COLOURS[] = {"Red", "White", "Green", "Amber", "Blue"};

static const Row VB_DISPLAY[] = {
    {"Virtual Boy", "3D view", "The Virtual Boy shows each eye its own picture. 2D: the left eye's picture, flat, for any TV. Red/cyan or red/blue glasses: both eyes at once, in 3D (anaglyph). 3D TV: both side by side, for a 3D TV or monitor in its side-by-side mode. Cross-eyed: both side by side, the right eye's on the left, to see in 3D by crossing your eyes; not recommended, as it strains the eyes. In a PS VR2 headset each eye always gets its own: with Use PS VR2 on, this is locked and the TV shows 2D.",
     K_CHOICE, APPLY_NOW, SP_NONE, false, INT_FIELD(vb_view), VB_VIEWS, 5, 0, NULL},
    {NULL, "Colour", "The colour of the Virtual Boy's LEDs on the TV: red as they were, or another (the anaglyph views use the glasses' colours).",
     K_CHOICE, APPLY_NOW, SP_NONE, false, INT_FIELD(vb_colour), VB_COLOURS, 5, 0, NULL},
};

static const Row VB_SAVES[] = {
    {NULL, "Saves", "Each game's battery-backed save RAM: see them, export them, delete them, or import a .sav file. Also on the shelf with {Touchpad}.",
     K_ACTION, APPLY_NOW, SP_MEMCARDS, true, NO_FIELD, NULL, 0, 0, NULL},
};

/* the shelf's rows, for boxes and cartridges (settings_screen.c's speak of jewel cases and discs) */
static const Row VB_BOXES[] = {
    {NULL, "Boxes", "The shelf shows each game in its 3D cardboard box. Off: the flat covers with a reflection on the floor.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(jewel_cases), OFF_ON, 2, 0, NULL},
};
static const Row VB_LIGHTING[] = {
    {NULL, "Cover lighting", "The light on the box's printed cover: its shading as the box turns. Off: the picture as it is.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(case_lighting), OFF_ON, 2, 0, NULL},
};
static const Row VB_CART_ANIMATION[] = {
    {NULL, "Cartridge animation", "When a game starts, its cartridge comes up out of the box and towards you.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(cart_animation), OFF_ON, 2, 0, NULL},
};

static const Row VB_VERSION[] = {
    {SwanStationPS5_TITLE, "Version", SwanStationPS5_TITLE "-PS5 by JJBurtenshaw: accurate Virtual Boy emulation for jailbroken PS5, in 3D, with Beetle VB (Mednafen's emulator by Mednafen Team).",
     K_INFO, APPLY_NOW, SP_VERSION, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const Row VB_CREDITS[] = {
    /* About's credits: who made the app, the interface and the emulator (everyone else: Credits and licences) */
    {NULL, "Made by", SwanStationPS5_TITLE "-PS5, by JJBurtenshaw.", K_INFO, APPLY_NOW, SP_CREDIT, true, NO_FIELD,
     (const char *const[]){"JJBurtenshaw"}, 1, 0, NULL},
    {NULL, "Interface", "The interface, SwanStationPS5's, by AngelXex.", K_INFO, APPLY_NOW, SP_CREDIT, true, NO_FIELD,
     (const char *const[]){"AngelXex"}, 1, 0, NULL},
    {NULL, "Emulator", "Beetle VB: Mednafen's Virtual Boy emulator, by Mednafen Team, as a libretro core.", K_INFO, APPLY_NOW, SP_CREDIT, true, NO_FIELD,
     (const char *const[]){"Mednafen Team"}, 1, 0, NULL},
};

static const Row VB_PEOPLE[] = {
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
    /* Controls: the Virtual Boy's pad, two D-pads, no rumble; one player */
    DROP(CONTROLS, "Controller"),
    SWAP(CONTROLS, "Left stick as D-pad", VB_PADS),
    DROP(CONTROLS, "Vibration"),
    SWAP(CONTROLS, "Light bar", STATION_LIGHTBAR),
    DROP(CONTROLS, "Players"),
    DROP(CONTROLS, "Rumble feel"),
    DROP(CONTROLS, "Trigger effects"),
    DROP(CONTROLS, "Swap {R2} / {L2} with {Cross} / {Square}"),
    DROP(CONTROLS, "NeGcon in compatible games"),
    DROP(CONTROLS, "Touchpad as a mouse"),
    DROP(CONTROLS, "Light gun"),
    DROP(CONTROLS, "Stick response"),
    SWAP(CONTROLS, "Touchpad shortcuts", STATION_HOTKEYS),
    SWAP(LIBRARY, "Memory cards", VB_SAVES),
    SWAP(LIBRARY, "Jewel cases", VB_BOXES),
    SWAP(LIBRARY, "Cover lighting", VB_LIGHTING),
    SWAP(LIBRARY, "Disc animation", VB_CART_ANIMATION),
#if defined(STATION_JEWEL_ONLY) || defined(STATION_DVD_ONLY)
    DROP(LIBRARY, "Case size"), /* every game in one kind of case: no tall ones */
#endif
    DROP(SYSTEM, "Start BIOS"),
    DROP(SYSTEM, "Region"),
    DROP(SYSTEM, "Fast CD loading"),
    DROP(SYSTEM, "PS1 startup intro"),
    DROP(SYSTEM, "Known game fixes"),
    DROP(SYSTEM, "Rewind"),
    DROP(SYSTEM, "Run-ahead"),
    DROP(SYSTEM, "Ask when a disc is put in"),
    DROP(SYSTEM, "Install to external memory"),
    DROP(SYSTEM, "Load whole disc into memory"), /* cartridges only: no disc to read ahead */
    DROP(SYSTEM, "Keep disc copies on the console"),
    SWAP(SYSTEM, "Who's playing", VB_PEOPLE),
    SWAP(ABOUT, "Version", VB_VERSION),
    DROP(ABOUT, "BIOS"),
    SWAP(ABOUT, "Created by", VB_CREDITS),
    DROP(ABOUT, "Check for updates"),
    DROP(ABOUT, "Check when " SwanStationPS5_TITLE " starts"),
};

static const StationAdd STATION_ADDS[] = {
    ADD(ABOUT, true, STATION_CREDITS_FIRST),
    ADD(DISPLAY, true, STATION_PICTURE),
    ADD(DISPLAY, false, VB_DISPLAY),
    ADD(CONTROLS, false, STATION_GAME_MENU),
};
