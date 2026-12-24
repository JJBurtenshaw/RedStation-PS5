/*
 * CycleStation - Settings' rows, included by settings_screen.c (STATION_SETTINGS_INC in the profile). Emulation has no
 * rows: bsnes always runs cycle-accurate (src/core/host.c, apply_snes_options).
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

static const Row SNES_PADS[] = {
    {NULL, "Left stick as D-pad", "The left stick moves the D-pad too.",
     K_TOGGLE, APPLY_NOW, SP_NONE, false, INT_FIELD(stick_dpad), STATION_STICK, 2, 0, STATION_STICK_ORDER},
};

static const Row SNES_PLAYERS[] = {
    {NULL, "Multitap", "The Super Multitap in port 2: up to 4 players, each with a PS5 controller, in the games made for it.",
     K_TOGGLE, APPLY_NEXT_GAME, SP_NONE, false, BOOL_FIELD(multitap), OFF_ON, 2, 0, NULL},
};

static const char *const SNES_EMU_THREAD[] = {"Automatic", "On", "Off"};

static const char *const SNES_ENTROPY[] = {"A little random", "Random", "Cleared"};
static const char *const SNES_ASPECTS[] = {"4:3 (TV)", "8:7 (square pixels)", "NTSC pixels", "PAL pixels"};

static const Row SNES_DISPLAY[] = {
    {"Super Nintendo", "Aspect ratio", "The picture's shape. 4:3: as on a TV of the time, as the games were made to be seen. 8:7: every pixel square (the picture narrower). NTSC or PAL pixels: the shape of a pixel on those TVs.",
     K_CHOICE, APPLY_NEXT_GAME, SP_NONE, false, INT_FIELD(snes_aspect), SNES_ASPECTS, 4, 0, NULL},
    {NULL, "Show overscan", "The lines at the top and the bottom of the picture that TVs hid (most games leave them black or unfinished).",
     K_TOGGLE, APPLY_NEXT_GAME, SP_NONE, false, BOOL_FIELD(snes_overscan), OFF_ON, 2, 0, NULL},
    {NULL, "Hi-res blending", "Games that draw in the 512-pixel hi-res modes, blended as a TV's picture blended them: the transparency effects of Kirby's Dream Land 3, Jurassic Park's... Off: every pixel sharp.",
     K_TOGGLE, APPLY_NEXT_GAME, SP_NONE, false, BOOL_FIELD(snes_blur), OFF_ON, 2, 0, NULL},
};

static const Row SNES_EMULATION[] = {
    {"Emulation", "Emulation thread", "bsnes on a CPU core of its own. Automatic: every game, each frame shown in the refresh it's made in (no frames late when the PS5 is busy, no added delay); a game measured too heavy for that (Super FX and SA-1: Yoshi's Island, Super Mario RPG, Star Fox...) runs a frame ahead, its picture one frame later (half a frame at 120 Hz), to keep full speed. On: always a frame ahead. Off: on the main thread.",
     K_CHOICE, APPLY_NEXT_GAME, SP_NONE, false, INT_FIELD(emu_thread), SNES_EMU_THREAD, 3, 0, NULL},
    {NULL, "Power-on state", "The console's memory and registers when it's switched on. On hardware they hold whatever the chips held: A little random is bsnes's default, close to it. Random: more of it, to catch games that read memory they never set. Cleared: all zero, as some emulators start.",
     K_CHOICE, APPLY_NEXT_GAME, SP_NONE, false, INT_FIELD(snes_entropy), SNES_ENTROPY, 3, 0, NULL},
    {NULL, "High-level coprocessors", "The DSP, Cx4 and ST chips some games carry, emulated by what they do instead of from their firmware, even when it's in the BIOS folder. Less accurate; for a game that misbehaves. Without the firmware the DSP1, DSP2, DSP4, ST010 and Cx4 games use it anyway.",
     K_TOGGLE, APPLY_NEXT_GAME, SP_NONE, false, BOOL_FIELD(snes_hle), OFF_ON, 2, 0, NULL},
};

static const char *const SNES_SCOPE[] = {"Automatic", "Super Scope", "Justifier", "Off"};
static const unsigned char SNES_SCOPE_ORDER[] = {0, 1, 3, 2}; /* (the setting's values: 2 Off, 3 Justifier) */

static const char *const SNES_TRIGGER_FEELS[] = {"Off", "On"};
static const Row SNES_TRIGGERS[] = {
    {NULL, "Adaptive triggers", "The DualSense's adaptive triggers. On: with a light gun (the Super Scope or the Justifier), {R2} resists, then gives way, like a gun's trigger. Off: the triggers always move freely.",
     K_TOGGLE, APPLY_NOW, SP_NONE, false, INT_FIELD(trigger_effects), SNES_TRIGGER_FEELS, 2, 0, NULL},
};

static const Row SNES_MOUSE[] = {
    {"Accessories", "Light gun", "A light gun in port 2, aimed by tilting the controller (its motion sensor; {L3} centres it), {R2} fires, {Options} Start or Pause; hold {L2} or {Square} to aim off the screen. The Super Scope also has {Cross} Cursor and {Circle} Turbo. Konami's Justifier is Lethal Enforcers' (choose the gun in its mode screen with the D-pad and Start: the menus are worked from the pad in port 1). Automatic: each to the games made for it (Super Scope 6, Battle Clash, Yoshi's Safari, Metal Combat...; Lethal Enforcers).",
     K_CHOICE, APPLY_NEXT_GAME, SP_NONE, false, INT_FIELD(snes_scope), SNES_SCOPE, 4, 0, SNES_SCOPE_ORDER},
    STATION_CROSSHAIR_ROWS,
    {NULL, "SNES Mouse", "The Super NES Mouse in port 1, moved with the touchpad (or the right stick); {Cross} or {R2} its left button, {Circle} or {L2} its right one. Mario Paint and Mario & Wario get it without this.",
     K_TOGGLE, APPLY_NEXT_GAME, SP_NONE, false, BOOL_FIELD(snes_mouse), OFF_ON, 2, 0, NULL},
};

/* the shelf's rows, for boxes and cartridges (settings_screen.c's speak of jewel cases and discs) */
static const Row SNES_BOXES[] = {
    {NULL, "Boxes", "The shelf shows each game in its 3D cardboard box. Off: the flat covers with a reflection on the floor.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(jewel_cases), OFF_ON, 2, 0, NULL},
};
static const Row SNES_LIGHTING[] = {
    {NULL, "Cover lighting", "The light on the box's printed cover: its shading as the box turns. Off: the picture as it is.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(case_lighting), OFF_ON, 2, 0, NULL},
};
static const Row SNES_CART_ANIMATION[] = {
    {NULL, "Cartridge animation", "When a game starts, its cartridge comes up out of the box and towards you.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(cart_animation), OFF_ON, 2, 0, NULL},
};

static const Row SNES_SAVES[] = {
    {NULL, "Saves", "Each game's battery-backed save RAM: see them, export them, delete them, or import a .sav file. Also on the shelf with {Touchpad}.",
     K_ACTION, APPLY_NOW, SP_MEMCARDS, true, NO_FIELD, NULL, 0, 0, NULL},
};

#if defined(STATION_CASE_CHOICE)
static const char *const SNES_CASE_STYLES[] = {"Jewel case", "DVD case", "By cover"};

static const Row SNES_CASES[] = {
    {NULL, "Case style", "The cases on the shelf: CD jewel cases (and tall ones, as Case size says), DVD cases (Amaray keep cases, as PS2, GameCube and Wii games came in, the CD on the hub inside), or by cover: a DVD-shaped cover gets a DVD case, a tall one a tall case, a square one a jewel case. A system of its own picks one in its profile (STATION_DVD_ONLY).",
     K_CHOICE, APPLY_NOW, SP_NONE, true, INT_FIELD(case_style), SNES_CASE_STYLES, 3, 0, NULL},
};
#endif

static const Row SNES_VERSION[] = {
    {SwanStationPS5_TITLE, "Version", SwanStationPS5_TITLE "-PS5 by JJBurtenshaw: cycle-accurate Super Nintendo / Super Famicom emulation for jailbroken PS5, with bsnes by Near and its contributors.",
     K_INFO, APPLY_NOW, SP_VERSION, true, NO_FIELD, NULL, 0, 0, NULL},
};

/* the coprocessors' firmware, each with its files and whether it's in the BIOS folder (app_describe_firmware: the
 * row's name up to its bracket is the chip) */
#define FIRMWARE_HELP(files, fallback) "Put a dump of your own in the BIOS folder, under any name: each part is known by its checksum (bsnes names them " files "). " fallback
#define FIRMWARE_HLE "Without it the game runs on bsnes's high-level version of the chip, which is less accurate."
#define FIRMWARE_NEEDED "The game needs it to run."
static const Row SNES_FIRMWARE[] = {
    {"Coprocessor firmware", "DSP1 (Pilotwings, Lock On...)", FIRMWARE_HELP("dsp1.program.rom and dsp1.data.rom, or one dsp1.rom", FIRMWARE_HLE),
     K_INFO, APPLY_NOW, SP_FIRMWARE, true, NO_FIELD, NULL, 0, 0, NULL},
    {NULL, "DSP1B (Super Mario Kart, Pilotwings...)", FIRMWARE_HELP("dsp1b.program.rom and dsp1b.data.rom, or one dsp1b.rom", FIRMWARE_HLE),
     K_INFO, APPLY_NOW, SP_FIRMWARE, true, NO_FIELD, NULL, 0, 0, NULL},
    {NULL, "DSP2 (Dungeon Master)", FIRMWARE_HELP("dsp2.program.rom and dsp2.data.rom, or one dsp2.rom", FIRMWARE_HLE),
     K_INFO, APPLY_NOW, SP_FIRMWARE, true, NO_FIELD, NULL, 0, 0, NULL},
    {NULL, "DSP3 (SD Gundam GX)", FIRMWARE_HELP("dsp3.program.rom and dsp3.data.rom, or one dsp3.rom", FIRMWARE_NEEDED),
     K_INFO, APPLY_NOW, SP_FIRMWARE, true, NO_FIELD, NULL, 0, 0, NULL},
    {NULL, "DSP4 (Top Gear 3000)", FIRMWARE_HELP("dsp4.program.rom and dsp4.data.rom, or one dsp4.rom", FIRMWARE_HLE),
     K_INFO, APPLY_NOW, SP_FIRMWARE, true, NO_FIELD, NULL, 0, 0, NULL},
    {NULL, "Cx4 (Mega Man X2, X3)", FIRMWARE_HELP("cx4.data.rom", FIRMWARE_HLE),
     K_INFO, APPLY_NOW, SP_FIRMWARE, true, NO_FIELD, NULL, 0, 0, NULL},
    {NULL, "ST010 (F1 ROC II)", FIRMWARE_HELP("st010.program.rom and st010.data.rom, or one st010.rom", FIRMWARE_HLE),
     K_INFO, APPLY_NOW, SP_FIRMWARE, true, NO_FIELD, NULL, 0, 0, NULL},
    {NULL, "ST011 (Hayazashi Nidan Morita Shougi)", FIRMWARE_HELP("st011.program.rom and st011.data.rom, or one st011.rom", FIRMWARE_NEEDED),
     K_INFO, APPLY_NOW, SP_FIRMWARE, true, NO_FIELD, NULL, 0, 0, NULL},
    {NULL, "ST018 (Hayazashi Nidan Morita Shougi 2)", FIRMWARE_HELP("st018.program.rom and st018.data.rom, or one st018.rom", FIRMWARE_NEEDED),
     K_INFO, APPLY_NOW, SP_FIRMWARE, true, NO_FIELD, NULL, 0, 0, NULL},
};
#define STATION_PAGE SNES_FIRMWARE /* System > Coprocessor firmware opens it (SP_PAGE) */

static const Row SNES_FIRMWARE_ROW[] = {
    {"BIOS", "Coprocessor firmware", "The Super Nintendo has no BIOS, but a few games carry a coprocessor with firmware of its own. {Cross}: each one, its file names and whether it's in the BIOS folder.",
     K_ACTION, APPLY_NOW, SP_PAGE, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const Row SNES_PEOPLE[] = {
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
    SWAP(CONTROLS, "Left stick as D-pad", SNES_PADS),
    DROP(CONTROLS, "Vibration"),
    SWAP(CONTROLS, "Light bar", STATION_LIGHTBAR),
    SWAP(CONTROLS, "Players", SNES_PLAYERS),
    DROP(CONTROLS, "Rumble feel"),
    SWAP(CONTROLS, "Trigger effects", SNES_TRIGGERS), /* On / Off: the light guns' click is the only effect */
    DROP(CONTROLS, "Swap {R2} / {L2} with {Cross} / {Square}"),
    DROP(CONTROLS, "NeGcon in compatible games"),
    SWAP(CONTROLS, "Touchpad as a mouse", SNES_MOUSE),
    DROP(CONTROLS, "Light gun"),
    DROP(CONTROLS, "Stick response"),
    DROP(CONTROLS, "Touchpad shortcuts"),
    SWAP(LIBRARY, "Memory cards", SNES_SAVES),
    SWAP(LIBRARY, "Jewel cases", SNES_BOXES),
    SWAP(LIBRARY, "Cover lighting", SNES_LIGHTING),
    SWAP(LIBRARY, "Disc animation", SNES_CART_ANIMATION),
#if defined(STATION_JEWEL_ONLY) || defined(STATION_DVD_ONLY)
    DROP(LIBRARY, "Case size"), /* every game in one kind of case: no tall ones */
#endif
    DROP(SYSTEM, "Start BIOS"),
    SWAP(SYSTEM, "Region", SNES_EMULATION),
    DROP(SYSTEM, "Fast CD loading"),
    DROP(SYSTEM, "PS1 startup intro"),
    DROP(SYSTEM, "Known game fixes"),
    DROP(SYSTEM, "Rewind"),
    DROP(SYSTEM, "Run-ahead"),
    DROP(SYSTEM, "Ask when a disc is put in"),
    DROP(SYSTEM, "Install to external memory"),
    DROP(SYSTEM, "Load whole disc into memory"), /* cartridges only: no disc to read ahead */
    DROP(SYSTEM, "Keep disc copies on the console"),
    SWAP(SYSTEM, "Who's playing", SNES_PEOPLE),
    SWAP(ABOUT, "Version", SNES_VERSION),
    DROP(ABOUT, "BIOS"), /* on System, first: SNES_FIRMWARE_ROW */
    DROP(ABOUT, "Created by"),
    DROP(ABOUT, "Check for updates"),
    DROP(ABOUT, "Check when " SwanStationPS5_TITLE " starts"),
};

static const StationAdd STATION_ADDS[] = {
    ADD(SYSTEM, true, SNES_FIRMWARE_ROW),
    ADD(ABOUT, true, STATION_CREDITS_FIRST),
    ADD(DISPLAY, true, STATION_PICTURE),
    ADD(DISPLAY, false, SNES_DISPLAY),
    ADD(CONTROLS, false, STATION_GAME_MENU),
#if defined(STATION_CASE_CHOICE)
    ADD(LIBRARY, false, SNES_CASES),
#endif
};
