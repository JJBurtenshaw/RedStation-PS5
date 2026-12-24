/*
 * YmirStation - Settings' Saturn rows, included by settings_screen.c (SwanStationPS5_CORE_YMIR).
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * A system's rows: STATION_SWAPS (SwanStationPS5's rows taken out, and the ones put in their places) and STATION_ADDS
 * (rows added at the start or the end of a tab), which station_rows (settings_screen.c) applies to each tab.
 */
/* ---------------------------------------------------------------- YmirStation: the Saturn's rows
 *
 * SwanStation's own options (and the rows only it reads: its renderer, PGXP, the PS1's controllers and memory cards)
 * do nothing for Ymir: they are left out, and the Saturn's settings, which cores/ymir/ymir_libretro.cpp reads as
 * ymir_* options (src/core/host.c), take their places. */
static const char *const SATURN_REGIONS[] = {"Auto (the disc's)", "North America", "Japan", "Europe (50 Hz)", "Asia"};
static const char *const SATURN_CD_SPEEDS[] = {"Real (2x)", "4x", "8x", "16x"};
static const char *const SATURN_CARTS[] = {"Automatic", "None", "1 MB RAM", "4 MB RAM"};
static const char *const SATURN_INTERP[] = {"Linear (the Saturn's)", "Nearest (harsher)"};
static const char *const SATURN_BUPS[] = {"Per game", "Shared (like a Saturn)"};

static const Row SATURN_EMULATION[] = {
    {"Emulation", "Region", "The Saturn the game runs on. Auto: the disc's own region (North America first when it lists several). Force one if a game misbehaves or to see another version's text; Europe runs at 50 Hz.",
     K_CHOICE, APPLY_NEXT_GAME, SP_NONE, false, INT_FIELD(saturn_region), SATURN_REGIONS, 5, 0, NULL},
    {NULL, "CD read speed", "How fast the Saturn's CD drive reads data: the real speed is 2x. Faster shortens loading; music and movies still play at their own speed. Rarely, a game glitches.",
     K_CHOICE, APPLY_NOW, SP_NONE, false, INT_FIELD(saturn_cd_speed), SATURN_CD_SPEEDS, 4, 0, NULL},
    {NULL, "Cartridge", "What is in the Saturn's cartridge slot. Automatic: what a game needs, from Ymir's game database: a RAM cartridge (1 or 4 MB: X-Men vs. Street Fighter, The King of Fighters '96...; the 6 MB development cartridge for the Heart of Darkness prototype), the backup memory cartridge, or the ROM cartridge of The King of Fighters '95 or Ultraman (put its 2 MB dump, mpr-18811-mx.ic1 or mpr-19367-mx.ic1, in the BIOS folder). Or always none, or always one RAM size.",
     K_CHOICE, APPLY_NEXT_GAME, SP_NONE, false, INT_FIELD(saturn_cart), SATURN_CARTS, 4, 0, NULL},
    {NULL, "Backup memory", "Per game: each game saves in its own Saturn memory, so none can fill it for the others; a game's memory starts empty (move its old saves over from the shared one in the Saves screen). Shared: one memory for every game, as on a real Saturn; set it for games that read another game's saves (Shining Force III's scenarios), with {L2} / {R2} at the top. The Saves screen shows both.",
     K_CHOICE, APPLY_NEXT_GAME, SP_NONE, false, BOOL_FIELD(saturn_bup_shared), SATURN_BUPS, 2, 0, NULL},
    {NULL, "SH-2 cache emulation", "Emulates the caches of the Saturn's two SH-2 processors. Slower: only for the few games that need it (they crash or show wrong graphics without it).",
     K_TOGGLE, APPLY_NEXT_GAME, SP_NONE, false, BOOL_FIELD(saturn_sh2_cache), OFF_ON, 2, 0, NULL},
};

static const char *const SATURN_DEINTERLACE[] = {"Automatic", "Off", "On"};

static const Row SATURN_VIDEO[] = {
    {"Saturn video", "Deinterlace", "Games in the Saturn's high-resolution interlaced modes (Virtua Fighter 2, menus, some sports games) shown whole in every frame, without flicker or combing; it uses more of the CPU. Automatic: on while a game shows such a picture, off otherwise. Off: the two fields woven, as a TV shows them. On: always ready.",
     K_CHOICE, APPLY_NOW, SP_NONE, false, INT_FIELD(saturn_deinterlace), SATURN_DEINTERLACE, 3, 0, NULL},
    {NULL, "Transparent meshes", "The Saturn drew see-through effects (shadows, flames, water) as a checkerboard that the TV's blur blended. On: real transparency instead.",
     K_TOGGLE, APPLY_NOW, SP_NONE, false, BOOL_FIELD(saturn_meshes), OFF_ON, 2, 0, NULL},
};

static const Row SATURN_SOUND[] = {
    {"Saturn", "Sound interpolation", "How the Saturn's sound chip smooths its samples. Linear is what the real one does; Nearest is rawer and harsher.",
     K_CHOICE, APPLY_NOW, SP_NONE, false, INT_FIELD(saturn_audio_interp), SATURN_INTERP, 2, 0, NULL},
};

/* Automatic first: what the disc says it works with (controls_saturn_pad) */
static const char *const SATURN_PADS1[] = {"Automatic", "Control Pad", "3D Control Pad (analog)", "Virtua Gun",
                                           "Arcade Racer (wheel)"};
static const char *const SATURN_PADS2[] = {"Automatic", "Control Pad", "3D Control Pad (analog)", "Arcade Racer (wheel)", "None",
                                           "Virtua Gun"};

/* The adaptive triggers: Off, or On (trigger_effects' Automatic: with the Virtua Gun, R2 clicks like a trigger) */
static const char *const SATURN_TRIGGER_FEELS[] = {"Off", "On"};
static const Row SATURN_TRIGGERS[] = {
    {NULL, "Adaptive triggers", "The DualSense's adaptive triggers. On: with the Virtua Gun, {R2} resists, then gives way, like a gun's trigger. Off: the triggers always move freely.",
     K_TOGGLE, APPLY_NOW, SP_NONE, false, INT_FIELD(trigger_effects), SATURN_TRIGGER_FEELS, 2, 0, NULL},
};

static const Row SATURN_STICK_ROW[] = {
    {NULL, "Player 1 controller", "The Saturn controller in port 1. Automatic: what the game's disc says it works with: the Virtua Gun for light-gun games, the 3D Control Pad for games that take it, the Control Pad for the others. Control Pad: every game. 3D Control Pad: the left stick and the analog {L2} / {R2} (NiGHTS, Panzer Dragoon Saga, racing games). Virtua Gun: point the controller at the screen to aim (motion sensor), {R2} fires, {L2} reloads, {L3} re-centres, {Options} is Start (Virtua Cop, House of the Dead). Arcade Racer: the left stick steers (Sega Rally, Daytona USA). Set it for one game with {L2} / {R2} at the top.",
     K_CHOICE, APPLY_NOW, SP_NONE, false, INT_FIELD(saturn_pad1), SATURN_PADS1, 5, 0, NULL},
    {NULL, "Player 2 controller", "The Saturn controller in port 2: the Control Pad, the 3D Control Pad (the left stick and the analog {L2} / {R2}), the Arcade Racer (the left stick steers) or a second Virtua Gun, aimed with player 2's controller as player 1's is (two-player gun games: Virtua Cop, House of the Dead). Automatic: plugged in only while a second controller is connected to the PS5 (a game such as Virtual On waits for player 2's Start when one is), the Virtua Gun for light-gun games, the 3D Control Pad for games whose disc says they take it, the Control Pad for the others. None: nothing in port 2.",
     K_CHOICE, APPLY_NOW, SP_NONE, false, INT_FIELD(saturn_pad2), SATURN_PADS2, 6, 0, NULL},
    STATION_CROSSHAIR_ROWS, /* the Virtua Gun's */
    {NULL, "Left stick as D-pad", "With the Control Pad (and the Virtua Gun's Start screens), the left stick moves the D-pad too. The 3D Control Pad and the Arcade Racer read the stick themselves.",
     K_TOGGLE, APPLY_NOW, SP_NONE, false, INT_FIELD(stick_dpad), STATION_STICK, 2, 0, STATION_STICK_ORDER},
};

static const Row SATURN_START_BIOS[] = {
    {"YmirStation", "Start BIOS", "Starts the Saturn's BIOS with no disc: its CD player, and its memory manager for the saves in the Saturn's backup memory. Its language and clock are kept for the games.",
     K_ACTION, APPLY_NOW, SP_BIOS_START, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const Row SATURN_VERSION[] = {
    {"YmirStation", "Version", "YmirStation-PS5 by JJBurtenshaw: Sega Saturn emulation for jailbroken PS5, with Ymir, the Saturn emulator by StrikerX3.",
     K_INFO, APPLY_NOW, SP_VERSION, true, NO_FIELD, NULL, 0, 0, NULL},
};

/* System's first rows: the BIOS each region starts from, above Start BIOS */
static const Row SATURN_BIOS[] = {
    {"BIOS", "Saturn BIOS (Japan)", "The BIOS Japanese games start from. YmirStation never includes one: put a dump of your own Saturn's (512 KB, any name) in the BIOS folder. Each is known by its checksum: Automatic takes the newest Japanese Saturn BIOS there is (v1.01, v1.003, v1.00), then an overseas one, then a V-Saturn or Hi-Saturn one, then any other 512 KB file. With more than one, Left / Right chooses; it takes effect when the next game starts.",
     K_INFO, APPLY_NOW, SP_FIRMWARE, true, NO_FIELD, NULL, 0, 0, NULL},
    {NULL, "Saturn BIOS (other regions)", "The BIOS games from North America, Europe and Asia start from: Automatic takes the newest overseas Saturn BIOS there is (v1.01a, v1.00a), then a Japanese one. With more than one, Left / Right chooses; it takes effect when the next game starts.",
     K_INFO, APPLY_NOW, SP_FIRMWARE, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const Row SATURN_SAVES[] = {
    {NULL, "Saves", "The Saturn's backup memories (each game's own, and the shared one): see the saves; export them as .bup files, copy or move them to another memory, or delete them, one or several at a time ({Cross} ticks them); import .bup files. Also on the shelf with {Touchpad}.",
     K_ACTION, APPLY_NOW, SP_MEMCARDS, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const Row SATURN_PEOPLE[] = {
    {"People", "Who's playing", "Profiles: each person keeps their own Saturn backup memory, save states, settings, play time and favourites. Games and covers are shared.",
     K_ACTION, APPLY_NOW, SP_WHO, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const StationSwap STATION_SWAPS[] = {
    DROP(DISPLAY, "Load HD textures"), /* PS1 texture packs */
    DROP(DISPLAY, "Black frame insertion"), /* no black frame insertion until a fixed 120 Hz is known to work */
    DROP(DISPLAY, "BFI intensity"),
    /* Graphics: SwanStation's renderer; the Saturn's video options instead (Upscale (CPU) stays: Ymir's frames are) */
    SWAP(GRAPHICS, "Renderer", SATURN_VIDEO),
    DROP(GRAPHICS, "Internal resolution"),
    DROP(GRAPHICS, "Precise geometry (PGXP)"),
    DROP(GRAPHICS, "True colour"),
    DROP(GRAPHICS, "Supersampling"),
    /* Controls: the Saturn's control pad has no analog mode, rumble, multitap, NeGcon, mouse or light gun here */
    DROP(CONTROLS, "Controller"),
    SWAP(CONTROLS, "Left stick as D-pad", SATURN_STICK_ROW),
    DROP(CONTROLS, "Vibration"),
    SWAP(CONTROLS, "Light bar", STATION_LIGHTBAR), /* no "Analog mode": the DualShock's */
    DROP(CONTROLS, "Players"),
    DROP(CONTROLS, "Rumble feel"),
    SWAP(CONTROLS, "Trigger effects", SATURN_TRIGGERS), /* On / Off: the Saturn's only effect is the gun's */
    DROP(CONTROLS, "Swap {R2} / {L2} with {Cross} / {Square}"),
    DROP(CONTROLS, "NeGcon in compatible games"),
    DROP(CONTROLS, "Touchpad as a mouse"),
    DROP(CONTROLS, "Light gun"),
    SWAP(LIBRARY, "Memory cards", SATURN_SAVES), /* the Saturn's backup memory */
    SWAP(SYSTEM, "Start BIOS", SATURN_START_BIOS),
    SWAP(SYSTEM, "Region", SATURN_EMULATION),
    DROP(SYSTEM, "Fast CD loading"),
    DROP(SYSTEM, "PS1 startup intro"),
    DROP(SYSTEM, "Known game fixes"),
    /* not yet: they save the game every frame, and Ymir's save states are much larger than SwanStation's */
    DROP(SYSTEM, "Rewind"),
    DROP(SYSTEM, "Run-ahead"),
    DROP(CONTROLS, "Touchpad shortcuts"),
    SWAP(ABOUT, "Version", SATURN_VERSION),
    DROP(ABOUT, "BIOS"),
    DROP(ABOUT, "Created by"),
    DROP(ABOUT, "Check for updates"), /* SwanStationPS5's releases: YmirStation doesn't update itself */
    DROP(ABOUT, "Check when " SwanStationPS5_TITLE " starts"),
    /* the USB disc drive: copying and playing discs read PS1 discs only */
    DROP(SYSTEM, "Ask when a disc is put in"),
    DROP(SYSTEM, "Install to external memory"),
    SWAP(SYSTEM, "Who's playing", SATURN_PEOPLE),
};

static const StationAdd STATION_ADDS[] = {
    ADD(SYSTEM, true, SATURN_BIOS),
    ADD(ABOUT, true, STATION_CREDITS_FIRST),
    ADD(DISPLAY, true, STATION_PICTURE),
    ADD(SOUND, false, SATURN_SOUND),
    ADD(CONTROLS, false, STATION_GAME_MENU),
};

