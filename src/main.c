/*
 * SwanStationPS5 - PlayStation X Super 5
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Entry point, game start/stop and the emulation screen. The other screens
 * live in src/ui (shelf, settings, in-game menu and cheats).
 * Emulation is SwanStation, linked statically and driven through libretro.
 */
#if __has_include("build_patch.h")
#include "build_patch.h" /* tools/build.sh: the last patch applied */
#else
#define BUILD_PATCH "unknown patch"
#endif
#include "ntfs/ntfsfs.h"
#include "drives.h"
#include "app.h"

#include "config.h"
#include "core/host.h"
#include "core/swanstation_options.h"
#include "bezels.h"
#include "black_frames.h"
#include "controls.h"
#include "gamedb.h"
#include "profiles.h"
#include "covers.h"
#include "art.h"
#include "disceta.h"
#include "discimport.h"
#include "i18n.h"
#include "platform/platform.h"
#include "platform/ps5_crash.h"
#include "platform/vk/vk_probe.h"
#include "nfs/nfs.h"
#include "play.h"
#include "remote.h"
#include "update.h"
#include "ra/achievements.h"
#include "ra/badges.h"
#include "stats.h"
#include "state_save.h"
#include "ui/coverflow.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/sfx.h"
#include "ui/text.h"
#include "ui/theme.h"
#if defined(STATION_VR)
#include "platform/vk/vk_present.h"
#include "platform/vr/vr.h"
#endif

#include <dirent.h>
#include <stdio.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdlib.h>
#include <ctype.h>
#include <math.h>
#include <SDL2/SDL.h>
#include <string.h>
#include <time.h>
#include "embed.h" /* (EmbedProgressFn: copy_file's, which OdinStation uses too) */
#if defined(STATION_CHIHIRO)
/* ChihiroStation's cabinet buttons, as the D-pad gave them (play's arcade pads): frames left of each, per pad */
static int arcade_test_frames[SwanStationPS5_MAX_PADS], arcade_service_frames[SwanStationPS5_MAX_PADS];
/* the pads as the core gets them: L3 and R3 are the cabinet's Test and Service there, so the sticks' own clicks are
 * taken off and only the D-pad's Test and Service put on */
static void arcade_cabinet_buttons(PadState *pads)
{
    for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
    {
        pads[i].buttons &= ~(BIT(BTN_L3) | BIT(BTN_R3));
        if (arcade_test_frames[i] > 0)
            pads[i].buttons |= BIT(BTN_L3), --arcade_test_frames[i];
        if (arcade_service_frames[i] > 0)
            pads[i].buttons |= BIT(BTN_R3), --arcade_service_frames[i];
    }
}
#endif

#if defined(STATION_EMBEDDED)
/* Inside another app (src/embed.h): the game picked on the shelf, handed to the host by station_embedded_run */
static char embedded_path[SwanStationPS5_PATH_MAX];
static char embedded_set[SwanStationPS5_PATH_MAX]; /* the set picked in the game's version menu (coverflow.c) */
static bool embedded_picked;
static float embedded_fade_in; /* 1 just back from a game: black, fading out */
/* the in-game menu over the host's game (station_embedded_menu): the host's side, what it ends with, and the game's
 * picture behind it */
static const EmbedMenu *embedded_menu;
static int embedded_menu_result;
static PlatTexture *embedded_backdrop;

bool embedded_host_active(void)
{
    return embedded_menu != NULL;
}

bool embedded_host_can_save(void)
{
    return embedded_menu && embedded_menu->save_states;
}

int embedded_buttons_count(void)
{
    return embedded_menu && embedded_menu->button_count ? embedded_menu->button_count(embedded_menu->user) : 0;
}

static int embedded_screens_now; /* as chosen while the menu is open (the host's value is as it opened) */
static bool embedded_game_known; /* the host's game found on the shelf by its file (station_embedded_menu) */

int embedded_screens(void)
{
    if (!embedded_menu || !embedded_menu->screens_set || embedded_menu->screens <= 0)
        return 0;
    return embedded_screens_now ? embedded_screens_now : embedded_menu->screens;
}

void embedded_screens_set(bool both)
{
    if (embedded_screens() <= 0)
        return;
    embedded_screens_now = both ? 2 : 1;
    embedded_menu->screens_set(both, embedded_menu->user);
}

/* Enable Test Menu (app_test_menu_on): the host keeps it for its game; 0 as the host said as the menu opened, else 1
 * off or 2 on, as chosen while it is open */
static int embedded_test_menu_now;

bool app_test_menu_offered(void)
{
    return embedded_menu && embedded_menu->test_menu_set;
}

bool app_test_menu_on(void)
{
    if (!app_test_menu_offered())
        return false;
    return embedded_test_menu_now ? embedded_test_menu_now == 2 : embedded_menu->test_menu;
}

void app_test_menu_set(bool on)
{
    if (!app_test_menu_offered())
        return;
    embedded_test_menu_now = on ? 2 : 1;
    embedded_menu->test_menu_set(on, embedded_menu->user);
}

const char *embedded_button_name(int index)
{
    const char *name = embedded_menu && embedded_menu->button_name ? embedded_menu->button_name(index, embedded_menu->user)
                                                                   : NULL;
    return name ? name : "";
}

int embedded_button_get(int index)
{
    return embedded_menu && embedded_menu->button_get ? embedded_menu->button_get(index, embedded_menu->user) : -1;
}

int embedded_button_choices(int index)
{
    return embedded_menu && embedded_menu->button_choices ? embedded_menu->button_choices(index, embedded_menu->user) : 0;
}

void embedded_button_set(int index, int choice)
{
    if (embedded_menu && embedded_menu->button_set)
        embedded_menu->button_set(index, choice, embedded_menu->user);
}

void embedded_buttons_reset(void)
{
    if (embedded_menu && embedded_menu->buttons_reset)
        embedded_menu->buttons_reset(embedded_menu->user);
}

bool embedded_host_in_test(void)
{
    return embedded_menu && embedded_menu->in_test;
}

int app_embedded_menu_end(int result)
{
    embedded_menu_result = result;
    return result;
}

bool embedded_host_save_state(const char *path)
{
    return embedded_menu && embedded_menu->save_states && embedded_menu->save_state &&
           embedded_menu->save_state(path, embedded_menu->user);
}

bool embedded_host_load_state(const char *path)
{
    if (!embedded_menu || !embedded_menu->save_states || !embedded_menu->load_state ||
        !embedded_menu->load_state(path, embedded_menu->user))
        return false;
    embedded_menu_result = EMBED_MENU_LOADED;
    return true;
}

void embedded_host_reset(void)
{
    if (embedded_menu && embedded_menu->reset)
        embedded_menu->reset(embedded_menu->user);
}

bool embedded_host_capture(uint8_t *rgba, int w, int h)
{
    const EmbedMenu *m = embedded_menu;
    if (!m || !m->frame || m->width <= 0 || m->height <= 0)
        return false;
    for (int y = 0; y < h; ++y)
    {
        const uint8_t *row = m->frame + (size_t)((y * 2 + 1) * m->height / (2 * h)) * m->width * 4;
        for (int x = 0; x < w; ++x)
        {
            memcpy(&rgba[((size_t)y * w + x) * 4], row + (size_t)((x * 2 + 1) * m->width / (2 * w)) * 4, 4);
            rgba[((size_t)y * w + x) * 4 + 3] = 255;
        }
    }
    return true;
}

#elif defined(STATION_TEST_MENU)
/* Enable Test Menu (app_test_menu_on), off at first and kept for each game in <user>/test-menu.ini: a line
 * "<game's id>=1" for each game it is on for */
static bool test_menu_on;
static char test_menu_id[sizeof(((Game *)0)->id)];

static void test_menu_file(char *out, size_t size)
{
    path_join(out, size, app.paths.user, "test-menu.ini");
}

/* as a game starts (app_start_game) */
static void test_menu_load(const Game *g)
{
    char path[SwanStationPS5_PATH_MAX];
    test_menu_file(path, sizeof(path));
    str_copy(test_menu_id, sizeof(test_menu_id), g ? g->id : "");
    test_menu_on = test_menu_id[0] && config_peek_bool_or(path, test_menu_id, false);
    if (test_menu_on)
        SwanStationPS5_log("test menu: on for %s (D-pad up: Test, D-pad down: Service)", test_menu_id);
}

bool app_test_menu_offered(void)
{
    return app.game != NULL && test_menu_id[0];
}

bool app_test_menu_on(void)
{
    return test_menu_on && app_test_menu_offered();
}

void app_test_menu_set(bool on)
{
    if (!app_test_menu_offered())
        return;
    test_menu_on = on;
    /* the file again: the other games' lines as they were, this game's only when it is on */
    char path[SwanStationPS5_PATH_MAX], temp[SwanStationPS5_PATH_MAX + 8];
    test_menu_file(path, sizeof(path));
    snprintf(temp, sizeof(temp), "%s.tmp", path);
    FILE *in = fopen(path, "r"), *out = fopen(temp, "w");
    if (!out)
    {
        if (in)
            fclose(in);
        SwanStationPS5_log("test menu: couldn't write %s", temp);
        return;
    }
    const size_t n = strlen(test_menu_id);
    char line[256];
    while (in && fgets(line, sizeof(line), in))
        if (!(strncmp(line, test_menu_id, n) == 0 && line[n] == '=') && line[0] != '\n')
            fputs(line, out);
    if (in)
        fclose(in);
    if (on)
        fprintf(out, "%s=1\n", test_menu_id);
    const bool ok = fclose(out) == 0 && rename(temp, path) == 0;
    SwanStationPS5_log("test menu: %s for %s%s", on ? "on" : "off", test_menu_id, ok ? "" : " (not kept: the file failed)");
}

#else
bool app_test_menu_offered(void)
{
    return false;
}

bool app_test_menu_on(void)
{
    return false;
}

void app_test_menu_set(bool on)
{
    (void)on;
}
#endif
/* The in-game menu's Screenshot, in every app (menu_screen.c, shot_page) */
void *tdefl_write_image_to_png_file_in_memory(const void *image, int w, int h, int num_chans, size_t *len_out);
void mz_free(void *p);

/* A picture of the game (a PNG) kept: for the shelf (as a cover picked by hand), for Details, or as a file in
 * screenshots/ (the in-game menu's Screenshot); freed here */
static bool shot_keep(int where, const Game *g, void *png, size_t len, char *msg, size_t size)
{
    bool ok = false;
    char path[SwanStationPS5_PATH_MAX], dir[SwanStationPS5_PATH_MAX], name[128];
    if (where == SHOT_DETAILS)
    {
        ok = art_set_own(g, ART_SNAP, png, len);
        str_copy(msg, size, tr(ok ? "Details will show this picture" : "Couldn't keep the picture for Details"));
    }
    else
    {
        if (where == SHOT_SHELF)
        {
            /* as a cover picked by hand (Details, then Square): covers/custom/<key>.png, ahead of any other */
            char key[80];
            covers_custom_dir(dir, sizeof(dir));
            library_cover_key(g, key, sizeof(key));
            static const char *const exts[] = {"png", "jpg", "jpeg"};
            for (int i = 0; i < 3; ++i)
            {
                snprintf(name, sizeof(name), "%s.%s", key, exts[i]);
                path_join(path, sizeof(path), dir, name);
                remove(path);
            }
            snprintf(name, sizeof(name), "%s.png", key);
        }
        else
        {
            /* <root>/screenshots/<game>-<date>-<time>.png */
            path_join(dir, sizeof(dir), app.paths.root, STATION_SCREENSHOTS);
            char base[64] = "game";
            if (g)
#if defined(STATION_EMBEDDED)
                str_copy(base, sizeof(base), g->set[0] ? g->set : g->id);
#else
                str_copy(base, sizeof(base), g->id);
#endif
            const time_t now = time(NULL);
            struct tm tm;
            localtime_r(&now, &tm);
            snprintf(name, sizeof(name), "%s-%04d%02d%02d-%02d%02d%02d.png", base, tm.tm_year + 1900, tm.tm_mon + 1,
                     tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
        }
        make_dirs(dir);
        path_join(path, sizeof(path), dir, name);
        FILE *f = fopen(path, "wb");
        ok = f && fwrite(png, 1, len, f) == len;
        if (f && fclose(f) != 0)
            ok = false;
        if (!ok)
            remove(path);
        if (ok && where == SHOT_SHELF)
        {
            /* every set of the game that shows this picture: the one played can be a version hidden behind the
             * shelf's own (Air Rescue's arescue under arescueu) */
            char key[80], other[80];
            library_cover_key(g, key, sizeof(key));
            for (int i = 0; i < app.library.count; ++i)
            {
                library_cover_key(&app.library.games[i], other, sizeof(other));
                if (!strcmp(key, other))
                    covers_reload(i);
            }
        }
        if (where == SHOT_SHELF)
            str_copy(msg, size, tr(ok ? "The shelf will show this picture" : "Couldn't keep the picture for the shelf"));
        else if (ok)
            snprintf(msg, size, tr("Saved to %s"), path);
        else
            str_copy(msg, size, tr("Couldn't save the screenshot"));
        SwanStationPS5_log("screenshot: %s %s", path, ok ? "written" : "failed");
    }
    mz_free(png);
    return ok;
}

#if !defined(STATION_EMBEDDED)
/* The in-game menu's Screenshot (menu_screen.c, as Supermodel-PS5's: every Station app): the game's last frame, kept for the shelf, for
 * Details or as a file */
bool app_game_screenshot(int where, char *msg, size_t size)
{
    const Game *g = app.game;
    if (!g)
    {
        str_copy(msg, size, tr("There's no picture of the game to keep"));
        return false;
    }
    int gx, gy, w, h;
    plat_game_rect(&gx, &gy, &w, &h);
    if (w <= 0 || h <= 0)
        w = 640, h = 480;
    if (w > 1280) /* (as big as a poster needs, the game's shape kept) */
    {
        h = h * 1280 / w;
        w = 1280;
    }
    uint8_t *rgba = malloc((size_t)w * h * 4);
    if (!rgba || !host_capture(rgba, w, h))
    {
        free(rgba);
        str_copy(msg, size, tr("There's no picture of the game to keep"));
        return false;
    }
    for (size_t i = 0, n = (size_t)w * h; i < n; ++i) /* RGBA to RGB, in place */
        memmove(rgba + i * 3, rgba + i * 4, 3);
    size_t len = 0;
    void *png = tdefl_write_image_to_png_file_in_memory(rgba, w, h, 3, &len);
    free(rgba);
    if (!png)
    {
        str_copy(msg, size, tr("Couldn't keep the picture"));
        return false;
    }
    return shot_keep(where, g, png, len, msg, size);
}
#endif
#if defined(STATION_EMBEDDED)
bool embedded_screenshot(int where, char *msg, size_t size)
{
    const EmbedMenu *m = embedded_menu;
    const Game *g = embedded_game_known && app.game_index >= 0 && app.game_index < app.library.count
                        ? &app.library.games[app.game_index]
                        : NULL;
    if (!m || !m->frame || m->width <= 0 || m->height <= 0)
    {
        str_copy(msg, size, tr("There's no picture of the game to keep"));
        return false;
    }
    if (where != SHOT_SAVE && !g)
    {
        str_copy(msg, size, tr("This game isn't on the shelf"));
        return false;
    }
    /* the game's picture alone: the host's rectangle, kept inside the frame */
    int x0 = 0, y0 = 0, w = m->width, h = m->height;
    if (m->game_w > 0 && m->game_h > 0)
    {
        x0 = m->game_x < 0 ? 0 : m->game_x;
        y0 = m->game_y < 0 ? 0 : m->game_y;
        w = m->game_w;
        h = m->game_h;
        if (x0 + w > m->width)
            w = m->width - x0;
        if (y0 + h > m->height)
            h = m->height - y0;
    }
    /* Left only chosen while the menu is open: the picture still shows both screens, so keep the left one's half */
    if (m->screens == 2 && embedded_screens_now == 1)
        w /= 2;
    uint8_t *rgb = w > 0 && h > 0 ? malloc((size_t)w * h * 3) : NULL;
    if (!rgb)
    {
        str_copy(msg, size, tr("Couldn't keep the picture"));
        return false;
    }
    for (int y = 0; y < h; ++y)
    {
        const uint8_t *row = m->frame + ((size_t)(y0 + y) * m->width + x0) * 4;
        for (int x = 0; x < w; ++x)
            memcpy(rgb + ((size_t)y * w + x) * 3, row + (size_t)x * 4, 3);
    }
    size_t len = 0;
    void *png = tdefl_write_image_to_png_file_in_memory(rgb, w, h, 3, &len);
    free(rgb);
    if (!png)
    {
        str_copy(msg, size, tr("Couldn't keep the picture"));
        return false;
    }
    return shot_keep(where, g, png, len, msg, size);
}
#endif
static bool sound_low_reset; /* a game started: Low sound delay back to one frame (see the pacing) */

#define UI_RATE 44100

App app = {.unlock_setting = true, .dt = 1.0f / 60.0f};

static char toast[160];
static uint64_t toast_until;
/* messages that arrive while one shows wait their turn */
static char toast_queue[4][160];
static uint64_t toast_queue_us[4];
static uint64_t toast_total_us = 2500000; /* how long the one on screen stays */
static int toast_queued;
static int covers_style_loaded = -1;
static bool covers_download_loaded;
static bool covers_local_art_loaded;

static void show_next_toast(const char *text, uint64_t length_us)
{
    str_copy(toast, sizeof(toast), text);
    toast_total_us = length_us;
    toast_until = plat_ticks_us() + length_us;
}

/* Every notice ends as a sentence: a full stop is added unless it already ends in punctuation (or a button picture) */
static const char *toast_sentence(const char *text, char *out, size_t size)
{
    size_t n = strlen(text);
    if (n == 0 || n + 2 > size)
        return text;
    char last = text[n - 1];
    if (strchr(".!?:;]", last) || (n >= 3 && !memcmp(text + n - 3, "\xE2\x80\xA6", 3))) /* … */
        return text;
    memcpy(out, text, n);
    out[n] = '.';
    out[n + 1] = '\0';
    return out;
}

void app_toast(const char *message)
{
    app_toast_for(message, 2.5f);
}

void app_toast_for(const char *message, float seconds)
{
    SwanStationPS5_log("%s", message);
    if (app.game && app.global.nostalgia && (app.screen == SCREEN_GAME || app.screen == SCREEN_LIBRARY))
        return;
    static const float NOTICE_TIMES[] = {0.5f, 1.0f, 1.5f, 2.0f}; /* Settings > Interface > Notice time */
    seconds *= NOTICE_TIMES[app.global.notice_time >= 0 && app.global.notice_time < 4 ? app.global.notice_time : 1];
    uint64_t length_us = (uint64_t)(seconds * 1e6f);
    char sentence[sizeof(toast)];
    const char *text = toast_sentence(tr(message), sentence, sizeof(sentence));
    if (toast[0] && plat_ticks_us() < toast_until)
    {
        if (!strcmp(toast, text))
            return;
        if (toast_queued < 4)
        {
            toast_queue_us[toast_queued] = length_us;
            str_copy(toast_queue[toast_queued++], sizeof(toast_queue[0]), text);
        }
        return;
    }
    show_next_toast(text, length_us);
}

/* A message's line, with the pictures of the buttons where it says [touchpad], [L3] or [R3]; its width (drawn when asked) */
static float toast_runs(const char *s, float x, float y, float a, bool draw)
{
    static const struct
    {
        const char *tag;
        enum PadGlyph glyph;
    } TAGS[] = {{"[touchpad]", GLYPH_TOUCHPAD}, {"[L3]", GLYPH_L3}, {"[R3]", GLYPH_R3}};
    const float size = 26, gap = 10;
    float start = x;
    while (*s)
    {
        const char *next = NULL;
        int which = -1;
        for (int t = 0; t < 3; ++t)
        {
            const char *at = strstr(s, TAGS[t].tag);
            if (at && (!next || at < next))
                next = at, which = t;
        }
        char run[160];
        size_t n = next ? (size_t)(next - s) : strlen(s);
        n = n < sizeof(run) - 1 ? n : sizeof(run) - 1;
        memcpy(run, s, n);
        run[n] = '\0';
        if (n && draw)
            text_draw(x, y, size, FONT_REGULAR, argb_alpha(TH_TEXT, a), ALIGN_LEFT, run);
        x += text_width(size, FONT_REGULAR, run);
        if (!next)
            break;
        float gw = pad_glyph_width(TAGS[which].glyph, size);
        x += gap;
        if (draw)
            draw_pad_glyph(TAGS[which].glyph, x + gw * 0.5f, y + size * 0.6f, size);
        x += gw + gap;
        s = next + strlen(TAGS[which].tag);
    }
    return x - start;
}

/* The screens call app_draw_toast() as they always did; it draws nothing there: the main loop draws the toast once,
 * after everything (the import card, the boxes), so it is never behind one. */
void app_draw_toast(void)
{
}

static void toast_render(void)
{
    uint64_t now = plat_ticks_us();
    if (toast_queued && (!toast[0] || now > toast_until))
    {
        show_next_toast(toast_queue[0], toast_queue_us[0]);
        memmove(toast_queue[0], toast_queue[1], sizeof(toast_queue[0]) * 3);
        memmove(toast_queue_us, toast_queue_us + 1, sizeof(toast_queue_us[0]) * 3);
        --toast_queued;
    }
    if (!toast[0] || now > toast_until)
        return;
    /* slide up in the first 150 ms, fade out in the last 300 ms */
    float shown = (float)(toast_total_us - (toast_until - now)) / 1e6f;
    float left = (float)(toast_until - now) / 1e6f;
    float a = left < 0.3f ? left / 0.3f : 1.0f;
    float rise = shown < 0.15f ? (1.0f - shown / 0.15f) * 24.0f : 0.0f;
    /* a line break in the message makes a second line */
    char first[sizeof(toast)];
    const char *second = strchr(toast, '\n');
    size_t first_len = second ? (size_t)(second - toast) : strlen(toast);
    memcpy(first, toast, first_len);
    first[first_len] = '\0';
    if (second)
        ++second;
    const float line_gap = 36;
    float w = toast_runs(first, 0, 0, 0, false), h = second ? 64 + line_gap : 64;
    if (second)
    {
        float w2 = toast_runs(second, 0, 0, 0, false);
        w = w2 > w ? w2 : w;
    }
    w += 96;
    float x = (plat_width() - w) * 0.5f, y = plat_height() - 190 - (second ? line_gap : 0) + rise;
    draw_rrect(x, y, w, h, h * 0.5f > 32 ? 32 : h * 0.5f, argb_alpha(TH_PILL_A(0xf0), a));
    icon_draw(ICON_INFO_CIRCLE, x + 22, y + h * 0.5f - 14, 28, argb_alpha(TH_FOCUS, a));
    draw_set_glyph_alpha(a); /* the pictures of the buttons fade with the text */
    toast_runs(first, x + 62, y + 17, a, true);
    if (second)
        toast_runs(second, x + 62, y + 17 + line_gap, a, true);
    draw_set_glyph_alpha(1.0f);
}

/* ---------------------------------------------------------------- message box */

static char box_text[480];
static bool box_open;
static float box_t; /* 0..1, the fade in */

void app_message_box(const char *message)
{
    str_copy(box_text, sizeof(box_text), tr(message));
    box_open = true;
    box_t = 0.0f;
}

/* X closes it; true while it is up (the screens below get no buttons then) */
static bool message_box_input(uint32_t *pressed)
{
    if (!box_open)
        return false;
    if (*pressed & BIT(BTN_CROSS))
    {
        box_open = false;
        sfx_play(SFX_BACK);
    }
    *pressed = 0;
    return true;
}

static void message_box_draw(void)
{
    if (!box_open)
        return;
    box_t = fminf(box_t + app.dt * 8.0f, 1.0f);
    const float side = 640, pad = 48, size = 28;
    float x = (plat_width() - side) * 0.5f, y = (plat_height() - side) * 0.5f + (1.0f - box_t) * 24.0f;
    draw_rrect(x, y, side, side, TH_RADIUS, argb_alpha(TH_PILL_A(0xf0), box_t));
    icon_draw(ICON_INFO_CIRCLE, x + (side - 56) * 0.5f, y + pad, 56, argb_alpha(TH_FOCUS, box_t));
    /* the message, word-wrapped and centred */
    char line[256];
    float yy = y + pad + 56 + 28;
    const char *m = box_text;
    while (*m && yy < y + side - 110)
    {
        size_t best = 0, i = 0;
        for (;;)
        {
            size_t j = i;
            while (m[j] && m[j] != ' ')
                ++j;
            size_t n = j < sizeof(line) - 1 ? j : sizeof(line) - 1;
            memcpy(line, m, n);
            line[n] = '\0';
            if (best > 0 && text_width(size, FONT_REGULAR, line) > side - 2 * pad)
                break;
            best = n;
            if (!m[j])
                break;
            i = j + 1;
        }
        if (best == 0)
            best = strlen(m) < sizeof(line) - 1 ? strlen(m) : sizeof(line) - 1;
        memcpy(line, m, best);
        line[best] = '\0';
        text_draw(x + side * 0.5f, yy, size, FONT_REGULAR, argb_alpha(TH_TEXT, box_t), ALIGN_CENTER, line);
        yy += size * 1.45f;
        m += best;
        while (*m == ' ')
            ++m;
    }
    /* "(X) Close" at the bottom */
    const char *close = tr("Close");
    const float hs = 26;
    float gw = pad_glyph_width(GLYPH_CROSS, hs);
    float hw = gw + hs * 0.35f + text_width(hs, FONT_REGULAR, close);
    float hx = x + (side - hw) * 0.5f, hy = y + side - pad - hs;
    draw_pad_glyph(GLYPH_CROSS, hx + gw * 0.5f, hy + hs * 0.6f, hs);
    text_draw(hx + gw + hs * 0.35f, hy, hs, FONT_REGULAR, argb_alpha(TH_TEXT, box_t), ALIGN_LEFT, close);
}

static bool hints_hidden(void); /* a card is open: its own buttons are in it, the screen's bar is not drawn */

static float hint_size = 26; /* smaller only while both sides of a crowded bar are drawn (app_draw_hints_both) */

void app_draw_hints(const int *glyphs, const char *const *labels, int count, const char *right)
{
    if (hints_hidden())
        return;
    draw_rect(TH_MARGIN, TH_HINT_Y - 22, plat_width() - 2 * TH_MARGIN, 2, TH_DIVIDER);
    float x = TH_MARGIN;
    for (int i = 0; i < count; ++i)
        x += draw_hint(x, TH_HINT_Y, (enum PadGlyph)glyphs[i], labels[i], hint_size, TH_HINT);
    if (right)
        text_draw(plat_width() - TH_MARGIN, TH_HINT_Y, 26, FONT_REGULAR, TH_HINT, ALIGN_RIGHT,
                  tr(right));
}

void app_draw_hints_right(const HintCombo *items, int count)
{
    if (hints_hidden())
        return;
    const float size = hint_size, gap = size * 1.4f;
    float total = 0;
    for (int i = 0; i < count; ++i)
        total += hint_combo_width(items[i].glyphs, items[i].count, items[i].label, size) +
                 (i < count - 1 ? gap : 0);
    float x = plat_width() - TH_MARGIN - total;
    for (int i = 0; i < count; ++i)
    {
        draw_hint_combo(x, TH_HINT_Y, items[i].glyphs, items[i].count, items[i].sep,
                        items[i].label, size, TH_HINT);
        x += hint_combo_width(items[i].glyphs, items[i].count, items[i].label, size) + gap;
    }
}

/* both sides of the bar; when they would meet (longer words in French, Portuguese or Spanish), all a little smaller */
void app_draw_hints_both(const int *glyphs, const char *const *labels, int count, const HintCombo *items, int items_count)
{
    float need = 0;
    for (int i = 0; i < count; ++i)
        need += hint_combo_width(&glyphs[i], 1, labels[i], 26) + 26 * 1.4f;
    for (int i = 0; i < items_count; ++i)
        need += hint_combo_width(items[i].glyphs, items[i].count, items[i].label, 26) + 26 * 1.4f;
    const float room = plat_width() - 2 * TH_MARGIN;
    hint_size = need > room ? fmaxf(18.0f, 26.0f * room / need) : 26.0f;
    app_draw_hints(glyphs, labels, count, NULL);
    app_draw_hints_right(items, items_count);
    hint_size = 26;
}

/* ---------------------------------------------------------------- input edges */

int app_nav_pad(void)
{
    for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
        if (app.pads[i].connected)
            return i;
    return 0;
}

/* Button presses for menus, with auto-repeat on directions and shoulders. Only the navigating controller counts: the
 * others are for playing. */
static bool nav_held_ignored; /* back from the host: what is held as the shelf returns (the Cross that answered the host's
                                * own box) is no press until it is let go */

static uint32_t nav_pressed(const PadState *pads)
{
    static uint32_t previous;
    static uint64_t repeat_at;
    static int repeats;
    uint32_t held = 0;
    {
        const int i = app_nav_pad();
        held |= pads[i].buttons;
        if (pads[i].ly < -20000)
            held |= BIT(BTN_UP);
        if (pads[i].ly > 20000)
            held |= BIT(BTN_DOWN);
        if (pads[i].lx < -20000)
            held |= BIT(BTN_LEFT);
        if (pads[i].lx > 20000)
            held |= BIT(BTN_RIGHT);
    }
    if (nav_held_ignored)
    {
        nav_held_ignored = false;
        previous = held;
    }
    uint32_t pressed = held & ~previous;
    const uint32_t dirs = BIT(BTN_UP) | BIT(BTN_DOWN) | BIT(BTN_LEFT) | BIT(BTN_RIGHT) |
                          BIT(BTN_L1) | BIT(BTN_R1) | BIT(BTN_L2) | BIT(BTN_R2);
    uint64_t now = plat_ticks_us();
    if (pressed & dirs)
    {
        repeat_at = now + 260000;
        repeats = 0;
    }
    else if ((held & dirs) && now >= repeat_at)
    {
        pressed |= held & dirs;
        /* speeds up the longer it is held */
        repeat_at = now + (repeats < 6 ? 70000 : 40000);
        ++repeats;
    }
    previous = held;
    return pressed;
}

/* ---------------------------------------------------------------- helpers */

void app_state_path(char *out, size_t size, int slot)
{
    char file[96];
    snprintf(file, sizeof(file), "%.80s.state%d", app.game ? app.game->id : "game", slot);
    path_join(out, size, app.paths.states, file);
}

/* The BIOS a region will run, from the choice in Console (core): that file when it is in bios/ (OpenBIOS is built into
 * the core, so it needs no file); with Auto, or a file that is gone, what the core does: the BIOS the folder holds, or
 * OpenBIOS when it holds none. */
static void __attribute__((unused)) bios_for_region(const char *key, char *out, size_t size)
{
    for (int i = 0; i < SS_OPT_COUNT; ++i)
    {
        if (strcmp(SS_OPTS[i].key, key) != 0)
            continue;
        const char *file = ss_opt_value(i, app.global.ss_opt[i]); /* "" is Auto */
        char path[SwanStationPS5_PATH_MAX];
        path_join(path, sizeof(path), app.paths.bios, file);
        if (file[0] && access(path, R_OK) == 0)
        {
            str_copy(out, size, file);
            return;
        }
        if (strcmp(file, "openbios.bin") == 0)
        {
            str_copy(out, size, "OpenBIOS");
            return;
        }
        str_copy(out, size, "OpenBIOS");
        DIR *d = opendir(app.paths.bios); /* Auto, or a file that is not there: the core uses what the folder holds */
        if (d)
        {
            struct dirent *e;
            while ((e = readdir(d)))
                if (str_icmp(path_ext(e->d_name), "bin") == 0)
                {
                    str_copy(out, size, e->d_name);
                    break;
                }
            closedir(d);
        }
        return;
    }
    str_copy(out, size, "?");
}

/* Settings > System > BIOS: the one each region will run */
#if defined(SwanStationPS5_CORE_YMIR)
/* YmirStation: the rows "Saturn BIOS (Japan)" and "Saturn BIOS (other regions)": the one Ymir will use for that side's
 * games (cores/ymir/ymir_libretro.cpp's FindBIOS: the one chosen, else Automatic's), what it is, and how many there are */
static int saturn_bios_row_side(const char *row)
{
    return !strcmp(row, "Saturn BIOS (Japan)") ? 0 : !strcmp(row, "Saturn BIOS (other regions)") ? 1 : -1;
}

void app_describe_firmware(const char *row, char *out, size_t size)
{
    const int side = saturn_bios_row_side(row);
    if (side < 0)
    {
        str_copy(out, size, "?");
        return;
    }
    char all[32][128];
    const int count = host_saturn_bios_list(app.paths.bios, side, all, 32);
    if (!count)
    {
        snprintf(out, size, "%s", tr("Missing: put your Saturn BIOS (512 KB) in the BIOS folder"));
        return;
    }
    int at = 0;
    for (int i = 0; i < count; ++i)
        if (app.global.saturn_bios[side][0] && !strcmp(all[i], app.global.saturn_bios[side]))
            at = i;
    char identity[64];
    host_saturn_bios_identity(app.paths.bios, all[at], identity, sizeof(identity));
    const bool chosen = app.global.saturn_bios[side][0] && !strcmp(all[at], app.global.saturn_bios[side]);
    if (count > 1)
        snprintf(out, size, "%s %s (%s)  (%s, %d %s)", chosen ? tr("Chosen:") : tr("Automatic:"),
                 identity[0] ? identity : tr("not a known dump"), all[at], tr("Left / Right to change"), count,
                 tr("found"));
    else
        snprintf(out, size, "%s %s (%s)", tr("Found:"), identity[0] ? identity : tr("not a known dump"), all[at]);
}

/* Left / Right (or Cross) on one: Automatic, then each 512 KB file in turn; for the next game started */
bool app_saturn_bios_step(const char *row, int delta)
{
    const int side = saturn_bios_row_side(row);
    if (side < 0)
        return false;
    char all[32][128];
    const int count = host_saturn_bios_list(app.paths.bios, side, all, 32);
    if (count < 2 && !app.global.saturn_bios[side][0])
        return false;
    int at = 0;
    for (int i = 0; i < count; ++i)
        if (!strcmp(all[i], app.global.saturn_bios[side]))
            at = i + 1;
    at = (at + delta + count + 1) % (count + 1);
    str_copy(app.global.saturn_bios[side], sizeof(app.global.saturn_bios[side]), at ? all[at - 1] : "");
    memcpy(app.settings.saturn_bios, app.global.saturn_bios, sizeof(app.settings.saturn_bios));
    config_save(&app.global, app.paths.config);
    SwanStationPS5_log("settings: Saturn BIOS for %s games: %s", side ? "other regions'" : "Japanese",
                       at ? all[at - 1] : "Automatic");
    return true;
}

/* YmirStation: the Saturn BIOS for games from outside Japan (the "Saturn BIOS (other regions)" row) */
void app_describe_bios(char *out, size_t size)
{
    app_describe_firmware("Saturn BIOS (other regions)", out, size);
}
#elif defined(STATION_PCE)
/* TurboStation: the System Card Geargrafx loads for CD games (syscard3.pce unless Settings choose another; HuCards
 * need none) */
void app_describe_bios(char *out, size_t size)
{
    /* any name, known by its CRC (as the game's start finds it), in a zip too; kept: the row is asked every frame */
    static char said[200];
    static uint64_t said_at;
    const uint64_t now = plat_ticks_us();
    if (!said[0] || now - said_at > 5000000u)
    {
        said_at = now;
        if (!host_pce_syscard_found(app.paths.bios, said, sizeof(said)))
            snprintf(said, sizeof(said), "%s",
                     tr("None: HuCards play without one; CD games need a System Card in the BIOS folder"));
    }
    snprintf(out, size, "%s", said);
}
#elif defined(STATION_MD)
/* MegaStation: the Sega CD's BIOS for each region (any name, known by its contents); cartridges need none */
void app_describe_bios(char *out, size_t size)
{
    /* kept as the firmware rows are (app_describe_firmware): asked every frame the About tab shows */
    static char said[400];
    static char chosen_then[3][128];
    static uint64_t said_at;
    const uint64_t now = plat_ticks_us();
    if (said[0] && !memcmp(chosen_then, app.global.md_bios, sizeof(chosen_then)) && now - said_at <= 5000000u)
    {
        str_copy(out, size, said);
        return;
    }
    memcpy(chosen_then, app.global.md_bios, sizeof(chosen_then));
    said_at = now;
    char *const whole = out;
    const size_t whole_size = size;
    out = said;
    size = sizeof(said);
    char names[3][128], s32x[3][128];
    host_md_bios_scan(app.paths.bios, names);
    host_md_32x_scan(app.paths.bios, s32x);
    const bool have_32x = s32x[1][0] && s32x[2][0];
    if (!names[0][0] && !names[1][0] && !names[2][0] && !have_32x)
    {
        snprintf(out, size, "%s",
                 tr("None: cartridges play without one; Sega CD and 32X games need theirs in the BIOS folder"));
        str_copy(whole, whole_size, said);
        return;
    }
    snprintf(out, size, "Sega CD: USA %s  \xc2\xb7  Europe %s  \xc2\xb7  Japan %s  \xc2\xb7  32X: %s",
             names[1][0] ? names[1] : "-", names[2][0] ? names[2] : "-", names[0][0] ? names[0] : "-",
             have_32x ? (s32x[0][0] ? tr("found") : tr("found (no 68000 BIOS)")) : "-");
    str_copy(whole, whole_size, said);
}

/* MegaStation: the Sega CD BIOS chosen for each region (Settings > System > BIOS) handed to the host */
void app_md_bios_sync(void)
{
    for (int r = 0; r < 3; ++r)
        host_md_bios_choose(r, app.global.md_bios[r]);
}

static int md_bios_row_region(const char *row)
{
    return !strcmp(row, "Sega CD (USA)") ? 1 : !strcmp(row, "Mega-CD (Europe)") ? 2 : !strcmp(row, "Mega-CD (Japan)") ? 0 : -1;
}

/* Left / Right (or Cross) on a Sega CD row: Automatic, then each of that region's BIOSes in the folder, in turn */
bool app_md_bios_step(const char *row, int delta)
{
    const int r = md_bios_row_region(row);
    if (r < 0)
        return false;
    char found[16][128];
    const int count = host_md_bios_list(app.paths.bios, r, found, 16);
    if (count < 2 && !app.global.md_bios[r][0])
        return false; /* one or none: nothing to choose */
    int at = 0; /* 0 Automatic, 1.. a file */
    for (int i = 0; i < count; ++i)
        if (!strcmp(found[i], app.global.md_bios[r]))
            at = i + 1;
    at = (at + delta + count + 1) % (count + 1);
    str_copy(app.global.md_bios[r], sizeof(app.global.md_bios[r]), at ? found[at - 1] : "");
    memcpy(app.settings.md_bios, app.global.md_bios, sizeof(app.settings.md_bios));
    app_md_bios_sync();
    config_save(&app.global, app.paths.config);
    if (app.game)
        app.md_bios_reload = true; /* the running game still has the one it started with: Console reset starts it again */
    SwanStationPS5_log("settings: Sega CD BIOS for %s: %s", r == 0 ? "Japan" : r == 1 ? "USA" : "Europe",
                       at ? found[at - 1] : "Automatic");
    return true;
}

/* MegaStation: Settings > System > BIOS's page, one row for each BIOS ("Sega CD (USA)", "32X Master SH-2"...): the file
 * of the BIOS folder found to be it (host_md_bios_scan, host_md_32x_scan: by their contents), or missing */
void app_describe_firmware(const char *row, char *out, size_t size)
{
    static const struct
    {
        const char *row;
        bool cd;
        int index; /* host_md_bios_scan's: 0 Japan, 1 USA, 2 Europe; host_md_32x_scan's: 0 68000, 1 Master, 2 Slave */
    } BIOSES[] = {{"Sega CD (USA)", true, 1},  {"Mega-CD (Europe)", true, 2}, {"Mega-CD (Japan)", true, 0},
                  {"32X Master SH-2", false, 1}, {"32X Slave SH-2", false, 2}, {"32X 68000", false, 0}};
    /* what each row says, kept: the page asks every frame, and finding each BIOS reads the folder's files; again when a
     * choice changes or after a few seconds (a file put in the folder meanwhile) */
    static char said[sizeof(BIOSES) / sizeof(BIOSES[0])][256];
    static bool known[sizeof(BIOSES) / sizeof(BIOSES[0])];
    static char chosen_then[3][128];
    static uint64_t said_at;
    const uint64_t now = plat_ticks_us();
    if (memcmp(chosen_then, app.global.md_bios, sizeof(chosen_then)) || now - said_at > 5000000u)
    {
        memset(known, 0, sizeof(known));
        memcpy(chosen_then, app.global.md_bios, sizeof(chosen_then));
        said_at = now;
    }
    char names[3][128];
    for (size_t i = 0; i < sizeof(BIOSES) / sizeof(BIOSES[0]); ++i)
    {
        if (strcmp(row, BIOSES[i].row))
            continue;
        if (known[i])
        {
            str_copy(out, size, said[i]);
            return;
        }
        char *const whole = out;
        const size_t whole_size = size;
        out = said[i];
        size = sizeof(said[i]);
        known[i] = true;
        if (BIOSES[i].cd)
            host_md_bios_scan(app.paths.bios, names);
        else
            host_md_32x_scan(app.paths.bios, names);
        const char *found = names[BIOSES[i].index];
        if (!found[0])
            snprintf(out, size, "%s", tr("Missing"));
        else if (BIOSES[i].cd)
        {
            char all[16][128];
            const int count = host_md_bios_list(app.paths.bios, BIOSES[i].index, all, 16);
            const bool chosen = app.global.md_bios[BIOSES[i].index][0] &&
                                !strcmp(app.global.md_bios[BIOSES[i].index], found);
            char identity[64], shown[200];
            host_md_bios_identity(app.paths.bios, found, identity, sizeof(identity));
            if (identity[0])
                snprintf(shown, sizeof(shown), "%s (%s)", identity, found);
            else
                snprintf(shown, sizeof(shown), "%s (%s)", found, tr("not a known dump"));
            if (count > 1)
                snprintf(out, size, "%s %s  (%s, %d %s)", chosen ? tr("Chosen:") : tr("Automatic:"), shown,
                         tr("Left / Right to change"), count, tr("found"));
            else
                snprintf(out, size, "%s %s", tr("Found:"), shown);
        }
        else
            snprintf(out, size, "%s %s", tr("Found:"), found);
        str_copy(whole, whole_size, said[i]);
        return;
    }
    str_copy(out, size, "?");
}
#elif defined(STATION_SNES)
/* CycleStation: no BIOS; the coprocessors' firmware that a few games need, in the BIOS folder under any name: each part
 * is known by its CRC-32 (src/core/host.c, SNES_FIRMWARE), alone or a chip's parts in one file */
void app_describe_bios(char *out, size_t size)
{
    static const char *const chips[][2] = {{"dsp1", "DSP1"},   {"dsp1b", "DSP1B"}, {"dsp2", "DSP2"},
                                           {"dsp3", "DSP3"},   {"dsp4", "DSP4"},   {"st010", "ST010"},
                                           {"st011", "ST011"}, {"st018", "ST018"}, {"cx4", "Cx4"}};
    char found[160] = "";
    for (size_t i = 0; i < sizeof(chips) / sizeof(chips[0]); ++i)
    {
        char files[256];
        if (host_snes_firmware_describe(app.paths.bios, chips[i][0], files, sizeof(files)))
        {
            const size_t n = strlen(found);
            snprintf(found + n, sizeof(found) - n, "%s%s", n ? " " : "", chips[i][1]);
        }
    }
    if (!found[0])
    {
        snprintf(out, size, "%s",
                 tr("None needed. Coprocessor firmware: none (most DSP and Cx4 games run without it, less accurately)"));
        return;
    }
    snprintf(out, size, "%s %s", tr("None needed. Coprocessor firmware:"), found);
}

/* CycleStation: one chip's firmware, as the row of Settings > About names it ("Cx4 (Mega Man X2, X3)"): the file(s) of
 * the BIOS folder it was found in, whatever they're called, or Missing */
void app_describe_firmware(const char *row, char *out, size_t size)
{
    char chip[16] = "";
    size_t n = 0;
    for (; row[n] && row[n] != ' ' && n < sizeof(chip) - 1; ++n)
        chip[n] = (char)tolower((unsigned char)row[n]);
    chip[n] = '\0';
    char files[256];
    const bool all = host_snes_firmware_describe(app.paths.bios, chip, files, sizeof(files));
    if (all)
        snprintf(out, size, "%s %s", tr("Found:"), files);
    else if (files[0])
        snprintf(out, size, "%s %s (%s)", tr("Found:"), files, tr("part of it is missing"));
    else
        snprintf(out, size, "%s", tr("Missing"));
}
#elif defined(STATION_NO_BIOS)
/* a system without a BIOS (StubStation's test core); a new system that needs one describes it here, as above */
void app_describe_bios(char *out, size_t size)
{
    snprintf(out, size, "%s", tr("None needed"));
}
#else
void app_describe_bios(char *out, size_t size)
{
    char j[64], u[64], p[64];
    bios_for_region("swanstation_BIOS_PathNTSCJ", j, sizeof(j));
    bios_for_region("swanstation_BIOS_PathNTSCU", u, sizeof(u));
    bios_for_region("swanstation_BIOS_PathPAL", p, sizeof(p));
    snprintf(out, size, "NTSC-J: %s  \xc2\xb7  NTSC-U: %s  \xc2\xb7  PAL: %s", j, u, p);
}
#endif

void app_restart_covers(void)
{
    covers_start(&app.library, &app.paths, &app.global);
    covers_style_loaded = app.global.cover_style;
    covers_download_loaded = app.global.cover_download;
    covers_local_art_loaded = app.global.local_art;
}

static Game dg;                  /* the disc played from the drive, while it is in (see disc_play_frame) */
static Game dp;                  /* a disc put in that is not in the library: its entry on the shelf asks again (see disc_ask_open) */
static bool dp_active, dp_gone;
static bool disc_after_game;
static int dp_removed_mark;
static DiscId dp_id;
static void dp_drop(void);
static bool dg_active, dg_gone;
static int dg_removed_mark;

static bool nfs_rescan_from_mount; /* the rescan that follows a mount does not start another */
static bool nfs_notify;            /* say how the mount went (the player asked for it) */

void app_nfs_notify(void)
{
    nfs_notify = true;
}

/* Settings > Rescan library's count: told once the games are all in, after an NFS share's mount and its scan when
 * there is one (not the count from before it, without the share's games) */
static bool count_pending;

static void toast_game_count(void)
{
    count_pending = false;
    char msg[64];
    snprintf(msg, sizeof(msg), tr(app.library.count == 1 ? "Found %d game" : "Found %d games"), app.library.count);
    app_toast(msg);
}

#define SCAN_ROOTS_MAX (3 + DRIVE_COUNT * 2 * 2 + DRIVE_COUNT * 2 + GAME_FOLDERS_MAX + NFS_MAX_SHARES + NTFSFS_MAX_VOLUMES * 3)
#define SCAN_PATH_MAX (NFS_PATH_MAX > SwanStationPS5_PATH_MAX ? NFS_PATH_MAX : SwanStationPS5_PATH_MAX)

/* The scan that follows an NFS mount lists the shares over the network: it runs on its own thread, into a library of its
 * own, while the shelf keeps the games it had. The main loop takes the result when the thread is done. */
static struct
{
    SDL_Thread *thread;
    SDL_atomic_t done;
    Library lib;
    char paths[SCAN_ROOTS_MAX][SCAN_PATH_MAX];
    const char *roots[SCAN_ROOTS_MAX];
    char index[SwanStationPS5_PATH_MAX];
    int count, nfs_first, shared;
    bool sandboxed;
} scan_async;

static int rescan_thread(void *unused)
{
    (void)unused;
    if (scan_async.sandboxed)
    {
        if (!library_load_index(&scan_async.lib, scan_async.index))
            scan_async.lib.count = 0;
        library_scan_append(&scan_async.lib, scan_async.roots + scan_async.nfs_first, scan_async.shared);
    }
    else
    {
        library_scan(&scan_async.lib, scan_async.roots, scan_async.count);
        if (scan_async.lib.count == 0)
            library_load_index(&scan_async.lib, scan_async.index);
    }
    SDL_AtomicSet(&scan_async.done, 1);
    return 0;
}

static void rescan_async_wait(void)
{
    if (!scan_async.thread)
        return;
    if (scan_async.thread != (SDL_Thread *)1)
        SDL_WaitThread(scan_async.thread, NULL);
    scan_async.thread = NULL;
    SDL_AtomicSet(&scan_async.done, 0);
    library_free(&scan_async.lib);
}

static void rescan_async_start(const char *const *roots, int count, const char *index, int nfs_first, int shared)
{
    for (int i = 0; i < count; ++i)
    {
        str_copy(scan_async.paths[i], sizeof(scan_async.paths[i]), roots[i]);
        scan_async.roots[i] = scan_async.paths[i];
    }
    str_copy(scan_async.index, sizeof(scan_async.index), index);
    scan_async.count = count;
    scan_async.nfs_first = nfs_first;
    scan_async.shared = shared;
    scan_async.sandboxed = app.sandboxed;
    SDL_AtomicSet(&scan_async.done, 0);
    scan_async.thread = SDL_CreateThread(rescan_thread, "library-scan", NULL);
    if (!scan_async.thread)
    {
        scan_async.thread = NULL;
        rescan_thread(NULL);
        scan_async.thread = (SDL_Thread *)1;
    }
}

bool app_library_loading(void)
{
    return app.global.nfs_shares[0] && (nfs_mount_running() || scan_async.thread != NULL || nfs_rescan_from_mount);
}

/* ---------------------------------------------------------------- ids before 0.9.0 */

/* Before 0.9.0 a game without a serial was known by its title alone, so every region's release, revision and hack of a
 * game shared its save states, resume point, own settings, cheats and play records (a European state offered on the
 * American cartridge). Each game is known by its file's name now (library.c, name_id); what was kept under a title
 * moves to the one game of the library with that title. A title several games share (USA and Europe both here) is
 * left as it was: whose it was can't be told; the log names them. Play records are copied to each. */
typedef struct
{
    char legacy[64];
    const char *id;
    int sharing; /* the library's games with this title */
} IdMove;

static int id_move_cmp(const void *a, const void *b)
{
    return strcmp(((const IdMove *)a)->legacy, ((const IdMove *)b)->legacy);
}

static const IdMove *id_move_find(const IdMove *moves, int n, const char *legacy)
{
    IdMove key;
    str_copy(key.legacy, sizeof(key.legacy), legacy);
    return bsearch(&key, moves, (size_t)n, sizeof(IdMove), id_move_cmp);
}

/* <dir>/<legacy>.<rest> -> <dir>/<id>.<rest>, for each title only one game has; how many moved, how many left */
static void id_moves_in(const char *dir, const IdMove *moves, int n, int *moved, int *left)
{
    DIR *d = opendir(dir);
    if (!d)
        return;
    struct dirent *e;
    while ((e = readdir(d)))
    {
        const char *dot = strchr(e->d_name, '.');
        if (!dot || dot == e->d_name || (size_t)(dot - e->d_name) >= sizeof(moves[0].legacy))
            continue;
        char legacy[64];
        snprintf(legacy, sizeof(legacy), "%.*s", (int)(dot - e->d_name), e->d_name);
        const IdMove *m = id_move_find(moves, n, legacy);
        if (!m || !strcmp(m->id, legacy))
            continue;
        if (m->sharing > 1)
        {
            ++*left;
            continue;
        }
        char from[SwanStationPS5_PATH_MAX], to[SwanStationPS5_PATH_MAX], name[300];
        path_join(from, sizeof(from), dir, e->d_name);
        snprintf(name, sizeof(name), "%s%s", m->id, dot);
        path_join(to, sizeof(to), dir, name);
        if (!path_exists(to) && rename(from, to) == 0)
            ++*moved;
    }
    closedir(d);
}

void app_migrate_ids(void)
{
    const Library *lib = &app.library;
    IdMove *moves = lib->count ? calloc((size_t)lib->count, sizeof(IdMove)) : NULL;
    if (!moves)
        return;
    int n = 0;
    for (int i = 0; i < lib->count; ++i)
    {
        const Game *g = &lib->games[i];
        if (g->serial[0] || game_is_bios(g))
            continue;
        library_title_id(g, moves[n].legacy, sizeof(moves[n].legacy));
        moves[n].id = g->id;
        ++n;
    }
    qsort(moves, (size_t)n, sizeof(IdMove), id_move_cmp);
    for (int i = 0; i < n;)
    {
        int k = i;
        while (k < n && !strcmp(moves[k].legacy, moves[i].legacy))
            ++k;
        for (int j = i; j < k; ++j)
            moves[j].sharing = k - i;
        i = k;
    }
    int moved = 0, left = 0;
    char dir[SwanStationPS5_PATH_MAX];
    id_moves_in(app.paths.states, moves, n, &moved, &left);
    path_join(dir, sizeof(dir), app.paths.user, "game-settings");
    id_moves_in(dir, moves, n, &moved, &left);
    path_join(dir, sizeof(dir), app.paths.cheats, "mine");
    id_moves_in(dir, moves, n, &moved, &left);
    path_join(dir, sizeof(dir), app.paths.cheats, "enabled");
    id_moves_in(dir, moves, n, &moved, &left);
    {
        char art[SwanStationPS5_PATH_MAX];
        path_join(art, sizeof(art), app.paths.root, "art");
        DIR *d = opendir(art);
        struct dirent *e;
        while (d && (e = readdir(d)))
            if (e->d_name[0] != '.')
            {
                path_join(dir, sizeof(dir), art, e->d_name);
                int unused = 0;
                id_moves_in(dir, moves, n, &moved, &unused); /* pictures: downloaded again when shared */
            }
        if (d)
            closedir(d);
    }
    /* play records: each game with the title gets them (play time, last played, favourite) */
    int records = 0;
    for (int i = 0; i < n; ++i)
    {
        if (!strcmp(moves[i].legacy, moves[i].id))
            continue;
        const GameStats *old = stats_find(moves[i].legacy);
        if (!old || (!old->seconds && !old->last_played && !old->favorite))
            continue;
        const GameStats copy = *old;
        GameStats *now = stats_get(moves[i].id);
        if (now && !now->seconds && !now->last_played && !now->favorite)
        {
            char id[sizeof(now->id)];
            str_copy(id, sizeof(id), now->id);
            *now = copy;
            str_copy(now->id, sizeof(now->id), id);
            ++records;
        }
    }
    if (records)
    {
        /* the title's record itself, now theirs: gone (unless a game is still known by it) */
        for (int i = 0; i < n; ++i)
        {
            GameStats *old = strcmp(moves[i].legacy, moves[i].id) ? stats_find(moves[i].legacy) : NULL;
            const IdMove *own = old ? id_move_find(moves, n, moves[i].legacy) : NULL;
            bool still = false;
            for (int j = 0; own && j < n && !still; ++j)
                still = !strcmp(moves[j].id, moves[i].legacy);
            if (old && !still)
            {
                old->seconds = 0;
                old->last_played = 0;
                old->favorite = false;
                old->ach_unlocked = -1;
            }
        }
        stats_save_async();
    }
    if (moved || left || records)
        SwanStationPS5_log("library: ids by file name: %d files moved to their game, %d records copied, %d files left "
                           "under a title several games share", moved, records, left);
    if (left)
        for (int i = 0; i < n; ++i)
            if (moves[i].sharing > 1 && (i == 0 || strcmp(moves[i].legacy, moves[i - 1].legacy)))
                SwanStationPS5_log("library: %s: %d games share this title; its old states and settings stay under it",
                                   moves[i].legacy, moves[i].sharing);
    free(moves);
}

static void rescan_async_poll(void)
{
    if (!scan_async.thread || app.game || !SDL_AtomicGet(&scan_async.done))
        return;
    if (scan_async.thread != (SDL_Thread *)1)
        SDL_WaitThread(scan_async.thread, NULL);
    scan_async.thread = NULL;
    SDL_AtomicSet(&scan_async.done, 0);
    library_free(&app.library);
    app.library = scan_async.lib;
    memset(&scan_async.lib, 0, sizeof(scan_async.lib));
    if (dg_active)
        library_add_game(&app.library, &dg);
    if (dp_active)
        library_add_game(&app.library, &dp);
    app_migrate_ids();
    shelf_library_changed();
    app_restart_covers();
    if (count_pending)
        toast_game_count();
}

void app_rescan_report(void)
{
    app_rescan();
    /* a mount that finished before this check (shares already up) has not been rescanned for yet either: its count
     * comes after the share's games are in, not "Found 0 games" before the notice that the share is connected */
    if (nfs_mount_busy())
        count_pending = true; /* told when the share's scan is in (rescan_async_poll), or after its notice */
    else
        toast_game_count();
}

void app_rescan(void)
{
    rescan_async_wait();
    if (app.settings_game)
    {
        /* the games are listed again: the shelf's game may not be the same pointer (or there) any more */
        app_save_settings();
        app.settings_game = NULL;
        app.game_has_own = false;
        app.settings = app.global;
    }
    /* The games folder, then on each drive both <drive>/<name> and <drive>/<name>/games, for our
     * folder name and for the PSXS5 one. YmirStation: ours and YmirPS5's. */
#if defined(SwanStationPS5_CORE_YMIR)
    static const char *const names[] = {"YmirStation", "YmirPS5"};
#else
    static const char *const names[] = {SwanStationPS5_TITLE};
#endif
    const int name_count = (int)(sizeof(names) / sizeof(names[0]));
    static char drive_roots[DRIVE_COUNT * 2 * 2][SwanStationPS5_PATH_MAX];
    static char usb_roots[DRIVE_COUNT * 2][SwanStationPS5_PATH_MAX];
    static char nfs_roots[NFS_MAX_SHARES + NTFSFS_MAX_VOLUMES * 3][NFS_PATH_MAX];
    static char ntfs_points[NTFSFS_MAX_VOLUMES][NTFSFS_PATH_MAX];
    const char *roots[SCAN_ROOTS_MAX];
    int root_count = 0;
    roots[root_count++] = app.paths.games;
#if defined(SwanStationPS5_CORE_YMIR)
    roots[root_count++] = "/data/YmirPS5/games"; /* YmirStation: YmirPS5's games, so a Saturn library already there shows up */
#endif
    int drive_count = 0;
    for (int d = 0; d < DRIVE_COUNT; ++d)
        for (int n = 0; n < name_count; ++n)
        {
            if (d < DRIVE_EXT_COUNT && !drive_usable(d))
                continue;
            char *plain = drive_roots[drive_count++], *games = drive_roots[drive_count++];
            snprintf(plain, SwanStationPS5_PATH_MAX, "%s/%s", drive_paths[d], names[n]);
            snprintf(games, SwanStationPS5_PATH_MAX, "%s/%s/games", drive_paths[d], names[n]);
            roots[root_count++] = plain;
            roots[root_count++] = games;
        }
    /* The system's folder name on every drive at once (/mnt/usb0/md...), as the drive's number changes with the ones
     * plugged in: usb_folder, no longer in Settings (Games folders took its place) but kept as saved, so a name chosen
     * before still finds its games */
    if (app.global.usb_folder[0])
        for (int u = 0; u < DRIVE_COUNT; ++u)
        {
            if (u < DRIVE_EXT_COUNT && !drive_usable(u))
                continue;
            snprintf(usb_roots[u * 2], SwanStationPS5_PATH_MAX, "%s/%s", drive_paths[u], app.global.usb_folder);
            snprintf(usb_roots[u * 2 + 1], SwanStationPS5_PATH_MAX, "%s/%s/games", drive_paths[u], app.global.usb_folder);
            roots[root_count++] = usb_roots[u * 2];
            roots[root_count++] = usb_roots[u * 2 + 1]; /* like <drive>/PSXS5/games: the folder is read the same way */
        }
    /* Settings > System > Games folders: the user's own folders, by their full path ("/data/roms/md", "/mnt/usb0/Sega").
     * One that isn't there (a drive not plugged in) is passed over by the scan. */
    static char folder_roots[GAME_FOLDERS_MAX][SwanStationPS5_PATH_MAX];
    int folder_count = 0;
    for (const char *p = app.global.game_folders; *p && folder_count < GAME_FOLDERS_MAX;)
    {
        const size_t len = strcspn(p, ";");
        if (len && len < SwanStationPS5_PATH_MAX && p[0] == '/')
        {
            memcpy(folder_roots[folder_count], p, len);
            folder_roots[folder_count][len] = '\0';
            roots[root_count++] = folder_roots[folder_count++];
        }
        p += len;
        if (*p == ';')
            ++p;
    }
    /* Settings > System > NFS shares: the ones that are not mounted are tried on their own thread, so a rescan never
     * waits for a server; the library is scanned again (in the main loop) when that is over */
    if (app.global.nfs_shares[0] && !app.game && !nfs_rescan_from_mount)
        nfs_mount_begin(8000);
    const int nfs_first = root_count;
    const int nfs_count = nfs_rescan_from_mount || app.game ? nfs_mount_points(nfs_roots, NFS_MAX_SHARES) : 0;
    int shared_count = nfs_count;
    if (app.global.ntfs_enabled)
    {
        if (!app.game)
            ntfsfs_scan();
        const int volumes = ntfsfs_mount_points(ntfs_points, NTFSFS_MAX_VOLUMES);
        for (int n = 0; n < volumes; ++n)
        {
            if (app.global.usb_folder[0])
            {
                snprintf(nfs_roots[shared_count++], NFS_PATH_MAX, "%s/%s", ntfs_points[n], app.global.usb_folder);
                snprintf(nfs_roots[shared_count++], NFS_PATH_MAX, "%s/%s/games", ntfs_points[n], app.global.usb_folder);
            }
            snprintf(nfs_roots[shared_count++], NFS_PATH_MAX, "%s/" SwanStationPS5_TITLE "/games", ntfs_points[n]);
        }
    }
    for (int n = 0; n < shared_count; ++n)
        roots[root_count++] = nfs_roots[n];
    char index[SwanStationPS5_PATH_MAX];
    path_join(index, sizeof(index), app.paths.root, "library.txt");
    char serials[SwanStationPS5_PATH_MAX];
    path_join(serials, sizeof(serials), app.paths.cache, "serials.tsv");
    library_serial_cache_load(serials);
    char playlists[SwanStationPS5_PATH_MAX];
    path_join(playlists, sizeof(playlists), app.paths.cache, "playlists");
    library_set_playlist_dir(playlists); /* multi-disc games on an NFS share */
    if (nfs_rescan_from_mount && !app.game)
    {
        rescan_async_start(roots, root_count, index, nfs_first, shared_count);
        return;
    }
    /* A rescan with shares to mount: the scan that follows the mount lists every folder, shares and all, so the games
     * already on the shelf stay until it is in, rather than a shelf without the shares' games (often none) meanwhile */
    if (!app.game && app.library.count > 0 && nfs_mount_busy())
        return;
    if (app.sandboxed)
    {
        /* Can't list folders: the sync tool's index is the library. */
        if (!library_load_index(&app.library, index))
            app.library.count = 0;
        library_scan_append(&app.library, roots + nfs_first, shared_count); /* the shares are listed by the app itself */
    }
    else
    {
        library_scan(&app.library, roots, root_count);
        if (app.library.count == 0)
            library_load_index(&app.library, index);
    }
    if (dg_active)
        library_add_game(&app.library, &dg);
    if (dp_active)
        library_add_game(&app.library, &dp);
    app_migrate_ids();
    if (nfs_rescan_from_mount)
        shelf_library_changed(); /* the shares came up on their own: the player stays where they were */
    else
        shelf_show_all();
    app_restart_covers();
}

const Paths *app_paths(void)
{
    return &app.paths;
}

void app_game_config_path(char *out, size_t size, const Game *g)
{
    char dir[SwanStationPS5_PATH_MAX], file[96];
    path_join(dir, sizeof(dir), app.paths.user, "game-settings");
    snprintf(file, sizeof(file), "%.80s.ini", g ? g->id : "none");
    path_join(out, size, dir, file);
}

void app_save_settings(void)
{
    config_save(&app.global, app.paths.config);
    const Game *own_game = app.game ? app.game : app.settings_game;
    if (own_game && app.game_has_own)
    {
        char path[SwanStationPS5_PATH_MAX], dir[SwanStationPS5_PATH_MAX];
        path_join(dir, sizeof(dir), app.paths.user, "game-settings");
        make_dirs(dir);
        app_game_config_path(path, sizeof(path), own_game);
        Settings own = app.settings;
        for (int i = 0; i < SS_OPT_COUNT; ++i)
            if (ss_opt_is_bios(i))
                own.ss_opt[i] = SS_OPTS[i].def; /* there is no BIOS per game: the file does not carry it */
        config_save(&own, path);
    }
    if (app.global.cover_style != covers_style_loaded ||
        app.global.cover_download != covers_download_loaded || app.global.local_art != covers_local_art_loaded)
        app_restart_covers();
}

/* ---------------------------------------------------------------- the screen: 120 Hz and VRR */

/* The package's param.json attribute3 (read before the screen opens): the main package's 524352 asks for VRR, and the
 * PS5 then offers only 60 Hz modes, the TV following each frame; 64 alone (a second package, built only when
 * APP_COMPAT_ATTRIBUTE3 is set) only takes VRR away: the flag for a fixed 120 Hz is not known yet */
static unsigned param_attribute3;
#define VRR_PACKAGE ((param_attribute3 & 0xc0000u) != 0)

bool app_vrr_package(void)
{
    return VRR_PACKAGE;
}

/* What the screen was found to do, remembered in <root>/screen.txt ("hz=120", "vrr=1"): a notice when it changes (another
 * TV, the console's 120 Hz or VRR setting turned on or off). The refresh is known when the screen opens; VRR only once a
 * game runs and its frames are seen to reach the screen at the game's own pace (CycleStation, STATION_VRR). */
static void screen_file(char *out, size_t size)
{
    path_join(out, size, app.paths.root, "screen.txt");
}

static int screen_recalled(const char *key)
{
    char path[SwanStationPS5_PATH_MAX];
    screen_file(path, sizeof(path));
    char value[16] = "";
    return config_peek_string(path, key, value, sizeof(value)) ? atoi(value) : -1;
}

static void screen_remember(int hz, int vrr)
{
    char path[SwanStationPS5_PATH_MAX];
    screen_file(path, sizeof(path));
    const int old_hz = screen_recalled("hz"), old_vrr = screen_recalled("vrr");
    FILE *f = fopen(path, "w");
    if (!f)
        return;
    fprintf(f, "hz=%d\nvrr=%d\n", hz >= 0 ? hz : old_hz, vrr >= 0 ? vrr : old_vrr);
    fclose(f);
}

static void screen_check_rate(void)
{
    const double hz = plat_display_hz();
    if (hz <= 1.0)
        return; /* unknown (no GPU interface) */
    const int now = hz > 100.0 ? 120 : 60, before = screen_recalled("hz");
    SwanStationPS5_log("screen: package attribute3 %u (%s)", param_attribute3,
                       VRR_PACKAGE ? "VRR: 60 Hz modes the TV follows" : param_attribute3 & 0x40u ? "120 Hz, no VRR" : "60 Hz");
    const bool asked = app.global.video_out != 0;
    SwanStationPS5_log("screen: %.2f Hz (%s; last time %s)", hz,
                       asked ? (now == 120 ? "120 Hz asked for and found" : "120 Hz asked for, the screen has none")
                             : "60 Hz chosen",
                       before < 0 ? "unknown" : before == 120 ? "120 Hz" : "60 Hz");
    /* what the screen takes is only logged (and shown in the setup's Screen and sound page), never a notice */
    if (asked || before < 0)
        screen_remember(now, -1);
}

int app_screen_vrr(void)
{
    return screen_recalled("vrr");
}

#if defined(STATION_VRR)
/* a game's frames were seen to reach the screen at its own pace (1) or at the screen's (0): once a session */
static void screen_saw_vrr(bool vrr)
{
    static bool told;
    if (told)
        return;
    told = true;
    const int before = screen_recalled("vrr");
    SwanStationPS5_log("screen: VRR %s (last time %s)", vrr ? "on: the TV follows the game" : "off: a fixed refresh",
                       before < 0 ? "unknown" : before ? "on" : "off");
    screen_remember(-1, vrr);
}
#endif

/* ---------------------------------------------------------------- the update question */

/* After an update the first screen says so: the version now, the settings kept, and where to reset them if something
 * goes wrong (Settings > System > Reset to Factory Settings). X goes on; shown once (the settings then carry the version). */
static bool question_open;
static float question_t;

/* A factory reset also drops every game's own settings. */
static void remove_game_settings(void)
{
    char dir[SwanStationPS5_PATH_MAX], file[SwanStationPS5_PATH_MAX];
    path_join(dir, sizeof(dir), app.paths.user, "game-settings");
    DIR *d = opendir(dir);
    if (!d)
        return;
    struct dirent *e;
    while ((e = readdir(d)))
        if (e->d_name[0] != '.')
        {
            path_join(file, sizeof(file), dir, e->d_name);
            remove(file);
        }
    closedir(d);
}

/* Triangle's answer: the factory's settings, but what describes the console, its drives and network kept (where the
 * games are, the BIOS chosen, the language, the TV's refresh), as an update is unlikely to change what they should be */
static void keep_setup(Settings *d, const Settings *was)
{
    d->language = was->language;
    d->theme = was->theme;
    str_copy(d->nfs_shares, sizeof(d->nfs_shares), was->nfs_shares);
    d->nfs_timeout = was->nfs_timeout;
    d->nfs_whole_disc = was->nfs_whole_disc;
    d->nfs_disc_copies = was->nfs_disc_copies;
    str_copy(d->usb_folder, sizeof(d->usb_folder), was->usb_folder);
    str_copy(d->game_folders, sizeof(d->game_folders), was->game_folders);
    d->ntfs_enabled = was->ntfs_enabled;
    d->install_to_ext = was->install_to_ext;
    memcpy(d->md_bios, was->md_bios, sizeof(d->md_bios));
    memcpy(d->saturn_bios, was->saturn_bios, sizeof(d->saturn_bios));
    d->video_out = was->video_out;
    d->remote = was->remote;
    d->update_check = was->update_check;
    d->cover_download = was->cover_download;
    d->local_art = was->local_art;
    d->test_notice = was->test_notice;
    d->art_logos = was->art_logos;
    d->art_backs = was->art_backs;
    d->art_spines = was->art_spines;
    d->hide_unlicensed = was->hide_unlicensed;
}

static void reset_to_factory(bool keep)
{
    remove_game_settings();
    Settings d;
    config_defaults(&d);
    if (keep)
        keep_setup(&d, &app.global);
    /* the same folders as before (drives kept): the games are the same, no need to list them again */
    const bool same_folders = !strcmp(d.usb_folder, app.global.usb_folder) && !strcmp(d.nfs_shares, app.global.nfs_shares) &&
                              !strcmp(d.game_folders, app.global.game_folders) &&
                              d.ntfs_enabled == app.global.ntfs_enabled;
    d.last_game = app.global.last_game; /* only where the shelf is stays; the rest, language included, is the factory's */
    app.global = d;
    app.settings = d;
    i18n_set(d.language);
    theme_apply(d.theme);
    sfx_configure(d.ui_sound, (d.ui_volume + 1) * 25);
    remote_update(d.remote);
    app_save_settings();
#if defined(STATION_MD)
    app_md_bios_sync();
#endif
    if (same_folders)
    {
        app.settings_game = NULL; /* (every game's own settings are gone) */
        app.game_has_own = false;
        shelf_show_all(); /* the shelf in its factory order and category, the same games */
    }
    else
        app_rescan(); /* the USB folder is back to its own */
    app_toast(keep ? "Factory settings restored; drives, network and BIOS kept" : "Factory settings restored");
    SwanStationPS5_log("settings: factory settings%s", keep ? ", the drives, network, BIOS and language kept" : "");
}

static void reset_question_open(void)
{
    question_open = true;
    question_t = 0.0f;
}

/* true while it is up: the screens below get no buttons. X (or Circle) goes on with the settings as they are */
static bool question_input(uint32_t *pressed)
{
    if (!question_open)
        return false;
    if (*pressed & (BIT(BTN_CROSS) | BIT(BTN_CIRCLE)))
    {
        question_open = false;
        sfx_play(SFX_SELECT);
        app_save_settings(); /* the settings stay; the file now carries this version */
    }
    *pressed = 0;
    return true;
}

/* A card in the middle of the screen over the rest, darkened: an icon, a title, a few lines word-wrapped, and the
 * buttons' answers along its bottom (the first in the theme's colour). `t` (0..1) fades and lifts it in. */
static void draw_card(float t, int icon, const char *title, const char *message, int count, const int *glyphs,
                      const char *const *labels)
{
    const float w = 1320, h = 560, pad = 56, size = 30;
    float x = (plat_width() - w) * 0.5f, y = (plat_height() - h) * 0.5f + (1.0f - t) * 24.0f;
    draw_rect(0, 0, plat_width(), plat_height(), argb_alpha(0xa0000000u, t));
    draw_rrect(x, y, w, h, TH_RADIUS, argb_alpha(TH_PILL_A(0xf8), t));
    icon_draw(icon, x + (w - 64) * 0.5f, y + pad, 64, argb_alpha(TH_FOCUS, t));
    text_draw_fit(x + w * 0.5f, y + pad + 64 + 18, 38, FONT_BOLD, argb_alpha(TH_TEXT, t), ALIGN_CENTER, w - 2 * pad,
                  title);
    /* the message, word-wrapped and centred */
    char line[256];
    float yy = y + pad + 64 + 18 + 38 + 26;
    const char *m = message;
    while (*m && yy < y + h - 130)
    {
        size_t best = 0, i = 0;
        for (;;)
        {
            size_t j = i;
            while (m[j] && m[j] != ' ')
                ++j;
            size_t n = j < sizeof(line) - 1 ? j : sizeof(line) - 1;
            memcpy(line, m, n);
            line[n] = '\0';
            if (best > 0 && text_width(size, FONT_REGULAR, line) > w - 2 * pad)
                break;
            best = n;
            if (!m[j])
                break;
            i = j + 1;
        }
        if (best == 0)
            best = strlen(m) < sizeof(line) - 1 ? strlen(m) : sizeof(line) - 1;
        memcpy(line, m, best);
        line[best] = '\0';
        text_draw(x + w * 0.5f, yy, size, FONT_REGULAR, argb_alpha(TH_TEXT, t), ALIGN_CENTER, line);
        yy += size * 1.45f;
        m += best;
        while (*m == ' ')
            ++m;
    }
    /* the answers, each with its button, centred along the bottom */
    const float hs = 28, gap = hs * 0.4f, space = 56, hy = y + h - pad - hs;
    float widths[4], total = 0;
    for (int i = 0; i < count && i < 4; ++i)
    {
        widths[i] = pad_glyph_width(glyphs[i], hs) + gap + text_width(hs, i ? FONT_REGULAR : FONT_BOLD, labels[i]);
        total += widths[i] + (i ? space : 0);
    }
    float hx = x + (w - total) * 0.5f;
    for (int i = 0; i < count && i < 4; ++i)
    {
        const float gw = pad_glyph_width(glyphs[i], hs);
        draw_pad_glyph(glyphs[i], hx + gw * 0.5f, hy + hs * 0.6f, hs);
        text_draw(hx + gw + gap, hy, hs, i ? FONT_REGULAR : FONT_BOLD, argb_alpha(i ? TH_TEXT : TH_FOCUS, t), ALIGN_LEFT,
                  labels[i]);
        hx += widths[i] + space;
    }
}

static void question_draw(void)
{
    if (!question_open)
        return;
    question_t = fminf(question_t + app.dt * 8.0f, 1.0f);
    char message[512];
    snprintf(message, sizeof(message),
             tr("Current version: %s. Your settings will be imported. If you encounter any problems, please use the "
                "\"Reset to Factory Settings\" option in the Settings -> System menu."),
             SwanStationPS5_VERSION);
    const int glyphs[1] = {GLYPH_CROSS};
    const char *const labels[1] = {tr("Continue")};
    draw_card(question_t, ICON_REFRESH, tr(SwanStationPS5_TITLE " was updated to the latest version!"), message, 1,
              glyphs, labels);
}

/* ---------------------------------------------------------------- confirmations */

/* app_confirm_open: a question over whatever is on screen, X to go ahead (its action runs), Circle to leave it */
static struct
{
    bool open;
    float t;
    int icon;
    char title[128], message[512], yes[64];
    void (*action)(void);
} confirm;

/* the screen's hint bar is left out while a card (draw_card) is up: the card shows the buttons that work */
static bool hints_hidden(void)
{
    return confirm.open || question_open;
}

void app_confirm_open(int icon, const char *title, const char *message, const char *yes, void (*action)(void))
{
    confirm.open = true;
    confirm.t = 0.0f;
    confirm.icon = icon;
    str_copy(confirm.title, sizeof(confirm.title), tr(title));
    str_copy(confirm.message, sizeof(confirm.message), tr(message));
    str_copy(confirm.yes, sizeof(confirm.yes), tr(yes));
    confirm.action = action;
    sfx_play(SFX_SELECT);
}

static bool confirm_input(uint32_t *pressed)
{
    if (!confirm.open)
        return false;
    if (*pressed & BIT(BTN_CROSS))
    {
        confirm.open = false;
        sfx_play(SFX_SELECT);
        if (confirm.action)
            confirm.action();
    }
    else if (*pressed & BIT(BTN_CIRCLE))
    {
        confirm.open = false;
        sfx_play(SFX_BACK);
    }
    *pressed = 0;
    return true;
}

static void confirm_draw(void)
{
    if (!confirm.open)
        return;
    confirm.t = fminf(confirm.t + app.dt * 8.0f, 1.0f);
    const int glyphs[2] = {GLYPH_CROSS, GLYPH_CIRCLE};
    const char *const labels[2] = {confirm.yes, tr("Cancel")};
    draw_card(confirm.t, confirm.icon, confirm.title, confirm.message, 2, glyphs, labels);
}

/* Settings > System > Reset to Factory Settings, once confirmed: every setting the factory's, and from the shelf the
 * setup again, language first (the games, saves and states stay) */
static void factory_reset_confirmed(void)
{
    reset_to_factory(false);
    if (!app.game)
        setup_open(SCREEN_LIBRARY);
}

void app_factory_reset_ask(void)
{
    app_confirm_open(ICON_REFRESH, "Reset to Factory Settings?",
                     "Every setting goes back to how it was when " SwanStationPS5_TITLE " was first installed, and every "
                     "game's own settings are removed. Your games, saves and save states are kept. The setup starts "
                     "again.",
                     "Reset", factory_reset_confirmed);
}

/* ---------------------------------------------------------------- achievements banner */

static bool opened_by_daemon;  /* the disc daemon started the app (payload/discd.c leaves <root>/daemon-launch) */
/* A home-screen forwarder (the PS5 Forwarder Format) starts the app with --rom <path> and maybe --exit-after-game:
 * that game starts at once, and with the flag the app closes when it ends. */
static char launch_rom[SwanStationPS5_PATH_MAX];
static bool exit_after_game;
static bool started_from_argument;
#if defined(STATION_XBASED)
static uint64_t launch_pending_until; /* a reset or a state's game not on the shelf yet (its NFS share still read) */
#endif
static uint64_t app_started_us;

/* Top right, one message at a time: slides in, holds, fades. */
/* A small card bottom right while a counted achievement moves. */
static void draw_tracker(void)
{
    char title[96], progress[24];
    float percent;
    if (!ra_tracker(title, sizeof(title), progress, sizeof(progress), &percent))
        return;
    const float w = 440, h = 92, x = plat_width() - w - 48, y = plat_height() - h - 48;
    draw_rrect(x, y, w, h, TH_RADIUS, TH_CARD_A(0xe8));
    icon_draw(ICON_TROPHY, x + 18, y + 18, 32, TH_GOLD);
    text_draw_fit(x + 62, y + 16, 22, FONT_BOLD, TH_TEXT, ALIGN_LEFT, w - 180, title);
    char right[48];
    snprintf(right, sizeof(right), "%s  %d%%", progress, (int)(percent + 0.5f));
    text_draw(x + w - 20, y + 18, 20, FONT_REGULAR, TH_FOCUS, ALIGN_RIGHT, right);
    float bw = w - 40, k = percent < 0 ? 0 : percent > 100 ? 1 : percent / 100.0f;
    draw_rrect(x + 20, y + 62, bw, 10, 5, TH_PILL);
    if (k > 0)
        draw_rrect(x + 20, y + 62, bw * k < 10 ? 10 : bw * k, 10, 5, TH_GOLD);
}

/* The fast forward / rewind icon of this frame (0: none): draw_speed_icon puts it over everything. */
static int speed_icon;

/* Over everything, last of the frame: the pop-ups, the badges and the rest give way to it while the button is held. */
static void draw_speed_icon(void)
{
    if (app.screen != SCREEN_GAME || !speed_icon)
        return;
    draw_rrect(plat_width() - 110, 30, 80, 60, 30, 0xb0000000u);
    icon_draw(speed_icon, plat_width() - 92, 38, 44, TH_TEXT);
}

/* Where the leaderboard timers start, top left: under the FPS counter when it shows. */
static float timers_top(void)
{
    return app.settings.show_fps ? 92.0f : 24.0f;
}

/* The badges of the achievements whose challenge is up (their Trigger flag), top right, one below the other, for as long as they are. They are
 * drawn before the pop-ups, so a pop-up that comes up covers them while it lasts. */
static void draw_challenges(void)
{
    RaChallenge list[8];
    const int n = ra_challenges(list, 8);
    if (!n)
        return;
    const float size = 56, gap = 16, x = plat_width() - 28 - size; /* the right edge */
    for (int i = 0; i < n; ++i)
    {
        const float y = 28 + i * (size + gap); /* the top corner, one below the other */
        draw_rrect(x - 4, y - 4, size + 8, size + 8, 12, TH_CARD_A(0xe0));
        PlatTexture *badge = ra_badge(list[i].id, list[i].badge_url);
        if (badge)
            plat_draw_texture(badge, x, y, size, size, 0xffffffffu, false);
        else
            icon_draw(ICON_TROPHY, x + 8, y + 8, 40, TH_GOLD);
    }
}

/* The live timer or value of the leaderboard attempts in progress, top left (under the FPS counter when it shows). */
static void draw_lb_trackers(void)
{
    RaLbTracker list[4];
    const int n = ra_lb_trackers(list, 4);
    for (int i = 0; i < n; ++i)
    {
        const float w = text_width(30, FONT_BOLD, list[i].display) + 40, h = 48;
        const float x = 24, y = timers_top() + i * (h + 10);
        draw_rrect(x, y, w, h, 24, TH_CARD_A(0xe0));
        text_draw(x + w * 0.5f, y + 8, 30, FONT_BOLD, TH_TEXT, ALIGN_CENTER, list[i].display);
    }
}

/* Splits `s` into lines no wider than max_w, at its own line breaks and at spaces (or between characters when a word is wider, as in Japanese).
 * Returns how many lines were filled; what does not fit in max_lines is dropped. */
#define WRAP_LINE 200
static int wrap_lines(const char *s, float size, int weight, float max_w, char out[][WRAP_LINE], int max_lines)
{
    int n = 0, len = 0, space = -1;
    char line[WRAP_LINE];
    line[0] = '\0';
    for (const char *p = s; *p && n < max_lines;)
    {
        const unsigned char b = (unsigned char)*p;
        if (b == '\n')
        {
            memcpy(out[n++], line, (size_t)len + 1); /* a break the text asks for */
            len = 0;
            line[0] = '\0';
            space = -1;
            ++p;
            continue;
        }
        int c = b < 0x80 ? 1 : (b & 0xE0) == 0xC0 ? 2 : (b & 0xF0) == 0xE0 ? 3 : 4;
        if (len + c >= WRAP_LINE)
            break;
        memcpy(line + len, p, (size_t)c);
        len += c;
        line[len] = '\0';
        if (b == ' ')
            space = len - 1;
        if (len > c && text_width(size, weight, line) > max_w)
        {
            int cut = space > 0 ? space : len - c;
            int rest = space > 0 ? space + 1 : len - c;
            memcpy(out[n], line, (size_t)cut);
            out[n++][cut] = '\0';
            memmove(line, line + rest, (size_t)(len - rest) + 1);
            len -= rest;
            space = -1;
            for (int i = 0; i < len; ++i)
                if (line[i] == ' ')
                    space = i;
        }
        p += c;
    }
    if (len > 0 && n < max_lines)
    {
        memcpy(out[n], line, (size_t)len + 1);
        ++n;
    }
    return n;
}

static void draw_achievement(void)
{
    const bool nostalgia = app.game && app.global.nostalgia && app.screen == SCREEN_GAME;
    if (app.screen == SCREEN_GAME && app.global.ra_tracker && !nostalgia)
        draw_tracker();
    if (app.screen == SCREEN_GAME && app.global.ra_challenges && !nostalgia)
        draw_challenges();
    if (app.screen == SCREEN_GAME && app.global.ra_lb_tracker && !nostalgia && ra_hardcore())
        draw_lb_trackers();
    static char title[96], detail[192];
    static uint64_t shown_at;
    const uint64_t length = 4500000;
    static bool showing;
    static unsigned badge_id;
    static PlatTexture *popup_badge;
    uint64_t now = plat_ticks_us();
    if (!showing || now > shown_at + length)
    {
        showing = ra_next_message(title, sizeof(title), detail, sizeof(detail), &badge_id);
        if (!showing)
            return;
        /* pop-ups off: messages that arrive during play are dropped, not shown */
        if ((!app.global.ra_popups || nostalgia) && app.screen == SCREEN_GAME)
        {
            showing = false;
            return;
        }
        shown_at = now;
        plat_texture_free(popup_badge);
        popup_badge = badge_id ? ra_badge_cached(badge_id) : NULL;
        if (badge_id && app.global.ra_popups && app.global.ra_popup_sound)
            sfx_play_notification();
    }
    float t = (float)(now - shown_at) / 1e6f, total = length / 1e6f;
    float in = t < 0.25f ? t / 0.25f : 1.0f, out = total - t < 0.4f ? (total - t) / 0.4f : 1.0f;
    float a = in < out ? in : out, slide = (1.0f - in) * (1.0f - in) * 80.0f;
    if (app.global.ra_popup_style == 1)
    {
        /* compact: a line at the top, two when it does not fit */
        char line[300], rows[2][WRAP_LINE];
        snprintf(line, sizeof(line), "%s  \xc2\xb7  %s", title, detail);
        const float room = plat_width() - 200 - 80;
        int n = wrap_lines(line, 22, FONT_REGULAR, room, rows, 2);
        float lw = text_width(22, FONT_REGULAR, line) + 90;
        if (n > 1 || lw > plat_width() - 200)
            lw = plat_width() - 200;
        float lh = 52 + (n > 1 ? (n - 1) * 28 : 0);
        float lx = (plat_width() - lw) * 0.5f, ly = 24 - slide * 0.5f;
        draw_rrect(lx, ly, lw, lh, n > 1 ? TH_RADIUS_SMALL : 26, argb_alpha(TH_CARD_A(0xf0), a));
        if (popup_badge)
            plat_draw_texture(popup_badge, lx + 18, ly + 11, 30, 30, argb_alpha(0xffffffffu, a), false);
        else
            icon_draw(ICON_TROPHY, lx + 18, ly + 11, 30, argb_alpha(TH_GOLD, a));
        for (int i = 0; i < n; ++i)
            text_draw_fit(lx + 60, ly + 13 + i * 28, 22, FONT_REGULAR, argb_alpha(TH_TEXT, a), ALIGN_LEFT, lw - 80,
                          rows[i]);
        return;
    }
    if (app.global.ra_popup_style == 2)
    {
        /* big trophy, in the middle */
        char rows[3][WRAP_LINE];
        int n = wrap_lines(detail, 22, FONT_REGULAR, 700, rows, 3);
        float bw = 760, bh = 300 + (n > 1 ? (n - 1) * 28 : 0), bx = (plat_width() - bw) * 0.5f,
              by = (plat_height() - bh) * 0.5f - 40 + slide * 0.4f;
        draw_rrect(bx, by, bw, bh, TH_RADIUS, argb_alpha(TH_CARD_A(0xf0), a));
        draw_circle(bx + bw * 0.5f, by + 92, 62, argb_alpha(0xff2a2410u, a));
        if (popup_badge)
            plat_draw_texture(popup_badge, bx + bw * 0.5f - 55, by + 37, 110, 110, argb_alpha(0xffffffffu, a), false);
        else
            icon_draw(ICON_TROPHY, bx + bw * 0.5f - 44, by + 48, 88, argb_alpha(TH_GOLD, a));
        text_draw_fit(bx + bw * 0.5f, by + 176, 34, FONT_BOLD, argb_alpha(TH_TEXT, a), ALIGN_CENTER, bw - 60, title);
        for (int i = 0; i < n; ++i)
            text_draw_fit(bx + bw * 0.5f, by + 230 + i * 28, 22, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, a), ALIGN_CENTER,
                          bw - 60, rows[i]);
        return;
    }
    char rows[3][WRAP_LINE];
    int n = wrap_lines(detail, 22, FONT_REGULAR, 660 - 140, rows, 3);
    const float w = 660, h = 116 + (n > 1 ? (n - 1) * 28 : 0), x = plat_width() - w - 48 + slide, y = 48;
    draw_rrect(x, y, w, h, TH_RADIUS, argb_alpha(TH_CARD_A(0xf0), a));
    draw_rrect(x + 18, y + 18, 80, 80, TH_RADIUS_SMALL, argb_alpha(0xff2a2410u, a));
    if (popup_badge)
        plat_draw_texture(popup_badge, x + 18, y + 18, 80, 80, argb_alpha(0xffffffffu, a), false);
    else
        icon_draw(ICON_TROPHY, x + 30, y + 30, 56, argb_alpha(TH_GOLD, a));
    text_draw_fit(x + 120, y + 20, 30, FONT_BOLD, argb_alpha(TH_TEXT, a), ALIGN_LEFT, w - 140, title);
    for (int i = 0; i < n; ++i)
        text_draw_fit(x + 120, y + 66 + i * 28, 22, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, a), ALIGN_LEFT, w - 140,
                      rows[i]);
}

/* ---------------------------------------------------------------- game start/stop */

static void draw_timer(void);

static bool speed_changed; /* fast forward or rewind: not the game's normal speed */

static BlackFramePhase black_frame_phase;

#if defined(STATION_XBASED)
/* ChihiroStation: from the boot until the game's first picture, a card at the bottom with a moving bar (xbased
 * says nothing of how far along it is: it reads the disc as the game asks) */
bool xbased_retro_chihiro_booting(void);

static void draw_core_loading(void)
{
    static uint64_t since;
    if (!xbased_retro_chihiro_booting())
    {
        since = 0;
        return;
    }
    const uint64_t now = plat_ticks_us();
    if (!since)
        since = now;
    const float t = (now - since) / 1e6f;
    if (t < 0.6f)
        return; /* (a quick start shows none) */
    const float a = fminf((t - 0.6f) / 0.3f, 1.0f);
    const float w = 520, h = 96, x = plat_width() * 0.5f - w * 0.5f, y = plat_height() - h - 72;
    draw_rrect(x, y, w, h, TH_RADIUS, argb_alpha(TH_CARD_A(0xe8), a));
    char line[64];
    snprintf(line, sizeof(line), "%s  %d s", tr("Loading the game..."), (int)t);
    text_draw(x + 28, y + 22, 26, FONT_BOLD, argb_alpha(TH_TEXT, a), ALIGN_LEFT, line);
    const float bx = x + 28, by = y + h - 30, bw = w - 56, seg = bw * 0.28f;
    draw_rrect(bx, by, bw, 8, 4, argb_alpha(0x40ffffffu, a));
    const float phase = fmodf(t * 0.6f, 1.0f), sx = bx - seg + (bw + seg) * phase;
    const float l = fmaxf(sx, bx), r = fminf(sx + seg, bx + bw);
    if (r > l)
        draw_rrect(l, by, r - l, 8, 4, argb_alpha(TH_FOCUS | 0xff000000u, a));
}
#endif

void app_draw_game(uint8_t dim)
{
#if defined(STATION_EMBEDDED)
    /* the host's game, paused under its in-game menu: its picture as it was */
    if (embedded_menu)
    {
        draw_rect(0, 0, (float)plat_width(), (float)plat_height(), 0xff000000u);
        if (embedded_backdrop)
            plat_draw_texture(embedded_backdrop, 0, 0, (float)plat_width(), (float)plat_height(), 0xffffffffu, true);
        if (dim < 255)
            draw_rect(0, 0, (float)plat_width(), (float)plat_height(), argb_alpha(0xff000000u, 1.0f - dim / 255.0f));
        return;
    }
#endif
    int w, h, fmt;
    size_t pitch;
    bool fresh;
#if defined(STATION_VB) && defined(STATION_VR)
    /* with PS VR2 on, the 3D is the headset's: the TV in 2D (Settings locks the 3D view meanwhile) */
    host_vb_view(app.global.vr_enabled ? 0 /* STEREO_VIEW_2D */ : app.settings.vb_view, app.settings.vb_colour);
#elif defined(STATION_VB)
    host_vb_view(app.settings.vb_view, app.settings.vb_colour);
#elif defined(STATION_STEREO)
    /* the 3D games' view on the TV; with PS VR2 on, 2D (the 3D is the headset's) */
    host_stereo_view(app.global.vr_enabled ? 0 : app.settings.vb_view);
#endif
    const void *pixels = host_frame(&w, &h, &pitch, &fmt, &fresh);
    if (pixels && fresh)
        plat_upload_game(pixels, w, h, pitch, fmt, app.settings.upscale, app.settings.upscale_filter);
    else if (!pixels && fresh && w > 0)
        plat_upload_game_gpu(w, h); /* the core rendered through Vulkan */
    Settings view = app.settings;
    if (bezel_shown(&view))
        view.border = 0; /* the bezel's window is the full-height 4:3 picture */

    /* around the picture: black, the current background, or a TV */
    int gx, gy, gw, gh;
    plat_game_rect(&gx, &gy, &gw, &gh);
    if (view.border && !bezel_shown(&view) && gw > 0 && gw < plat_width() - 8)
    {
        float k = dim / 255.0f;
        if (view.border == 1)
        {
            shelf_backdrop();
            draw_rect(0, 0, plat_width(), plat_height(), argb_alpha(0xff000000u, 0.45f + 0.55f * (1 - k)));
        }
        else
        {
            /* a 90s TV: dark room, plastic body, recessed screen, a power light */
            draw_rect(0, 0, plat_width(), plat_height(), argb_lerp(0xff000000u, 0xff0c0d14u, k));
            draw_rrect(gx - 74, gy - 58, gw + 148, gh + 130, 56, argb_lerp(0xff000000u, 0xff26262du, k));
            draw_rrect(gx - 34, gy - 58, gw + 68, 8, 4, argb_lerp(0xff000000u, 0xff36363fu, k));
            draw_rrect(gx - 26, gy - 24, gw + 52, gh + 48, 34, argb_lerp(0xff000000u, 0xff0e0e11u, k));
            draw_circle(gx + gw + 30, gy + gh + 44, 7, argb_lerp(0xff000000u, 0xff3cd070u, k));
            text_draw(gx + gw * 0.5f, gy + gh + 32, 22, FONT_BOLD, argb_lerp(0xff000000u, 0xff5a5a66u, k),
                      ALIGN_CENTER, SwanStationPS5_TITLE);
        }
    }
    plat_set_colour(view.brightness, view.colour, view.sharpen);
    plat_set_fsr(app.settings.fsr);
    {
        double core_hz = host_fps();
        double speed = app.fps > 1.0f && core_hz > 1.0 ? app.fps * 100.0 / core_hz : 100.0;
        plat_set_framegen(app.settings.framegen == 2 ? 3 : app.settings.framegen, core_hz, speed, !speed_changed);
    }
    plat_draw_game(&view, play_widescreen_active() ? 16.0f / 9.0f : host_aspect(), dim);
    bezel_draw(&view, dim);
    if (app.screen == SCREEN_GAME)
    {
#if !defined(STATION_STEREO) /* (StereoStation's: Gearsystem draws it into each eye's picture) */
        controls_draw_crosshair(&app.settings, gx, gy, gw, gh); /* the app draws it: every core, every style */
#endif
        draw_timer();
#if defined(STATION_XBASED)
        draw_core_loading();
#endif
    }
}

/* Is there a BIOS file (any .bin) in dir? When the folder can't be listed (sandboxed mode) we can't tell: yes. */
static bool bios_dir_has_bin(const char *dir)
{
    DIR *d = opendir(dir);
    if (!d)
        return true;
    bool found = false;
    struct dirent *e;
    while (!found && (e = readdir(d)))
        found = str_icmp(path_ext(e->d_name), "bin") == 0 || str_icmp(path_ext(e->d_name), "zip") == 0; /* a zip: its files count (host_bios_path) */
    closedir(d);
    return found;
}

/* Is there a BIOS file (any .bin) in bios/? */
static bool bios_file_present(void)
{
    return bios_dir_has_bin(app.paths.bios);
}

/* Also support the BIOS folders of PSXS5 and of the other homebrew (PPSA99248): used when ours has no BIOS file and one of
 * those has. */
static void bios_use_legacy_dir(void)
{
#if defined(SwanStationPS5_CORE_YMIR)
    static const char *const legacy[] = {"/data/YmirPS5/bios"}; /* YmirStation: YmirPS5's Saturn BIOS */
#else
    static const char *const legacy[] = {""}; /* none */
#endif
    if (bios_dir_has_bin(app.paths.bios) || !legacy[0][0])
        return;
    for (size_t i = 0; i < sizeof(legacy) / sizeof(legacy[0]); ++i)
    {
        DIR *d = opendir(legacy[i]);
        if (!d) /* missing or can't be listed: nothing proves it holds a BIOS */
            continue;
        closedir(d);
        if (!bios_dir_has_bin(legacy[i]))
            continue;
        str_copy(app.paths.bios, sizeof(app.paths.bios), legacy[i]);
        SwanStationPS5_log("bios: none in our bios folder, using %s", legacy[i]);
        return;
    }
}

/* A libcrypt game (most PAL discs) needs its .sbi file beside the disc image, with the image's name. The package holds
 * them (assets/sbi_files/<serial>.sbi: patches, from psxdatacenter): when the disc has none, its copy is put there. */

/* Spyro: Year of the Dragon and CTR have two pressings under one serial, each with its own .sbi: they are told apart by
 * the CRC-32 of the first .bin of the disc (Redump's). */
static const struct
{
    const char *serial;
    uint32_t crc;
    const char *file;
} SBI_BY_CRC[] = {
    {"SCES-02105", 0xf21229a3u, "SCES-02105_NoEDC.sbi"}, /* CTR, original */
    {"SCES-02105", 0x2a98762fu, "SCES-02105_EDC.sbi"},   /* CTR, Platinum */
    {"SCES-02835", 0x5d3785eeu, "SCES-02835_v1.0.sbi"},  /* Spyro, original */
    {"SCES-02835", 0x9bcfefe1u, "SCES-02835_v1.1.sbi"},  /* Spyro, Platinum */
};

/* CRC-32 of a file; `permille` (0..1000) says how far it is, for the bar */
static bool crc32_of_file(const char *path, uint32_t *out, SDL_atomic_t *permille)
{
    static uint32_t table[256];
    if (!table[1])
        for (uint32_t i = 0; i < 256; ++i)
        {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k)
                c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    fseek(f, 0, SEEK_END);
    long total = ftell(f);
    fseek(f, 0, SEEK_SET);
    static uint8_t buf[256 * 1024];
    uint32_t crc = 0xffffffffu;
    size_t n;
    long done = 0;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
    {
        for (size_t i = 0; i < n; ++i)
            crc = table[(crc ^ buf[i]) & 0xff] ^ (crc >> 8);
        done += (long)n;
        SDL_AtomicSet(permille, total > 0 ? (int)(done * 1000 / total) : 0);
    }
    fclose(f);
    *out = ~crc;
    return true;
}

/* The disc's first .bin: the image itself, or the first FILE of its .cue (beside it) */
static bool first_bin_of(const char *image, char *bin, size_t size)
{
    const char *ext = path_ext(image);
    if (!strcasecmp(ext, "bin"))
    {
        str_copy(bin, size, image);
        return true;
    }
    if (strcasecmp(ext, "cue"))
        return false;
    FILE *f = fopen(image, "rb");
    if (!f)
        return false;
    char line[512], name[SwanStationPS5_PATH_MAX] = "";
    while (fgets(line, sizeof(line), f))
    {
        const char *p = line;
        while (*p == ' ' || *p == '\t')
            ++p;
        if (strncasecmp(p, "FILE", 4))
            continue;
        const char *q = strchr(p, '"'), *e = q ? strchr(q + 1, '"') : NULL;
        if (!e)
            break;
        size_t len = (size_t)(e - q - 1);
        if (len < sizeof(name))
        {
            memcpy(name, q + 1, len);
            name[len] = '\0';
        }
        break;
    }
    fclose(f);
    if (!name[0])
        return false;
    str_copy(bin, size, image);
    char *slash = strrchr(bin, '/');
    size_t dir = slash ? (size_t)(slash - bin) + 1 : 0;
    if (dir + strlen(name) >= size)
        return false;
    strcpy(bin + dir, name);
    return true;
}

/* The CRC-32 runs in a thread, with a bar on screen meanwhile; the game starts when it is done */
static struct
{
    bool active;
    SDL_atomic_t done, permille;
    bool ok;
    uint32_t crc;
    char bin[SwanStationPS5_PATH_MAX], serial[16], target[SwanStationPS5_PATH_MAX];
    int game;
    bool resume;
} SC;
static int sbi_checked_game = -1; /* its CRC was read: start it, whatever the result was */

static int sbi_crc_thread(void *unused)
{
    (void)unused;
    SC.ok = crc32_of_file(SC.bin, &SC.crc, &SC.permille);
    SDL_AtomicSet(&SC.done, 1);
    return 0;
}

/* The copy that matches the CRC-32, once it is known */
static void sbi_finish(void)
{
    char name[64], source[SwanStationPS5_PATH_MAX];
    if (!SC.ok)
        return;
    for (size_t i = 0; i < sizeof(SBI_BY_CRC) / sizeof(SBI_BY_CRC[0]); ++i)
    {
        if (strcmp(SBI_BY_CRC[i].serial, SC.serial) || SBI_BY_CRC[i].crc != SC.crc)
            continue;
        snprintf(name, sizeof(name), "sbi_files/%s", SBI_BY_CRC[i].file);
        plat_asset_path(source, sizeof(source), name);
        file_copy(source, SC.target);
        return;
    }
}

/* false when the CRC-32 is being read: the game starts when it is done */
static bool sbi_prepare(int index, bool resume)
{
    const Game *g = &app.library.games[index];
    if (index == sbi_checked_game)
    {
        sbi_checked_game = -1;
        return true;
    }
    if (SC.active || !g->serial[0] || !strcasecmp(path_ext(g->path), "m3u"))
        return !SC.active;
    char target[SwanStationPS5_PATH_MAX], name[64], source[SwanStationPS5_PATH_MAX];
    str_copy(target, sizeof(target), g->path);
    char *slash = strrchr(target, '/'), *dot = strrchr(target, '.');
    if (!dot || (slash && dot < slash) || (size_t)(dot - target) + 5 > sizeof(target))
        return true;
    strcpy(dot, ".sbi");
    FILE *have = fopen(target, "rb");
    if (have)
    {
        fclose(have);
        return true;
    }
    snprintf(name, sizeof(name), "sbi_files/%s.sbi", g->serial);
    plat_asset_path(source, sizeof(source), name);
    if (file_copy(source, target))
        return true;
    /* a serial with two pressings: the disc's CRC-32 says which */
    bool listed = false;
    for (size_t i = 0; i < sizeof(SBI_BY_CRC) / sizeof(SBI_BY_CRC[0]); ++i)
        listed |= !strcmp(SBI_BY_CRC[i].serial, g->serial);
    if (!listed || !first_bin_of(g->path, SC.bin, sizeof(SC.bin)))
        return true;
    str_copy(SC.serial, sizeof(SC.serial), g->serial);
    str_copy(SC.target, sizeof(SC.target), target);
    SC.game = index;
    SC.resume = resume;
    SC.ok = false;
    SDL_AtomicSet(&SC.done, 0);
    SDL_AtomicSet(&SC.permille, 0);
    SDL_Thread *t = SDL_CreateThread(sbi_crc_thread, "sbi-crc", NULL);
    if (!t)
        return true; /* no thread: no patch, the box says why the game does not start */
    SDL_DetachThread(t);
    SC.active = true;
    return false;
}

/* Every frame while it runs: the buttons stay out of the screens below; when it is done, the game starts */
static bool sbi_check_input(uint32_t *pressed)
{
    if (!SC.active)
        return false;
    *pressed = 0;
    if (SDL_AtomicGet(&SC.done))
    {
        SC.active = false;
        sbi_finish();
        sbi_checked_game = SC.game;
        app_start_game(SC.game, SC.resume);
    }
    return true;
}

/* The bar, as the one that comes up when O is held to close the app: a panel with the message and the progress */
static void sbi_check_draw(void)
{
    if (!SC.active)
        return;
    const char *msg = tr("Extracting the CRC-32 to try to apply the LibCrypt patch...");
    float w = text_width(26, FONT_REGULAR, msg) + 96, h = 84;
    float x = (plat_width() - w) * 0.5f, y = plat_height() - 300;
    float p = SDL_AtomicGet(&SC.permille) / 1000.0f;
    draw_rrect(x, y, w, h, TH_RADIUS_SMALL, 0xf0000000u | (TH_PILL & 0xffffffu));
    text_draw(plat_width() * 0.5f, y + 12, 26, FONT_REGULAR, TH_TEXT, ALIGN_CENTER, msg);
    draw_rrect(x + 32, y + 56, w - 64, 12, 6, TH_DIVIDER);
    draw_rrect(x + 32, y + 56, fmaxf(12.0f, (w - 64) * fminf(p, 1.0f)), 12, 6, TH_FOCUS);
}

/* The disc import (Settings > System > SwanStationPS5 > Import disc, or a disc put in the drive on the shelf): while it
 * runs the buttons stay out of every screen and nothing can cancel it; when it ends the result is shown and the
 * library looks for the new game */
static char handled_discs[16][24]; /* discs already dealt with since the app opened: each one starts once */
static int handled_count;
static bool auto_launch;           /* the import was started by a disc being put in: start the game when it is done */

static bool disc_handled(const char *key)
{
    for (int i = 0; i < handled_count; ++i)
        if (!strcmp(handled_discs[i], key))
            return true;
    return false;
}

static void disc_mark_handled(const char *key)
{
    if (key[0] && !disc_handled(key) && handled_count < 16)
        str_copy(handled_discs[handled_count++], sizeof(handled_discs[0]), key);
}

/* One of the files in the game's folder carries the disc's "[key]": a disc of a game with several, installed beside
 * the others */
static bool folder_has_disc(const Game *g, const char *tag)
{
    DIR *d = opendir(g->folder);
    bool found = false;
    struct dirent *e;
    while (d && !found && (e = readdir(d)))
        if (strstr(e->d_name, tag))
        {
            const char *ext = path_ext(e->d_name);
            found = !str_icmp(ext, "cue") || !str_icmp(ext, "chd") || !str_icmp(ext, "iso") || !str_icmp(ext, "pbp") ||
                    !str_icmp(ext, "ecm") || !str_icmp(ext, "mds");
        }
    if (d)
        closedir(d);
    return found;
}

/* The game for a disc key in the library: its serial, the "[key]" the installation put in the folder's or the file's
 * name, or a disc of it that was installed beside the first */
static int find_game_by_key(const char *key)
{
    char tag[32];
    snprintf(tag, sizeof(tag), "[%s]", key);
    for (int i = 0; i < app.library.count; ++i)
    {
        const Game *g = &app.library.games[i];
        if ((g->serial[0] && !strcasecmp(g->serial, key)) || strstr(g->path, tag))
            return i;
    }
    for (int i = 0; i < app.library.count; ++i)
        if (folder_has_disc(&app.library.games[i], tag))
            return i;
    return -1;
}

/* Which disc of the game's playlist (.m3u) is the one put in: 0 for the first. -1 when it is not a playlist. */
static int disc_index_in_playlist(const Game *g, const char *key)
{
    if (str_icmp(path_ext(g->path), "m3u") != 0)
        return -1;
    FILE *f = fopen(g->path, "r");
    if (!f)
        return -1;
    char tag[32], line[SwanStationPS5_PATH_MAX];
    snprintf(tag, sizeof(tag), "[%s]", key);
    int index = 0, found = -1;
    while (found < 0 && fgets(line, sizeof(line), f))
    {
        line[strcspn(line, "\r\n")] = '\0';
        if (!line[0] || line[0] == '#')
            continue;
        if (strstr(line, tag))
            found = index;
        ++index;
    }
    fclose(f);
    return found;
}

/* The first game started in a session the disc daemon opened goes straight in: no animation, no click. Anything after
 * that, or in a session the player opened, plays as usual. */
static bool daemon_direct_boot(void)
{
    static bool used;
    if (used || !opened_by_daemon || plat_ticks_us() - app_started_us > 90000000u)
        return false;
    used = true;
    return true;
}

/* Starts the game on the disc that was put in */
static void play_from_disc(int game, const char *key)
{
    host_set_initial_disc(disc_index_in_playlist(&app.library.games[game], key));
    if (!shelf_play_game(game, daemon_direct_boot()))
        SwanStationPS5_log("disc: the game could not be started from the shelf");
}

/* what went wrong, in a box that stays until X */
static const char *import_why(DiscImportState s)
{
    static const char *const WHY[] = {
        [DI_NO_DRIVE] = "No CD drive was found. Plug the USB CD drive into the console and try again.",
        [DI_NO_DISC] = "The CD drive has no disc ready. Put in a disc, wait for it to spin up and try again.",
        [DI_NOT_PS1] = "This disc is not a PS1 game: its first track is not data or it has no readable volume. Nothing was installed.",
        [DI_UNREADABLE] = "The disc has too many sectors that cannot be read, so the installation was stopped and what was copied was deleted. Clean the disc or try another copy.",
        [DI_DRIVE_LOST] = "The disc or the drive was removed during the installation. What was copied was deleted.",
        [DI_WRITE_FAILED] = "The game could not be written to the games folder. Check that there is free space and try again.",
        [DI_STALLED] = "The installation was stopped: the CD drive did not read anything for 30 seconds. The disc may be dirty, scratched or badly burned. Clean it and try again; what was copied was deleted.",
    };
    return WHY[s];
}

/* Play from disc (the answer to a disc put in): the disc in the drive is read into memory and its game is on the
 * shelf, started by itself, for as long as the disc is in. It is a Game of its own (not in any folder): the library
 * gets it back after a rescan, and it goes when the disc is taken out (or, if it is being played, when that ends). */
static const char *play_why(DiscImportState s)
{
    switch (s)
    {
    case DI_DRIVE_LOST: return "The disc or the drive was removed before the game could be read.";
    case DI_WRITE_FAILED: return "There is not enough memory to read the disc.";
    default: return import_why(s);
    }
}

static void disc_game_id(const DiscId *id, char *out, size_t size)
{
    if (id->serial[0])
    {
        str_copy(out, size, id->serial);
        return;
    }
    size_t w = 0;
    for (const char *p = id->title; *p && w + 1 < size; ++p)
        out[w++] = isalnum((unsigned char)*p) ? *p : '_';
    out[w] = '\0';
}

static void dg_make(void)
{
    const DiscId *id = discplay_id();
    memset(&dg, 0, sizeof(dg));
    str_copy(dg.title, sizeof(dg.title), id->title);
    str_copy(dg.serial, sizeof(dg.serial), id->serial);
    str_copy(dg.path, sizeof(dg.path), discplay_path());
    str_copy(dg.folder, sizeof(dg.folder), "/discplay");
    const char *base = strrchr(dg.path, '/');
    str_copy(dg.disc_name, sizeof(dg.disc_name), base ? base + 1 : dg.path);
    char *dot = strrchr(dg.disc_name, '.');
    if (dot)
        *dot = '\0';
    disc_game_id(id, dg.id, sizeof(dg.id));
    dg.discs = 1;
}

static void dg_drop(void)
{
    SwanStationPS5_log("disc: '%s' is gone: its game leaves the library", dg.title);
    library_remove_path(&app.library, dg.path);
    discplay_stop();
    dg_active = dg_gone = false;
    shelf_library_changed();
}

/* Every frame: the disc read for the game is ready (start it), failed (say why) or went away (drop its game) */
static void disc_play_frame(void)
{
    const DiscPlayState st = discplay_state();
    if (st == DP_FAILED)
    {
        const DiscImportState why = discplay_error();
        discplay_stop();
        app_message_box(play_why(why));
        return;
    }
    if (!dg_active && st == DP_READY && app.screen == SCREEN_LIBRARY && !app.game && shelf_idle() && !box_open &&
        !SC.active)
    {
        dg_make();
        char key[24];
        str_copy(key, sizeof(key), discplay_id()->key);
        dp_drop();
        if (!library_add_game(&app.library, &dg))
        {
            discplay_stop();
            return;
        }
        dg_active = true;
        dg_gone = false;
        dg_removed_mark = discwatch_removed();
        app_restart_covers();
        shelf_show_all();
        SwanStationPS5_log("disc: '%s' (%s) is read into memory and starts from the disc", dg.title, key);
        play_from_disc(app.library.count - 1, key);
        return;
    }
    if (!dg_active)
        return;
    if (!dg_gone && (discwatch_removed() != dg_removed_mark || discplay_lost()))
        dg_gone = true;
    if (dg_gone && !app.game && app.screen == SCREEN_LIBRARY && shelf_idle() && !SC.active)
        dg_drop();
}

/* The disc is being identified: the buttons stay out of the screens below, and a panel says so */
static bool play_input(uint32_t *pressed)
{
    if (discplay_state() != DP_PREPARING)
        return false;
    *pressed = 0;
    return true;
}

static void play_draw(void)
{
    if (discplay_state() != DP_PREPARING)
        return;
    const char *msg = tr("Reading the disc...");
    float w = text_width(26, FONT_REGULAR, msg) + 96, h = 84;
    float x = (plat_width() - w) * 0.5f, y = plat_height() - 300;
    draw_rrect(x, y, w, h, TH_RADIUS_SMALL, 0xf0000000u | (TH_PILL & 0xffffffu));
    text_draw(plat_width() * 0.5f, y + 28, 26, FONT_REGULAR, TH_TEXT, ALIGN_CENTER, msg);
}

#define CANCEL_HOLD 2.0f /* seconds O is held to cancel an import, as to close the app */
static float cancel_hold;

static bool import_input(uint32_t *pressed)
{
    DiscImportState s = discimport_state();
    if (s == DI_IDLE)
        return false;
    uint32_t was_pressed = *pressed;
    *pressed = 0;
    if (s == DI_RUNNING)
    {
        discimport_check_stall(); /* no progress for 30 seconds: it is given up and the next frame says why */
        /* O: a tap only says how to cancel; holding it (like closing the app) cancels */
        static bool armed;
        const bool circle = (app.pads[app_nav_pad()].buttons & BIT(BTN_CIRCLE)) != 0;
        if (was_pressed & BIT(BTN_CIRCLE))
        {
            armed = true;
            app_toast("Hold {Circle} to cancel the installation.");
        }
        if (circle && armed)
        {
            cancel_hold += app.dt;
            if (cancel_hold >= CANCEL_HOLD)
            {
                cancel_hold = 0.0f;
                armed = false;
                discimport_cancel();
            }
        }
        else
        {
            cancel_hold = 0.0f;
            armed = false;
        }
        return true;
    }
    cancel_hold = 0.0f;
    char msg[160], key[24];
    str_copy(key, sizeof(key), discimport_key());
    disc_mark_handled(key); /* whatever happened, the same disc does not start it again by itself */
    bool launch = auto_launch;
    auto_launch = false;
    switch (s)
    {
    case DI_OK: /* no notice: the game appears on the shelf, and starts by itself if a disc put in began this */
        msg[0] = '\0';
        dp_drop();
        app_rescan();
        break;
    case DI_OK_INCOMPLETE:
        snprintf(msg, sizeof(msg), tr("Installed with %d unreadable sectors: %s"), discimport_bad(), discimport_title());
        dp_drop();
        app_rescan();
        break;
    case DI_ALREADY:
        snprintf(msg, sizeof(msg), tr("Already in your games: %s"), discimport_title());
        dp_drop();
        app_rescan();
        break;
    default: break;
    }
    if (s == DI_CANCELLED)
    {
        discimport_ack();
        app_toast("Installation cancelled.");
        return true;
    }
    if (s != DI_OK && s != DI_OK_INCOMPLETE && s != DI_ALREADY)
    {
        discimport_ack();
        app_message_box(import_why(s));
        return true;
    }
    discimport_ack();
    if (msg[0])
        app_toast_for(msg, 6.0f);
    if (launch) /* a disc put in on the shelf: the game starts by itself once it is in */
    {
        int game = find_game_by_key(key);
        if (game >= 0)
            play_from_disc(game, key);
    }
    return true;
}

/* The disc daemon (payload/discd.c) and the app share the drive: the app writes the time into <root>/app-alive every
 * couple of seconds, so the daemon leaves the drive to it; and the daemon writes <root>/disc-busy while it installs a
 * disc without the app, so the app leaves it alone and keeps its hands off the half-written files. */
static bool stamp_is_fresh(const char *name, int within)
{
    char path[SwanStationPS5_PATH_MAX];
    path_join(path, sizeof(path), app.paths.root, name);
    FILE *f = fopen(path, "r");
    long long t = 0;
    if (!f)
        return false;
    int got = fscanf(f, "%lld", &t);
    fclose(f);
    long long now = (long long)time(NULL);
    return got == 1 && now >= t && now - t <= within;
}

/* The stamps on a thread of their own: writing app-alive (every 2 s) and opening disc-busy (every frame) on the main
 * loop made a game frame late every 2 s (7-10 ms in the disc part, CycleStation's log). The thread writes app-alive
 * only while the main loop keeps turning (it ticks main_tick), so a hung app still looks gone to the daemon. */
static SDL_atomic_t stamps_busy, stamps_main_tick;
static SDL_Thread *stamps_thread;
static int stamps_run(void *arg)
{
    (void)arg;
    int last_tick = -1;
    for (unsigned n = 0;; ++n)
    {
        SDL_AtomicSet(&stamps_busy, stamp_is_fresh("disc-busy", 10));
        if (n % 4 == 0)
        {
            const int tick = SDL_AtomicGet(&stamps_main_tick);
            if (tick != last_tick)
            {
                last_tick = tick;
                char path[SwanStationPS5_PATH_MAX];
                path_join(path, sizeof(path), app.paths.root, "app-alive");
                FILE *f = fopen(path, "w");
                if (f)
                {
                    fprintf(f, "%lld\n", (long long)time(NULL));
                    fclose(f);
                }
            }
        }
        SDL_Delay(500);
    }
    return 0;
}

static bool daemon_installing(void)
{
    if (!stamps_thread)
        return stamp_is_fresh("disc-busy", 10);
    return SDL_AtomicGet(&stamps_busy) != 0;
}

static void write_alive_stamp(void)
{
    static bool tried;
    SDL_AtomicAdd(&stamps_main_tick, 1);
    if (tried && !stamps_thread)
    {
        static uint64_t last_us;
        const uint64_t now = plat_ticks_us();
        if (last_us && now - last_us < 2000000)
            return;
        last_us = now;
        char path[SwanStationPS5_PATH_MAX];
        path_join(path, sizeof(path), app.paths.root, "app-alive");
        FILE *f = fopen(path, "w");
        if (f)
        {
            fprintf(f, "%lld\n", (long long)time(NULL));
            fclose(f);
        }
        return;
    }
    if (tried)
        return;
    tried = true;
    SDL_AtomicSet(&stamps_busy, stamp_is_fresh("disc-busy", 10));
    stamps_thread = SDL_CreateThread(stamps_run, "stamps", NULL);
    if (stamps_thread)
        SDL_DetachThread(stamps_thread); /* the pointer stays as a sign the thread runs; it is never waited for */
    else /* no thread: written here every 2 s as before */
        SwanStationPS5_log("stamps: no thread (%s), written on the main loop", SDL_GetError());
}

/* A disc put in the drive: one that is not in the library asks how to play it (from the disc, or copied first); one that
 * is there is shown on the shelf and asks whether to start it. Nothing starts by itself. */
static struct
{
    bool open;
    bool known;
    int sel;
    int game;
    int removed_mark;
    float t;
    DiscId id;
} dq;

static int dp_index(void)
{
    if (!dp_active)
        return -1;
    for (int i = 0; i < app.library.count; ++i)
        if (!strcmp(app.library.games[i].path, dp.path))
            return i;
    return -1;
}

static void dp_make(const DiscId *id)
{
    memset(&dp, 0, sizeof(dp));
    str_copy(dp.title, sizeof(dp.title), id->title);
    str_copy(dp.serial, sizeof(dp.serial), id->serial);
    snprintf(dp.path, sizeof(dp.path), "/discpending/%s", id->key);
    str_copy(dp.folder, sizeof(dp.folder), "/discpending");
    str_copy(dp.disc_name, sizeof(dp.disc_name), id->key);
    disc_game_id(id, dp.id, sizeof(dp.id));
    dp.discs = 1;
    dp_id = *id;
}

static void dp_drop(void)
{
    if (!dp_active)
        return;
    library_remove_path(&app.library, dp.path);
    dp_active = dp_gone = false;
    shelf_library_changed();
}

static void disc_ask_close(void)
{
    dq.open = false;
}

static void disc_ask_open(const DiscId *id, int game)
{
    memset(&dq, 0, sizeof(dq));
    dq.open = true;
    dq.known = game >= 0;
    dq.game = game;
    dq.id = *id;
    dq.removed_mark = discwatch_removed();
}

/* X on the entry of a disc that is not in the library: the question again. True when the game was that entry. */
bool app_disc_pending(int index)
{
    if (!dp_active || index < 0 || index >= app.library.count || strcmp(app.library.games[index].path, dp.path))
        return false;
    if (dq.open || discimport_state() != DI_IDLE || discplay_state() != DP_IDLE)
        return true;
    disc_ask_open(&dp_id, -1);
    return true;
}

static bool disc_ask_input(uint32_t *pressed)
{
    if (!dq.open)
        return false;
    if (discwatch_removed() != dq.removed_mark)
    {
        disc_ask_close();
        return false;
    }
    if (!dq.known && (*pressed & (BIT(BTN_LEFT) | BIT(BTN_RIGHT))))
    {
        dq.sel ^= 1;
        sfx_play(SFX_CLICK);
    }
    else if (*pressed & BIT(BTN_CROSS))
    {
        const DiscId id = dq.id;
        const bool known = dq.known;
        const int sel = dq.sel;
        disc_ask_close();
        if (known)
        {
            int game = find_game_by_key(id.key);
            if (game >= 0)
            {
                host_set_initial_disc(disc_index_in_playlist(&app.library.games[game], id.key));
                if (!shelf_start_game(game))
                    SwanStationPS5_log("disc: the game could not be started from the shelf");
            }
        }
        else if (sel == 0)
        {
            if (!discplay_start())
                SwanStationPS5_log("disc: the disc could not be read for playing");
        }
        else
        {
            char ext_games[SwanStationPS5_PATH_MAX];
            auto_launch = discimport_start(app.global.install_to_ext && drives_ext_games(ext_games, sizeof(ext_games)) ? ext_games : app.paths.games);
        }
    }
    else if (*pressed & BIT(BTN_CIRCLE))
    {
        disc_ask_close();
        sfx_play(SFX_BACK);
    }
    *pressed = 0;
    return true;
}

static void disc_ask_wrap(const char *m, float x, float y, float size, float width, uint32_t color)
{
    char line[256];
    while (*m)
    {
        size_t best = 0, i = 0;
        for (;;)
        {
            size_t j = i;
            while (m[j] && m[j] != ' ')
                ++j;
            size_t n = j < sizeof(line) - 1 ? j : sizeof(line) - 1;
            memcpy(line, m, n);
            line[n] = '\0';
            if (best > 0 && text_width(size, FONT_REGULAR, line) > width)
                break;
            best = n;
            if (!m[j])
                break;
            i = j + 1;
        }
        if (best == 0)
            best = strlen(m) < sizeof(line) - 1 ? strlen(m) : sizeof(line) - 1;
        memcpy(line, m, best);
        line[best] = '\0';
        text_draw(x, y, size, FONT_REGULAR, color, ALIGN_CENTER, line);
        y += size * 1.45f;
        m += best;
        while (*m == ' ')
            ++m;
    }
}

static void disc_ask_card(float x, float y, float w, float h, bool sel, const char *title, const char *l1, const char *l2, float a)
{
    draw_rrect(x, y, w, h, TH_RADIUS, argb_alpha(sel ? TH_ROW_SELECTED : TH_PILL, a));
    if (sel)
        draw_rrect_outline(x, y, w, h, TH_RADIUS, 3, argb_alpha(TH_FOCUS, a));
    text_draw_fit(x + w * 0.5f, y + 22, 32, FONT_BOLD, argb_alpha(TH_TEXT, a), ALIGN_CENTER, w - 32, title);
    text_draw_fit(x + w * 0.5f, y + 78, 24, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, a), ALIGN_CENTER, w - 32, l1);
    text_draw_fit(x + w * 0.5f, y + 78 + 34, 24, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, a), ALIGN_CENTER, w - 32, l2);
}

static void disc_ask_draw(void)
{
    if (!dq.open)
        return;
    dq.t = fminf(dq.t + app.dt * 8.0f, 1.0f);
    const float a = dq.t, w = 940, h = dq.known ? 540 : 640, pad = 48, cs = 190;
    float x = (plat_width() - w) * 0.5f, y = (plat_height() - h) * 0.5f + (1.0f - a) * 24.0f;
    draw_rect(0, 0, plat_width(), plat_height(), argb_alpha(0xa0000000u, a));
    draw_rrect(x, y, w, h, TH_RADIUS, argb_alpha(TH_PILL_A(0xf8), a));

    PlatTexture *cover = NULL;
    const int cover_game = dq.known ? dq.game : dp_index();
    if (cover_game >= 0 && cover_game < app.library.count)
        cover = shelf_cover_or_none(cover_game);
    else
        cover = shelf_no_cover();
    draw_rrect(x + pad, y + pad, cs, cs, TH_RADIUS_SMALL, argb_alpha(TH_DIVIDER, a));
    if (cover)
    {
        int tw, th;
        plat_texture_size(cover, &tw, &th);
        float k = fminf(cs / (float)tw, cs / (float)th), dw = tw * k, dh = th * k;
        plat_draw_texture(cover, x + pad + (cs - dw) * 0.5f, y + pad + (cs - dh) * 0.5f, dw, dh, argb_alpha(0xffffffffu, a), true);
    }

    const char *drive = tr("Disc in the drive");
    const float ds = 22, is = 36;
    float dw = text_width(ds, FONT_REGULAR, drive);
    icon_draw(ICON_DISC, x + w - pad - dw - is - 10, y + pad - 4, is, argb_alpha(TH_FOCUS, a));
    text_draw(x + w - pad, y + pad + 2, ds, FONT_REGULAR, argb_alpha(TH_HINT, a), ALIGN_RIGHT, drive);

    const float tx = x + pad + cs + 32, tw = x + w - pad - tx;
    text_draw_fit(tx, y + pad + 62, 38, FONT_BOLD, argb_alpha(TH_TEXT, a), ALIGN_LEFT, tw, dq.id.title);
    if (dq.id.serial[0])
        text_draw(tx, y + pad + 118, 22, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, a), ALIGN_LEFT, dq.id.serial);

    float yy = y + pad + cs + 40;
    const float hs = 28, gap = hs * 0.4f;
    if (dq.known)
    {
        disc_ask_wrap(tr("This game is already in your games. Do you want to start it?"), x + w * 0.5f, yy, 30, w - 2 * pad,
                      argb_alpha(TH_TEXT, a));
        const char *yes = tr("Start"), *no = tr("Cancel");
        const float gw1 = pad_glyph_width(GLYPH_CROSS, hs), gw2 = pad_glyph_width(GLYPH_CIRCLE, hs);
        const float w1 = gw1 + gap + text_width(hs, FONT_BOLD, yes), w2 = gw2 + gap + text_width(hs, FONT_REGULAR, no);
        const float space = 56, hy = y + h - pad - hs;
        float hx = x + (w - (w1 + space + w2)) * 0.5f;
        draw_pad_glyph(GLYPH_CROSS, hx + gw1 * 0.5f, hy + hs * 0.6f, hs);
        text_draw(hx + gw1 + gap, hy, hs, FONT_BOLD, argb_alpha(TH_FOCUS, a), ALIGN_LEFT, yes);
        hx += w1 + space;
        draw_pad_glyph(GLYPH_CIRCLE, hx + gw2 * 0.5f, hy + hs * 0.6f, hs);
        text_draw(hx + gw2 + gap, hy, hs, FONT_REGULAR, argb_alpha(TH_TEXT, a), ALIGN_LEFT, no);
        return;
    }
    text_draw(x + w * 0.5f, yy, 28, FONT_REGULAR, argb_alpha(TH_TEXT, a), ALIGN_CENTER, tr("How do you want to play it?"));
    const float cg = 24, cw = (w - 2 * pad - cg) * 0.5f, ch = 150, cy = yy + 46;
    disc_ask_card(x + pad, cy, cw, ch, dq.sel == 0, tr("Play from disc"), tr("Starts right now."), tr("The disc stays in the drive."), a);
    disc_ask_card(x + pad + cw + cg, cy, cw, ch, dq.sel == 1, tr("Copy to storage"), tr("A few minutes, then it plays."),
                  tr("After that the disc can come out."), a);
    const float fs = 24, hy = y + h - pad - fs;
    const int dirs[2] = {GLYPH_LEFT, GLYPH_RIGHT};
    const char *l1 = tr("Choose"), *l2 = tr("Select"), *l3 = tr("Cancel");
    const float w1 = hint_combo_width(dirs, 2, l1, fs), w2 = pad_glyph_width(GLYPH_CROSS, fs) + fs * 0.35f + text_width(fs, FONT_REGULAR, l2),
                w3 = pad_glyph_width(GLYPH_CIRCLE, fs) + fs * 0.35f + text_width(fs, FONT_REGULAR, l3), sp = 40;
    float hx = x + (w - (w1 + w2 + w3 + 2 * sp)) * 0.5f;
    hx += draw_hint_combo(hx, hy, dirs, 2, '/', l1, fs, argb_alpha(TH_HINT, a)) + sp;
    hx += draw_hint(hx, hy, GLYPH_CROSS, l2, fs, argb_alpha(TH_HINT, a)) + sp;
    draw_hint(hx, hy, GLYPH_CIRCLE, l3, fs, argb_alpha(TH_HINT, a));
}

/* Every frame: on the shelf, a disc newly put in the USB CD drive asks what to do with it */
static void disc_auto_frame(void)
{
    write_alive_stamp();
#if defined(SwanStationPS5_STATION)
    /* YmirStation: copying and playing discs from the USB drive reads PS1 discs only: the drive is left alone */
    discwatch_set_active(false);
    return;
#endif
    if (dp_active && !dp_gone && discwatch_removed() != dp_removed_mark)
        dp_gone = true;
    if (dp_gone && !dq.open && !app.game && app.screen == SCREEN_LIBRARY && shelf_idle() && !SC.active)
        dp_drop();
    disc_play_frame();
    const bool daemon_busy = daemon_installing();
    discwatch_pause(daemon_busy); /* the daemon is at the drive */
    if (daemon_busy)
        return;
    /* a disc taken out forgets that it was handled: put back, it asks again. One left in does not ask twice. */
    static int removed_seen;
    if (discwatch_removed() != removed_seen)
    {
        removed_seen = discwatch_removed();
        handled_count = 0;
    }
    bool free_for_disc = app.screen == SCREEN_LIBRARY && !app.game && shelf_idle() && !dq.open &&
                         discimport_state() == DI_IDLE && discplay_state() == DP_IDLE && !box_open && !SC.active;
    discwatch_set_active(free_for_disc);
    DiscId id;
    if (!free_for_disc || !discwatch_take(&id) || disc_handled(id.key))
        return;
    disc_mark_handled(id.key);
    int game = find_game_by_key(id.key);
    const bool after = disc_after_game && plat_ticks_us() - app_started_us < 15000000u;
    const bool ask = app.global.disc_ask && !after;
    SwanStationPS5_log("disc: '%s' (%s) put in: %s", id.title, id.key, game >= 0 ? "it is in the library, asking whether to start it" : "asking how to play it");
    if (game >= 0)
        shelf_show_game(game);
    else
    {
        dp_drop();
        dp_make(&id);
        if (library_add_game(&app.library, &dp))
        {
            dp_active = true;
            dp_gone = false;
            dp_removed_mark = discwatch_removed();
            app_restart_covers();
            shelf_show_all();
            shelf_show_game(dp_index());
        }
    }
    disc_after_game = false;
    if (ask)
        disc_ask_open(&id, game);
}

static void import_draw(void)
{
    static Eta eta;
    static int eta_next;
    static long eta_left_s;
    static double eta_at;
    const double now = SDL_GetTicks() / 1000.0;
    if (discimport_state() != DI_RUNNING)
    {
        eta = (Eta){0};
        eta_next = 0;
        eta_left_s = -1;
        return;
    }
    const char *title = discimport_title();
    char msg[200];
    if (title[0])
        snprintf(msg, sizeof(msg), tr("Installing %s..."), title);
    else
        str_copy(msg, sizeof(msg), tr("Installing..."));
    PlatTexture *cover = (PlatTexture *)discimport_cover();
    if (!cover && discimport_cover_none())
        cover = (PlatTexture *)shelf_no_cover(); /* as on the shelf: assets/nocover.png */
    /* a fixed size, so the card does not change while the disc is identified and the cover arrives */
    const float ch = 200, cw = ch, text_w = 760;
    float w = text_w + cw + 32 + 64, h = ch + 64;
    float x = (plat_width() - w) * 0.5f, y = plat_height() - h - 140;
    float p = discimport_permille() / 1000.0f;
    char pct[16];
    snprintf(pct, sizeof(pct), "%d%%", discimport_permille() / 10);
    if (discimport_dumping() && title[0])
    {
        if (eta_next == 0)
        {
            eta.prev_time = now;
            eta_next = 5;
            eta_left_s = -1;
        }
        else if (discimport_permille() / 10 >= eta_next)
        {
            long l = eta_left(&eta, p, now, discimport_total_sectors());
            if (l >= 0)
            {
                eta_left_s = l;
                eta_at = now;
            }
            while (eta_next <= discimport_permille() / 10)
                eta_next += 5;
        }
    }
    draw_rrect(x, y, w, h, TH_RADIUS_SMALL, 0xf0000000u | (TH_PILL & 0xffffffu));
    draw_rrect(x + 32, y + 32, cw, ch, TH_RADIUS_SMALL, TH_DIVIDER);
    if (cover)
    {
        int tw, th;
        plat_texture_size(cover, &tw, &th);
        float k = fminf(cw / (float)tw, ch / (float)th), dw = tw * k, dh = th * k;
        plat_draw_texture(cover, x + 32 + (cw - dw) * 0.5f, y + 32 + (ch - dh) * 0.5f, dw, dh, 0xffffffffu, true);
    }
    const float tx = x + 32 + cw + 32, tw_area = x + w - 32 - tx;
    text_draw_fit(tx, y + 44, 30, FONT_BOLD, TH_TEXT, ALIGN_LEFT, tw_area, msg);
    float bar_w = tw_area - 90;
    draw_rrect(tx, y + 108, bar_w, 12, 6, TH_DIVIDER);
    draw_rrect(tx, y + 108, fmaxf(12.0f, bar_w * fminf(p, 1.0f)), 12, 6, TH_FOCUS);
    text_draw(tx + tw_area, y + 94, 26, FONT_REGULAR, TH_TEXT, ALIGN_RIGHT, pct);
    if (eta_left_s >= 0)
    {
        long sec = (long)(eta_left_s - (now - eta_at) + 2) / 5 * 5;
        char when[64];
        if (sec < 5)
            sec = 5;
        if (sec >= 60)
            snprintf(when, sizeof(when), tr("%ld min %ld s left"), sec / 60, sec % 60);
        else
            snprintf(when, sizeof(when), tr("%ld s left"), sec);
        text_draw(tx, y + 138, 24, FONT_REGULAR, TH_TEXT_DIM, ALIGN_LEFT, when);
    }
    {
        const char *games = discimport_games_dir();
        char where[64], drive[24];
        if (strncmp(games, "/mnt/", 5) == 0)
        {
            str_copy(drive, sizeof(drive), games);
            char *slash = strchr(drive + 5, '/');
            if (slash)
                *slash = '\0';
        }
        else
            str_copy(drive, sizeof(drive), "/data");
        snprintf(where, sizeof(where), tr("Installing to: %s"), drive);
        text_draw(tx, y + 172, 24, FONT_REGULAR, TH_TEXT_DIM, ALIGN_LEFT, where);
    }
    /* bottom right: how to cancel */
    const char *cancel = tr("Cancel (hold)");
    const float cancel_w = text_width(22, FONT_REGULAR, cancel);
    text_draw(x + w - 32, y + h - 58, 22, FONT_REGULAR, TH_TEXT_DIM, ALIGN_RIGHT, cancel);
    draw_pad_glyph(GLYPH_CIRCLE, x + w - 32 - cancel_w - 26, y + h - 46, 28);
    if (cancel_hold > 0.3f)
    {
        /* O held: a bar fills up to the cancel, as when closing the app */
        const char *cmsg = tr("Keep holding to cancel the installation...");
        float cwid = text_width(26, FONT_REGULAR, cmsg) + 96, chgt = 84;
        float cx = (plat_width() - cwid) * 0.5f, cy = y - chgt - 24;
        draw_rrect(cx, cy, cwid, chgt, TH_RADIUS_SMALL, 0xf0000000u | (TH_PILL & 0xffffffu));
        text_draw(plat_width() * 0.5f, cy + 12, 26, FONT_REGULAR, TH_TEXT, ALIGN_CENTER, cmsg);
        draw_rrect(cx + 32, cy + 56, cwid - 64, 12, 6, TH_DIVIDER);
        draw_rrect(cx + 32, cy + 56, fmaxf(12.0f, (cwid - 64) * fminf(cancel_hold / CANCEL_HOLD, 1.0f)), 12, 6,
                   TH_DANGER);
    }
}

static void crop_ratio_text(char *out, size_t size, float r)
{
    static const struct
    {
        int w, h;
    } COMMON[] = {{4, 3}, {16, 9}, {3, 2}, {1, 1}, {5, 4}, {8, 7}, {2, 1}, {21, 9}, {10, 7}, {16, 10}, {19, 9}};
    for (size_t i = 0; i < sizeof(COMMON) / sizeof(COMMON[0]); ++i)
        if (fabsf(r * COMMON[i].h / COMMON[i].w - 1.0f) < 0.01f)
        {
            snprintf(out, size, "%d:%d", COMMON[i].w, COMMON[i].h);
            return;
        }
    snprintf(out, size, "%.2f:1", r);
}

static const char *menu_combo_hint(void)
{
    if (app.global.menu_hold == 0)
        return app.global.menu_combo == 1   ? "Press {L3} + {R3} to open the game menu."
               : app.global.menu_combo == 2 ? "Press {Options} + {Touchpad} to open the game menu."
                                            : "Press {Touchpad} + {R3} to open the game menu.";
    return app.global.menu_combo == 1   ? "Hold {L3} + {R3} to open the game menu."
           : app.global.menu_combo == 2 ? "Hold {Options} + {Touchpad} to open the game menu."
                                        : "Hold {Touchpad} + {R3} to open the game menu.";
}

#if defined(STATION_GAME_HELP)
/* ---------------------------------------------------------------- the buttons' help as a game starts */

/* Settings > Controls > Help when a game starts: a panel at the bottom left, fading in and out (Supermodel-PS5's) */
static uint32_t help_start, help_until;

static void game_help_show(void)
{
    static const float SECONDS[] = {0, 3, 5, 10, 15};
    const int k = app.global.game_help >= 0 && app.global.game_help < 5 ? app.global.game_help : 2;
    help_start = SDL_GetTicks();
    help_until = k ? help_start + (uint32_t)(SECONDS[k] * 1000.0f) : 0;
}

static void game_help_draw(void)
{
    const uint32_t now = SDL_GetTicks();
    if (!help_until || app.screen != SCREEN_GAME || !app.game)
        return;
    if (now >= help_until)
    {
        help_until = 0;
        return;
    }
    static const char *const COMBOS[] = {"{Touchpad} + {R3}", "{L3} + {R3}", "{Options} + {Touchpad}"};
    char menu[96];
    const char *combo = COMBOS[app.global.menu_combo >= 0 && app.global.menu_combo < 3 ? app.global.menu_combo : 1];
    if (app.global.menu_hold)
        snprintf(menu, sizeof(menu), "%s %s", combo, tr("(hold)"));
    else
        str_copy(menu, sizeof(menu), combo);
    const char *lines[5][2] = {{menu, tr("Game menu")}, {"{Touchpad}", tr("Insert coin")}, {"{Options}", tr("Start")}};
    int n = 3;
#if defined(STATION_TEST_MENU)
    /* Enable Test Menu on for the game (the game menu): the D-pad's up is Test, its down Service; off, R3 is Service */
    if (app_test_menu_on())
    {
        lines[n][0] = "{Up}", lines[n++][1] = tr("Test menu");
        lines[n][0] = "{Down}", lines[n++][1] = tr("Service");
    }
#if !defined(STATION_CHIHIRO) /* (ChihiroStation's Service is the D-pad's alone) */
    else
        lines[n][0] = "{R3}", lines[n++][1] = tr("Service");
#endif
#else
    static char test[48];
    snprintf(test, sizeof(test), "{Up} %s", tr("(hold)")); /* the core's TestButton: D-pad up held a second */
    lines[n][0] = test, lines[n++][1] = tr("Test menu");
#if defined(STATION_CHIHIRO)
    static char service[48];
    snprintf(service, sizeof(service), "{Down} %s", tr("(hold)")); /* ChihiroStation: Service on the D-pad, not R3 */
    lines[n][0] = service, lines[n++][1] = tr("Service");
#else
    lines[n][0] = "{R3}", lines[n++][1] = tr("Service");
#endif
#endif
    const float shown = (now - help_start) / 1000.0f, left = (help_until - now) / 1000.0f;
    const float a = left < 0.4f ? left / 0.4f : shown < 0.25f ? shown / 0.25f : 1.0f;
    const float size = 26.0f, line = 42.0f, pad = 24.0f, gap = 28.0f;
    float key_w = 0, name_w = 0;
    for (int i = 0; i < n; ++i)
    {
        key_w = fmaxf(key_w, text_width(size, FONT_BOLD, lines[i][0]));
        name_w = fmaxf(name_w, text_width(size, FONT_REGULAR, lines[i][1]));
    }
    const float w = pad * 2 + key_w + gap + name_w, h = pad * 2 + line * n - (line - size);
    const float x = 48.0f, y = (float)plat_height() - 48.0f - h;
    draw_set_glyph_alpha(a);
    draw_rrect(x, y, w, h, 18.0f, argb_alpha(0xe0181c24u, a));
    for (int i = 0; i < n; ++i)
    {
        const float ly = y + pad + i * line;
        text_draw(x + pad, ly, size, FONT_BOLD, argb_alpha(theme.focus | 0xff000000u, a), ALIGN_LEFT, lines[i][0]);
        text_draw(x + pad + key_w + gap, ly, size, FONT_REGULAR, argb_alpha(0xffffffffu, a), ALIGN_LEFT, lines[i][1]);
    }
    draw_set_glyph_alpha(1.0f);
}
#endif

#if defined(STATION_ARCADE_SETS)
/* ---------------------------------------------------------------- a game on an NFS share: copied first */

/* A game on an NFS share is copied to the console before it starts, with its parent's set, the BIOS and the shared
 * sets it takes files from (cores/odin/odin_libretro.cpp, retro_odinstation_sets_of): Odin reads its files whole as it
 * builds the board, and the shelf shows how far the copy is instead of a frozen picture (NaomiStation's too: a
 * cartridge game's sets, src/core/naomi_games.c, arcade_sets_of). The copies go in
 * <cache>/nfs-game, which keeps the last game's only: starting it again copies nothing. */
static bool copy_file(const char *from, const char *to, EmbedProgressFn progress, void *user, char *error, size_t size);
#if defined(STATION_ODIN)
int odin_retro_odinstation_sets_of(const char *list_path, const char *name, char *out, size_t size);
#else
int arcade_sets_of(const char *name, char *out, size_t size); /* src/core/naomi_games.c, chihiro_games.c */
#endif

#define NFS_COPY_SETS 12

static struct
{
    bool active;                       /* the screen shows the copy */
    int index;                         /* the game, when it is done */
    bool resume;
    bool start;                        /* all copied: the game starts in this frame's drawing (nfs_copy_draw) */
    char dir[SwanStationPS5_PATH_MAX]; /* the share's folder of the game */
    char sets[NFS_COPY_SETS][64];      /* file names: <set>.zip */
    int count, at;
    char ready[SwanStationPS5_PATH_MAX]; /* the copy of the game, for app_start_game */
    uint64_t last_done;
    uint32_t last_move;
    /* the thread's */
    SDL_atomic_t busy, finished, ok, stop, done_kb, total_kb;
    char why[480];
} nc;

static bool nfs_copy_progress(uint64_t done, uint64_t total, void *user)
{
    (void)user;
    SDL_AtomicSet(&nc.done_kb, (int)(done >> 10));
    SDL_AtomicSet(&nc.total_kb, (int)(total >> 10));
    return !SDL_AtomicGet(&nc.stop);
}

static char nc_from[SwanStationPS5_PATH_MAX], nc_to[SwanStationPS5_PATH_MAX];

static int nfs_copy_thread(void *unused)
{
    (void)unused;
    const bool ok = copy_file(nc_from, nc_to, nfs_copy_progress, NULL, nc.why, sizeof(nc.why));
    SDL_AtomicSet(&nc.ok, ok);
    SDL_AtomicSet(&nc.finished, 1);
    SDL_AtomicSet(&nc.busy, 0);
    return 0;
}

static void nfs_copy_folder(char *out, size_t size)
{
    path_join(out, size, app.paths.cache, "nfs-game");
}

/* The next set that is on the share: its copy begun. False when none is left. */
static bool nfs_copy_next(void)
{
    char folder[SwanStationPS5_PATH_MAX];
    nfs_copy_folder(folder, sizeof(folder));
    for (; nc.at < nc.count; ++nc.at)
    {
        snprintf(nc_from, sizeof(nc_from), "%s/%s", nc.dir, nc.sets[nc.at]);
        struct stat st;
        if (stat(nc_from, &st) != 0 || !S_ISREG(st.st_mode))
        {
            SwanStationPS5_log("nfs copy: %s isn't on the share", nc.sets[nc.at]);
            continue; /* a set the console has (the BIOS folder), or one the game runs without */
        }
        snprintf(nc_to, sizeof(nc_to), "%s/%s", folder, nc.sets[nc.at]);
        SDL_AtomicSet(&nc.finished, 0);
        SDL_AtomicSet(&nc.ok, 0);
        SDL_AtomicSet(&nc.stop, 0);
        SDL_AtomicSet(&nc.done_kb, 0);
        SDL_AtomicSet(&nc.total_kb, (int)((uint64_t)st.st_size >> 10));
        nc.why[0] = '\0';
        nc.last_done = 0;
        nc.last_move = SDL_GetTicks();
        SDL_AtomicSet(&nc.busy, 1);
        SDL_Thread *t = SDL_CreateThread(nfs_copy_thread, "nfs copy", NULL);
        if (!t)
        {
            SDL_AtomicSet(&nc.busy, 0);
            snprintf(nc.why, sizeof(nc.why), "no thread");
            SDL_AtomicSet(&nc.finished, 1);
            return true;
        }
        SDL_DetachThread(t);
        return true;
    }
    return false;
}

/* Begins copying the game from its share. True when it did (the game starts when the copy is done, app_start_game
 * again); false when the game isn't on a share, or its copy is ready in `path` */
static bool nfs_copy_begin(int index, bool resume, const Game *g, char *path, size_t size)
{
    if (strncmp(g->path, "/nfs/", 5) != 0)
        return false;
    char folder[SwanStationPS5_PATH_MAX];
    nfs_copy_folder(folder, sizeof(folder));
    if (nc.ready[0] && nc.index == index)
    {
        str_copy(path, size, nc.ready);
        nc.ready[0] = '\0';
        return false;
    }
    if (SDL_AtomicGet(&nc.busy))
    {
        app_toast("The last copy from the NFS share is still waiting for the server. Try again in a moment.");
        return true;
    }
    const char *file = strrchr(g->path, '/') + 1;
    const char *dot = strrchr(file, '.');
    char name[64];
    snprintf(name, sizeof(name), "%.*s", dot ? (int)(dot - file) : (int)strlen(file), file);
    char sets[1024];
#if defined(STATION_ODIN)
    char list[SwanStationPS5_PATH_MAX];
    plat_asset_path(list, sizeof(list), "odin-games.json");
    if (odin_retro_odinstation_sets_of(list, name, sets, sizeof(sets)) <= 0)
        snprintf(sets, sizeof(sets), "%s\n", name);
#else
    /* NaomiStation: a cartridge game with its parent set and BIOS; a GD-ROM game loads from the share as it is (its
     * zip is small, and its disc in MAME's chds folder beside the roms is read as it plays) */
    const int listed = arcade_sets_of(name, sets, sizeof(sets));
    if (listed == 0)
        return false;
    if (listed < 0)
        snprintf(sets, sizeof(sets), "%s\n", name);
#endif
    nc.count = 0;
    str_copy(nc.sets[nc.count++], sizeof(nc.sets[0]), file); /* the game's own file, .zip or .7z as it is */
    for (char *line = strtok(sets, "\n"); line && nc.count < NFS_COPY_SETS; line = strtok(NULL, "\n"))
        if (strcmp(line, name) != 0)
        {
            snprintf(nc.sets[nc.count], sizeof(nc.sets[0]), "%s.zip", line);
            char probe[SwanStationPS5_PATH_MAX];
            struct stat st;
            snprintf(probe, sizeof(probe), "%.*s/%s", (int)(file - 1 - g->path), g->path, nc.sets[nc.count]);
            if (stat(probe, &st) != 0)
                snprintf(nc.sets[nc.count], sizeof(nc.sets[0]), "%s.7z", line);
            ++nc.count;
        }
    snprintf(nc.dir, sizeof(nc.dir), "%.*s", (int)(file - 1 - g->path), g->path);
    /* the copies of another game go: only this one's are kept */
    mkdir(app.paths.cache, 0777);
    mkdir(folder, 0777);
    DIR *d = opendir(folder);
    if (d)
    {
        struct dirent *e;
        while ((e = readdir(d)) != NULL)
        {
            if (e->d_name[0] == '.')
                continue;
            bool keep = false;
            for (int i = 0; i < nc.count; ++i)
                keep |= strcmp(e->d_name, nc.sets[i]) == 0;
            if (!keep)
            {
                char old[SwanStationPS5_PATH_MAX];
                path_join(old, sizeof(old), folder, e->d_name);
                remove(old);
            }
        }
        closedir(d);
    }
    nc.index = index;
    nc.resume = resume;
    nc.at = 0;
    nc.ready[0] = '\0';
    SwanStationPS5_log("nfs copy: %s and %d other sets to %s", file, nc.count - 1, folder);
    if (!nfs_copy_next())
        return false; /* the game's file vanished from the share: the load says so */
    nc.active = true;
    return true;
}

/* Each frame while copying: Circle gives up; the next set, or the game when all are there */
static void nfs_copy_input(uint32_t *pressed)
{
    if (!nc.active)
        return;
    if (*pressed & BIT(BTN_CIRCLE))
    {
        SDL_AtomicSet(&nc.stop, 1);
        nc.active = false;
        SwanStationPS5_log("nfs copy: %s given up after %d MB", nc.sets[nc.at], SDL_AtomicGet(&nc.done_kb) >> 10);
        app_toast("Copying from the NFS share was stopped.");
    }
    *pressed = 0;
    if (!nc.active || !SDL_AtomicGet(&nc.finished))
        return;
    if (!SDL_AtomicGet(&nc.ok))
    {
        nc.active = false;
        char text[600];
        snprintf(text, sizeof(text), "%s %s: %s", tr("Could not copy from the NFS share:"), nc.sets[nc.at], nc.why);
        app_toast_for(text, 8.0f);
        return;
    }
    ++nc.at;
    if (nfs_copy_next())
        return;
    nc.active = false;
    char folder[SwanStationPS5_PATH_MAX];
    nfs_copy_folder(folder, sizeof(folder));
    snprintf(nc.ready, sizeof(nc.ready), "%s/%s", folder, nc.sets[0]);
    SwanStationPS5_log("nfs copy: done, the game starts from %s", nc.ready);
    nc.start = true;
}

bool app_game_loading(void)
{
    return nc.active || nc.start;
}

static void nfs_copy_draw(void)
{
    if (nc.start)
    {
        nc.start = false;
        app_start_game(nc.index, nc.resume); /* where the shelf starts one: in the frame, as the screens draw */
        return;
    }
    if (!nc.active)
        return;
    const uint64_t done = (uint64_t)SDL_AtomicGet(&nc.done_kb) << 10, total = (uint64_t)SDL_AtomicGet(&nc.total_kb) << 10;
    const uint32_t now = SDL_GetTicks();
    if (done != nc.last_done)
    {
        nc.last_done = done;
        nc.last_move = now;
    }
    char line[320];
    if (nc.count > 1)
        snprintf(line, sizeof(line), "%s: %.1f of %.1f MB  (%d of %d)", nc.sets[nc.at], done / 1048576.0,
                 total / 1048576.0, nc.at + 1, nc.count);
    else
        snprintf(line, sizeof(line), "%s: %.1f of %.1f MB", nc.sets[nc.at], done / 1048576.0, total / 1048576.0);
    const uint32_t still = (now - nc.last_move) / 1000;
    char wait[200] = "";
    if (still >= 5)
        snprintf(wait, sizeof(wait), tr("No data from the share for %u s."), still);
    /* the arcade apps' loading screen (LindberghStation's), over the shelf's launch */
    shelf_draw_loading_screen(tr("Copying from the NFS share"), total ? (float)((double)done / (double)total) : 0.0f,
                              line, wait, tr("{Circle} Stop"), 1.0f, true);
}
#endif
#if !defined(STATION_ARCADE_SETS)
bool app_game_loading(void)
{
    return false; /* (no copy before a game starts: the loading screen over its picture until it does) */
}
#endif

#if defined(STATION_EMBEDDED)
void app_embedded_set(const char *path)
{
    str_copy(embedded_set, sizeof(embedded_set), path ? path : "");
}
#endif

#if defined(STATION_NAOMI)
/* a frame of the loading screen while Flycast loads the game on its thread (host_set_load_frame): the frame being drawn
 * as the game started is shown, and another one begun, as the main loop expects after host_load */
static bool frame_open; /* the main loop's frame is begun and not yet shown */

static void load_frame(float progress)
{
    if (frame_open)
        plat_end_frame();
    while (!plat_begin_frame(0xff000000u))
        plat_sleep_us(1000);
    shelf_draw_loading(progress);
    if (!frame_open)
        plat_end_frame(); /* (a game started outside the main loop's frame: each frame shown here) */
}
#endif

void app_start_game(int index, bool resume)
{
    if (index < 0 || index >= app.library.count)
        return;
    if (!sbi_prepare(index, resume))
        return;
    app.md_bios_reload = false;
    const Game *g = &app.library.games[index];
#if defined(STATION_EMBEDDED)
    /* the host runs it: the shelf remembers it and hands it over (station_embedded_run) */
    str_copy(embedded_path, sizeof(embedded_path), embedded_set[0] ? embedded_set : g->path);
    embedded_set[0] = '\0';
    embedded_picked = true;
    app.global.last_game = index;
    config_save(&app.global, app.paths.config);
    {
        GameStats *picked = stats_get(g->id);
        if (picked)
        {
            picked->last_played = (int64_t)time(NULL);
            stats_save();
        }
    }
    SwanStationPS5_log("start: %s from %s, run by the host", shelf_game_title(g), g->path);
    return;
#endif
    char error[480], own[SwanStationPS5_PATH_MAX];
    app_game_config_path(own, sizeof(own), g);
    app.game_has_own = config_load_game(&app.settings, &app.global, own);
#if defined(STATION_TEST_MENU)
    test_menu_load(g);
#endif
    bool translated = play_prepare_patch(g);
    play_rewind_reset();
    controls_start(g, &app.settings);
    guide_prefetch(g); /* the in-game menu's Guides and Manual, read now rather than when it first opens */
    manual_prefetch(g);
    app.play_seconds = 0;
    host_set_gun(controls_gun_for(g, &app.settings));
    host_set_special(controls_special_for(g, &app.settings));
#if defined(STATION_MD)
    host_set_md_multitap(controls_md_multitap_for(g, &app.settings));
#endif
#if defined(STATION_MD) && defined(STATION_VR)
    /* the Sega VR headset in port 2 for a game made for it, with PS VR2 on (Nuclear Rush: the only one known) */
    host_set_segavr(app.global.vr_enabled && strstr(g->title, "Nuclear Rush") != NULL);
#endif
    {
        const GameInfo *info = gamedb_get(g->serial);
        unsigned fixes = info && app.settings.game_fixes ? info->flags & GDB_FIXES : 0;
        /* a DualShock starts in digital mode until its ANALOG button is pressed;
         * games that use the sticks get it in analog mode (Gran Turismo...) */
        if (info && (info->flags & GDB_ANALOG) && !(info->flags & GDB_NO_AUTO_ANALOG))
            fixes |= GDB_ANALOG;
        host_set_fixes(fixes, info && app.settings.game_fixes ? info : NULL);
        if (fixes || (info && app.settings.game_fixes && info->set))
            SwanStationPS5_log("start: known fixes %x, values %x (game database)", fixes, info ? info->set : 0u);
    }
    sound_low_reset = true;
    SwanStationPS5_log("start: %s (%s) from %s%s", shelf_game_title(g), g->serial, g->path,
              app.game_has_own ? " with its own settings" : "");
#if defined(STATION_ARCADE_SETS)
    char load_path[SwanStationPS5_PATH_MAX];
    str_copy(load_path, sizeof(load_path), g->path);
    if (nfs_copy_begin(index, resume, g, load_path, sizeof(load_path)))
    {
        controls_stop();
        app.settings = app.global;
        return; /* on the share: copied first, and started again (nfs_copy_input) */
    }
#else
    const char *load_path = g->path;
#endif
#if defined(STATION_NAOMI)
    host_set_load_frame(load_frame);
#endif
    if (!host_load(load_path, g->serial, &app.paths, &app.settings, error, sizeof(error)))
    {
        controls_stop();
        app.settings = app.global;
        if (strstr(error, "libcrypt protection") || strstr(error, "System Card") || strstr(error, "/bios") ||
            strstr(error, tr("The System Card couldn't be prepared")))
            app_message_box(error); /* it stays until X: it says what to do */
        else
            app_toast(error);
        return;
    }
    app.game = g;
    app.game_index = index;
    app.global.last_game = index;
#if defined(STATION_ARCADE_SETS)
    /* a version picked from its game's menu: the shelf comes back on its game */
    for (int i = 0; g->set_hidden && i < app.library.count; ++i)
        if (!app.library.games[i].set_hidden && !strcmp(app.library.games[i].set, g->set))
            app.global.last_game = i;
#endif
    config_save(&app.global, app.paths.config);
    GameStats *st = stats_get(g->id);
    if (st)
    {
        st->last_played = (int64_t)time(NULL);
        stats_save();
    }
#if !SwanStationPS5_STATION /* SwanStation's: Ymir needs a BIOS to start at all, and always draws on the CPU */
    if (!bios_file_present()) /* after the load: it blocks, and the notice would run out before it was drawn */
        app_toast_for("BIOS not found, SCPH1001.BIN is recommended due to the low compatibility of OpenBios.", 10.0f);
    if (app.settings.renderer == 1)
        app_toast_for("Rendering on the CPU, using the GPU is recommended.", 5.0f);
#endif
    {
        char hint[200];
        snprintf(hint, sizeof(hint), "%s", tr(menu_combo_hint()));
        /* a DualShock: how to press its ANALOG button (the core's combo, Settings > Controls); the Saturn has none */
        if (!SwanStationPS5_STATION && app.settings.analog && !controls_special_for(g, &app.settings) &&
            !controls_gun_active())
        {
            static const char *const COMBOS[] = {
                "{L1} + {R1} + {L3} + {R3}", "{L1} + {L2} + {R1} + {R2} + {Options} + {Touchpad}",
                "{L1} + {R1} + {Touchpad}", "{L1} + {R1} + {Options}", "{L1} + {R1} + {L3}", "{L1} + {R1} + {R3}",
                "{L2} + {R2} + {Touchpad}", "{L2} + {R2} + {Options}", "{L2} + {R2} + {L3}", "{L2} + {R2} + {R3}",
                "{L3} + {R3}"};
            int combo = 2; /* L1 + R1 + Select, the core's own default */
            for (int i = 0; i < SS_OPT_COUNT; ++i)
                if (!strcmp(SS_OPTS[i].key, "swanstation_Controller_AnalogCombo"))
                {
                    int v = app.settings.ss_opt[i];
                    combo = v >= 0 && v < 11 ? v : SS_OPTS[i].def;
                }
            size_t n = strlen(hint);
            snprintf(hint + n, sizeof(hint) - n, "\n");
            n = strlen(hint);
            snprintf(hint + n, sizeof(hint) - n, tr("%s for the ANALOG button."), COMBOS[combo]);
        }
#if defined(STATION_GAME_HELP)
        game_help_show(); /* the game menu's combination is in it: no notice too */
        if (app.global.menu_reminder && !app.global.game_help)
#else
        if (app.global.menu_reminder)
#endif
            app_toast_for(hint, 8.0f);
        else
            SwanStationPS5_log("%s (reminder off)", menu_combo_hint());
    }
    plat_audio_low_latency(app.settings.sound_latency != 1);
    plat_audio_open(host_sample_rate());
    plat_audio_clear();
    ra_game_loaded(g->path);
    if (ra_hardcore())
        cheats_clear(&app.cheats); /* hardcore: no cheats */
    else if (cheats_load(&app.cheats, g, app.paths.cheats))
    {
        cheats_apply(&app.cheats);
        int on = 0;
        for (int i = 0; i < app.cheats.count; ++i)
            on += app.cheats.items[i].enabled;
        if (on)
        {
            char msg[64];
            snprintf(msg, sizeof(msg), tr(on == 1 ? "%d cheat active" : "%d cheats active"), on);
            app_toast(msg);
        }
    }
    if (play_widescreen())
        app_toast("Widescreen on");
    else if (app.settings.widescreen && !ra_hardcore())
        app_toast("This game has no widescreen code: playing in 4:3");
    if (translated)
        app_toast("Translation patch applied");
    if (resume)
        play_load_resume();
    plat_prepare_game(&app.settings);
    if (controls_gun_active())
        app_toast("Light gun: point the controller at the screen, {R2} fires, {L3} re-centres");
    app.screen = SCREEN_GAME;
}

void app_start_bios(void)
{
    static Game bios;
    memset(&bios, 0, sizeof(bios));
    str_copy(bios.title, sizeof(bios.title), "BIOS");
    str_copy(bios.id, sizeof(bios.id), "bios");
    app_close_shelf_settings(); /* the settings in effect are the global ones, not those of the game under the cursor */
    char error[480];
    app.game_has_own = false;
    app.settings = app.global;
    play_rewind_reset();
    controls_start(&bios, &app.settings);
    app.play_seconds = 0;
    host_set_gun(0);
    host_set_special(0);
#if defined(STATION_MD)
    host_set_md_multitap(0);
#endif
#if defined(STATION_MD) && defined(STATION_VR)
    host_set_segavr(false);
#endif
    host_set_fixes(0, NULL);
    static const char *const boot_regions[] = {"NTSC-U", "NTSC-J", "PAL"};
    const char *boot_region = boot_regions[app.global.bios_start >= 0 && app.global.bios_start < 3 ? app.global.bios_start : 0];
    host_set_region_override(boot_region); /* the BIOS the console's choice for that region names */
    sound_low_reset = true;
    SwanStationPS5_log("start: BIOS with no disc (%s)", boot_region);
    if (!host_load("", "", &app.paths, &app.settings, error, sizeof(error)))
    {
        host_set_region_override(NULL);
        controls_stop();
        app_toast(error);
        return;
    }
    app.game = &bios;
    app.game_index = -1;
    if (!SwanStationPS5_STATION && !bios_file_present())
        app_toast_for("BIOS not found, SCPH1001.BIN is recommended due to the low compatibility of OpenBios.", 10.0f);
    plat_audio_low_latency(app.settings.sound_latency != 1);
    plat_audio_open(host_sample_rate());
    plat_audio_clear();
    cheats_clear(&app.cheats);
    plat_prepare_game(&app.settings);
    if (app.global.menu_reminder)
        app_toast_for(menu_combo_hint(), 8.0f);
    app.screen = SCREEN_GAME;
}

/* A game leaves memory behind that the heap cannot give back (a console that rests with it mapped does not wake up), so
 * going back to the library starts the title again: the system ends this process and runs the title's executable. */
static void restart_for_clean_memory(void)
{
#if defined(__PROSPERO__)
    static bool asked;
    if (asked)
        return;
    asked = true;
    app_save_settings();
    stats_save();
    char path[SwanStationPS5_PATH_MAX];
    path_join(path, sizeof(path), app.paths.root, "open-library");
    FILE *f = fopen(path, "w");
    if (f)
    {
        fprintf(f, "%lld\n", (long long)time(NULL));
        fclose(f);
    }
    SwanStationPS5_log("restart: the title starts again to give the game's memory back");
    extern int sceSystemServiceLoadExec(const char *path, const char **arguments);
    SwanStationPS5_log_flush();
    int rc = sceSystemServiceLoadExec("/app0/eboot.bin", NULL);
    SwanStationPS5_log("restart: refused (0x%x), staying in this process", (unsigned)rc);
    remove(path);
    asked = false;
#endif
}

#if defined(STATION_XBASED)
/* A Chihiro state loads only as its game boots, and a game boots once in a process: the title starts again, and the
 * "load-state" file (the game's path, then the state's) has it start that game into the state. */
void xbased_retro_chihiro_state_at_boot(const char *path);

void app_restart_into_state(const char *state_path)
{
#if defined(__PROSPERO__)
    if (!app.game)
        return;
    const char *game_path = app.game->path;
    char marker[SwanStationPS5_PATH_MAX];
    path_join(marker, sizeof(marker), app.paths.root, "load-state");
    FILE *f = fopen(marker, "w");
    if (!f)
        return;
    /* (no state: a reset, the game started again from its beginning) */
    fprintf(f, "%s\n%s\n", game_path, state_path ? state_path : "");
    fclose(f);
    SwanStationPS5_log("%s: the title starts again, %s%s%s", state_path ? "load state" : "reset", game_path,
                       state_path ? " into " : "", state_path ? state_path : "");
    app_toast(state_path ? tr("Loading the state...") : tr("Resetting..."));
    restart_for_clean_memory();
    remove(marker); /* (the restart was refused) */
#else
    (void)state_path;
#endif
}

/* At the start: the game and state app_restart_into_state left, once */
static void take_load_state(void)
{
    char marker[SwanStationPS5_PATH_MAX], game[SwanStationPS5_PATH_MAX], state[SwanStationPS5_PATH_MAX];
    path_join(marker, sizeof(marker), app.paths.root, "load-state");
    FILE *f = fopen(marker, "r");
    if (!f)
        return;
    state[0] = '\0';
    const bool ok = fgets(game, sizeof(game), f) != NULL;
    if (ok && !fgets(state, sizeof(state), f))
        state[0] = '\0';
    fclose(f);
    remove(marker);
    if (!ok)
        return;
    game[strcspn(game, "\r\n")] = '\0';
    state[strcspn(state, "\r\n")] = '\0';
    if (!game[0] || launch_rom[0])
        return;
    str_copy(launch_rom, sizeof(launch_rom), game);
    if (state[0])
        xbased_retro_chihiro_state_at_boot(state);
    SwanStationPS5_log("%s: %s starts%s%s", state[0] ? "load state" : "reset", game, state[0] ? " into " : "", state);
}
#endif

static void disc_after_stop(void)
{
    if (!dg_active)
        return;
    const bool in_drive = !dg_gone && discwatch_removed() == dg_removed_mark && !discplay_lost();
    DiscId id = *discplay_id();
    library_remove_path(&app.library, dg.path);
    discplay_stop();
    dg_active = dg_gone = false;
    if (in_drive)
    {
        dp_drop();
        dp_make(&id);
        if (library_add_game(&app.library, &dp))
        {
            dp_active = true;
            dp_gone = false;
            dp_removed_mark = discwatch_removed();
        }
    }
    app_restart_covers();
    shelf_show_all();
    if (dp_active)
        shelf_show_game(dp_index());
}

/* While a game is played (signed in to RetroAchievements), downloads the badge pictures that are missing for its achievements, once
 * per game. */
static void badges_prefetch_tick(void)
{
    static char for_game[64];
    static bool started;
    if (!app.game || game_is_bios(app.game))
    {
        if (for_game[0])
            ra_badges_prefetch_stop();
        for_game[0] = '\0';
        return;
    }
    if (strcmp(for_game, app.game->id) != 0)
    {
        ra_badges_prefetch_stop();
        str_copy(for_game, sizeof(for_game), app.game->id);
        started = false;
    }
    int unlocked, total;
    if (started || app.screen != SCREEN_GAME || !ra_signed_in() || !ra_game_progress(&unlocked, &total))
        return;
    static RaBadgeJob jobs[600];
    ra_badges_prefetch(jobs, ra_badge_jobs(jobs, 600));
    started = true;
}

static void store_ra_progress(GameStats *st)
{
    int soft, hard, total;
    if (!st || !ra_game_progress_modes(&soft, &hard, &total))
        return;
    st->ach_soft = soft;
    st->ach_hard = hard;
    st->ach_total = total;
    st->ach_unlocked = ra_hardcore() ? hard : soft;
}

void app_stop_game(void)
{
    host_set_region_override(NULL);
    play_save_resume(false);
    state_save_flush();
    play_rewind_reset();
    store_ra_progress(app.game && !game_is_bios(app.game) ? stats_get(app.game->id) : NULL);
    stats_save();
    if (!game_is_bios(app.game))
        ra_game_unloaded();
    controls_stop();
    host_unload();
    plat_audio_open(UI_RATE);
    plat_audio_clear();
    cheats_clear(&app.cheats);
    app.game = NULL;
#if defined(STATION_TEST_MENU)
    test_menu_load(NULL);
#endif
    sfx_silence(false);
    app.game_has_own = false;
    app.settings = app.global;
    app.screen = SCREEN_LIBRARY;
    if (started_from_argument && exit_after_game)
    {
        SwanStationPS5_log("forwarder: the game ended, closing (--exit-after-game)");
        app.quit_requested = true;
    }
    else if (app.global.restart_after_game)
        restart_for_clean_memory();
#if defined(STATION_XBASED) || defined(STATION_NAOMI)
    else if (true)
        restart_for_clean_memory(); /* ChihiroStation: xbased can't start another game in the same process (its
                                     * threads, its guest's memory, its GPU device): the app starts again.
                                     * NaomiStation: Flycast's memory isn't all given back either, and the next
                                     * GD-ROM game's load ran out of it (the system closed the app): likewise */
#endif
    else
        disc_after_stop();
}

/* The library game a forwarder's --rom names: that file, else the game in the folder holding it (or in that folder).
 * -1 when none. */
static int game_for_launch_path(const char *path)
{
    for (int i = 0; i < app.library.count; ++i)
        if (strcmp(app.library.games[i].path, path) == 0)
            return i;
    char folder[SwanStationPS5_PATH_MAX];
    str_copy(folder, sizeof(folder), path);
    size_t length = strlen(folder);
    while (length > 1 && folder[length - 1] == '/')
        folder[--length] = '\0';
    for (int i = 0; i < app.library.count; ++i)
        if (strcmp(app.library.games[i].folder, folder) == 0)
            return i;
    char *slash = strrchr(folder, '/');
    if (slash && slash != folder)
    {
        *slash = '\0';
        for (int i = 0; i < app.library.count; ++i)
            if (strcmp(app.library.games[i].folder, folder) == 0 &&
                strcmp(app.library.games[i].folder, app.paths.games) != 0)
                return i;
    }
    return -1;
}

/* Settings from the shelf: the game under the cursor can have its own, as from the game's menu */
void app_open_shelf_settings(const Game *game)
{
    app.settings_game = game;
    if (game)
    {
        char own[SwanStationPS5_PATH_MAX];
        app_game_config_path(own, sizeof(own), game);
        app.game_has_own = config_load_game(&app.settings, &app.global, own);
    }
    app_open_settings(SCREEN_LIBRARY);
}

void app_close_shelf_settings(void)
{
    if (app.game || !app.settings_game)
        return;
    app.settings_game = NULL;
    app.game_has_own = false;
    app.settings = app.global;
}

void app_open_settings(enum Screen back_to)
{
    app.settings_return = back_to;
    app.screen = SCREEN_SETTINGS;
    settings_opened();
}

void app_open_remap(enum Screen back_to)
{
    app.settings_return = back_to;
    app.screen = SCREEN_SETTINGS;
    settings_open_remap();
}

/* ---------------------------------------------------------------- emulation */

/* The player's button mapping: each controller button presses its mapped PS1
 * button (Settings > Controls > Button mapping). */
static uint32_t map_buttons(uint32_t buttons)
{
    uint32_t out = buttons & ~0xffffu;
    for (int b = 0; b < 16; ++b)
        if (buttons & BIT(b))
        {
            int to = app.settings.button_map[b];
            if (to >= 0 && to < 16)
                out |= BIT(to);
        }
    return out;
}

/* Speedrun timer: touchpad + Triangle starts/pauses, touchpad + Circle resets.
 * It counts only while the game runs (not in the SwanStationPS5 menu). */
static struct
{
    bool shown, running;
    double seconds;
} timer;

static void draw_timer(void)
{
    if (!timer.shown)
        return;
    int cs = (int)(timer.seconds * 100.0);
    char text[32];
    if (cs >= 360000)
        snprintf(text, sizeof(text), "%d:%02d:%02d.%02d", cs / 360000, cs / 6000 % 60, cs / 100 % 60, cs % 100);
    else
        snprintf(text, sizeof(text), "%02d:%02d.%02d", cs / 6000, cs / 100 % 60, cs % 100);
    float w = text_width(34, FONT_BOLD, "00:00:00.00") + 48;
    draw_rrect(40, 40, w, 64, TH_RADIUS_SMALL, TH_CARD_A(0xd0));
    text_draw(40 + w * 0.5f, 50, 34, FONT_BOLD, timer.running ? TH_TEXT : TH_GOLD, ALIGN_CENTER, text);
}

/* The DualSense light bars: per player, or the cover's colour. */
static void update_lightbars(void)
{
    static const uint32_t players[SwanStationPS5_MAX_PADS] = {0x2050ff, 0xff2030, 0x20d040, 0xff40c0};
    if (app.settings.lightbar == 0)
        return;
    uint32_t cover = app.game ? covers_color(app.game_index) & 0xffffff : 0;
    for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
    {
        uint32_t rgb = app.settings.lightbar == 2 && cover ? cover : players[i];
        if (app.settings.lightbar == 3) /* red in analog mode, off in digital */
            rgb = app.game && host_analog_mode(i) ? 0xff0000 : 0x000000;
        plat_set_lightbar(i, rgb);
    }
}

static float auto_since, auto_shown; /* auto-save: time since the last, and its icon */

/* Buttons still held from the menu when the game comes back (the Cross that
 * chose Resume): the game doesn't see them until they're let go. */
static uint32_t held_from_menu;
static bool input_reported;      /* the first button that reached the game was logged */
static uint64_t input_start_us;  /* when the game screen was entered */

/* Where a game's frame goes, at its worst over each 4 s (the clock line): what makes a frame late. 0 waiting for the
 * clock, 1 the controllers and events, 2 a picture to draw into (the swapchain), 3 the game (emulating and drawing),
 * 4 the rest of the drawing and the present */
static uint64_t part_worst[5];
static uint64_t poll_worst; /* of the controllers' part: plat_poll alone */
/* The controllers' part over 3 ms (a frame late): how often, how far apart, and in its worst what took the time:
 * working (the main thread's CPU time) or waiting (another thread or the system had the CPU) */
static struct
{
    int count;
    uint64_t last_at, gap_min, gap_max;
    uint64_t wall, cpu, poll, menus, disc, saves;
} slow1;
static uint64_t thread_cpu_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)ts.tv_nsec / 1000u;
}
static bool poll_reset;
static void part_end(int part, uint64_t *since)
{
    const uint64_t now = plat_ticks_us();
    if (now - *since > part_worst[part])
        part_worst[part] = now - *since;
    *since = now;
}

#if defined(STATION_VRR)
/* The game's own clock (CycleStation): on a 120 Hz mode (the package's attribute3 offers it, and VRR with it when the
 * TV and the PS5 have it on), each of the game's frames is run and presented when its own clock says, 60.10 times a
 * second for an NTSC game, 50.01 for PAL: with VRR the TV refreshes with it, at the game's original rate. The main loop
 * waits for that moment before it reads the controllers (clock_wait). */
static bool clock_pacing;     /* on while a game runs by its clock */
static uint64_t clock_due;    /* when its next frame is due */
static uint64_t clock_period; /* its frame time, in microseconds */
static uint64_t clock_last, clock_sum, clock_worst;
static int clock_count, clock_late; /* frames timed; of them, frames already late when their time came */

static unsigned clock_from_window; /* the first vblank window measured with the clock in charge */
static bool fixed_120;             /* the screen measured at a fixed 120 Hz: two refreshes a frame instead */
static bool fixed_screen;          /* the screen measured not following the clock (no VRR): paced by it instead */
static int fixed_120_phase;

static void clock_wait(void)
{
    uint64_t now = plat_ticks_us();
    if (clock_due - now > 3 * clock_period && clock_due > now)
        return; /* the clock was just reset: no wait */
    if (clock_due <= now)
        ++clock_late; /* late: no wait, but timed all the same (left out, the next gap looked like two frames') */
    else
    {
        const uint64_t left = clock_due - now;
        if (left > 1500)
            plat_sleep_us((uint32_t)(left - 1000)); /* the last millisecond waited out awake: a sleep can run long */
        while ((now = plat_ticks_us()) < clock_due)
            ;
    }
    if (clock_last && now - clock_last < 3 * clock_period) /* (not across a pause) */
    {
        const uint64_t gap = now - clock_last;
        clock_sum += gap;
        const uint64_t off = gap > clock_period ? gap - clock_period : clock_period - gap;
        clock_worst = off > clock_worst ? off : clock_worst;
        ++clock_count;
    }
    clock_last = now;
}
#endif

static void game_screen(PadState *pads)
{
    uint32_t held_now = 0;
    for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
        held_now |= pads[i].buttons;
    held_from_menu &= held_now;
    for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
        pads[i].buttons &= ~held_from_menu;
    if (!input_reported)
    {
        uint32_t reaching = 0;
        for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
            reaching |= pads[i].buttons;
        if (reaching)
        {
            input_reported = true;
            SwanStationPS5_log("input: the first buttons reach the game (0x%x) %.1f s after it began", reaching,
                      (double)(plat_ticks_us() - input_start_us) / 1e6);
        }
    }

    /* Touchpad: a tap is the PS1's Select (the PS5 SDL driver has no Create
     * button); the menu is the touchpad held for 1 second. */
    static uint64_t touch_since[SwanStationPS5_MAX_PADS];
    static bool touch_used[SwanStationPS5_MAX_PADS];
    static int select_frames[SwanStationPS5_MAX_PADS];
    bool touch_of[SwanStationPS5_MAX_PADS], chord_of[SwanStationPS5_MAX_PADS];
    bool touch = false, chord = false;
    uint64_t t_now = plat_ticks_us();
    bool open_menu = false;
    /* touchpad held + R2: fast forward; + L2: rewind. The shortcuts are player 1's; on the other
     * pads the touchpad is just that pad's Select */
    uint32_t all = pads[0].buttons;
    /* touchpad + two shoulder buttons: the DualShock's analog mode combo (L1 + R1 + Select...): the
     * touchpad is the Select held down, and the shoulders go to the game */
    const uint32_t shoulders = BIT(BTN_L1) | BIT(BTN_R1) | BIT(BTN_L2) | BIT(BTN_R2);
    for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
    {
        touch_of[i] = pads[i].buttons & BIT(BTN_MENU);
        chord_of[i] = touch_of[i] && __builtin_popcount(pads[i].buttons & shoulders) >= 2;
    }
    touch = touch_of[0];
    chord = chord_of[0];
    bool fast = touch && !chord && (all & BIT(BTN_R2)), back = touch && !chord && (all & BIT(BTN_L2));
    speed_changed = fast || back;
    if (touch && (fast || back || chord))
        touch_used[0] = true; /* a combo, not Select or the menu */
    /* touchpad + Square: screenshot; + Triangle / Circle: timer */
    static uint32_t combo_all_prev;
    uint32_t newly = touch ? all & ~combo_all_prev : 0;
    combo_all_prev = all;
    const uint32_t combo_keys = BIT(BTN_SQUARE) | BIT(BTN_TRIANGLE) | BIT(BTN_CIRCLE);
    if (touch && !chord && (all & combo_keys))
        touch_used[0] = true;
    if (newly & BIT(BTN_SQUARE))
    {
        bool ok = play_screenshot();
        app_toast(ok ? "Screenshot saved in " SwanStationPS5_DATA_ROOT "/" STATION_SCREENSHOTS : "Could not save the screenshot");
        sfx_play(ok ? SFX_SELECT : SFX_BACK);
    }
    if (newly & BIT(BTN_TRIANGLE))
    {
        timer.shown = true;
        timer.running = !timer.running;
        sfx_play(SFX_CLICK);
    }
    if (newly & BIT(BTN_CIRCLE))
    {
        timer.running = false;
        timer.seconds = 0;
        timer.shown = false;
        app_toast("Timer reset");
    }
    /* The touchpad is also the shortcuts' key, so Select waits this long to be sure no shortcut
     * follows; after it, holding the touchpad holds Select until a shortcut is used. */
    const uint64_t select_hold_us = 0, tap_us = 150000;
#if defined(STATION_ARCADE_PADS)
    (void)select_hold_us, (void)tap_us;
#endif
    for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
    {
        if (touch_of[i])
        {
            if (!touch_since[i])
                touch_since[i] = t_now;
        }
        else
        {
            /* a quick tap: Select for ~100 ms, long enough for every game to see it (a longer
             * touch has been held as Select while it lasted, below) */
#if defined(STATION_ARCADE_PADS)
            if (touch_since[i] && !touch_used[i] && t_now - touch_since[i] < 1000000)
                select_frames[i] = 6; /* an arcade app: a press of any length, let go with no shortcut used: a coin */
#else
            if (touch_since[i] && !touch_used[i] && t_now - touch_since[i] <= tap_us)
                select_frames[i] = 6;
#endif
            touch_since[i] = 0;
            touch_used[i] = false;
        }
    }
    /* player 1's menu combination held for the chosen time: the SwanStationPS5 menu */
    static uint64_t menu_since;
    static const uint64_t MENU_HOLD_US[3] = {0, 500000, 1000000};
    const uint32_t first_pad = pads[0].buttons;
    const int menu_combo = app.global.menu_combo;
    const bool menu_held = menu_combo == 1 ? (first_pad & BIT(BTN_L3)) && (first_pad & BIT(BTN_R3)) && !(first_pad & shoulders)
                           : menu_combo == 2 ? touch_of[0] && !chord_of[0] && (first_pad & BIT(BTN_START))
                                             : touch_of[0] && !chord_of[0] && (first_pad & BIT(BTN_R3));
    if (!menu_held)
        menu_since = 0;
    else if (!menu_since)
        menu_since = t_now;
    if (menu_held && t_now - menu_since >= MENU_HOLD_US[app.global.menu_hold])
    {
        open_menu = true;
        menu_since = 0;
        touch_used[0] = true; /* not a Select when it is let go */
    }
    if (open_menu)
    {
        menu_open();
        app_draw_game(255);
        return;
    }
    /* L3 re-centres the player's light gun: read from the controller's own buttons, before the shortcuts, the button
     * mapping and the arcade cabinet's Test take theirs */
    {
        static uint32_t l3_before[2];
        for (int i = 0; i < 2 && i < SwanStationPS5_MAX_PADS; ++i)
        {
            const uint32_t l3 = pads[i].buttons & BIT(BTN_L3);
            if (l3 && !l3_before[i])
                controls_recenter_player(i);
            l3_before[i] = l3;
        }
    }
    for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
    {
        if (i == 0 && (fast || back))
            pads[i].buttons &= ~(BIT(BTN_L2) | BIT(BTN_R2));
        if (i == 0 && touch) /* the combo buttons go to SwanStationPS5, not the game */
            pads[i].buttons &= ~(chord ? combo_keys & ~BIT(BTN_R1) : combo_keys);
        pads[i].buttons = map_buttons(pads[i].buttons & ~BIT(BTN_MENU));
#if defined(STATION_ARCADE_PADS)
        /* NaomiStation, ChihiroStation: Select is the coin, put in by a press of the touchpad alone (as it is let go,
         * below), never while it is held for a shortcut; L3 and R3 held with it are the menu's, not the cabinet's Test
         * and Service. Test and Service come from the D-pad: NaomiStation's with Enable Test Menu on (below),
         * ChihiroStation's held 2 seconds */
        if (touch_of[i])
            pads[i].buttons &= ~(BIT(BTN_L3) | BIT(BTN_R3));
        pads[i].buttons &= ~BIT(BTN_L3);
#if defined(STATION_CHIHIRO)
        /* ChihiroStation: no stick ever reaches Test, Service or a coin. L3 and R3 go to no cabinet button (L3 still
         * centres the gun games' sight, read above before it is taken off: arcade_cabinet_buttons). Test and Service
         * come only from the D-pad itself, read here before the stick can drive it, and only with Enable Test Menu on
         * for the game (the game menu): a press of Up is Test, of Down Service, and the game sees neither. Off, the
         * D-pad is the game's alone. */
        {
            static uint32_t prev[SwanStationPS5_MAX_PADS];
            const uint32_t b = pads[i].buttons, newly_b = b & ~prev[i];
            prev[i] = b;
            if (app_test_menu_on())
            {
                if (newly_b & BIT(BTN_UP))
                {
                    arcade_test_frames[i] = 6;
                    SwanStationPS5_log("arcade: up on pad %d: Test", i + 1);
                }
                if (newly_b & BIT(BTN_DOWN))
                {
                    arcade_service_frames[i] = 6;
                    SwanStationPS5_log("arcade: down on pad %d: Service", i + 1);
                }
                pads[i].buttons &= ~(BIT(BTN_UP) | BIT(BTN_DOWN));
            }
        }
        if (0)
#endif
        {
            /* NaomiStation: with Enable Test Menu on for the game (the game menu), a press of the D-pad's up is Test (a
             * moment of L3, the core's Test) and a press of its down Service (a moment of R3, the core's Service);
             * with it off the D-pad presses neither */
            static uint32_t prev[SwanStationPS5_MAX_PADS];
            static int test_frames[SwanStationPS5_MAX_PADS], service_frames[SwanStationPS5_MAX_PADS];
            const uint32_t newly_b = pads[i].buttons & ~prev[i];
            prev[i] = pads[i].buttons;
            if (app_test_menu_on())
            {
                if (newly_b & BIT(BTN_UP))
                {
                    test_frames[i] = 6;
                    SwanStationPS5_log("arcade: up on pad %d: Test", i + 1);
                }
                if (newly_b & BIT(BTN_DOWN))
                {
                    service_frames[i] = 6;
                    SwanStationPS5_log("arcade: down on pad %d: Service", i + 1);
                }
            }
            if (test_frames[i] > 0)
            {
                pads[i].buttons |= BIT(BTN_L3);
                --test_frames[i];
            }
            if (service_frames[i] > 0)
            {
                pads[i].buttons |= BIT(BTN_R3);
                --service_frames[i];
            }
        }
#else
        if (chord_of[i])
            pads[i].buttons |= BIT(BTN_SELECT);
        if (touch_of[i] && !touch_used[i] && t_now - touch_since[i] >= select_hold_us)
            pads[i].buttons |= BIT(BTN_SELECT);
#endif
        if (select_frames[i] > 0)
        {
            pads[i].buttons |= BIT(BTN_SELECT);
            --select_frames[i];
        }
        /* A digital pad has no sticks: let the left stick drive the D-pad. With a
         * DualShock, Auto leaves that to the core (only while the game keeps it in
         * digital mode: AnalogDPadInDigitalMode in host.c), Always does it here. */
#if defined(SwanStationPS5_CORE_YMIR)
        /* YmirStation: the Saturn's Control Pad is digital: Auto drives the D-pad too. Not with a controller that
         * reads the stick itself (the 3D Control Pad, the Arcade Racer) */
        const int saturn_pad = i < 2 ? controls_saturn_pad(i, &app.settings) : SATURN_CONTROL_PAD;
        bool map = app.settings.stick_dpad != STICK_DPAD_OFF && saturn_pad != SATURN_3D_PAD &&
                   saturn_pad != SATURN_ARCADE_RACER;
#elif defined(SwanStationPS5_STATION)
        bool map = app.settings.stick_dpad != STICK_DPAD_OFF; /* a digital pad: the stick drives the D-pad */
#else
        bool map = app.settings.stick_dpad == STICK_DPAD_ALWAYS ||
                   (app.settings.stick_dpad == STICK_DPAD_AUTO && !app.settings.analog);
#endif
        if (map)
        {
            const int16_t dead = 16000;
            if (pads[i].lx < -dead) pads[i].buttons |= BIT(BTN_LEFT);
            if (pads[i].lx > dead) pads[i].buttons |= BIT(BTN_RIGHT);
            if (pads[i].ly < -dead) pads[i].buttons |= BIT(BTN_UP);
            if (pads[i].ly > dead) pads[i].buttons |= BIT(BTN_DOWN);
        }
    }
    controls_apply(pads, &app.settings, app.dt);
#if defined(STATION_CHIHIRO)
    arcade_cabinet_buttons(pads);
#endif
    host_set_pads(pads);

    /* Pace by the audio queue: the core's 59.94/50 Hz never matches the TV
     * exactly, so run 0-2 frames per refresh to keep ~3 frames of sound queued. */
    static uint64_t last_us, fps_window_start;
    static int fps_frames;
    static uint32_t fps_news_at, fps_repeats_at;
    uint64_t now = plat_ticks_us();
    size_t per_frame = (size_t)(host_sample_rate() / host_fps());
    size_t queued = plat_audio_queued_frames();
    /* A queue far over any delay asked for (Normal keeps 3 frames, Low up to 3) can only shrink 0.5% at a time by the
     * sound's speed: 1.8 s of it once took minutes to go, with the sound that far behind the picture (MegaStation,
     * Lunar). Over 12 frames' worth, it is dropped at once: a moment's gap, then sound and picture together. */
    if (app.screen == SCREEN_GAME && per_frame && queued > per_frame * 12)
    {
        SwanStationPS5_log("sound: %u ms queued, far over the delay asked for: dropped, to keep the sound with the picture",
                           (unsigned)(queued * 1000 / (size_t)host_sample_rate()));
        plat_audio_clear();
        queued = 0;
    }
    /* the sound kept queued: Settings > Sound > Sound delay (low: 1 frame, normal: 3). One frame is enough now that
     * frames come on time (late ones are 3-6 ms off); the queue running dry is counted in the pacing log */
    /* Low starts at one frame and grows for a game whose frames come unevenly (a Super FX game on bsnes, say): each
     * time the queue runs dry once the game has settled, half a frame more, up to Normal's three; back to one for the
     * next game */
    static double low_extra;
    static uint64_t game_since_us;
    static bool was_game;
    if (sound_low_reset)
    {
        sound_low_reset = false;
        low_extra = 0.0;
    }
    if (app.screen == SCREEN_GAME && !was_game)
    {
        game_since_us = now;
        /* a game starting, or back from the menu: a frame of silence queued first, so the first frames (slow with the
         * disc's first reads) don't find the queue empty, and the sound starts from a frame's margin */
        static int16_t silence[2 * 2048];
        const size_t frames = per_frame < 2048 ? per_frame : 2048;
        if (queued < frames)
        {
            plat_audio_push(silence, frames - queued);
            queued = frames;
        }
    }
    /* a game heavy enough to run a frame ahead has frames of uneven length (Yoshi's Island: 19.5 ms at worst for
     * 16.6): two frames of sound from then on, not one, so a heavy moment doesn't break it up (Automatic delay) */
    if (app.screen == SCREEN_GAME && host_frame_ahead() && low_extra < 1.0)
    {
        low_extra = 1.0;
        SwanStationPS5_log("sound: a heavy game: Automatic delay now keeps 2.0 frames for it");
    }
    was_game = app.screen == SCREEN_GAME;
    const double sound_frames = app.settings.sound_latency == 1 ? 3.0 : app.settings.sound_latency == 2 ? 1.0 : 1.0 + low_extra;
    static unsigned sound_dry; /* times the queue was found empty while a game ran: the sound broke up */
    static uint64_t dry_grown_us; /* the last time Automatic delay grew: at most once in 2 s, for a moment's stall that
                                   * finds the queue empty frame after frame is one stall, not several */
    if (!queued && app.screen == SCREEN_GAME)
    {
        ++sound_dry;
        if (app.settings.sound_latency == 0 && low_extra < 2.0 && now - game_since_us > 5000000 &&
            now - dry_grown_us > 2000000)
        {
            dry_grown_us = now;
            low_extra += 0.5;
            SwanStationPS5_log("sound: the queue ran dry; Automatic delay now keeps %.1f frames for this game", 1.0 + low_extra);
        }
    }
    int runs = 1;
    if (queued < per_frame * (sound_frames > 1.0 ? sound_frames - 1.0 : 0.5))
        runs = 2;
    else if (queued > per_frame * (sound_frames + 2.0))
        runs = 0;
    /* Video sync: one core frame per refresh (every other refresh for BFI). */
    double sound_ratio = 1.0;
#if defined(STATION_MD) && defined(STATION_VR)
    /* Nuclear Rush's "Checking for head tracker": the Sega VR driver's own 5-second wait after resetting the headset,
     * a busy loop with nothing on screen moving, run through fast */
    const bool segavr_wait = host_segavr_waiting();
#else
    const bool segavr_wait = false;
#endif
    const bool fast_forward = (fast && !ra_hardcore()) || segavr_wait;
    bool optimal_active = false;
    bool bfi_active = false;
    {
        const double display_hz = plat_display_hz(), core_hz = host_fps();
#if SwanStationPS5_STATION
        const bool bfi_offered = false; /* the Station apps: no black frame insertion (no fixed 120 Hz mode to run it on) */
#else
        const bool bfi_offered = true;
#endif
        bfi_active = black_frames_active(bfi_offered && app.screen == SCREEN_GAME && app.settings.black_frames &&
                                            app.settings.black_frame_intensity > 0,
                                        app.settings.frame_pacing, app.settings.framegen,
                                        display_hz, core_hz);
        if (app.settings.frame_pacing && !app.settings.framegen && !back && !fast_forward &&
            display_hz > 20.0 && core_hz > 20.0 &&
            ((display_hz > core_hz * 0.97 && display_hz < core_hz * 1.03) || bfi_active))
        {
            runs = 1;
            optimal_active = true;
            const double target = (double)per_frame * sound_frames;
            double error = ((double)queued - target) / target * 0.05; /* too full: play a little faster */
            sound_ratio = 1.0 + (error < -0.005 ? -0.005 : error > 0.005 ? 0.005 : error);
        }
#if defined(STATION_VRR)
        /* a 120 Hz mode: one of the game's frames each time its own clock comes round (clock_wait) */
        const bool vrr_package = VRR_PACKAGE;
        const bool paced = app.settings.frame_pacing && !app.settings.framegen && !back && !fast_forward &&
                           !bfi_active && core_hz > 20.0;
        /* With the clock in charge, when the presents reach the screen says what it does: with VRR, one each of the
         * game's frame times (the median gap is its period); at a fixed refresh they land on its vblanks (16.683 ms at
         * 59.94 Hz: another median). Not following: the screen paces the game for the rest of the session, one frame a
         * refresh with the sound fitted to it; at a fixed 120 Hz (gaps of 8.3 ms seen) each frame for two refreshes */
        double pm_median, pm_min;
        int pm_count;
        unsigned pm_window;
        const bool pm = plat_present_stats(&pm_median, &pm_min, &pm_count, &pm_window);
        const double period_ms = 1000.0 / core_hz;
        if (pm && clock_pacing && !fixed_screen && pm_window >= clock_from_window && pm_count > 60 &&
            fabs(pm_median - period_ms) > 0.025)
        {
            fixed_screen = true;
            SwanStationPS5_log("pacing: the screen doesn't follow the game (a present every %.3f ms, the game's %.3f): "
                               "no VRR, the screen paces it",
                               pm_median, period_ms);
            screen_saw_vrr(false);
        }
        /* the presents a few windows on, still at the game's own pace: the TV follows it */
        if (pm && clock_pacing && !fixed_screen && pm_window >= clock_from_window + 3 && pm_count > 60 &&
            fabs(pm_median - period_ms) <= 0.025)
            screen_saw_vrr(true);
        if (pm && fixed_screen && !fixed_120 && pm_count > 60 && pm_min > 4.0 && pm_min < 12.0)
        {
            fixed_120 = true;
            SwanStationPS5_log("pacing: the screen is at a fixed 120 Hz (presents %.2f ms apart): each frame for two refreshes",
                               pm_min);
        }
        /* No VRR after all (fixed_screen): still a clock, but the screen's (59.94 Hz for a 60.10 Hz game, the game
         * 0.27% slower and the sound fitted to it): presents on this PS5 don't wait for the refresh (83 a second on a
         * 59.94 Hz mode once the clock let go), so nothing else would hold the game to the screen */
        /* Only a game whose rate is within 1% of the screen's (or of half a 120 Hz screen's) is held to it: 60.10 Hz on
         * 59.94 Hz. Any other (50 Hz, 57.5 Hz on 60 or 120 Hz with no VRR) keeps its own clock and its right speed, a
         * frame shown twice now and then */
        const bool near_screen = display_hz > 20.0 && fabs(display_hz / core_hz - 1.0) < 0.01;
        const bool near_half = display_hz > 20.0 && fabs(display_hz * 0.5 / core_hz - 1.0) < 0.01;
        const bool two_refreshes = paced && fixed_120 && near_half;
        const bool by_clock = paced && !two_refreshes && (vrr_package || display_hz > core_hz * 1.5);
        const bool screen_clock = by_clock && fixed_screen && near_screen;
        if (two_refreshes)
        {
            runs = (fixed_120_phase ^= 1);
            optimal_active = true;
            const double target = (double)per_frame * sound_frames;
            double error = ((double)queued - target) / target * 0.05;
            sound_ratio = 1.0 + (error < -0.005 ? -0.005 : error > 0.005 ? 0.005 : error);
        }
        static bool clock_is_screens;
        if (by_clock != clock_pacing || screen_clock != clock_is_screens)
        {
            if (screen_clock)
                SwanStationPS5_log("pacing: by a clock at the screen's %.2f Hz (the %.2f Hz game a little slower, its "
                                   "sound fitted to it)",
                                   display_hz, core_hz);
            else
                SwanStationPS5_log(!by_clock      ? "pacing: by the screen again (%.2f Hz game, %.2f Hz mode)"
                                   : fixed_screen ? "pacing: by the game's own clock, %.2f Hz, on a %.2f Hz mode (no VRR, too far "
                                                    "from the screen's rate to be held to it: a frame shown twice now and then)"
                                                  : "pacing: by the game's own clock, %.2f Hz, on a %.2f Hz mode (the TV follows it with VRR on)",
                                   core_hz, display_hz);
            clock_pacing = by_clock;
            clock_is_screens = screen_clock;
            clock_last = 0;
            double median, shortest;
            int count;
            unsigned window = 0;
            plat_present_stats(&median, &shortest, &count, &window);
            clock_from_window = window + 2; /* the window under way began before the clock: the one after it */
        }
        if (by_clock)
        {
            clock_period = (uint64_t)(1e6 / (screen_clock ? display_hz : core_hz) + 0.5);
            if (!clock_due || now > clock_due + 3 * clock_period || clock_due > now + 3 * clock_period)
                clock_due = now; /* starting, or back from a pause or a menu */
            clock_due += clock_period;
            runs = 1;
            optimal_active = true;
            const double target = (double)per_frame * sound_frames;
            double error = ((double)queued - target) / target * 0.05;
            sound_ratio = 1.0 + (error < -0.005 ? -0.005 : error > 0.005 ? 0.005 : error);
        }
#endif
    }
    plat_audio_set_ratio(sound_ratio);
    static bool rewind_hint;
    (void)rewind_hint;
    if (back)
    {
        /* step back two recorded moments a second... per refresh: smooth enough */
        static int pace;
        if (++pace >= 3)
        {
            pace = 0;
            if (play_rewind_step())
                host_run_frame(); /* draws the restored moment */
#if !defined(SwanStationPS5_STATION) /* YmirStation: no rewind yet, so nothing to turn on */
            else if (!app.settings.rewind && !rewind_hint)
            {
                app_toast("Turn on Rewind in Settings > System");
                rewind_hint = true;
            }
#endif
        }
        plat_audio_clear();
        runs = 0;
    }
    else if (fast_forward)
    {
        runs = segavr_wait ? 8 : 4;
        if (queued > per_frame * 3)
            plat_audio_clear(); /* keep up instead of queueing sound */
    }
#if defined(SwanStationPS5_DESKTOP)
    plat_want_fps_limit(fast_forward || back ? 0.0 : host_fps()); /* one present per core frame: 59.94 NTSC, 50 PAL */
#endif
    const BlackFrameStep bfi = black_frames_step(&black_frame_phase, bfi_active, runs, fast_forward || back);
    const bool bfi_dim = bfi.dim;
    runs = bfi.runs;
    if (timer.running)
        timer.seconds += app.dt;
    update_lightbars();
    static uint64_t emu_us, loops_since;
    static int emu_frames, loops;
    ++loops;
    /* what the pacing did, for comparing Optimal frame pacing on and off: refreshes by frames run, the sound's stretch */
    static int refreshes_by_runs[3], optimal_refreshes, pace_refreshes;
    static double ratio_min = 2.0, ratio_max = 0.0;
    if (!back && !fast)
    {
        ++refreshes_by_runs[runs < 0 ? 0 : runs > 2 ? 2 : runs];
        ++pace_refreshes;
        optimal_refreshes += optimal_active;
        if (optimal_active)
        {
            ratio_min = sound_ratio < ratio_min ? sound_ratio : ratio_min;
            ratio_max = sound_ratio > ratio_max ? sound_ratio : ratio_max;
        }
    }
    uint64_t emu_start = plat_ticks_us();
    /* Run-ahead: run the real frame, keep it, run 1 or 2 more to show where the
     * game is about to be (silently), then go back to the real one. What's on
     * screen answers the buttons that many frames sooner. */
    static void *ahead_state;
    static size_t ahead_size;
    /* run-ahead shows frames of a look-ahead that are not the game's own: Double frames needs the real ones */
    int ahead = !fast && !back && !app.settings.framegen ? app.settings.run_ahead : 0;
    if (ahead > 0 && runs > 0 && (!ahead_state || host_state_size() != ahead_size))
    {
        free(ahead_state); /* another game's states are another size */
        ahead_size = host_state_size();
        ahead_state = ahead_size ? malloc(ahead_size) : NULL;
    }
    for (int i = 0; i < runs && !host_core_stopped(); ++i)
    {
        host_run_frame();
        ra_frame();
        play_rewind_record();
        if (ahead > 0 && i == runs - 1 && ahead_state && host_state_size() == ahead_size &&
            host_serialize(ahead_state, ahead_size))
        {
            host_set_speculative(true);
            for (int k = 0; k < ahead; ++k)
                host_run_frame();
            host_unserialize(ahead_state, ahead_size);
            host_set_speculative(false);
        }
    }
    /* the core stopped the game on an emulation error: back to the shelf, saying so (no quick resume of it is kept) */
    if (host_core_stopped())
    {
        SwanStationPS5_log("the core stopped the game on an emulation error: back to the shelf");
        app_stop_game();
        app_toast_for("The game stopped: the emulator hit an error it can't go on from", 6.0f);
        return;
    }
    /* Quick resume: checkpoint every three minutes. */
    static float since_resume;
    since_resume += app.dt;
    if (since_resume > 180.0f && !bfi_dim)
    {
        since_resume = 0;
        play_save_resume(true);
    }
    /* auto-save: every 5, 10 or 15 minutes of play, the oldest of three slots */
    if (app.play_seconds < app.dt * 2)
        auto_since = 0; /* a game just started */
    app.play_seconds += app.dt;
    if (app.settings.autosave > 0 && !ra_hardcore())
    {
        auto_since += app.dt;
        if (auto_since > app.settings.autosave * 300.0f && !bfi_dim)
        {
            auto_since = 0;
            if (play_save_auto())
                auto_shown = 2.0f;
        }
    }
    emu_us += plat_ticks_us() - emu_start;
    emu_frames += runs;
    if (emu_frames >= 240)
    {
        /* the 4-second windows' lines: a window with something to see (the sound running dry, a late frame, a slow
         * controllers part, the game below speed), else one a minute */
        static int window;
        const double game_hz = host_fps();
        const bool notable = sound_dry ||
#if defined(STATION_VRR)
                             (clock_pacing && clock_late) || slow1.count ||
#endif
                             (game_hz > 1.0 && app.fps * 100.0 / game_hz < 97.0);
        const bool chatty = notable || window++ % 15 == 0;
        if (chatty)
            SwanStationPS5_log("emu: %.1f ms per emulated frame, %.1f fps measured, the game's own frames %u new, %u repeated",
                      emu_us / 1000.0 / emu_frames, app.fps, host_frames_new(), host_frames_repeated());
        if (chatty)
        {
            double core_hz = game_hz;
            SwanStationPS5_log("speed: game at %.1f%% (%.1f of %.2f fps), screen %.2f Hz, %.1f presents a second, Generate frames %s, frames shown for each of the game's: %d",
                               core_hz > 1.0 ? app.fps * 100.0 / core_hz : 0.0, app.fps, core_hz, plat_display_hz(),
                               loops_since && now > loops_since ? loops * 1000000.0 / (double)(now - loops_since) : 0.0,
                               app.settings.framegen == 2 ? "x4" : app.settings.framegen ? "x2" : "off",
                               plat_framegen_times() > 1 ? plat_framegen_times() : 1);
        }
        emu_us = 0;
        emu_frames = 0;
        loops = 0;
        loops_since = now;
        if (pace_refreshes)
        {
            if (chatty)
                SwanStationPS5_log("pacing: %s, %d refreshes: %d with no frame, %d with one, %d with two or more; sound speed %.4f to %.4f; "
                                   "sound queued %.0f ms (%s), ran dry %u times",
                                   optimal_refreshes * 2 > pace_refreshes ? "optimal" : "usual", pace_refreshes,
                                   refreshes_by_runs[0], refreshes_by_runs[1], refreshes_by_runs[2],
                                   optimal_refreshes ? ratio_min : 1.0, optimal_refreshes ? ratio_max : 1.0,
                                   queued * 1000.0 / (host_sample_rate() > 0 ? host_sample_rate() : 48000),
                                   app.settings.sound_latency == 1 ? "normal delay" : app.settings.sound_latency == 2 ? "low delay" : "automatic delay", sound_dry);
            sound_dry = 0;
            refreshes_by_runs[0] = refreshes_by_runs[1] = refreshes_by_runs[2] = 0;
            optimal_refreshes = pace_refreshes = 0;
            ratio_min = 2.0;
            ratio_max = 0.0;
        }
#if defined(STATION_VRR)
        if (clock_pacing && clock_count)
        {
            if (chatty)
                SwanStationPS5_log("clock: a frame every %.3f ms (%.2f Hz; the clock's %.3f ms), %.2f ms off at worst, "
                                   "%d of %d late",
                                   clock_sum / 1000.0 / clock_count, clock_count * 1e6 / (double)clock_sum,
                                   clock_period / 1000.0, clock_worst / 1000.0, clock_late, clock_count);
            if (chatty)
                SwanStationPS5_log("frame parts at worst: clock wait %.1f ms, controllers %.1f (reading them %.1f), picture "
                                   "to draw into %.1f, game %.1f (the core %.1f), drawing and present %.1f",
                                   part_worst[0] / 1000.0, part_worst[1] / 1000.0, poll_worst / 1000.0,
                                   part_worst[2] / 1000.0, part_worst[3] / 1000.0, host_run_worst_us(true) / 1000.0,
                                   part_worst[4] / 1000.0);
            if (slow1.count)
                SwanStationPS5_log("controllers part: %d times over 3 ms, %.0f to %.0f ms apart; the worst %.1f ms, the "
                                   "main thread working %.1f ms of it: reading %.1f, disc %.1f, menus %.1f, saves %.1f",
                                   slow1.count, slow1.gap_min / 1000.0, slow1.gap_max / 1000.0, slow1.wall / 1000.0,
                                   slow1.cpu / 1000.0, slow1.poll / 1000.0, slow1.disc / 1000.0, slow1.menus / 1000.0,
                                   slow1.saves / 1000.0);
            {
                const uint64_t keep = slow1.last_at;
                memset(&slow1, 0, sizeof(slow1));
                slow1.last_at = keep;
            }
            poll_reset = true;
            const double game_worst_us = (double)part_worst[3]; /* the game's own part, at worst, this window */
            memset(part_worst, 0, sizeof(part_worst));
            /* The clock falling behind: presents held to a fixed refresh (no VRR, even if the package asked for it)
             * hold the game to it (16.683 ms a frame at 59.94 Hz for a clock of 16.639: 0.26% behind; with VRR the
             * clock is kept to within a few microseconds). Where the presents can't be timed (plat_present_stats),
             * this is how to tell: a clock at the screen's rate then, one frame a refresh, the sound fitted to it */
            static int behind; /* windows in a row (two, not to be fooled by a game's slow moment) */
            /* Only a clock held to the refresh says "no VRR": frames on average one refresh apart (within 0.15%), the
             * game itself in time. A game that takes longer than its frame at moments (Yoshi's Island, a Super FX
             * game, 19.5 ms for 16.6 at worst) falls behind with VRR on too, its frames anything but one refresh
             * apart (16.820 ms on a 16.683 ms refresh): that is the game, not the screen */
            const double mean_us = clock_count ? (double)clock_sum / clock_count : 0.0;
            const double refresh_us = plat_display_hz() > 20.0 ? 1e6 / plat_display_hz() : 0.0;
            const bool held_to_refresh = refresh_us > 0.0 && fabs(mean_us / refresh_us - 1.0) < 0.0015;
            const bool game_in_time = game_worst_us < clock_period * 0.95;
            behind = clock_count > 120 && mean_us > clock_period * 1.0015 && held_to_refresh && game_in_time ? behind + 1 : 0;
            if (!fixed_screen && behind >= 2)
            {
                fixed_screen = true;
                SwanStationPS5_log("pacing: the clock can't keep the game's time (%.3f ms a frame for %.3f): no VRR, "
                                   "the screen paces it",
                                   clock_sum / 1000.0 / clock_count, clock_period / 1000.0);
            }
            clock_sum = clock_worst = 0;
            clock_count = clock_late = 0;
        }
        {
            double median, shortest;
            int count;
            unsigned window;
            if (app.screen == SCREEN_GAME && plat_present_stats(&median, &shortest, &count, &window))
                SwanStationPS5_log("screen: presents shown every %.3f ms (median; %.2f Hz), %.2f at the shortest, %d in 2 s%s",
                                   median, median > 0.0 ? 1000.0 / median : 0.0, shortest, count,
                                   fixed_120 ? ": fixed 120 Hz" : fixed_screen ? ": fixed" : clock_pacing ? ": following the game" : "");
        }
#endif
    }
    fps_frames += runs;
    if (now - fps_window_start >= 1000000)
    {
        app.fps = fps_frames * 1000000.0f / (float)(now - fps_window_start);
        /* the game's own frames among them: a 30 fps game on a 60 fps core repeats every picture */
        uint32_t news = host_frames_new(), repeats = host_frames_repeated();
        uint32_t all_frames = news - fps_news_at + repeats - fps_repeats_at;
        app.real_fps = all_frames ? app.fps * (float)(news - fps_news_at) / (float)all_frames : app.fps;
        fps_news_at = news;
        fps_repeats_at = repeats;
        fps_frames = 0;
        fps_window_start = now;
    }
    if (!bfi_active && runs == 0 && now - last_us < 4000)
        plat_sleep_us(1000);
    last_us = now;

    app_draw_game(bfi_dim ? black_frames_dim(app.settings.black_frame_intensity) : 255);
    if (auto_shown > 0)
    {
        /* a quiet sign that an auto-save was written */
        auto_shown -= app.dt;
        float a = auto_shown > 1.6f ? (2.0f - auto_shown) / 0.4f : auto_shown < 0.5f ? auto_shown / 0.5f : 1.0f;
        draw_rrect(plat_width() - 96, plat_height() - 96, 64, 64, 32, argb_alpha(0xb0000000u, a));
        icon_draw(ICON_DEVICE_FLOPPY, plat_width() - 82, plat_height() - 82, 36, argb_alpha(TH_TEXT, a));
    }
    if (app.settings.show_fps)
    {
        char f[64];
        double fg_hz = plat_framegen_hz();
        if (fg_hz > 1.0)
        {
            /* frames being generated: the frames the eye gets, each of the game's own and those generated, up to the screen's rate (25 -> 50) */
            double own = app.real_fps > 1.0f ? app.real_fps : app.fps;
            int times = plat_framegen_times();
            double shown = own * (times > 1 ? times : 2) < fg_hz ? own * (times > 1 ? times : 2) : fg_hz;
            snprintf(f, sizeof(f), "%.1f FPS (%s %.1f) | FG x%d", shown, tr("game"), own, times > 1 ? times : 2);
        }
        else if (app.real_fps > 0.0f && app.fps - app.real_fps >= 1.0f)
            snprintf(f, sizeof(f), "%.1f FPS (%s %.1f)", app.fps, tr("game"), app.real_fps);
        else
            snprintf(f, sizeof(f), "%.1f FPS", app.fps);
        float w = text_width(26, FONT_BOLD, f) + 40;
        draw_rrect(24, 24, w, 52, 26, 0xb0000000u);
        text_draw(44, 36, 26, FONT_BOLD, TH_GOOD, ALIGN_LEFT, f);
    }
    speed_icon = (fast || back) ? (back ? ICON_HISTORY : ICON_PLAYER_TRACK_NEXT) : 0; /* drawn by draw_speed_icon, over everything */
    app_draw_toast();
}

/* Play time: counted while a game runs (not while its menu is open). */
static void count_play_time(void)
{
    static float seconds;
    static uint64_t saved_at;
    if (!app.game || app.screen != SCREEN_GAME)
        return;
    seconds += app.dt;
    if (seconds < 1.0f)
        return;
    GameStats *st = game_is_bios(app.game) ? NULL : stats_get(app.game->id);
    if (st)
        st->seconds += (uint32_t)seconds;
    seconds -= (float)(uint32_t)seconds;
    uint64_t now = plat_ticks_us();
    if (now - saved_at > 60000000) /* write it down once a minute */
    {
        store_ra_progress(st);
        stats_save_async();
        saved_at = now;
    }
}

/* ---------------------------------------------------------------- main */

#if defined(__PROSPERO__)
static int stop_services(void *done)
{
    remote_update(false);
    ra_shutdown();
    covers_stop();
    SDL_AtomicSet((SDL_atomic_t *)done, 1);
    return 0;
}
#endif

#if defined(STATION_VR)
/* RedStation, with the PS VR2's screen fixed in the room: Options held for a second puts it in front of you again, as
 * in the headset's own games. Held back while it's down, so the hold reaches nothing else; a shorter press reaches the
 * game (Start) or the screen when it's let go, as a press of a few frames. Touchpad + Options (the game menu) is let
 * through as it is. */
static void vr_options_hold(PadState *pads)
{
    static uint64_t since[SwanStationPS5_MAX_PADS];
    static bool done[SwanStationPS5_MAX_PADS];
    static int pulse[SwanStationPS5_MAX_PADS];
    const bool active = vr_state() == VR_ON && !app.global.vr_follow;
    const uint64_t now = plat_ticks_us();
    for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
    {
        uint32_t *b = &pads[i].buttons;
        const bool down = (*b & BIT(BTN_START)) != 0;
        if (down && active && !(*b & BIT(BTN_MENU)) && (since[i] || !pulse[i]))
        {
            if (!since[i])
                since[i] = now, done[i] = false;
            if (!done[i] && now - since[i] >= 1000000)
            {
                done[i] = true;
                vr_recentre();
                app_toast("PS VR2: the screen is in front of you");
                sfx_play(SFX_CLICK);
            }
            *b &= ~BIT(BTN_START);
            continue;
        }
        if (since[i] && !down && !done[i])
            pulse[i] = 6; /* a short press: let go, so it goes on now */
        if (since[i] && down)
        {
            done[i] = true; /* the touchpad came down too (the game menu), or the headset went: Options as it is, and
                             * nothing more when it's let go */
            continue;
        }
        since[i] = 0;
        if (pulse[i] > 0)
        {
            *b |= BIT(BTN_START);
            --pulse[i];
        }
    }
}
#endif

#if defined(STATION_EMBEDDED)
/* embed.h: the sandbox refuses fstatfs (EPERM), so About > Drives and the extended and USB drives need the unlock */
#include "platform/ps5_unlock.h"
static bool embedded_drives_readable(void)
{
    return drive_free_mb("/data") >= 0;
}

bool station_embedded_unlock(char *error, size_t size)
{
    /* /data listed isn't enough here: a HEN may whitelist the title (it lists /data) and leave it in its sandbox,
     * where fstatfs is refused (EPERM). So the unlock is asked for until the drives' space can be read. */
    ps5_unlock_goal(embedded_drives_readable);
    const bool ok = plat_prepare_storage(error, size);
    ps5_unlock_goal(NULL);
    return ok;
}
#endif

#if defined(STATION_EMBEDDED) || defined(STATION_ARCADE_SETS)
/* A file copied whole (from an NFS share), to a .part renamed when it is all there; one already there, of its size,
 * is kept. progress returning false stops it. */
static bool copy_file(const char *from, const char *to, EmbedProgressFn progress, void *user, char *error, size_t size)
{
    struct stat src, dst;
    if (stat(from, &src) != 0)
    {
        snprintf(error, size, "not found: %s", from);
        return false;
    }
    if (stat(to, &dst) == 0 && dst.st_size == src.st_size)
        return true; /* copied before */
    if (progress)
        progress(0, (uint64_t)src.st_size, user); /* its size shows at once */
    SwanStationPS5_log("copy %s (%lld bytes): opening", from, (long long)src.st_size);
    const uint64_t copy_t0 = plat_ticks_us();
    nfs_copy_through(true); /* (a big file's read-ahead thread kept Sega Rally 2's copy from starting) */
    FILE *in = fopen(from, "rb");
    if (!in)
    {
        nfs_copy_through(false);
        snprintf(error, size, "can't read %s (%s)", from, strerror(errno));
        return false;
    }
    char part[SwanStationPS5_PATH_MAX];
    snprintf(part, sizeof(part), "%s.part", to);
    FILE *out = fopen(part, "wb");
    if (!out)
    {
        snprintf(error, size, "can't write %s (%s)", part, strerror(errno));
        fclose(in);
        return false;
    }
    const size_t chunk = 1u << 20;
    uint8_t *buffer = malloc(chunk);
    uint64_t done = 0, total = (uint64_t)src.st_size;
    bool ok = buffer != NULL;
    if (!ok)
        snprintf(error, size, "no memory");
    while (ok)
    {
        size_t got = fread(buffer, 1, chunk, in);
        if (got == 0)
        {
            if (ferror(in))
            {
                snprintf(error, size, "reading %s failed", from);
                ok = false;
            }
            break;
        }
        if (fwrite(buffer, 1, got, out) != got)
        {
            snprintf(error, size, "writing %s failed (%s)", part, strerror(errno));
            ok = false;
            break;
        }
        if (done == 0)
            SwanStationPS5_log("copy %s: the first %zu bytes after %.1f s", from, got,
                               (plat_ticks_us() - copy_t0) / 1e6);
        done += got;
        if (progress && !progress(done, total, user))
        {
            snprintf(error, size, "stopped");
            ok = false;
        }
    }
    free(buffer);
    fclose(in);
    nfs_copy_through(false);
    if (fclose(out) != 0 && ok)
    {
        snprintf(error, size, "writing %s failed", part);
        ok = false;
    }
    if (ok && done != total)
    {
        snprintf(error, size, "%s: %llu of %llu bytes read", from, (unsigned long long)done, (unsigned long long)total);
        ok = false;
    }
    if (ok && rename(part, to) != 0)
    {
        snprintf(error, size, "can't rename %s (%s)", part, strerror(errno));
        ok = false;
    }
    if (!ok)
        remove(part);
    SwanStationPS5_log("copy %s to %s: %s", from, to, ok ? "done" : error);
    return ok;
}
#endif

#if defined(STATION_EMBEDDED)
bool station_embedded_copy(const char *from, const char *to, EmbedProgressFn progress, void *user, char *error,
                           size_t size)
{
    return copy_file(from, to, progress, user, error, size);
}

static bool embedded_started;

void station_embedded_look(EmbedLook *out)
{
    memset(out, 0, sizeof(*out));
    if (theme_current() < 0 || !theme.font_regular)
        return;
    const char *fonts[2] = {theme.font_regular, theme.font_bold};
    char *dst[2] = {out->font_regular, out->font_bold};
    for (int i = 0; i < 2; ++i)
    {
        if (fonts[i][0] == '/')
            str_copy(dst[i], sizeof(out->font_regular), fonts[i]);
        else
            plat_asset_path(dst[i], sizeof(out->font_regular), fonts[i]);
    }
    out->pill = TH_PILL_A(0xf0);
    out->text = TH_TEXT;
    out->focus = TH_FOCUS;
}

void station_embedded_loading(const char *heading, float progress, const char *line, const char *warning,
                              const char *hint, bool moving)
{
    if (!embedded_started)
        return;
#if defined(STATION_ARCADE_SHELF)
    /* the picked game's title screen as the launch left it, and the arcade apps' loading screen over it */
    if (!plat_begin_frame(0xff000000u))
        return;
    shelf_draw_launch_backdrop();
    shelf_draw_loading_screen(heading ? heading : tr("Loading"), progress, line, warning, hint, 1.0f, moving);
    plat_end_frame();
#else
    (void)heading, (void)progress, (void)line, (void)warning, (void)hint, (void)moving;
#endif
}

int station_embedded_menu(const EmbedMenu *menu)
{
    if (!embedded_started || !menu)
        return EMBED_MENU_RESUME;
    /* the game the host runs: its file as the shelf knows it, else the shelf's file of the same name (a copy from an
     * NFS share); no folder of games guessed at (any game in it would do) */
    int index = -1;
    for (int i = 0; menu->game_path && i < app.library.count && index < 0; ++i)
        if (!strcmp(app.library.games[i].path, menu->game_path))
            index = i;
    if (index < 0 && menu->game_path && menu->game_path[0])
    {
        /* a copy of a game on an NFS share: the shelf's game of the same file */
        const char *slash = strrchr(menu->game_path, '/');
        const char *name = slash ? slash + 1 : menu->game_path;
        for (int i = 0; i < app.library.count && index < 0; ++i)
        {
            const char *own = strrchr(app.library.games[i].path, '/');
            if (strcmp(own ? own + 1 : app.library.games[i].path, name) == 0)
                index = i;
        }
    }
    /* else the last game played, for the menu alone: it could be another game (or another index once the shelf has
     * been scanned again), so no picture is kept for it (embedded_screenshot) */
    embedded_game_known = index >= 0;
    if (index >= 0)
        SwanStationPS5_log("embedded: %s is the shelf's %s", menu->game_path, app.library.games[index].path);
    else
    {
        index = app.global.last_game;
        SwanStationPS5_log("embedded: %s isn't on the shelf: no pictures are kept for it", menu->game_path ? menu->game_path : "");
    }
    if (index < 0 || index >= app.library.count)
    {
        SwanStationPS5_log("embedded: the in-game menu: %s isn't on the shelf", menu->game_path ? menu->game_path : "");
        return EMBED_MENU_RESUME;
    }
    embedded_menu = menu;
    embedded_screens_now = 0;
    embedded_test_menu_now = 0;
    embedded_menu_result = EMBED_MENU_RESUME;
    embedded_backdrop = menu->frame && menu->width > 0 && menu->height > 0
                            ? plat_texture_create(menu->frame, menu->width, menu->height, true)
                            : NULL;
    app.game = &app.library.games[index];
    app.game_index = index;
    app.settings = app.global;
    menu_open();
    SwanStationPS5_log("embedded: the in-game menu over %s", shelf_game_title(app.game));
    char unused[8];
    station_embedded_run(unused, sizeof(unused));
    const int result = embedded_menu_result;
    plat_texture_free(embedded_backdrop);
    embedded_backdrop = NULL;
    embedded_menu = NULL;
    app.game = NULL;
    app.screen = SCREEN_LIBRARY;
    app.settings = app.global;
    SwanStationPS5_log("embedded: the in-game menu closed (%d)", result);
    return result;
}

#if defined(STATION_EMBEDDED)
/* What an older build kept in <root>/station, moved up into <root> (the shelf's data folder is Supermodel's own now):
 * each file and folder that isn't there yet, a folder that is merged into it, under Supermodel's names for the
 * folders it has too (screenshots, log, saves). Anything already there stays as it is, and so does its old copy. */
static void move_merge(const char *from, const char *to)
{
    struct stat st;
    if (stat(to, &st) != 0)
    {
        if (rename(from, to) != 0)
            SwanStationPS5_log("data: could not move %s to %s (errno %d)", from, to, errno);
        return;
    }
    if (!S_ISDIR(st.st_mode) || !path_is_dir(from))
        return;
    DIR *d = opendir(from);
    if (!d)
        return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL)
    {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
            continue;
        char a[SwanStationPS5_PATH_MAX], b[SwanStationPS5_PATH_MAX];
        path_join(a, sizeof(a), from, e->d_name);
        path_join(b, sizeof(b), to, e->d_name);
        move_merge(a, b);
    }
    closedir(d);
    rmdir(from); /* (only when all of it moved) */
}

static void embedded_move_old_data(const char *root)
{
    char old[SwanStationPS5_PATH_MAX];
    path_join(old, sizeof(old), root, "station");
    if (!path_is_dir(old))
        return;
    static const char *const renamed[][2] = {{"screenshots", STATION_SCREENSHOTS}, {"logs", "log"}, {"saves", "saves"},
                                             {"states", "saves"}, {"bios", "cache"}, {"cheats", "cache"}};
    DIR *d = opendir(old);
    if (!d)
        return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL)
    {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
            continue;
        const char *name = e->d_name;
        for (size_t i = 0; i < sizeof(renamed) / sizeof(renamed[0]); ++i)
            if (!strcmp(name, renamed[i][0]))
                name = renamed[i][1];
        char a[SwanStationPS5_PATH_MAX], b[SwanStationPS5_PATH_MAX];
        path_join(a, sizeof(a), old, e->d_name);
        path_join(b, sizeof(b), root, name);
        move_merge(a, b);
    }
    closedir(d);
    rmdir(old);
}
#endif

int station_embedded_run(char *path, size_t size)
{
    int argc = 1;
    char *argv[] = {(char *)SwanStationPS5_NAME, NULL};
    embedded_picked = false;
    if (embedded_started && embedded_menu)
    {
        /* the in-game menu (station_embedded_menu), over the host's paused game: silent (the host's game keeps the
         * console's sound device) */
        app.quit_requested = false;
        SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
        embedded_fade_in = 0.0f;
        nav_held_ignored = true;
        goto resume;
    }
    if (embedded_started)
    {
        /* back from the host's game, or from its menu: the shelf as it was left */
        plat_audio_open(UI_RATE);
        plat_audio_clear();
        app.quit_requested = false;
        SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
        SwanStationPS5_log("embedded: back on the shelf");
        embedded_fade_in = 1.0f;
        nav_held_ignored = true;
        goto resume;
    }
    embedded_started = true;
#else
int main(int argc, char **argv)
{
#endif
    for (int i = 1; i < argc; ++i)
    {
        if (strcmp(argv[i], "--rom") == 0 && i + 1 < argc)
            str_copy(launch_rom, sizeof(launch_rom), argv[++i]);
        else if (strcmp(argv[i], "--exit-after-game") == 0)
            exit_after_game = true;
    }
    /* First thing: proves the loader accepted the title and main() runs. (Turned off: the notice showed on screen.)
    plat_notify("SwanStationPS5 " SwanStationPS5_VERSION " starting...");
    */
    char root[SwanStationPS5_PATH_MAX];
    plat_default_root(root, sizeof(root));
#if defined(STATION_EMBEDDED)
    embedded_move_old_data(root);
#endif
    config_paths(&app.paths, root);
#if defined(STATION_EMBEDDED)
    str_copy(app.paths.games, sizeof(app.paths.games), embed_games_dir()); /* the host's ROM folder */
#endif

#if defined(STATION_VR)
    /* RedStation: the PS VR2 system modules loaded before the storage is unlocked: after it, loading them fails
     * (HLA-PSVR2's finding; the headset view then can't start) */
    vr_preload();
#endif
    /* Unlock before SDL starts any thread: the HEN changes this process's
     * credentials, which Porpoise did not survive with threads running. */
#if defined(STATION_EMBEDDED)
    app.sandboxed = false; /* the host unlocked the storage before its threads started */
    snprintf(app.sandbox_reason, sizeof(app.sandbox_reason), "the host's");
#else
    app.sandboxed = !plat_prepare_storage(app.sandbox_reason, sizeof(app.sandbox_reason));
#endif
    /* An empty file called reset-settings, beside the settings file, asks for clean settings by hand: removed before
     * anything reads it (and the signed-in profile's once the profiles are known). */
    char reset_marker[SwanStationPS5_PATH_MAX];
    path_join(reset_marker, sizeof(reset_marker), app.paths.root, "reset-settings");
    const bool settings_reset = path_exists(reset_marker);
    if (settings_reset)
        remove(app.paths.config);
    /* A new version after settings written by another: the first screen says so, the settings kept (the files of
     * versions before 1.1.4 carry no version). */
    char saved_version[32] = "";
    const bool version_changed =
        !settings_reset && path_exists(app.paths.config) &&
        (!config_peek_string(app.paths.config, "version", saved_version, sizeof(saved_version)) ||
         strcmp(saved_version, SwanStationPS5_VERSION) != 0);
    /* frame interpolation wants the 120 Hz mode, chosen when the screen opens */
    /* video_mode (0.9.1 on: 0 60 Hz, 1 120 Hz, 2 Automatic); before it, video_out, whose 0 was only the old default: 120 Hz
     * chosen counts, the rest is Automatic now */
    char video_out[8] = "";
    if (!config_peek_string(app.paths.config, "video_mode", video_out, sizeof(video_out)))
    {
        char old[8] = "";
        config_peek_string(app.paths.config, "video_out", old, sizeof(old));
        str_copy(video_out, sizeof(video_out), atoi(old) == 1 ? "1" : "2");
    }
#if defined(STATION_VRR)
    /* the 120 Hz mode whenever the package's param.json offers it (attribute3: every Station app's main package does, with
     * VRR; its compatibility package doesn't, and stays at 60 Hz), unless Video output says 60 Hz */
    const bool high_refresh = !video_out[0] || atoi(video_out) != 0;
#else
    /* 120 Hz asked for, or Automatic (2, and a new install's: no setting yet): the 120 Hz mode when the TV has it */
    const bool high_refresh = !video_out[0] || atoi(video_out) == 1 || atoi(video_out) == 2;
#endif
    if (high_refresh)
    {
        static const char *const params[] = {"/mnt/sandbox/" SwanStationPS5_TITLE_ID "_000/app0/sce_sys/param.json", "/app0/sce_sys/param.json",
                                             "/data/homebrew/" SwanStationPS5_TITLE_ID "/sce_sys/param.json"};
        for (size_t i = 0; i < sizeof(params) / sizeof(params[0]); ++i)
        {
            FILE *f = fopen(params[i], "rb");
            if (!f)
                continue;
            fclose(f);
            setenv("PS5_VIDEOOUT_PARAM_JSON", params[i], 0);
            SwanStationPS5_log("screen: param.json for the 120 Hz mode: %s", params[i]);
#if defined(STATION_VRR)
            {
                char text[4096];
                FILE *pf = fopen(params[i], "rb");
                const size_t got = pf ? fread(text, 1, sizeof(text) - 1, pf) : 0;
                if (pf)
                    fclose(pf);
                text[got] = '\0';
                const char *at = strstr(text, "\"attribute3\"");
                at = at ? strchr(at, ':') : NULL;
                param_attribute3 = at ? (unsigned)strtoul(at + 1, NULL, 10) : 0;
                SwanStationPS5_log("screen: attribute3 %u (%s)", param_attribute3,
                                   param_attribute3 & 0x80000u   ? "high-refresh VRR"
                                   : param_attribute3 & 0x40000u ? "VRR"
                                   : param_attribute3 & 0x40u    ? "120 Hz"
                                                                 : "60 Hz");
            }
#endif
            break;
        }
    }
    else
        setenv("PS5_VIDEOOUT_PARAM_JSON", "/nonexistent", 1);
    plat_want_high_refresh(high_refresh);
    plat_want_output(2); /* always 4K (1080p when the TV lacks the mode) */

    if (!plat_init())
    {
        char msg[300];
        snprintf(msg, sizeof(msg), SwanStationPS5_TITLE ": %s", plat_init_error());
        plat_notify(msg);
        for (;;)
            plat_sleep_us(1000000);
    }

    if (!text_init())
        plat_notify(SwanStationPS5_TITLE ": interface font missing from assets/fonts");

    /* Sandboxed or not, files in /data open and save; only listing differs. */
    const char *dirs[] = {app.paths.root,   app.paths.games,  app.paths.bios,
                          app.paths.saves,  app.paths.states, app.paths.cheats,
                          app.paths.covers, app.paths.logs,   app.paths.cache};
    for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); ++i)
        make_dirs(dirs[i]);
#if defined(STATION_STEREO)
    {
        /* the arcade games' samples (MAME's sets, SubRoc-3D's), when they aren't beside the games */
        char samples[SwanStationPS5_PATH_MAX];
        path_join(samples, sizeof(samples), app.paths.root, "samples");
        make_dirs(samples);
    }
#endif
    bios_use_legacy_dir();
    bios_choices_scan(app.paths.bios); /* before the settings are read: the BIOS options list the folder's files */
    char probe[SwanStationPS5_PATH_MAX];
    path_join(probe, sizeof(probe), app.paths.root, ".write-test");
    FILE *pf = fopen(probe, "w");
    if (pf)
    {
        fclose(pf);
        remove(probe);
    }
    else
        snprintf(app.storage_error, sizeof(app.storage_error),
                 "%s isn't writable. Is the HEN running? (%s)", app.paths.root, app.sandbox_reason);
    char log_path[SwanStationPS5_PATH_MAX];
    path_join(log_path, sizeof(log_path), app.paths.logs, SwanStationPS5_NAME ".log");
    SwanStationPS5_log_open(log_path);
#if !defined(STATION_EMBEDDED) /* the host's crash report and console */
    ps5_crash_install(log_path);
#if defined(__PROSPERO__)
    /* the log's stderr lines go to klog: nc <PS5 IP> 3232 shows them live */
    extern int ps5_klog_capture_stderr(const char *prefix);
    ps5_klog_capture_stderr("");
#endif
#endif
    /* a second games folder on each extended storage, only when it is mounted */
    char found_drives[256];
    app.drive_count = drives_list(found_drives, sizeof(found_drives), -1);
    for (int i = 0; i < app.drive_count; ++i)
        drives_list(app.drive_text[i], sizeof(app.drive_text[i]), i);
    SwanStationPS5_log("drives found: %s", app.drive_count ? found_drives : "none");
    const char *const *ext_drives = drive_paths;
    for (int i = 0; i < DRIVE_EXT_COUNT; ++i)
    {
        struct stat ext;
        char games[64];
        snprintf(games, sizeof(games), "%s/" SwanStationPS5_TITLE "/games", ext_drives[i]);
        if (!drive_usable(i))
            SwanStationPS5_log("games folder %s: %s is not available", games, ext_drives[i]);
        else if (stat(games, &ext) == 0)
            SwanStationPS5_log("games folder %s: already exists", games);
        else if (make_dirs(games))
            SwanStationPS5_log("games folder %s: created successfully", games);
        else
            SwanStationPS5_log("games folder %s: could not be created (%s)", games, strerror(errno));
    }
    if (!stamp_is_fresh("disc-busy", 10)) /* the daemon may be writing a game right now */
    {
        discimport_cleanup(app.paths.games);
        for (int i = 0; i < DRIVE_EXT_COUNT; ++i)
        {
            if (!drive_usable(i))
                continue;
            char ext_games[SwanStationPS5_PATH_MAX];
            snprintf(ext_games, sizeof(ext_games), "%s/" SwanStationPS5_TITLE "/games", drive_paths[i]);
            discimport_cleanup(ext_games);
        }
    }
    app_started_us = plat_ticks_us();
    if (stamp_is_fresh("daemon-launch", 90))
    {
        opened_by_daemon = true;
        char marker[SwanStationPS5_PATH_MAX];
        path_join(marker, sizeof(marker), app.paths.root, "daemon-launch");
        remove(marker);
        SwanStationPS5_log("started by the disc daemon: no notice sounds for the first seconds");
    }
    if (stamp_is_fresh("open-library", 60))
    {
        char marker[SwanStationPS5_PATH_MAX];
        path_join(marker, sizeof(marker), app.paths.root, "open-library");
        remove(marker);
        disc_after_game = true;
        SwanStationPS5_log("started again after a game: the disc in the drive is shown on the shelf, with no question");
    }
    SwanStationPS5_log(SwanStationPS5_TITLE " %s starting, data root %s", SwanStationPS5_VERSION, app.paths.root);
    SwanStationPS5_log("screen: %s", plat_screen_info());
#if defined(__PROSPERO__) && !defined(STATION_EMBEDDED)
    extern size_t ps5_heap_size_mb(void);
    SwanStationPS5_log("heap: %zu MB of address range%s", ps5_heap_size_mb(),
              ps5_heap_size_mb() ? "" : " (unavailable: using the system heap)");
#endif
    SwanStationPS5_log(app.sandboxed ? "storage: sandboxed (%s)" : "storage: unlocked%s",
              app.sandboxed ? app.sandbox_reason : "");
    SwanStationPS5_log("storage probe before unlock: %s", plat_sandbox_probe());
#if !defined(STATION_EMBEDDED)
    vk_probe(app.paths.root); /* v2: proves the Vulkan driver runs; logs only */
#endif
    app.unlock_setting = !plat_unlock_disabled();

    if (!app.storage_error[0])
        profiles_startup(); /* whose saves, settings and stats */
    if (settings_reset)
    {
        remove(app.paths.config);
        remove(reset_marker);
        remove_game_settings();
        SwanStationPS5_log("settings: clean start, asked for by hand");
    }
    /* no settings yet (a new install, a new profile's first start, or settings reset by hand): the setup comes first */
    const bool first_start = !app.storage_error[0] && !path_exists(app.paths.config);
    if (version_changed)
    {
        SwanStationPS5_log("settings: saved by %s, this is %s: asking", saved_version[0] ? saved_version : "an older version",
                           SwanStationPS5_VERSION);
        reset_question_open();
    }
    config_load(&app.global, app.paths.config);
#if defined(STATION_EMBEDDED)
    /* no NFS shares of the shelf's own: the host's, as it is set there */
    if (!app.global.nfs_shares[0])
        str_copy(app.global.nfs_shares, sizeof(app.global.nfs_shares), embed_nfs_share());
#endif
    app.settings = app.global;
    screen_check_rate(); /* 120 Hz found (or gone) since the last start: a notice */
#if defined(STATION_MD)
    app_md_bios_sync();
#endif
    {
        char sbi_dir[SwanStationPS5_PATH_MAX];
        path_join(sbi_dir, sizeof(sbi_dir), app.paths.cache, "nfs-sbi");
        nfs_set_sbi_dir(sbi_dir);
    }
    if (app.global.nfs_shares[0])
    {
        char nfs_error[256];
        if (!nfs_set_shares(app.global.nfs_shares, nfs_error, sizeof(nfs_error)))
            SwanStationPS5_log("nfs: %s", nfs_error);
    }
    i18n_set(app.global.language);
#if defined(STATION_ARCADE_SHELF)
    theme_scan_custom(app.paths.root); /* (those on the shares once they are up: below, after the mount) */
#endif
    theme_apply(app.global.theme);
    stats_load(app.paths.user);
    state_save_init();
    plat_audio_open(UI_RATE);
    sfx_init(UI_RATE);
    sfx_configure(app.global.ui_sound, (app.global.ui_volume + 1) * 25);
    if (!app.storage_error[0])
    {
        ra_init(&app.paths);
        stats_set_ra_mode(ra_hardcore());
        gamedb_start(); /* DuckStation's game database, downloaded once */
    }
    remote_update(app.global.remote && !app.storage_error[0]);
#if !SwanStationPS5_STATION /* SwanStationPS5's releases: YmirStation has none of its own to look for yet */
    if (app.global.update_check && !app.storage_error[0])
        update_check();
#endif
    shelf_init(app.global.last_game);
    if (!app.storage_error[0])
        app_rescan();
    shelf_select_game(app.global.last_game);
#if defined(STATION_XBASED)
    take_load_state();
#endif
    if (launch_rom[0] && !app.storage_error[0])
    {
        const int index = game_for_launch_path(launch_rom);
        SwanStationPS5_log("forwarder: --rom %s -> %s%s", launch_rom,
                           index >= 0 ? app.library.games[index].path : "not in the library",
                           exit_after_game ? " (exit after the game)" : "");
        if (index >= 0)
        {
            shelf_select_game(index);
            app_start_game(index, false);
            started_from_argument = app.screen == SCREEN_GAME;
        }
#if defined(STATION_XBASED)
        else
            launch_pending_until = plat_ticks_us() + 30000000ull; /* (started once the shelf has it: below) */
#endif
    }
#if defined(STATION_SUPERMODEL)
    /* Supermodel's few setup pages (theme, games, free play and the Screenshot how-to): once, then from Settings */
    char setup_done[SwanStationPS5_PATH_MAX];
    path_join(setup_done, sizeof(setup_done), app.paths.root, "setup-done");
    (void)first_start;
    const bool setup_due = !path_exists(setup_done) || app.global.setup_next_start;
    if (setup_due && !app.storage_error[0])
    {
        FILE *done = fopen(setup_done, "w");
        if (done)
            fclose(done);
    }
    if (setup_due && !app.storage_error[0] && app.screen == SCREEN_LIBRARY)
#elif defined(STATION_EMBEDDED)
    (void)first_start; /* no setup: the host's settings and folders */
    if (false)
#else
    if ((first_start || app.global.setup_next_start) && app.screen == SCREEN_LIBRARY && !opened_by_daemon)
#endif
    {
        if (app.global.setup_next_start)
        {
            app.global.setup_next_start = app.settings.setup_next_start = false; /* once */
            app_save_settings();
        }
        setup_open(SCREEN_LIBRARY);
    }
    SwanStationPS5_log("build: %s %s, %s", __DATE__, __TIME__, BUILD_PATCH);
    /* (Turned off: the notice showed on screen.)
    plat_notify("SwanStationPS5 ready");
    */

#if defined(STATION_EMBEDDED)
resume:;
#endif
    bool quit = false;
    PadState pads[SwanStationPS5_MAX_PADS];
    uint64_t last = plat_ticks_us();
    const uint64_t opened = last;
    bool auto_update_tried = false;
    while (!quit)
    {
#if defined(STATION_EMBEDDED)
        /* a game for the host: the last frame (the shelf's black one, coverflow.c's start_black) stays on screen
         * while the host loads it; the shelf isn't drawn again until the game is over */
        if (embedded_picked)
            break;
        /* the in-game menu closed: back to the host's game */
        if (embedded_menu && (app.screen == SCREEN_GAME || app.screen == SCREEN_LIBRARY))
            break;
#endif
        uint64_t now = plat_ticks_us();
        app.dt = (float)(now - last) / 1e6f;
        if (app.dt > 0.1f)
            app.dt = 0.1f;
        last = now;

        /* An update found at start installs by itself, once, a second after the app opened (or when found, if later) */
        if (!auto_update_tried && update_state() == UPDATE_AVAILABLE && now - opened >= 1000000)
        {
            auto_update_tried = true;
            app_toast_for("An update is available and will be installed on your next restart.", 4.0f);
            update_install();
        }

        uint64_t part_t = plat_ticks_us();
#if defined(STATION_VRR)
        if (clock_pacing && app.screen == SCREEN_GAME)
            clock_wait(); /* the game's next frame is due then: the controllers are read just before it runs */
#endif
        part_end(0, &part_t);
        const uint64_t p1_cpu = thread_cpu_us();
        plat_poll(pads, &quit);
#if defined(STATION_VR)
        vr_options_hold(pads);
#endif
        {
            static uint64_t poll_worst_local;
            const uint64_t polled = plat_ticks_us() - part_t;
            if (polled > poll_worst_local)
                poll_worst_local = polled;
            poll_worst = poll_worst_local;
            if (poll_reset)
                poll_worst_local = poll_reset = 0;
        }
        if (app.quit_requested)
            quit = true;
        memcpy(app.pads, pads, sizeof(app.pads));
        const uint64_t p1_polled = plat_ticks_us();
        uint32_t pressed = nav_pressed(pads);
        disc_auto_frame();
#if defined(STATION_ARCADE_SETS)
        nfs_copy_input(&pressed);
#endif
        const uint64_t p1_disc = plat_ticks_us();
        if (!confirm_input(&pressed) && !question_input(&pressed) && !sbi_check_input(&pressed) && !disc_ask_input(&pressed) && !play_input(&pressed) && !import_input(&pressed))
            message_box_input(&pressed);
        const uint64_t p1_menus = plat_ticks_us();
        /* the shelf and settings paint a full-screen backdrop: no clear needed */
        bool backdrop = app.screen == SCREEN_LIBRARY || (app.screen == SCREEN_SETTINGS && !app.game);
        state_save_poll();
        {
            const uint64_t end = plat_ticks_us();
            if (app.screen == SCREEN_GAME && end - part_t > 3000)
            {
                if (slow1.last_at)
                {
                    const uint64_t gap = end - slow1.last_at;
                    if (!slow1.gap_min || gap < slow1.gap_min)
                        slow1.gap_min = gap;
                    if (gap > slow1.gap_max)
                        slow1.gap_max = gap;
                }
                slow1.last_at = end;
                ++slow1.count;
                if (end - part_t > slow1.wall)
                {
                    slow1.wall = end - part_t;
                    slow1.cpu = thread_cpu_us() - p1_cpu;
                    slow1.poll = p1_polled - part_t;
                    slow1.disc = p1_disc - p1_polled;
                    slow1.menus = p1_menus - p1_disc;
                    slow1.saves = end - p1_menus;
                }
            }
        }
        part_end(1, &part_t);
        if (!plat_begin_frame(backdrop ? 0 : 0xff000000u))
        {
            plat_sleep_us(1000);
            continue;
        }
#if defined(STATION_NAOMI)
        frame_open = true;
#endif
        part_end(2, &part_t);
        static const char *const screen_names[] = {"library", "game",         "menu",
                                                   "settings", "cheats", "achievements",
                                                   "memory cards", "library stats", "manual",
                                                   "cheat search", "guide", "profile", "sign in", "text input", "setup"};
        ps5_crash_step(screen_names[app.screen]);
        static enum Screen last_screen = SCREEN_LIBRARY;
        enum Screen this_screen = app.screen;
        /* the lights the app sets (player colours, cover colour, analog mode) are only on inside a game */
        if (!app.game && app.settings.lightbar != 0)
            for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
                plat_set_lightbar(i, 0x000000);
#if defined(SwanStationPS5_DESKTOP)
        /* the limit is set by game_screen (the game's own rate); any other screen, a pause too, has none */
        if (app.screen != SCREEN_GAME)
            plat_want_fps_limit(0.0);
#endif
        const bool part_game = app.screen == SCREEN_GAME;
#if defined(STATION_VR)
        /* RedStation: the headset's settings to its thread (src/platform/vr/vr.cpp), and a word when the game goes into
         * the headset or comes out of it */
        {
            /* the game in 3D while it's on screen; anything else (the shelf, Settings, the game menu over the game) the
             * TV's picture, mirrored into the headset flat (vk_mirror.inc) */
            const bool interface = app.screen != SCREEN_GAME;
            vr_configure(app.global.vr_enabled, app.global.vr_size, app.global.vr_distance, app.settings.vb_colour,
                         interface, app.global.vr_follow);
            vkp_mirror_want(interface && vr_state() == VR_ON);
            vkp_mirror_stereo(app.global.vr_shelf3d); /* (only where nothing but the interface is on the screen) */
            static VrState told = VR_OFF;
            const VrState now = vr_state();
#if defined(STATION_STEREO)
            host_set_vr(now == VR_ON); /* StereoStation: the eyes to the headset while it's on */
#endif
#if defined(STATION_MD)
            /* MegaStation: the game's frames to the headset while it's on; and where the head points, to the Sega VR
             * headset (Nuclear Rush) */
            host_set_vr(now == VR_ON);
            {
                float right, up;
                if (host_segavr() && vr_head(&right, &up))
                    host_segavr_head(right, up);
            }
#endif
            if (now != told)
            {
                if (now == VR_ON)
                    app_toast("PS VR2: the game is in the headset");
                else if (told == VR_ON && now == VR_LOOKING)
                    app_toast("PS VR2: headset switched off, the game is on the TV");
                else if (now == VR_UNSUPPORTED)
                    app_toast_for("PS VR2: this console's firmware isn't supported yet, so the game stays on the TV", 6.0f);
                told = now;
            }
        }
#endif
#if defined(STATION_CHIHIRO) && defined(__PROSPERO__)
        /* ChihiroStation: xbased's memory test (src/core/chihiro_probe.c), the first time the shelf shows, only when
         * asked for: a file named run-xbased-probe in the data folder, taken away as the test starts */
        static bool probed;
        if (!probed && app.screen == SCREEN_LIBRARY)
        {
            probed = true;
            const char *log_path = SwanStationPS5_DATA_ROOT "/xbased-probe-app.log";
            const char *marker = SwanStationPS5_DATA_ROOT "/run-xbased-probe";
            if (path_exists(marker))
            {
                extern int xbased_probe_run(const char *log_path, int to_stdout);
                remove(marker); /* first: a test that crashes the app isn't run again */
                SwanStationPS5_log("xbased: the memory test, into %s", log_path);
                const int failed = xbased_probe_run(log_path, 0);
                SwanStationPS5_log("xbased: the memory test: %d failed", failed);
                char note[200];
                snprintf(note, sizeof(note), "Memory test for xbased: %s. Report: %s", failed ? "some checks failed" : "all passed",
                         log_path);
                app_toast_for(note, 8.0f);
            }
        }
#endif
#if defined(STATION_STUB) && !defined(STATION_EMBEDDED)
        /* StubStation alone: what it is, the first time the shelf shows (Settings > About > Startup notice). Not every
         * app still on the test core: a new Station app or Supermodel's shelf never shows it. */
        static bool test_told;
        if (!test_told && app.screen == SCREEN_LIBRARY)
        {
            test_told = true;
            if (app.global.test_notice)
                app_toast_for("THIS IS NOT AN EMULATOR. " SwanStationPS5_TITLE " is a test app: its games test the "
                              "console, the screen and the interface. Settings > About turns this notice off.",
                              8.0f);
        }
#endif
#if defined(STATION_XBASED)
        /* the game a reset or a state started the title again for, once the library holds it (its NFS share is
         * read after the shelf opens), for 30 seconds at most */
        if (launch_pending_until && app.screen == SCREEN_LIBRARY)
        {
            const int index = game_for_launch_path(launch_rom);
            if (index >= 0)
            {
                launch_pending_until = 0;
                SwanStationPS5_log("launch: %s is on the shelf now, starting it", launch_rom);
                shelf_select_game(index);
                app_start_game(index, false);
            }
            else if (plat_ticks_us() > launch_pending_until)
            {
                launch_pending_until = 0;
                SwanStationPS5_log("launch: %s never came onto the shelf", launch_rom);
            }
        }
#endif
        switch (app.screen)
        {
        case SCREEN_LIBRARY: shelf_screen(pressed); break;
        case SCREEN_GAME:
            if (last_screen != SCREEN_GAME)
            {
                black_frame_phase = BFI_BRIGHT;
                int connected = 0;
                uint32_t held = 0;
                for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
                {
                    held_from_menu |= pads[i].buttons;
                    held |= pads[i].buttons;
                    connected += pads[i].connected;
                }
                if (last_screen != SCREEN_MENU && last_screen != SCREEN_SETTINGS)
                {
                    input_reported = false;
                    input_start_us = plat_ticks_us();
                    SwanStationPS5_log("input: game screen, %d pad(s) connected, buttons held at the start 0x%x", connected, held);
                }
            }
            game_screen(pads);
            break;
        case SCREEN_MENU: menu_screen(pressed); break;
        case SCREEN_SETTINGS:
            if (app.game && !app.settings_preview && (pressed & BIT(BTN_MENU)) && settings_preview_allowed())
            {
                app.settings_preview = true;
                app.settings_preview_time = 0;
                if (app.settings.manual_crop)
                    manual_crop_fix();
            }
            else if (app.settings_preview && (pressed & BIT(BTN_MENU)))
            {
                app.settings_preview = false;
                if (app.settings.manual_crop)
                    app_save_settings();
                sfx_play(SFX_BACK);
            }
            if (app.settings_preview && app.game)
            {
                app.settings_preview_time += app.dt;
                /* the game keeps running, without the pad: its picture, with the settings as they are now */
                PadState idle[SwanStationPS5_MAX_PADS];
                memcpy(idle, pads, sizeof(idle));
                for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
                {
                    idle[i].buttons = 0;
                    idle[i].lx = idle[i].ly = idle[i].rx = idle[i].ry = 0;
                    idle[i].l2 = idle[i].r2 = 0;
                    idle[i].touching = false;
                    idle[i].mouse_dx = idle[i].mouse_dy = 0;
                }
                if (app.settings.manual_crop)
                {
                    const int up = (pressed & BIT(BTN_UP)) != 0, down = (pressed & BIT(BTN_DOWN)) != 0,
                              left = (pressed & BIT(BTN_LEFT)) != 0, right = (pressed & BIT(BTN_RIGHT)) != 0,
                              l1 = (pressed & BIT(BTN_L1)) != 0, r1 = (pressed & BIT(BTN_R1)) != 0;
                    if (pressed & BIT(BTN_SQUARE))
                        manual_crop_edit(0, 0, 0, true);
                    else
                        manual_crop_edit(right - left, 2 * (down - up), 2 * (r1 - l1), false);
                }
                game_screen(idle);
                if (app.settings.manual_crop)
                {
                    const float t = app.settings_preview_time, in = t < 0.25f ? t / 0.25f : 1.0f;
                    const float w = 900, h = 266, x = (plat_width() - w) * 0.5f, y = plat_height() - h - 36 + (1.0f - in) * 60.0f;
                    char values[96], ratio[24];
                    draw_rrect(x, y, w, h, TH_RADIUS, argb_alpha(TH_CARD_A(0xf0), in));
                    text_draw_fit(x + 36, y + 22, 26, FONT_BOLD, argb_alpha(TH_TEXT, in), ALIGN_LEFT, w - 72,
                                  tr("Manual crop"));
                    text_draw_fit(x + 36, y + 66, 24, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, in), ALIGN_LEFT, w - 72,
                                  tr("{Left} {Right}  Stretch or narrow the picture, keeping its aspect ratio"));
                    text_draw_fit(x + 36, y + 102, 24, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, in), ALIGN_LEFT, w - 72,
                                  tr("{Up} {Down}  Move the picture up or down"));
                    text_draw_fit(x + 36, y + 138, 24, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, in), ALIGN_LEFT, w - 72,
                                  tr("{L1} {R1}  Move the picture left or right"));
                    text_draw_fit(x + 36, y + 174, 24, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, in), ALIGN_LEFT, w - 72,
                                  tr("{Square}  Back to the original area"));
                    crop_ratio_text(ratio, sizeof(ratio),
                                    (play_widescreen_active() ? 16.0f / 9.0f : host_aspect()) * app.settings.mc_w /
                                        app.settings.mc_h);
                    snprintf(values, sizeof(values), "%d%%   x %+d   y %+d   %s", app.settings.mc_w, app.settings.mc_x,
                             app.settings.mc_y, ratio);
                    text_draw_fit(x + 36, y + 216, 22, FONT_BOLD, argb_alpha(TH_TEXT, in), ALIGN_LEFT, w - 72, values);
                }
                {
                    const float t = app.settings_preview_time, in = t < 0.25f ? t / 0.25f : 1.0f,
                                slide = (1.0f - in) * (1.0f - in) * 80.0f;
                    const float w = 660, h = 116, x = (plat_width() - w) * 0.5f, y = -slide;
                    draw_rrect(x, y - TH_RADIUS, w, h + TH_RADIUS, TH_RADIUS, argb_alpha(TH_CARD_A(0xf0), in));
                    icon_draw(ICON_DEVICE_TV, x + 30, y + 30, 56, argb_alpha(TH_TEXT, in));
                    text_draw_fit(x + 120, y + 20, 30, FONT_BOLD, argb_alpha(TH_TEXT, in), ALIGN_LEFT, w - 140,
                                  tr("Preview"));
                    text_draw(x + 120, y + 66, 22, FONT_REGULAR, argb_alpha(TH_TEXT_DIM, in), ALIGN_LEFT,
                              tr("Press {Touchpad} to return to settings..."));
                }
                app_draw_toast();
            }
            else
                settings_screen(pressed);
            break;
        case SCREEN_CHEATS: cheats_screen(pressed); break;
        case SCREEN_ACHIEVEMENTS: achievements_screen(pressed); break;
        case SCREEN_MEMCARDS: memcards_screen(pressed); break;
        case SCREEN_STATS: library_stats_screen(pressed); break;
        case SCREEN_MANUAL: manual_screen(pressed); break;
        case SCREEN_CHEAT_SEARCH: cheat_search_screen(pressed); break;
        case SCREEN_GUIDE: guide_screen(pressed); break;
        case SCREEN_PROFILE: profile_screen(pressed); break;
        case SCREEN_RA_LOGIN: login_screen(pressed); break;
        case SCREEN_TEXT_INPUT: textinput_screen(pressed); break;
        case SCREEN_SETUP: setup_screen(pressed); break;
        default: break;
        }
        last_screen = this_screen;
        count_play_time();
        badges_prefetch_tick();
        remote_frame();
        /* a game's cheat file arrived from libretro-database */
        {
            const bool nostalgia = app.game && app.global.nostalgia && app.screen == SCREEN_GAME;
            sfx_silence(nostalgia);
            sfx_game_audio(app.game && app.screen == SCREEN_GAME);
            sfx_pump();
        }
        {
            static const int nfs_seconds[] = {5, 10, 15, 20, 30};
            static bool nfs_told;
            nfs_set_read_timeout(nfs_seconds[app.global.nfs_timeout >= 0 && app.global.nfs_timeout < 5 ? app.global.nfs_timeout : 2]);
            nfs_set_whole_file(app.global.nfs_whole_disc);
            {
                /* Keep disc copies on the console: <data>/cache/discs, up to the size chosen */
                /* Keep disc copies on the console: on an extended storage drive when one is plugged in (its writes
                 * matter less), <data>/cache/discs otherwise; worked out when the setting changes */
                static const uint64_t gb[] = {0, 10, 25, 50, 100};
                static char copies_dir[SwanStationPS5_PATH_MAX];
                static int copies_for = -1;
                const int k = app.global.nfs_disc_copies >= 0 && app.global.nfs_disc_copies < 5 ? app.global.nfs_disc_copies : 0;
                if (k != copies_for && (k || !copies_dir[0])) /* (turned off: the same folder, for its copies to go) */
                {
                    copies_for = k;
                    path_join(copies_dir, sizeof(copies_dir), app.paths.cache, "discs");
                    for (int d = 0; k && d < DRIVE_EXT_COUNT; ++d)
                        if (drive_usable(d))
                        {
                            char base[SwanStationPS5_PATH_MAX];
                            snprintf(base, sizeof(base), "%s/" SwanStationPS5_TITLE, drive_paths[d]);
                            mkdir(base, 0777);
                            snprintf(copies_dir, sizeof(copies_dir), "%s/disc-copies", base);
                            break;
                        }
                    if (k)
                        SwanStationPS5_log("nfs: disc copies kept in %s, up to %u GB", copies_dir, (unsigned)gb[k]);
                }
                nfs_set_disc_copies(copies_dir, gb[k] << 30);
            }
            const bool again = nfs_reconnecting() && app.game;
            if (again && !nfs_told)
                app_toast("Reconnecting to the NFS server.");
            nfs_told = again;
        }
        if (nfs_connection_lost() && app.game)
        {
            app_stop_game();
            app_toast("NFS communication was lost.");
            app_rescan();
        }
        if (ntfsfs_connection_lost() && app.game)
        {
            app_stop_game();
            app_toast("The NTFS disk was disconnected.");
            app_rescan();
        }
        rescan_async_poll();
        if (nfs_mount_finished() && !app.game)
        {
#if defined(STATION_ARCADE_SHELF)
            /* the shares' own themes, now they are up: the one chosen may be one of them */
            theme_scan_custom(app.paths.root);
            if (app.global.theme >= THEME_COUNT)
                theme_apply(app.global.theme < theme_count() ? app.global.theme : THEME_DEFAULT);
#endif
            nfs_rescan_from_mount = true;
            app_rescan();
            nfs_rescan_from_mount = false;
            if (nfs_notify)
            {
                nfs_notify = false;
                char detail[400], message[500];
                const int why = nfs_first_failure(detail, sizeof(detail));
                switch (why)
                {
                case NFS_FAIL_NONE: app_toast("NFS share connected."); break;
                case NFS_FAIL_NO_ANSWER: app_toast_for(tr("NFS share not connected: the server did not answer."), 6.0f); break;
                case NFS_FAIL_REFUSED: app_toast_for(tr("NFS share not connected: the server refused the mount."), 6.0f); break;
                case NFS_FAIL_NO_FOLDER: app_toast_for(tr("NFS share not connected: the folder is not on the server."), 6.0f); break;
                case NFS_FAIL_CONNECT:
                    app_toast_for(tr("NFS share not connected: the connection was refused or could not be made."), 6.0f);
                    break;
                case NFS_FAIL_CLOSED:
                    app_toast_for(tr("NFS share not connected: the server closed the connection."), 6.0f);
                    break;
                case NFS_FAIL_NAME:
                    app_toast_for(tr("NFS share not connected: the server's name could not be found."), 6.0f);
                    break;
                case NFS_FAIL_DENIED:
                    app_toast_for(tr("NFS share not connected: the server denies access to this console."), 6.0f);
                    break;
                case NFS_FAIL_NOT_EXPORTED:
                    snprintf(message, sizeof(message), "%s %.300s",
                             tr("NFS share not connected: that folder is not exported by the server. It exports:"), detail);
                    app_toast_for(message, 8.0f);
                    break;
                default:
                    snprintf(message, sizeof(message), "%s %.300s", tr("NFS share not connected:"), detail);
                    app_toast_for(message, 6.0f);
                    break;
                }
            }
            if (count_pending && !scan_async.thread) /* no scan of the share to wait for */
                toast_game_count();
        }
        if (cheats_fetch_finished() && app.game && !ra_hardcore() &&
            cheats_load(&app.cheats, app.game, app.paths.cheats))
        {
            cheats_apply(&app.cheats);
            play_widescreen(); /* the file may hold the game's widescreen code */
        }
        if (app.screen != SCREEN_SETTINGS)
            app.settings_preview = false;
        if (app.screen != SCREEN_GAME)
            ra_idle();
        part_end(3, &part_t);
        draw_achievement();
        sbi_check_draw();
        play_draw();
        import_draw();
        disc_ask_draw();
        message_box_draw();
        question_draw();
        confirm_draw();
#if defined(STATION_GAME_HELP)
        game_help_draw();
#endif
#if defined(STATION_ARCADE_SETS)
        nfs_copy_draw();
#endif
        toast_render();
        draw_speed_icon();
#if defined(STATION_EMBEDDED)
        /* the in-game menu just closed: the game's picture, not a black frame, until the host draws again */
        if (embedded_menu && app.screen == SCREEN_GAME)
            app_draw_game(255);
        /* back from the host's game: the shelf fades in from the black it left on */
        if (embedded_fade_in > 0.0f)
        {
            draw_rect(0, 0, (float)plat_width(), (float)plat_height(), argb_alpha(0xff000000u, embedded_fade_in));
            embedded_fade_in = fmaxf(embedded_fade_in - app.dt / 0.4f, 0.0f);
        }
#endif
#if defined(STATION_NAOMI)
        frame_open = false;
#endif
        plat_end_frame();
        part_end(4, &part_t);
        if (!part_game)
            memset(part_worst, 0, sizeof(part_worst)); /* a game's frames only */
    }

#if defined(STATION_EMBEDDED)
    /* back to the host: a game to run, or the player left; everything stays for the next call */
    config_save(&app.global, app.paths.config);
    if (!embedded_menu)
        plat_audio_close();
    SwanStationPS5_log_flush();
    if (embedded_menu)
        return embedded_menu_result;
    if (embedded_picked)
    {
        str_copy(path, size, embedded_path);
        SwanStationPS5_log("embedded: %s for the host", embedded_path);
        return 1;
    }
    SwanStationPS5_log("embedded: back to the host's menu");
    return 0;
#endif
    /* Only the desktop build gets here; the PS5 shell closes the title. */
    ps5_crash_step("shutdown");
    SwanStationPS5_log("shutdown: leaving the main loop");
    if (app.game)
        app_stop_game();
    state_save_shutdown();
    config_save(&app.global, app.paths.config);
#if defined(STATION_VR)
    vr_shutdown(); /* the headset's session closed (VR mode off) before the title goes */
#endif
    stats_shutdown();
    SwanStationPS5_log("shutdown: settings and stats saved");
#if !defined(__PROSPERO__)
    /* the console takes the title down with its threads and sockets: waiting for them (a cover download, a
     * RetroAchievements request, the phone's server) could leave the screen frozen for up to half a minute */
    remote_update(false);
    ra_shutdown();
    SwanStationPS5_log("shutdown: network and RetroAchievements stopped");
    covers_stop();
    plat_audio_close();
    icons_shutdown();
    ra_badges_shutdown();
    text_shutdown();
    library_free(&app.library);
    SwanStationPS5_log("shutdown: interface freed");
    plat_shutdown();
    SwanStationPS5_log("shutdown: done");
    SwanStationPS5_log_flush();
#endif
#if defined(__PROSPERO__)
    /* The system closes the title: exit()/_exit() raise SIGSYS on the console. As ProsperoStore does it: LoadExec
     * "exit" ends the title normally. */
    extern int sceSystemServiceLoadExec(const char *path, const char **arguments);
    /* extern int sceSystemServiceGetAppIdOfRunningBigApp(void);
     * extern int sceSystemServiceKillApp(int app_id, int how, int reason, int core_dump); */
    SwanStationPS5_log("shutdown: closing the title");
    {
        static SDL_atomic_t services_done;
        SDL_Thread *stopper = SDL_CreateThread(stop_services, "stop-services", &services_done);
        for (int waited = 0; stopper && !SDL_AtomicGet(&services_done) && waited < 2000; waited += 10)
            plat_sleep_us(10000);
        if (stopper && SDL_AtomicGet(&services_done))
        {
            SDL_WaitThread(stopper, NULL);
            SwanStationPS5_log("shutdown: network and RetroAchievements stopped");
        }
        else
        {
            if (stopper)
                SDL_DetachThread(stopper);
            SwanStationPS5_log("shutdown: services did not stop in 2 s, closing anyway");
        }
    }
    icons_shutdown();
    ra_badges_shutdown();
    text_shutdown();
    library_free(&app.library);
    SwanStationPS5_log("shutdown: interface freed");
    plat_release();
    SwanStationPS5_log_flush();
    fflush(NULL);
    for (;;)
    {
        /* sceSystemServiceKillApp(sceSystemServiceGetAppIdOfRunningBigApp(), -1, 0, 0); */
        int rc = sceSystemServiceLoadExec("exit", NULL);
        SwanStationPS5_log("shutdown: LoadExec exit refused rc=0x%x", (unsigned)rc);
        plat_sleep_us(1000000); /* until the shell takes the title down; asked again if it did not */
    }
#endif
    return 0;
}
