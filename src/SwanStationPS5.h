/*
 * SwanStationPS5 - PlayStation X Super 5
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Shared types for the frontend. Everything here is plain C11 so the same
 * sources build for the PS5 (no full libc++) and for the desktop test build.
 */
#ifndef SwanStationPS5_H
#define SwanStationPS5_H

#include <stdbool.h>
#include "core/bios_choices.h"
#include "core/swanstation_options.h"
#include <stddef.h>
#include <stdint.h>

/* Station: SwanStationPS5's interface with one emulator per app, chosen when building (make SYSTEM=..., which defines
 * STATION_SYSTEM_* for a system other than the Saturn). Each app's profile, src/profiles/<system>.h, gives its name,
 * title ID, data folder and version, so the apps install and keep their files side by side:
 *   STATION_SATURN  YmirStation: Ymir, the Sega Saturn emulator (the default; profiles/saturn.h)
 *   STATION_PCE     TurboStation: Geargrafx, the PC Engine / TurboGrafx-16, its CD-ROM and the SuperGrafx (profiles/pce.h)
 *   STATION_STUB    StubStation: a built-in test core, the starting point of a new system (profiles/stub.h,
 *                   docs/STATION.md)
 * SwanStationPS5_STATION is set for every one of them: what they share and SwanStationPS5's PlayStation app doesn't. */
/* RC=N (make RC=2): a release candidate, its version "X.Y.Z-rc2". The updater counts a release as newer than its own
 * candidates (src/update.c), so a console running one is offered the release once it's published. */
#define STATION_STR_(x) #x
#define STATION_STR(x) STATION_STR_(x)
#if defined(STATION_RC)
#define STATION_RC_SUFFIX "-rc" STATION_STR(STATION_RC)
#elif defined(STATION_BETA) /* BETA=N (make BETA=1): a beta, "X.Y.Z-beta1", counted as the updater counts a candidate */
#define STATION_RC_SUFFIX "-beta" STATION_STR(STATION_BETA)
#elif defined(STATION_DEV) /* DEV=N (make DEV=24): a development build, "X.Y.Z-dev24", counted as the updater counts a candidate */
#define STATION_RC_SUFFIX "-dev" STATION_STR(STATION_DEV)
#else
#define STATION_RC_SUFFIX ""
#endif
#if defined(STATION_SYSTEM_PCE)
#include "profiles/pce.h"
#elif defined(STATION_SYSTEM_STUB)
#include "profiles/stub.h"
#elif defined(STATION_SYSTEM_SUPERMODEL)
#include "profiles/supermodel.h"
#elif defined(STATION_SYSTEM_MD)
#include "profiles/md.h"
#elif defined(STATION_SYSTEM_SNES)
#include "profiles/snes.h"
#elif defined(STATION_SYSTEM_VB)
#include "profiles/vb.h"
#elif defined(STATION_SYSTEM_STEREO)
#include "profiles/stereo.h"
#elif defined(STATION_SYSTEM_NAOMI)
#include "profiles/naomi.h"
#elif defined(STATION_SYSTEM_ODIN)
#include "profiles/odin.h"
#elif defined(STATION_SYSTEM_CHIHIRO)
#include "profiles/chihiro.h"
/* NEW-STATION: tools/new-station.py adds a new system's profile here */
#else
#include "profiles/saturn.h"
#endif
#define SwanStationPS5_STATION 1 /* a Station app, whichever its system */
#ifndef STATION_SAVE_SUFFIX
#define STATION_SAVE_SUFFIX "_1.mcd" /* SwanStationPS5's memory card */
#endif
/* Updates come from the app's own GitHub releases (src/update.h: UPDATE_REPO); a profile can define
 * SwanStationPS5_NO_UPDATES to have none */
/* the shelf's tag for a game without a serial: none for a system whose games have none (TurboStation) */
#if defined(STATION_NAME_REGIONS)
#define STATION_NO_SERIAL_TAG ""
#else
#define STATION_NO_SERIAL_TAG tr("No serial")
#endif
#define SwanStationPS5_PATH_MAX 512
#define GAME_FOLDERS_MAX 8 /* Settings > System > Games folders: how many of them */

/* Pad bits use RetroPad numbering so the host can hand the mask to the core
 * unchanged. PlayStation names: Cross = B, Circle = A, Square = Y, Triangle = X. */
enum
{
    BTN_CROSS = 0,
    BTN_SQUARE = 1,
    BTN_SELECT = 2,
    BTN_START = 3,
    BTN_UP = 4,
    BTN_DOWN = 5,
    BTN_LEFT = 6,
    BTN_RIGHT = 7,
    BTN_CIRCLE = 8,
    BTN_TRIANGLE = 9,
    BTN_L1 = 10,
    BTN_R1 = 11,
    BTN_L2 = 12,
    BTN_R2 = 13,
    BTN_L3 = 14,
    BTN_R3 = 15,
    BTN_MENU = 16, /* touchpad click: opens the SwanStationPS5 in-game menu */
};
#define BIT(b) (1u << (b))
#define SwanStationPS5_MAX_PADS 4 /* 3 and 4 play through a multitap */

typedef struct
{
    bool connected;
    uint32_t buttons;
    int16_t lx, ly, rx, ry;
    uint8_t l2, r2;    /* how far the triggers are pressed, 0..255 */
    bool motion;       /* quat holds the controller's orientation */
    float quat[4];     /* x, y, z, w */
    /* the light gun (filled in by SwanStationPS5): -32767..32767 across the picture */
    int16_t gun_x, gun_y;
    bool gun_offscreen;
    /* the touchpad (one finger) and, for mouse games, the pointer's move this frame */
    bool touching;
    uint16_t touch_x, touch_y; /* 0..1919, 0..1079 */
    int16_t mouse_dx, mouse_dy;
} PadState;

enum UpscaleFilter
{
    UPSCALE_SHARP = 0, /* nearest-neighbour prescale: crisp pixels */
    UPSCALE_SMOOTH_PIXELS, /* Scale2x/Scale3x edge smoothing */
    UPSCALE_XBR,           /* xBR: edge-directed, smoothest (2x passes) */
    UPSCALE_FILTER_COUNT
};

enum RegionMode
{
    REGION_AUTO = 0,
    REGION_NTSC_J, /* the core's order: Auto, NTSC-J, NTSC-U, PAL */
    REGION_NTSC,
    REGION_PAL,
    REGION_COUNT
};

typedef struct
{
    bool integer_scale; /* whole-number scale factors only */
    bool smooth;      /* bilinear for the final scale to the screen */
    int renderer;     /* SwanStation: 0 Vulkan (the GPU), 1 Software (the CPU) */
    int internal_res; /* the core's scale, 1..16 (1 native) */
    int upscale;      /* 1..4: prescale before the final scale */
    int upscale_filter; /* enum UpscaleFilter */
    bool show_fps;
    int region;       /* enum RegionMode */
    bool dithering;
    int cd_speed;     /* CD read speed-up, 1..10 (1 off): shorter loads, rare glitches */
    bool analog;      /* DualShock instead of digital pad */
    int state_slot;   /* 0..9 */
    int last_game;    /* library cursor */
    int cover_style;  /* enum CoverStyle */
    bool cover_download; /* fetch missing covers over the network */
    bool test_notice;    /* StubStation: "This is not an emulator" when the app starts (Settings > About) */
    bool local_art;
    bool art_logos;
    bool art_backs;      /* the selected case turns round to the game's box back (another frontend's), R3 held */
    bool art_spines;     /* the cases' spines are the games' own (another frontend's box side pictures) */      /* the game's logo (another frontend's wheel or marquee picture) over the shelf, for its name */      /* use another frontend's art beside the games (covers_local_art): Skraper's media/... */
    int ui_sound;     /* SFX_STYLE_* in ui/sfx.h; SFX_STYLE_OFF mutes */
    int ui_volume;    /* 0..3 = 25/50/75/100 % */
    int sound_latency; /* games' sound: 0 Automatic (1 frame queued, up to 3 for a game whose sound runs dry; a 512-sample
                        * buffer), 1 Normal (3 frames, 1024), 2 Low (1 frame always, 512) */
    int stick_dpad;   /* enum StickDpad */
    int menu_combo;   /* how the game menu opens: 0 touchpad + L1 + R1 held, 1 L3 + R3 held, 2 Options + touchpad held */
    int menu_hold;    /* how long that combination is held: 0 immediate, 1 0.5 s, 2 1 s */
    bool hide_unlicensed; /* the shelf leaves out games tagged (Unl) */
    bool setup_next_start; /* the setup before the shelf at the next start (then off) */
    bool menu_reminder; /* the "Hold L3 + R3 to open the game menu" notice when a game starts */
    int xbased_res;   /* ChihiroStation: xbased's render scale, per game: 0 Auto (by screen), 1 640x480, 2 2x, 3 3x, 4 4x */
    int flycast_res;  /* NaomiStation: Flycast's internal resolution, per game: 0 Automatic (2x for a 2D game, else 1440x1080), 1 640x480, 2 1280x960, 3 1440x1080, 4 1920x1440 */
    int game_help;    /* the buttons' help as a game starts: 0 off, 1..4 = 3, 5, 10, 15 s (OdinStation, as Supermodel-PS5's) */
    int notice_time;  /* how long notices stay up: 0 short (half), 1 normal, 2 long (1.5x), 3 longer (double) */
    int language;     /* enum Lang in i18n.h */
    int vibration;        /* controller vibration: 0 off, 1..4 = 25/50/75/100 % */
    /* Button mapping: for each controller button (BTN_CROSS..BTN_R3), the PS1
     * button it presses (BTN_*), or -1 for nothing. */
    int8_t button_map[16];
    int sort_mode;        /* shelf order, enum SortMode in ui/coverflow.h */
    int shelf_category;   /* shelf filter, enum ShelfCategory in ui/coverflow.h */
    int background;       /* 0 dark, 1 the selected cover's colour */
    bool widescreen;      /* turn on the game's widescreen code, show 16:9 */
    bool multitap;        /* 4 players through a multitap in port 1 */
    bool rewind;          /* keep the last seconds for rewinding */
    bool quick_resume;    /* save on quitting, offer Continue on the shelf */
    int crt;              /* scanlines: 0 off, 1 light, 2 strong */
    int border;           /* around the picture: 0 black, 1 glow, 2 TV frame */
    bool remote;          /* settings page for phones on the local network */
    bool update_check;    /* look for new SwanStationPS5 releases at start */
    bool pgxp;            /* precise geometry, no wobbling polygons */
    int shader;           /* 0 off, 1 LCD3x, 2 CRT Royale Fast, 3 and 4 retired, 5 to 8 NTSC, 9 to 12 CRT Lottes, CRT Pi, 11 retired, zfast LCD, 13 to 16 CRT Royale, Newpixie, Hyllian NTSC, Mattias */
    bool hd_textures;     /* use a texture pack beside the game when there is one */
    int theme;            /* enum ThemeId in ui/theme.h */
    int crop_edges;       /* 0 off, 1: 8 lines top and bottom, 2: 16 (the black a CRT hid) */
    bool manual_crop;     /* the core's crop mode is ignored (drawn as None) and the picture's area is set by hand (mc_*) */
    int mc_w, mc_h;       /* manual crop: the picture's width and height as a percentage of its normal size (25..150) */
    int mc_x, mc_y;       /* manual crop: how far the picture is moved, in thousandths of the screen (-500..500) */
    bool ra_popups;       /* achievement unlock banners while playing */
    bool ra_popup_sound;  /* the notification sound when an achievement unlocks (with the banners on) */
    bool ra_tracker;      /* the progress card when a counted achievement moves */
    bool ra_challenges;   /* the badges of the achievements whose Trigger flag is up (challenge indicators) */
    bool ra_lb_tracker;   /* the live timer or value of a leaderboard attempt */
    int ra_popup_style;   /* 0 banner, 1 compact, 2 big trophy */
    int bios_start;       /* Start BIOS boots this region's BIOS: 0 NTSC-U (default), 1 NTSC-J, 2 PAL; not saved */
    int lightbar;         /* 0 left to the system, 1 player colours, 2 the game's cover colour, 3 red in analog mode / off in digital */
    int stick_deadzone;   /* 0 off, 1..4: 5, 10, 15, 20 % of the stick's travel ignored */
    int stick_response;   /* 0 normal, 1 precise (slow near the centre), 2 quick */
    bool free_play;       /* ChihiroStation: the games on free play (else a credit takes a coin) */
    int trigger_effects;  /* DualSense triggers: 0 off, 1 automatic (pedal / gun click), then one feel for every game: click, light click, firm, buzz */
    bool racing_triggers; /* R2 and Cross swap places, and L2 and Square (off by default) */
    int rumble_feel;      /* 0 classic, 1 soft, 2 punchy, 3 punchy and in the triggers */
    int lightgun;         /* 0 automatic (known gun games), 1 off, 2 on */
    int overclock;        /* 0 off, 1 a little, 2 a lot */
    int brightness;       /* 0 darker, 1 normal, 2 brighter, 3 brightest */
    int colour;           /* 0 natural, 1 vivid, 2 soft, 3 warm, 4 cool, 5 black and white */
    int autosave;         /* 0 off, else every 5, 10 or 15 minutes into the auto slots */
    bool bezel;           /* the game's artwork around a 4:3 picture, when downloaded */
    int msaa;             /* anti-aliasing 0 off, 1..4 = 2x, 4x, 8x, 16x */
    int texture_filter;   /* 0 off, 1 bilinear, 2 xBR, 3 SABR, 4 JINC2, 5 3-point */
    bool filter_2d;       /* filter 2D sprites and menus too (off keeps them sharp) */
    bool supersampling;   /* render at the internal resolution, then scale down */
    int deinterlace;      /* 0 weave, 1 bob, 2 motion-adaptive */
    bool pal60;           /* European games at 60 Hz */
    bool game_fixes;      /* turn off what DuckStation's database says a game breaks with */
    bool fmv_smooth;      /* smooth the colour blocks of FMVs (MDEC chroma filter) */
    bool true_colour;     /* 32-bit colour, no dithering */
    bool boot_intro;      /* the PS1's startup logo and sound before the game (a real BIOS) */
    int sharpen;          /* 0 off, 1 light, 2 strong (AMD FidelityFX CAS) */
    bool disc_in_tray;    /* the disc spins flat on its tray, without lifting or growing, as in 1.3.7 */
    bool disc_animation;  /* the disc slides out of its case when a game starts */
    bool cart_animation;  /* Station: a cartridge (or a HuCard) comes out of its case when a game starts */
    bool cart_in_case;    /* Station: the cartridge stays in its case, as disc_in_tray for a disc */
    bool disc_ask; /* a disc put in opens its question by itself; off: only when the game is pressed on the shelf */
    bool ntfs_enabled; /* the NTFS disks plugged in are listed under /ntfs and their games on the shelf */
    bool restart_after_game; /* closing a game starts the title again (gives the game's memory back); off: the library stays in the same process */
    bool install_to_ext; /* a disc is installed on the first extended storage with room (1 GB free) instead of /data */
    bool case_lighting;   /* the cover in the jewel case gets light: its shading and the glare over the lid; off: the picture as it is */
    bool jewel_cases;     /* the shelf shows 3D jewel cases; off: the flat covers with a reflection, as in 1.1.8 */
    int case_size;        /* YmirStation: the cases' size: 0 by the cover's shape (tall North American art, a tall case), 1 all square, 2 all tall */
    int case_style;       /* the cases' kind: 0 jewel cases, 1 DVD cases, 2 by the cover's shape (StubStation's choice; STATION_DVD_ONLY: 1) */
    /* YmirStation: the Saturn's own settings (Ymir's; cores/ymir/ymir_libretro.cpp reads them as ymir_* options) */
    int saturn_region;    /* 0 auto (the disc's), 1 North America, 2 Japan, 3 Europe (PAL), 4 Asia */
    int saturn_cd_speed;  /* 0 the real 2x, 1 4x, 2 8x, 3 16x */
    int saturn_cart;      /* 0 automatic (Ymir's game database), 1 none, 2 1 MB RAM, 3 4 MB RAM */
    bool saturn_sh2_cache; /* emulate the SH-2s' caches (slower; a few games need it) */
    int saturn_deinterlace; /* high-resolution interlaced pictures shown whole in every frame: 0 automatically (while a game
                             * shows one), 1 off, 2 always */
    bool saturn_meshes;   /* VDP1's mesh (checkerboard) shading drawn as real transparency */
    int saturn_audio_interp; /* 0 linear (the real SCSP's), 1 nearest (harsher) */
    int saturn_pad1;      /* player 1's Saturn controller: 0 Automatic (what the disc says it works with), 1 Control Pad,
                             2 3D Control Pad, 3 Virtua Gun, 4 Arcade Racer (controls_saturn_pad: the one connected) */
    int saturn_pad2;      /* player 2's: 0 Automatic, 1 Control Pad, 2 3D Control Pad, 3 Arcade Racer */
    bool saturn_bup_shared; /* one backup memory for every game, as on the console; off: each game its own */
    bool saturn_crosshair;  /* the Virtua Gun's crosshair where it aims (from 1.0.2's settings: crosshair) */
    int crosshair;          /* Station: a light gun's crosshair, drawn by the app where the controller aims: 0 none, 1 cross,
                             * 2 ring, 3 ring and cross, 4 dot, 5 corners (controls_draw_crosshair) */
    int crosshair_colour;   /* 0 white, 1 red, 2 green, 3 yellow, 4 cyan, 5 magenta */
    int crosshair_size;     /* 0 small, 1 medium, 2 large */
    /* TurboStation: Geargrafx's (src/core/host.c, apply_pce_options) */
    int pce_console;        /* 0 auto (the game's), 1 PC Engine (Japan), 2 SuperGrafx, 3 TurboGrafx-16 (USA) */
    int pce_cdrom;          /* 0 auto, 1 CD-ROM², 2 Super CD-ROM², 3 Arcade CD-ROM² */
    int pce_syscard;        /* the System Card for CD games: 0 System Card 3, 1 System Card 2, 2 System Card 1 */
    bool pce_sprite_limit;  /* no sprite limit: less flicker, though some games rely on it */
    bool pce_six_button;    /* the Avenue Pad 6 (six buttons) instead of the two-button pad */
    bool pce_turbo;         /* the two-button pad's turbo: Square a turbo II, Triangle a turbo I */
    int pce_turbo_rate;     /* turbo presses a second, less 4 (0..26: 4 to 30) */
    /* CycleStation: where bsnes runs (src/core/host.c, the emulation thread) */
    int emu_thread;         /* 0 Automatic (a game too heavy for one frame moves there), 1 On, 2 Off */
    /* CycleStation: bsnes's own (src/core/host.c, apply_snes_options) */
    int snes_aspect;        /* 0 4:3 (as on a TV), 1 8:7 (square pixels), 2 NTSC's pixel shape, 3 PAL's */
    bool snes_overscan;     /* the lines the TV hid at the top and the bottom */
    bool snes_blur;         /* hi-res modes blended, as a TV's picture blended them */
    int snes_entropy;       /* the power-on state: 0 a little random (Low), 1 random (High), 2 all clear (None) */
    bool snes_hle;          /* coprocessors high-level, even with their firmware */
    bool snes_mouse;        /* the SNES Mouse in port 1 (the touchpad); Mario Paint has it whatever this says */
    int snes_scope;         /* a light gun in port 2, aimed by the controller's tilt: 0 Automatic, 1 the Super Scope, 2 none,
                             * 3 the Justifier */
    int md_gun;             /* MegaStation: a light gun in port 2, aimed the same way: 0 Automatic, 1 the Menacer, 2 none,
                             * 3 the Justifier */
    int md_multitap;        /* MegaStation: a multitap in port 1 for players 3 and 4: 0 Automatic (the games made for one),
                             * 1 none, 2 Sega's Team Player, 3 EA's 4 Way Play */
    int vb_view;            /* RedStation: the TV's 3D view (src/core/stereo.h, StereoView): 0 one eye, 1 red/cyan, 2 red/blue,
                             * 3 a 3D TV's side by side, 4 cross-eyed */
    int stereo_shift;       /* StereoStation: the eyes' pictures moved apart (+) or together (-), in pixels: a game's
                             * layers lined up (src/core/stereo_rgb.c) */
    bool fds_fast_load;     /* StereoStation: the Disk System's loading and disk changes run fast (Mesen's 10x) */
    int vb_colour;          /* RedStation: the LEDs' colour on the TV (STEREO_COLOURS): 0 red, 1 white, 2 green, 3 amber, 4 blue */
    int vb_right_dpad;      /* RedStation: the Virtual Boy's right D-pad: 0 the right stick, 1 the face buttons */
    int vb_ab;              /* with the face buttons: A/B/L/R on 0 R2/L2/L1/R1, 1 R1/L1/L2/R2, 2 R1/R2/L1/L2 */
    bool vr_enabled;        /* Settings > PS VR2 (STATION_VR_UI): the game in a PS VR2 headset when one is on */
    int vr_size;            /* its screen's width: 0 small, 1 medium, 2 large, 3 huge (src/platform/vr/vr.cpp) */
    int vr_distance;        /* its screen's distance: 0 near (1 m), 1 middle (2 m), 2 far (4 m) */
    bool vr_follow;         /* the screen moves with the head; off (the default): fixed in the room (Options held
                             * puts it in front again) */
    bool vr_shelf3d;        /* the shelf's cases in 3D in the headset (each eye's view of them); on by default */
    bool vr_theme_bg;       /* the headset's shelf on the theme's background; off (the default): on black */
    bool negcon;          /* racing games that take a NeGcon: analog gas and brake on R2 / L2 */
    bool touch_mouse;     /* mouse games: the touchpad moves the pointer */
    int run_ahead;        /* 0 off, 1 to 10 frames less input lag */
    bool fast_effects;    /* screen effects on the GPU, without the software copy */
    bool fsr;             /* FSR 1 scales the picture before the shader */
    char usb_folder[48];  /* a folder name looked for on USB drives: /mnt/ext0/<name>, /mnt/ext1/<name> and /mnt/usb0/<name> to /mnt/usb7/<name> (empty: none) */
    int nfs_disc_copies; /* Keep disc copies on the console: 0 off (default), 1..4 = up to 10, 25, 50, 100 GB of them */
    bool nfs_whole_disc; /* a game's disc image on an NFS share read whole into memory while it plays (default on) */
    int nfs_timeout;  /* how long an NFS read may take before the connection is given up: 0..4 = 5, 10, 15, 20, 30 s (2 default) */
    char md_bios[3][128];
    char saturn_bios[2][128]; /* YmirStation: the Saturn BIOS chosen for Japanese games and for the others ("": Automatic) */  /* MegaStation: the Sega CD BIOS chosen for Japan, USA and Europe, a file of the BIOS folder ("": Automatic) */
    char nfs_shares[512]; /* nfs:// addresses of the servers that hold games, ';' between them (empty: none); src/nfs/nfs.h */
    char game_folders[512]; /* Games folders: full paths of folders of the user's own to look for games in, ';' between
                             * them (empty: none), up to GAME_FOLDERS_MAX */
    bool nostalgia;       /* while a game is played: no sound of the app, no notices or trophies, and the game is silent */
    bool frame_pacing;    /* Video sync: one game frame per screen refresh, the sound stretched by a hair to keep up; off: synchronised to the sound */
    bool black_frames;    /* dim intervening refreshes at 120 Hz */
    int black_frame_intensity; /* intervening frame's dimming, 0-100 percent */
    int video_out;        /* picture output to the TV: 0 60 Hz, 1 120 Hz, 2 Automatic: 120 Hz when the screen has it (from the next start) */
    int framegen;         /* generated frames: 0 off, 1 one between two of the game's (x2), 2 three (x4, a 30 fps game on a 120 Hz screen) */
    int aspect_before_wide; /* the aspect ratio (index) the widescreen hack replaced with 16:9, or -1; saved by value */
    int ss_opt[SS_OPT_COUNT]; /* SwanStation's own core options: the chosen value's index in SS_OPTS[i].values */
} Settings;

enum StickDpad
{
    STICK_DPAD_AUTO = 0, /* left stick drives the D-pad while the game uses digital mode */
    STICK_DPAD_ALWAYS,
    STICK_DPAD_OFF,
    STICK_DPAD_COUNT
};

enum CoverStyle
{
    COVER_FLAT = 0, /* front art, shown in perspective by SwanStationPS5 */
    /* COVER_BOX3D,    pre-rendered 3D jewel case (no longer used) */
    COVER_STYLE_COUNT
};

#ifndef STATION_SCREENSHOTS
#define STATION_SCREENSHOTS "screenshots" /* below the root */
#endif

/* Data layout below the SwanStationPS5 root (default SwanStationPS5_DATA_ROOT on PS5). */
typedef struct
{
    char root[SwanStationPS5_PATH_MAX];
    char games[SwanStationPS5_PATH_MAX];
    char bios[SwanStationPS5_PATH_MAX];
    char saves[SwanStationPS5_PATH_MAX];
    char states[SwanStationPS5_PATH_MAX];
    char cheats[SwanStationPS5_PATH_MAX];
    char covers[SwanStationPS5_PATH_MAX]; /* covers/default/<serial>.jpg, covers/3d/<serial>.png */
    char logs[SwanStationPS5_PATH_MAX];
    char cache[SwanStationPS5_PATH_MAX];  /* downloads and the emulator's shader cache (cache/swanstation) */
    char config[SwanStationPS5_PATH_MAX];
    char user[SwanStationPS5_PATH_MAX];   /* the profile's folder (saves, states, settings, stats): root for the main one */
} Paths;

void SwanStationPS5_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void SwanStationPS5_log_open(const char *path);
void SwanStationPS5_log_flush(void); /* waits for queued log lines to be written */

/* Small string helpers shared by the frontend. */
void str_copy(char *dst, size_t size, const char *src);
void path_join(char *dst, size_t size, const char *a, const char *b);
bool path_exists(const char *path);
bool path_is_dir(const char *path);
bool make_dirs(const char *path);
bool file_copy(const char *from, const char *to); /* replaces `to` */
const char *path_ext(const char *path);  /* lower-case-insensitive extension without dot, "" if none */
int str_icmp(const char *a, const char *b);
/* localtime into *out (the PS5 libc has no localtime_r); false on failure */
struct tm;
bool local_time(long long when, struct tm *out);

#endif
