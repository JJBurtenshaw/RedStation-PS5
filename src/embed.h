/*
 * Station inside another app (STATION_EMBEDDED, tools/build-embedded.sh): the shelf and its menus run in the host
 * app's process, on the host's screen, and a game picked there is handed back to the host, which runs it with its own
 * emulator. The host (Supermodel's PS5 app) provides the embed_* functions; the Station provides station_embedded_run.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_EMBED_H
#define STATION_EMBED_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------- the Station's side */

/* Shows the shelf until a game is picked (returns 1, its path in path) or the player leaves (returns 0: Settings >
 * Quit, or Options held). The first call starts the interface; later calls come back to it as it was left. The host's
 * screen must be open. Sound is the Station's own while it runs and closed when it returns. */
int station_embedded_run(char *path, size_t size);

/* For the host's main(), first thing and still single-threaded: asks for the unlock the standalone Station apps ask
 * for (a loaded HEN, then the Lapy helper, lapy.elf, beside the app), so the shelf can read the drives' space. False,
 * and why in error, when nothing answered (the host runs sandboxed, as before). */
bool station_embedded_unlock(char *error, size_t size);

/* Copies a file the shelf can read (a game on its NFS share, /nfs/...) to a path of the host's, through the Station's
 * own file layer; progress (may be NULL) is called now and then and returns false to stop. A copy already there with
 * the same size is kept. Returns false with the reason in error (ENOENT's "not found" when there is no such file). */
typedef bool (*EmbedProgressFn)(uint64_t done, uint64_t total, void *user);
bool station_embedded_copy(const char *from, const char *to, EmbedProgressFn progress, void *user, char *error,
                           size_t size);

/* The in-game menu (L3+R3 held in the host's game): the Station's own, over the paused game's picture, until the player
 * resumes or leaves. Save state, Load state and Reset are done through the host's functions while it shows; what the
 * game should do next is returned (EMBED_MENU_*). The shelf must have run first (station_embedded_run). */
typedef struct
{
    const char *game_path;   /* the path station_embedded_run handed over */
    const uint8_t *frame;    /* the game's picture as shown (R, G, B, A bytes, the screen's size), NULL for none */
    int width, height;
    bool save_states;        /* the game's board can save its state */
    bool (*save_state)(const char *path, void *user);
    bool (*load_state)(const char *path, void *user);
    void (*reset)(void *user);
    void *user;
    bool in_test;            /* the game is in its board's test menu: Test menu leaves it */
    /* the game's buttons (Buttons in the menu): how many, each one's name, and which of the pad's it is (an index in
     * EMBED_PAD_BUTTONS' order, -1 for another); setting one is kept for the game; reset: the defaults again */
    int (*button_count)(void *user);
    const char *(*button_name)(int index, void *user);
    int (*button_get)(int index, void *user);
    void (*button_set)(int index, int choice, void *user);
    void (*buttons_reset)(void *user);
    int game_x, game_y, game_w, game_h; /* the game's picture in frame (the rest its letterbox); 0 x 0: all of it */
    /* a game on two screens (Multi 32): 1 the left one shown, 2 both; 0 a game on one; set: both or the left alone */
    int screens;
    void (*screens_set)(bool both, void *user);
    /* a Buttons row's choices: 0 (or no function) the pad's buttons (EMBED_PAD_BUTTONS), 2 Off and On (0 and 1) */
    int (*button_choices)(int index, void *user);
    /* Enable Test Menu, kept by the host for each game (off at first): on, D-pad up presses the board's Test button
     * and D-pad down its Service button, once a press. No test_menu_set: the menu doesn't offer it */
    bool test_menu;
    void (*test_menu_set)(bool on, void *user);
} EmbedMenu;
#define EMBED_PAD_BUTTONS {"Cross", "Circle", "Square", "Triangle", "L1", "R1", "L2", "R2", "None"}
#define EMBED_PAD_BUTTON_COUNT 9
enum
{
    EMBED_MENU_RESUME,  /* back to the game */
    EMBED_MENU_QUIT,    /* the game ends: back to the shelf */
    EMBED_MENU_COIN,    /* back to the game with a coin inserted */
    EMBED_MENU_TEST,    /* back to the game in the board's test menu */
    EMBED_MENU_LOADED,  /* a state was loaded: back to the game */
};
int station_embedded_menu(const EmbedMenu *menu);

/* The shelf's look, for the host's own messages over a game (in the Station's style): the theme's fonts (whole paths,
 * "" before the shelf has run) and colours (0xAARRGGBB). */
typedef struct
{
    char font_regular[512];
    char font_bold[512];
    uint32_t pill;   /* a message's ground */
    uint32_t text;   /* its text */
    uint32_t focus;  /* the accent (its icon) */
} EmbedLook;
void station_embedded_look(EmbedLook *out);

/* One frame of the arcade Stations' loading screen (LindberghStation's, as the shelf shows it while a game loads), over
 * the picked game's title screen: heading (NULL: "Loading") over the game's name, a bar of progress (0 to 1; < 0 not
 * known), a line under it with a turning spinner, then a warning and a hint (each NULL for none). For the host's own
 * waits after the shelf hands a game over (a copy from an NFS share, the ROMs read): call it again for each frame, with
 * moving true. moving false: the last frame before the host stays busy (the ROMs read on its thread), with no spinner
 * and nothing moving on the bar, as it would stand still. Does nothing before the shelf has run. */
void station_embedded_loading(const char *heading, float progress, const char *line, const char *warning,
                              const char *hint, bool moving);

/* ---------------------------------------------------------------- the host's side */

/* The host's Vulkan screen: the objects the interface draws with (as void*: VkInstance, VkPhysicalDevice, VkDevice,
 * VkQueue), its colour format (VkFormat), size, and frames in flight, and vkGetInstanceProcAddr. The screen draws
 * with dynamic rendering into its own images. */
typedef struct
{
    void *instance, *gpu, *device, *queue;
    uint32_t family;
    int format;
    int width, height;
    int frames;
    void *get_instance_proc_addr;
} EmbedScreen;
bool embed_screen(EmbedScreen *screen);

/* One frame drawn by draw, called twice with a VkCommandBuffer: phase 0 before the screen's rendering begins (uploads
 * and barriers), phase 1 inside it, the screen's image cleared to black. slot: the frame in flight
 * (0..frames-1), whose earlier use the GPU has finished. Paced by the screen. */
typedef void (*EmbedDrawFn)(void *command_buffer, int phase, int slot, void *user);
bool embed_present(EmbedDrawFn draw, void *user);
/* A picture drawn by the CPU (R, G, B, A bytes), fitted to the screen: for when the GPU interface can't start. */
bool embed_present_rgba(const uint32_t *pixels, int width, int height, int pitch_pixels);
double embed_display_hz(void);
const char *embed_describe(void); /* "3840x2160 @ 119.88 Hz" */

/* The games: the folder the shelf lists (the host's ROM folder), and what the host knows of a game by its file's path;
 * false when it doesn't know the file as a game (it is left off the shelf: a BIOS or a part of another set). The sets
 * of one game (its releases and revisions) share `set`: one game on the shelf, its sets offered as it starts. */
typedef struct
{
    char title[96];   /* the game's name, without its version */
    char set[96];     /* the same for each of the game's sets */
    char version[96]; /* this set's ("Japan, Revision A"), "" for none */
    char maker[48];
    int year;         /* 0 unknown */
    int rank;         /* the order of the game's sets: 0 its main (parent) set */
    char board[32];   /* its arcade board ("Model 3 Step 2.1", "Model 2B", "System 32") */
    char about[240];  /* a line about the game, for Details ("" for none) */
    char controls[48]; /* its cabinet's controls, English, a %d the number of buttons ("Joystick, %d buttons") */
    int buttons;
    int players;       /* how many play at once on one cabinet; 0 unknown (no "Players" pill on the shelf) */
} EmbedGame;
const char *embed_games_dir(void);
/* The host's own settings, shown in the shelf's Settings (its Display, Controls, Sound and System tabs): each a choice
 * of `count` labels. embed_setting_set returns a note to show ("" or NULL for none: "Used from the next game"). */
typedef struct
{
    const char *tab;   /* "Display", "Controls", "Sound" or "System" */
    const char *group; /* a heading over it, NULL for none */
    const char *name, *help;
    const char *const *labels;
    int count;
} EmbedSetting;
int embed_setting_count(void);
bool embed_setting(int index, EmbedSetting *out);
int embed_setting_get(int index);
const char *embed_setting_set(int index, int value);
/* Per-game settings (the shelf's "This game"), where the host has them (weak: a host without them keeps every setting
 * the same for all games): whether a setting can be a game's own; a game's (by its path; the one for all games when it
 * has none of its own); changing it (the note as embed_setting_set's); and taking all of a game's own away */
bool embed_setting_per_game(int index) __attribute__((weak));
int embed_setting_get_game(int index, const char *path) __attribute__((weak));
const char *embed_setting_set_game(int index, const char *path, int value) __attribute__((weak));
void embed_settings_clear_game(const char *path) __attribute__((weak));
bool embed_game_info(const char *path, EmbedGame *out);
/* After embed_setting_set: true once when that setting changed which files are games (the shelf lists them again) */
bool embed_games_changed(void);
/* The host's NFS share, nfs://server/export/folder of its ROM sets ("" for none): the shelf's Settings > System > NFS
 * shares when it has none of its own (src/nfs/nfs.h); their games are listed with the local ones. A game picked there
 * has a /nfs/... path: the host copies it with station_embedded_copy. */
const char *embed_nfs_share(void);

#ifdef __cplusplus
}
#endif

#endif
