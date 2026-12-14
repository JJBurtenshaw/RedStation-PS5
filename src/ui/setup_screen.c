/*
 * Station - the first start's setup: a few pages before the shelf, each with the usual choice already made, so ✕
 * through all of them is a fine setup. Language (the console's to begin with), the whole setup from a phone (or the
 * console's pages, one at a time), theme (the shelf behind changes as it
 * is chosen), where the games are (the drives' folder, NFS shares), the BIOS each system needs, the screen and the
 * sound, the game menu's buttons, and going online (covers, update checks). Opened when there are no settings yet, after
 * a reset to the factory settings, and from Settings > About > Run setup again.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "../app.h"
#include "../i18n.h"
#include "../platform/platform.h"
#include "../remote.h"
#if defined(STATION_EMBEDDED)
#include "../embed.h"
#endif
#include "coverflow.h"
#include "draw.h"
#include "icons.h"
#include "sfx.h"
#include "text.h"
#include "theme.h"
#include <stdio.h>
#include <string.h>

#define CENTER_X (plat_width() * 0.5f)

enum
{
    PG_LANGUAGE,
    PG_PHONE, /* the whole setup from a phone's or a computer's browser, or Continue for the console's pages */
    PG_THEME,
    PG_GAMES,
    PG_BIOS,
    PG_VR, /* PS VR2 (STATION_VR_UI): in the BIOS page's place, for a system that has none */
    PG_SCREEN,
    PG_CONTROLS,
    PG_ONLINE,
    PG_ARCADE, /* Supermodel's shelf: the in-game Screenshot for the shelf's pictures */
    PG_COUNT
};
static int page_step(int page, int step); /* the next page shown (a system without a BIOS has no BIOS page) */



static struct
{
    int page, row;
    float t;           /* the page's fade in */
    float switch_t[4]; /* the page's switches, sliding */
    bool games_changed; /* a games folder or a share was added: the library is scanned again at the end */
    enum Screen back_to;
} U;

void settings_nfs_shares_set(const char *text); /* settings_screen.c */
void settings_game_folders_set(const char *text);
void settings_draw_url_qr(const char *text, float x, float y, float size);

static const char *const MENU_COMBO_NAMES[] = {"{Touchpad} + {R3}", "{L3} + {R3}", "{Options} + {Touchpad}"};
static const char *const SOUND_DELAY_NAMES[] = {"Automatic", "Normal", "Low"};

/* The BIOS page's rows, each chosen with Left / Right as in Settings > System > BIOS (YmirStation, MegaStation; the
 * others' BIOS can only be shown) */
#if defined(SwanStationPS5_CORE_YMIR)
static const char *const BIOS_ROWS[] = {"Saturn BIOS (Japan)", "Saturn BIOS (other regions)"};
#define BIOS_CHOOSABLE 2
#elif defined(STATION_MD)
static const char *const BIOS_ROWS[] = {"Sega CD (USA)", "Mega-CD (Europe)", "Mega-CD (Japan)", "32X Master SH-2", "32X Slave SH-2", "32X 68000"};
#define BIOS_CHOOSABLE 6
#else
#define BIOS_CHOOSABLE 0
#endif

static bool bios_step(int row, int delta)
{
#if defined(SwanStationPS5_CORE_YMIR)
    return row < BIOS_CHOOSABLE && app_saturn_bios_step(BIOS_ROWS[row], delta);
#elif defined(STATION_MD)
    return row < BIOS_CHOOSABLE && app_md_bios_step(BIOS_ROWS[row], delta);
#else
    (void)row, (void)delta;
    return false;
#endif
}

/* the rows a page has: its choices, then Continue (Finish on the last page), always the last row */
static int rows_of(int page)
{
    switch (page)
    {
    case PG_LANGUAGE: return LANG_COUNT; /* no Continue: ✕ on a language goes on */
    case PG_PHONE: return 2;    /* from the phone (then: Finished setting up), set up here instead */
    case PG_THEME: return THEME_COUNT; /* no Continue: ✕ on a theme goes on */
    case PG_GAMES: return 3;    /* the drives' folder, add an NFS share */
    case PG_SCREEN: return 4;   /* video output, sound delay, the frame rate */
    case PG_CONTROLS: return 5; /* the game menu's buttons, how long they're held, its reminder, how long notices stay */
    case PG_ONLINE: return 4;   /* covers, update checks, the phone page */
    case PG_BIOS: return BIOS_CHOOSABLE + 1; /* each BIOS (where there is a choice) */
    case PG_VR: return 4;      /* use PS VR2, the screen's size and distance */
    case PG_ARCADE: return 1;   /* (only Continue) */
    default: return 1;
    }
}

static bool on_continue(void)
{
    return U.page != PG_LANGUAGE && U.page != PG_THEME && U.row == rows_of(U.page) - 1;
}

/* "Continue" has another meaning elsewhere (a game's, 続きから): the setup's own words */
static const char *continue_label(void)
{
    return page_step(U.page, 1) >= PG_COUNT ? tr("Finish")
           : U.page == PG_PHONE   ? tr("Set up here instead")
           : i18n_get() == LANG_EN ? "Continue" : tr("Continue (setup)");
}

static void set_both_int(int *global, int *current, int v)
{
    *global = v;
    *current = v;
}

void setup_open(enum Screen back_to)
{
    U.page = page_step(-1, 1); /* the first page shown */
    U.row = U.page == PG_LANGUAGE ? app.global.language : U.page == PG_THEME ? app.global.theme : 0;
    U.t = 0.0f;
    U.games_changed = false;
    U.back_to = back_to;
    app.screen = SCREEN_SETUP;
    SwanStationPS5_log("setup: opened");
}

/* a system without a BIOS (STATION_NO_BIOS: RedStation, StubStation) has no BIOS page, and only an app with the PS VR2
 * settings (STATION_VR_UI) its PS VR2 page: a page not shown is stepped over and not counted */
static bool page_shown(int page)
{
#if defined(STATION_SUPERMODEL)
    /* Supermodel's shelf has its own few pages (the host keeps the rest: BIOS, screen, game menu) */
    return page == PG_THEME || page == PG_GAMES || page == PG_ARCADE;
#else
    if (page == PG_ARCADE)
        return false;
#endif
#if defined(STATION_NO_BIOS)
    if (page == PG_BIOS)
        return false;
#endif
#if !defined(STATION_VR_UI) || defined(STATION_VR_NO_SETUP_PAGE)
    if (page == PG_VR)
        return false;
#endif
    (void)page;
    return true;
}

/* the next page shown after (step 1) or before (-1) `page`; -1 or PG_COUNT past the ends */
static int page_step(int page, int step)
{
    do
        page += step;
    while (page >= 0 && page < PG_COUNT && !page_shown(page));
    return page;
}

/* how many pages are shown, and where `page` is among them (from 0) */
static int pages_shown(void)
{
    int n = 0;
    for (int i = 0; i < PG_COUNT; ++i)
        n += page_shown(i);
    return n;
}

static int page_number(int page)
{
    int n = 0;
    for (int i = 0; i < page; ++i)
        n += page_shown(i);
    return n;
}

static void go_to(int page)
{
    U.page = page;
    U.t = 0.0f;
    /* on the choice already made, or on Continue: ✕ through every page is a fine setup */
    U.row = page == PG_LANGUAGE ? app.global.language : page == PG_THEME ? app.global.theme : rows_of(page) - 1;
    for (int i = 0; i < 4; ++i)
        U.switch_t[i] = -1.0f; /* the switches start where they are */
}

static void finish(bool skipped)
{
    app_save_settings();
    app.screen = U.back_to;
    SwanStationPS5_log("setup: %s", skipped ? "skipped" : "done");
    if (U.games_changed)
        app_rescan_report();
    app_toast(skipped ? "Setup skipped: Settings > About > Run setup again" : "All set");
}

static void folder_added(const char *text)
{
    while (*text == ' ')
        ++text;
    if (!text[0])
        return;
    char list[sizeof(app.global.game_folders)];
    snprintf(list, sizeof(list), "%s%s%s", app.global.game_folders, app.global.game_folders[0] ? ";" : "", text);
    settings_game_folders_set(list);
    U.games_changed = true;
}

static void share_added(const char *text)
{
    while (*text == ' ')
        ++text;
    if (!text[0])
        return;
    char list[sizeof(app.global.nfs_shares)];
    snprintf(list, sizeof(list), "%s%s%s", app.global.nfs_shares, app.global.nfs_shares[0] ? ";" : "", text);
    settings_nfs_shares_set(list);
    U.games_changed = true;
}

/* Left / Right (or ✕ on a choice): the row's value changes */
static void change(int delta)
{
    switch (U.page)
    {
    case PG_BIOS:
        if (bios_step(U.row, delta))
            sfx_play(SFX_CLICK);
        return;
#if defined(STATION_VR_UI)
    case PG_VR:
        if (U.row == 0)
            app.global.vr_enabled = app.settings.vr_enabled = !app.global.vr_enabled;
        else if (!app.global.vr_enabled)
        {
            sfx_play(SFX_BACK); /* the size and the distance wait for PS VR2 to be on */
            return;
        }
        else if (U.row == 1)
            set_both_int(&app.global.vr_size, &app.settings.vr_size, (app.global.vr_size + 4 + delta) % 4);
        else
            set_both_int(&app.global.vr_distance, &app.settings.vr_distance, (app.global.vr_distance + 3 + delta) % 3);
        break;
#endif
    case PG_SCREEN:
        if (U.row == 0)
        {
            /* Automatic, 60 Hz, 120 Hz (the setting's values 2, 0, 1); from the next start */
            static const int order[3] = {2, 0, 1};
            int at = 0;
            for (int i = 0; i < 3; ++i)
                if (order[i] == app.global.video_out)
                    at = i;
            set_both_int(&app.global.video_out, &app.settings.video_out, order[(at + 3 + delta) % 3]);
        }
        else if (U.row == 1)
        {
            const int v = (app.global.sound_latency + 3 + delta) % 3;
            set_both_int(&app.global.sound_latency, &app.settings.sound_latency, v);
        }
        else
            app.global.show_fps = app.settings.show_fps = !app.global.show_fps; /* every game's (a game's own can differ) */
        break;
    case PG_CONTROLS:
        if (U.row == 0)
        {
            const int v = (app.global.menu_combo + 3 + delta) % 3;
            set_both_int(&app.global.menu_combo, &app.settings.menu_combo, v);
        }
        else if (U.row == 1)
        {
            const int v = (app.global.menu_hold + 3 + delta) % 3;
            set_both_int(&app.global.menu_hold, &app.settings.menu_hold, v);
        }
        else if (U.row == 2)
            app.global.menu_reminder = app.settings.menu_reminder = !app.global.menu_reminder;
        else
        {
            const int v = (app.global.notice_time + 4 + delta) % 4;
            set_both_int(&app.global.notice_time, &app.settings.notice_time, v);
        }
        break;
    case PG_ONLINE:
        if (U.row == 0)
            app.global.cover_download = app.settings.cover_download = !app.global.cover_download;
        else if (U.row == 1)
            app.global.update_check = app.settings.update_check = !app.global.update_check;
        else
        {
            app.global.remote = app.settings.remote = !app.global.remote;
            remote_update(app.global.remote); /* the page is up at once: its code shows here */
        }
        break;
    default: return;
    }
    sfx_play(SFX_CLICK);
}

/* the theme page's list is two columns: Up / Down in a column (round at its ends), Left / Right across */
static void theme_move(uint32_t pressed)
{
    const int half = (THEME_COUNT + 1) / 2;
    const int col = U.row >= half ? half : 0, len = col ? THEME_COUNT - half : half;
    if (pressed & BIT(BTN_DOWN))
        U.row = col + (U.row - col + 1) % len;
    if (pressed & BIT(BTN_UP))
        U.row = col + (U.row - col + len - 1) % len;
    if ((pressed & BIT(BTN_RIGHT)) && U.row < half && U.row + half < THEME_COUNT)
        U.row += half;
    if ((pressed & BIT(BTN_LEFT)) && U.row >= half)
        U.row -= half;
}

/* from the phone: its page is up (its code shows here), and Finished setting up takes its place */
static void phone_on(void)
{
    if (!app.global.remote)
    {
        app.global.remote = app.settings.remote = true;
        remote_update(true);
    }
}

static void input(uint32_t pressed)
{
    const int rows = rows_of(U.page);
    const int before = U.row;
    if (U.page == PG_THEME)
        theme_move(pressed);
    else
    {
        if (pressed & BIT(BTN_UP))
            U.row = (U.row + rows - 1) % rows;
        if (pressed & BIT(BTN_DOWN))
            U.row = (U.row + 1) % rows;
    }
    if (U.row != before)
    {
        sfx_play(SFX_CLICK);
        /* the language and the theme change as they are chosen (Continue keeps the last one) */
        if (U.page == PG_LANGUAGE && U.row < LANG_COUNT)
        {
            set_both_int(&app.global.language, &app.settings.language, U.row);
            i18n_set(U.row);
        }
        else if (U.page == PG_THEME && U.row < THEME_COUNT)
        {
            set_both_int(&app.global.theme, &app.settings.theme, U.row);
            theme_apply(U.row);
        }
    }
    const int delta = (pressed & BIT(BTN_RIGHT)) ? 1 : (pressed & BIT(BTN_LEFT)) ? -1 : 0;
    if (delta && !on_continue())
        change(delta);
    if (pressed & BIT(BTN_START))
    {
        sfx_play(SFX_BACK);
        finish(true);
        return;
    }
    if (pressed & (BIT(BTN_CIRCLE) | BIT(BTN_L1)))
    {
        if (page_step(U.page, -1) >= 0)
        {
            sfx_play(SFX_BACK);
            go_to(page_step(U.page, -1));
        }
        return;
    }
    /* Your games: ✕ (or {Square}) on a row types it */
    if (U.page == PG_GAMES && !on_continue() && (pressed & (BIT(BTN_SQUARE) | BIT(BTN_CROSS))))
    {
        sfx_play(SFX_SELECT);
        if (U.row == 0)
            textinput_open(SCREEN_SETUP, "Add a games folder",
                           "Type the folder's full path. Example: /mnt/usb0/roms/" STATION_USB_FOLDER, "/mnt/usb0/",
                           folder_added);
        else
            textinput_open(SCREEN_SETUP, "Add an NFS share",
                           "Type the share's nfs:// address. Example: nfs://192.168.1.85/" STATION_USB_FOLDER,
                           "nfs://192.168.1.171/volume1/STORAGE/", share_added);
        return;
    }
    /* from the phone: ✕ puts its page up, and once up ✕ is Finished setting up */
    if (U.page == PG_PHONE && U.row == 0 && (pressed & BIT(BTN_CROSS)))
    {
        sfx_play(SFX_SELECT);
        if (app.global.remote && remote_address()[0])
            finish(false);
        else
            phone_on();
        return;
    }
    /* ✕ on a setting changes it (a switch turns); on a language or a theme, or on Continue, it goes on */
    if ((U.page == PG_BIOS || U.page == PG_VR || U.page == PG_SCREEN || U.page == PG_CONTROLS || U.page == PG_ONLINE) && !on_continue() &&
        (pressed & BIT(BTN_CROSS)))
    {
        change(1);
        return;
    }
    if (pressed & (BIT(BTN_CROSS) | BIT(BTN_R1)))
    {
        sfx_play(SFX_SELECT);
        if (page_step(U.page, 1) < PG_COUNT)
            go_to(page_step(U.page, 1));
        else
            finish(false);
    }
}

/* ------------------------------------------------------------------------------------------------- drawing */

static float card_x, card_w, line_y, card_top, card_bottom;

static void line(const char *text, uint32_t colour, float size)
{
    text_draw_fit(card_x + 60, line_y, size, FONT_REGULAR, colour, ALIGN_LEFT, card_w - 120, text);
    line_y += size * 1.6f;
}

/* a row: its name on the left, its value on the right, the selected one outlined */
static uint32_t row_value_tint; /* the next row's value in this colour (a missing BIOS in gold), 0: the usual */

static void row(int i, const char *name, const char *value)
{
    const bool on = i == U.row;
    const float h = 62, x = card_x + 40, w = card_w - 80;
    if (on)
    {
        draw_rrect(x, line_y, w, h, TH_RADIUS_SMALL, TH_ROW_SELECTED);
        draw_rrect_outline(x, line_y, w, h, TH_RADIUS_SMALL, 3, TH_FOCUS);
    }
    text_draw_fit(x + 24, line_y + 15, 28, on ? FONT_BOLD : FONT_REGULAR, TH_TEXT, ALIGN_LEFT, value ? w * 0.55f : w - 48,
                  name);
    if (value)
        text_draw_fit(x + w - 24, line_y + 15, 26, FONT_REGULAR, row_value_tint ? row_value_tint : on ? TH_FOCUS : TH_TEXT_SOFT,
                      ALIGN_RIGHT, w * 0.4f, value);
    row_value_tint = 0;
    line_y += h + 8;
}

/* an on / off setting: its name, and a switch on the right */
static void row_switch(int i, const char *name, bool value)
{
    float *t = &U.switch_t[i & 3];
    if (*t < 0.0f)
        *t = value ? 1.0f : 0.0f;
    anim_approach(t, value ? 1.0f : 0.0f, app.dt, TH_SNAP);
    const float y = line_y;
    row(i, name, NULL);
    const float h = 36, x = card_x + card_w - 40 - 24 - h * 2.1f;
    draw_switch(x, y + 13, h, *t);
}

/* a row with a chevron on the right (the choice made, Continue) */
static void row_chevron(int i, const char *name, bool chevron)
{
    const float y = line_y;
    row(i, name, NULL);
    if (chevron)
        icon_draw(ICON_CHEVRON_RIGHT, card_x + card_w - 40 - 24 - 34, y + 14, 34, i == U.row ? TH_FOCUS : TH_TEXT_SOFT);
}

/* Continue (Finish on the last page): the last row, at the bottom of the card */
static void continue_row(void)
{
    if (U.page == PG_LANGUAGE || U.page == PG_THEME)
        return; /* ✕ on a language or a theme is the page's Continue */
    line_y = card_bottom - 100;
    row_chevron(rows_of(U.page) - 1, continue_label(), true);
}

/* a list to choose one from (languages): a column of rows, a chevron on the one chosen */
static void choices(int count, int chosen, const char *(*name)(int))
{
    for (int i = 0; i < count; ++i)
        row_chevron(i, name(i), i == chosen);
}

static const char *language_name(int i)
{
    return i18n_name(i);
}

static const char *theme_name(int i)
{
    return tr(THEME_NAMES[i]);
}

/* the phone page's code to scan, and the address to type (or no network) */
static void phone_code(void)
{
    const char *url = remote_address();
    if (!url[0])
    {
        line(tr("No network connection"), TH_DANGER, 22);
        return;
    }
    const float qs = 200, qx = card_x + card_w - 60 - qs, qy = line_y + 10;
    settings_draw_url_qr(url, qx, qy, qs);
    text_draw(card_x + 60, qy + 40, 26, FONT_BOLD, TH_TEXT, ALIGN_LEFT, tr("Scan with your phone"));
    text_draw(card_x + 60, qy + 84, 26, FONT_REGULAR, TH_FOCUS, ALIGN_LEFT, url);
    line_y = qy + qs + 16;
}

static void bios_rows(void)
{
    char buf[400];
    snprintf(buf, sizeof(buf), tr("BIOS folder: %s/ (any file names: each is known by its contents)"), app.paths.bios);
    line(buf, TH_TEXT_DIM, 22);
    line(tr("A file copied there over FTP now shows here within a few seconds."), TH_TEXT_DIM, 22);
    line_y += 12;
#if BIOS_CHOOSABLE
    /* each BIOS: the file in use (or Missing), Left / Right for another, as in Settings > System > BIOS */
    for (int i = 0; i < BIOS_CHOOSABLE; ++i)
    {
        app_describe_firmware(BIOS_ROWS[i], buf, sizeof(buf));
        row_value_tint = strstr(buf, tr("Missing")) ? TH_GOLD : 0;
        row(i, tr(BIOS_ROWS[i]), buf);
    }
    if (!on_continue())
        line(tr("{Left} {Right} to choose, when there is more than one. Automatic takes the best one found."), TH_TEXT_DIM, 22);
#else
    app_describe_bios(buf, sizeof(buf));
    line(buf, TH_TEXT, 24);
#endif
}

void setup_screen(uint32_t pressed)
{
    input(pressed);
    if (app.screen != SCREEN_SETUP)
        return;
    U.t = U.t + app.dt * 6.0f > 1.0f ? 1.0f : U.t + app.dt * 6.0f;

    shelf_backdrop();
    draw_rect(0, 0, plat_width(), plat_height(), TH_SCRIM);
    card_w = 1240;
    card_x = CENTER_X - card_w * 0.5f;
    const float card_y = 70 + (1.0f - U.t) * 20.0f, card_h = 860;
    draw_rrect(card_x, card_y, card_w, card_h, TH_RADIUS, TH_CARD);
    card_top = card_y;
    card_bottom = card_y + card_h;

    /* where in the setup: a dot for each page */
    for (int i = 0, shown = pages_shown(); i < PG_COUNT; ++i)
    {
        if (!page_shown(i))
            continue;
        const float dx = CENTER_X + (page_number(i) - (shown - 1) * 0.5f) * 30.0f;
        draw_rrect(dx - (i == U.page ? 10 : 5), card_y + 34, i == U.page ? 20 : 10, 10, 5, i <= U.page ? TH_FOCUS : TH_PILL);
    }
    static const char *const TITLES[PG_COUNT] = {"Language", "Settings from your phone", "Theme", "Your games", "BIOS", "PS VR2", "Screen and sound",
                                                  "Game menu", "Online", "Pictures"};
    static const int ICONS[PG_COUNT] = {ICON_LANGUAGE, ICON_WIFI, ICON_PALETTE, ICON_FOLDER, ICON_CPU, ICON_CARDBOARDS, ICON_DEVICE_TV,
                                        ICON_DEVICE_GAMEPAD_2, ICON_WORLD, ICON_PHOTO};
    icon_draw(ICONS[U.page], card_x + 56, card_y + 78, 48, TH_FOCUS);
    text_draw(card_x + 124, card_y + 76, 40, FONT_BOLD, TH_TEXT, ALIGN_LEFT, tr(TITLES[U.page]));
    char buf[600];
    snprintf(buf, sizeof(buf), tr("Welcome to %s. Step %d of %d."), SwanStationPS5_TITLE, page_number(U.page) + 1, pages_shown());
    text_draw_fit(card_x + card_w - 56, card_y + 90, 22, FONT_REGULAR, TH_TEXT_DIM, ALIGN_RIGHT, 520, buf);
    line_y = card_y + 160;

    switch (U.page)
    {
    case PG_LANGUAGE:
        line(tr("The language of the menus. The console's is chosen to begin with."), TH_TEXT_DIM, 24);
        line_y += 8;
        choices(LANG_COUNT, app.global.language, language_name);
        break;
    case PG_PHONE:
        line(tr("Every setting is also on a page in your phone's or computer's browser, on the same network."), TH_TEXT_DIM, 24);
        line(tr("The whole setup can be done from there."), TH_TEXT_DIM, 24);
        line_y += 8;
        {
            const bool up = app.global.remote && remote_address()[0];
            row_chevron(0, tr(up ? "Finished setting up" : "Set up from your phone"), true);
            line_y += 10;
            if (app.global.remote)
                phone_code();
            if (up)
                line(tr("Choose Finished setting up when you are done there."), TH_TEXT_DIM, 22);
            else if (!app.global.remote)
                line(tr("Or set up here on the console: the next pages, one at a time."), TH_TEXT_DIM, 22);
        }
        break;
    case PG_THEME:
        line(tr("The look of the shelf and the menus: it changes behind this page as you choose."), TH_TEXT_DIM, 24);
        line_y += 8;
        {
            /* the list in two columns (eight themes), the chosen one's description under it, set apart */
            const int chosen = app.global.theme >= 0 && app.global.theme < THEME_COUNT ? app.global.theme : 0;
            const float top = line_y, half = (card_w - 80) * 0.5f, x0 = card_x, w0 = card_w;
            for (int i = 0; i < THEME_COUNT; ++i)
            {
                card_x = x0 + (i >= (THEME_COUNT + 1) / 2 ? half : 0);
                card_w = half + 80;
                line_y = top + (i % ((THEME_COUNT + 1) / 2)) * 70;
                row_chevron(i, theme_name(i), i == chosen);
            }
            card_x = x0;
            card_w = w0;
            line_y = top + ((THEME_COUNT + 1) / 2) * 70 + 34;
            draw_rect(card_x + 60, line_y, card_w - 120, 2, TH_PILL);
            line_y += 34;
            text_draw_fit(card_x + 60, line_y, 26, FONT_BOLD, TH_TEXT, ALIGN_LEFT, card_w - 120, theme_name(chosen));
            line_y += 46;
            line(tr(THEME_ABOUT[chosen]), TH_TEXT_SOFT, 24);
        }
        break;
    case PG_GAMES:
    {
        snprintf(buf, sizeof(buf), tr("Copy your games over FTP to %s/"), app.paths.games);
        line(buf, TH_TEXT, 26);
#if defined(STATION_SHELF_TIP)
        line(tr(STATION_SHELF_TIP), TH_TEXT_DIM, 22);
#endif
        line_y += 10;
        int folders = 0;
        for (const char *p = app.global.game_folders; *p; ++p)
            folders += p == app.global.game_folders || p[-1] == ';';
        snprintf(buf, sizeof(buf), tr("%d folders"), folders);
        row(0, tr("Add a games folder"), buf);
        int shares = 0;
        for (const char *p = app.global.nfs_shares; *p; ++p)
            shares += p == app.global.nfs_shares || p[-1] == ';';
        snprintf(buf, sizeof(buf), tr("%d shares"), shares);
        row(1, tr("Add an NFS share"), buf);
        line_y += 10;
        line(tr("{Cross} on a row to type it. A games folder is a folder's full path, on the console (/data/roms) or a drive "
                "(/mnt/usb0/roms); an NFS share is a folder on a computer or a NAS of your network."),
             TH_TEXT_DIM, 22);
        /* the folders, then the shares, added so far */
        for (int list = 0; list < 2; ++list)
            for (const char *p = list ? app.global.nfs_shares : app.global.game_folders; *p && line_y < card_bottom - 150;)
            {
                const size_t n = strcspn(p, ";");
                snprintf(buf, sizeof(buf), "%.*s", (int)n, p);
                line(buf, TH_TEXT_SOFT, 22);
                p += n;
                if (*p == ';')
                    ++p;
            }
        break;
    }
    case PG_BIOS:
#if defined(SwanStationPS5_CORE_YMIR)
        line(tr("Saturn games need a BIOS: a dump of your own console's. One for Japanese games and one for the others "
                "(either works for both, with the wrong language or region at worst)."),
             TH_TEXT_DIM, 24);
#elif defined(STATION_MD)
        line(tr("Mega Drive cartridges need no BIOS. Sega CD and 32X games need dumps of your own console's."), TH_TEXT_DIM, 24);
#elif defined(STATION_PCE)
        line(tr("HuCards need no BIOS. CD games need a dump of your own System Card."), TH_TEXT_DIM, 24);
#elif defined(STATION_SNES)
        line(tr("The Super Nintendo needs no BIOS. A few games carry a coprocessor whose firmware can be added."), TH_TEXT_DIM, 24);
#else
        line(tr("This system needs no BIOS."), TH_TEXT_DIM, 24);
#endif
        line_y += 8;
        bios_rows();
        break;
#if defined(STATION_VR_UI)
    case PG_VR:
    {
#if defined(STATION_VR)
        line(tr("Play in a PS VR2 headset: each eye on its own screen in the dark, the TV showing the game too."), TH_TEXT_DIM, 24);
#else
        line(tr(SwanStationPS5_TITLE " has no headset code yet: these are kept for when it does."), TH_TEXT_DIM, 24);
#endif
        line_y += 8;
        static const char *const SIZES[4] = {"Small", "Medium", "Large", "Huge"};
        static const char *const DISTANCES[3] = {"Near (1 m)", "Middle (2 m)", "Far (4 m)"};
        row_switch(0, tr("Use PS VR2"), app.global.vr_enabled);
        if (!app.global.vr_enabled)
            row_value_tint = TH_TEXT_DIM;
        row(1, tr("Screen size"), tr(SIZES[app.global.vr_size & 3]));
        if (!app.global.vr_enabled)
            row_value_tint = TH_TEXT_DIM;
        row(2, tr("Distance"), tr(DISTANCES[app.global.vr_distance % 3]));
        line_y += 10;
        line(tr(U.row == 0   ? "On: whenever a headset is plugged in and switched on, the game goes into it. Off: the TV alone."
                : !app.global.vr_enabled && U.row < 3 ? "Turn on Use PS VR2 first."
                : U.row == 1 ? "How wide the screen is in the headset."
                : U.row == 2 ? "How far away the screen is: the game's own 3D is in front of it and behind it."
                             : "All of these are also in Settings > PS VR2."),
             TH_TEXT_DIM, 22);
        break;
    }
#endif
    case PG_SCREEN:
    {
        const double hz = plat_display_hz();
#if defined(STATION_PRESENT_TIMING)
        const int vrr = app_screen_vrr();
#else
        const int vrr = app_vrr_package() ? 2 : -1; /* (not measurable on the PS5: vk_present.c) */
#endif
        /* the refresh (none with a VRR package: its 60 Hz modes would make a 120 Hz TV look wrong), then VRR */
        if (!app_vrr_package())
            line(hz > 100.0 ? tr("120 Hz: on") : hz > 1.0 ? tr("120 Hz: not offered by this TV (60 Hz)") : "", TH_TEXT, 26);
        line(vrr == 2   ? tr("VRR: asked for (your TV's info screen shows whether it's on)")
             : vrr == 1 ? tr("VRR: on")
             : vrr == 0 ? tr("VRR: off")
                        : tr("VRR: checked when a game starts"),
             TH_TEXT, 26);
        line_y += 10;
        static const char *const OUT_NAMES[3] = {"60 Hz", "120 Hz", "Automatic"};
        row(0, tr("Video output"), tr(OUT_NAMES[app.global.video_out % 3]));
        row(1, tr("Sound delay"), tr(SOUND_DELAY_NAMES[app.global.sound_latency % 3]));
        row_switch(2, tr("Show FPS"), app.global.show_fps);
        line_y += 10;
        if (U.row < 3)
            line(tr(U.row == 0   ? "Automatic: 120 Hz when the TV and the console offer it. A change takes effect the next time the app starts."
                    : U.row == 1 ? "Automatic: as little delay as each game allows. Normal: a steady 70 ms. Low: 30 ms, never more."
                                 : "The frame rate in a corner while you play."),
                 TH_TEXT_DIM, 22);
        break;
    }
    case PG_CONTROLS:
        line(tr("During a game, this combination opens the game menu: save, load, settings, quit."), TH_TEXT_DIM, 24);
        line_y += 8;
        row(0, tr("Game menu combination"), tr(MENU_COMBO_NAMES[app.global.menu_combo % 3]));
        {
            static const char *const HOLDS[3] = {"Immediate", "0.5 seconds", "1 second"};
            static const char *const NOTICES[4] = {"Short", "Normal", "Long", "Longer"};
            row(1, tr("Game menu hold time"), tr(HOLDS[app.global.menu_hold % 3]));
            row_switch(2, tr("Game menu reminder"), app.global.menu_reminder);
            row(3, tr("Notice time"), tr(NOTICES[app.global.notice_time % 4]));
        }
        line_y += 10;
        line(tr(U.row == 1   ? "How long the combination is held before the menu opens."
                : U.row == 2 ? "When a game starts, a notice says which buttons open the game menu."
                : U.row == 3 ? "How long that notice and the others stay on screen: Short is half, Longer twice."
                : U.row == 0 ? "{Left} {Right} to choose."
                             : ""),
             TH_TEXT_DIM, 22);
        break;
    case PG_ONLINE:
        line(tr(SwanStationPS5_TITLE " can go online for these. Both can be changed later in Settings."), TH_TEXT_DIM, 24);
        line_y += 8;
        row_switch(0, tr("Download missing covers"), app.global.cover_download);
        row_switch(1, tr("Check for updates"), app.global.update_check);
        row_switch(2, tr("Settings from your phone"), app.global.remote);
        line_y += 10;
        line(tr(U.row == 0   ? "Covers, title screens and gameplay pictures from libretro-thumbnails, as the shelf needs them."
                : U.row == 1 ? "At start, a look at GitHub for a newer version (nothing is installed without asking)."
                : U.row == 2 ? "A page in your phone's or computer's browser, on the same network, with every setting."
                             : "Setup is done: to the shelf. Everything here is also in Settings."),
             TH_TEXT_DIM, 22);
        if (app.global.remote)
            phone_code();
        break;
#if defined(STATION_EMBEDDED)
    case PG_ARCADE:
    {
        text_draw_fit(card_x + 60, line_y, 28, FONT_BOLD, TH_TEXT, ALIGN_LEFT, card_w - 120, tr("Your own pictures"));
        line_y += 50;
        line(tr("A game's picture on the shelf, or its screenshot in Details, can be one you take:"), TH_TEXT, 24);
        line(tr("1. Play the game to the moment you want: its title screen for the shelf, the action for Details."), TH_TEXT_SOFT, 22);
        line(tr("2. Open the game menu ({L3} + {R3}) and choose Screenshot."), TH_TEXT_SOFT, 22);
        line(tr("3. Choose Use on the shelf, Use in Details, or Just save it (a PNG in the Screenshots folder)."), TH_TEXT_SOFT, 22);
        line(tr("Only the game's picture is kept, without the black bars at its sides."), TH_TEXT_DIM, 22);
        break;
    }
#endif
    default: break;
    }
    continue_row();

    /* the hints: what ✕ does on this row, Left / Right where they change something, R1 always on, ○ back */
    const bool last = page_step(U.page, 1) >= PG_COUNT, setting = !on_continue() && (U.page >= PG_SCREEN || U.page == PG_BIOS || U.page == PG_VR);
    int glyphs[5], n = 0;
    const char *labels[5];
    glyphs[n] = GLYPH_CROSS;
    labels[n++] = on_continue() ? (last ? "Finish" : "Next")
                  : U.page == PG_PHONE            ? (app.global.remote && remote_address()[0] ? "Finish" : "Select")
                  : U.page == PG_GAMES || setting ? "Change"
                                                  : "Next";
    if (setting || U.page == PG_THEME)
    {
        glyphs[n] = GLYPH_LEFT;
        labels[n++] = setting ? "Change" : "Choose";
    }
    if (!last)
    {
        glyphs[n] = GLYPH_R1;
        labels[n++] = "Next";
    }
    if (page_step(U.page, -1) >= 0) /* a page shown before this one */
    {
        glyphs[n] = GLYPH_CIRCLE;
        labels[n++] = "Back";
    }
    glyphs[n] = GLYPH_START;
    labels[n++] = "Skip setup";
    app_draw_hints(glyphs, labels, n, NULL);
    app_draw_toast();
}
