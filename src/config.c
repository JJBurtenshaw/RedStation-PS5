/*
 * SwanStationPS5 - settings stored as key=value lines in <root>/SwanStationPS5.ini.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "config.h"

#include "i18n.h"
#include "platform/platform.h"
#include "ui/theme.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void config_defaults(Settings *s)
{
    memset(s, 0, sizeof(*s));
    s->language = plat_system_language(); /* until the ini says otherwise: the console's */
    s->smooth = false; /* sharp pixels; "Smooth final scaling" is opt-in */
    s->internal_res = 9; /* 9x (4K) */
    s->cd_speed = 1;
    s->fds_fast_load = true;
    s->nfs_timeout = 2;
    s->nfs_whole_disc = true;
    s->nfs_disc_copies = 0;
    s->frame_pacing = true; /* Video sync */
    s->black_frame_intensity = 50;
    s->true_colour = true; /* True Color is on by default */
    s->upscale = 2;
    s->upscale_filter = UPSCALE_SHARP;
    s->region = REGION_AUTO;
    s->dithering = true;
#if defined(STATION_ODIN) || defined(STATION_CHIHIRO)
    s->lightgun = 0; /* Automatic: OdinStation's Brave Firefighters and ChihiroStation's gun games aim with the motion
                      * sensor */
#else
    s->lightgun = 1; /* Off */
#endif
#if defined(STATION_JEWEL_ONLY)
    s->case_size = 1; /* every game in a CD jewel case */
#endif
#if defined(STATION_CASE_CHOICE)
    s->case_style = 2; /* StubStation: each test game in its kind of case, by its cover */
#endif
#if defined(STATION_PCE)
    s->pce_turbo_rate = 11; /* 15 presses a second (Turbo rate's 4 + 11) */
#endif
    s->saturn_crosshair = true; /* YmirStation: the Virtua Gun's crosshair */
    s->crosshair = 3;           /* Station: a ring and a cross, white, medium */
    s->crosshair_size = 1;
    s->analog = true; /* DualShock: it starts in digital mode, so digital-only games still work */
    s->boot_intro = true; /* the BIOS runs its full start-up (no fast boot) */
    s->cover_style = COVER_FLAT;
    s->cover_download = true;
    s->local_art = true;
    s->test_notice = true;
#if defined(STATION_STEREO)
    s->art_logos = true; /* StereoStation: on, the game's logo beside its name (its few games, each with its logo) */
#else
    s->art_logos = false; /* off: just the name (on: the game's logo beside it, when it has one) */
#endif
    s->art_backs = true;  /* on: the game's own back or spine when it has one, the app's otherwise */
    s->art_spines = true;
    s->ui_sound = 0;  /* Soft */
    s->ui_volume = 1; /* 50 % */
    s->vibration = 4;
    s->menu_combo = 1;
    s->menu_hold = 1;
    s->menu_reminder = true;
    s->notice_time = 1;
#if defined(STATION_CHIHIRO)
    s->hide_unlicensed = true; /* Hide non-games: on (region, firmware and update discs); kept as hide_non_games */
#endif
    s->flycast_res = 0;
    s->xbased_res = 0; /* Auto: by the screen (4x on 4K, 3x on 1440p, 2x on 1080p) */
    s->game_help = 2;
    s->video_out = 2; /* Automatic: 120 Hz when the screen has it */
#if defined(STATION_NO_QUICK_RESUME)
    s->quick_resume = false; /* NaomiStation, ChihiroStation: off at first, as a state is 40 MB and more and quitting
                              * waited for it */
#else
    s->quick_resume = true;
#endif
    s->update_check = true;
#if defined(SwanStationPS5_STATION)
    snprintf(s->usb_folder, sizeof(s->usb_folder), STATION_USB_FOLDER); /* /mnt/ext0/saturn, /mnt/usb0/saturn... */
#else
    snprintf(s->usb_folder, sizeof(s->usb_folder), "psx"); /* /mnt/ext0/psx, /mnt/ext1/psx and /mnt/usb0/psx to /mnt/usb7/psx */
#endif
    s->bezel = false; /* the game's artwork frame, when there is one */
    s->theme = THEME_DEFAULT; /* Grayrat, or YmirStation's Saturn (ui/theme.h) */
    s->pgxp = true; /* no wobbling polygons */
    s->ra_popups = true;
    s->ra_popup_sound = true;
    s->hd_textures = true;
    s->ra_tracker = true;
    s->ra_challenges = true;
    s->ra_lb_tracker = true;
    s->trigger_effects = 1;
    s->lightbar = 3; /* red in analog mode, off in digital */
    s->brightness = 1;
    s->game_fixes = true;
    s->disc_animation = true;
    s->cart_animation = true;
    s->vr_size = 1;     /* PS VR2: a medium screen */
    s->vr_distance = 1; /* at a middle distance */
    s->vr_shelf3d = true; /* the shelf in 3D in it */
    s->jewel_cases = true;
    s->case_lighting = true;
    s->disc_ask = true;
    s->install_to_ext = false;
    s->restart_after_game = false;
    s->ntfs_enabled = true;
    s->negcon = false;
    s->touch_mouse = false;
    s->racing_triggers = false;
    for (int i = 0; i < 16; ++i)
        s->button_map[i] = (int8_t)i;
    s->aspect_before_wide = -1;
    s->mc_w = s->mc_h = 100;
    for (int i = 0; i < SS_OPT_COUNT; ++i)
        s->ss_opt[i] = SS_OPTS[i].def;
}

static int clamp_int(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static bool as_bool(const char *v)
{
    return strcmp(v, "1") == 0 || strcmp(v, "true") == 0 || strcmp(v, "on") == 0;
}

/* Applies the keys in a file over what *s already holds. */
static bool config_apply(Settings *s, const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        return false;
    char line[1024]; /* long enough for nfs_shares */
    bool seen_vibration = false;
    int old_rumble = -1, old_strength = -1;
    while (fgets(line, sizeof(line), f))
    {
        char *eq = strchr(line, '=');
        if (!eq || line[0] == '#')
            continue;
        *eq = '\0';
        char *key = line, *value = eq + 1;
        value[strcspn(value, "\r\n")] = '\0';
        if (strcmp(key, "aspect_before_widescreen") == 0)
        {
            /* the aspect ratio the widescreen hack replaced with 16:9, by value */
            for (int i = 0; i < SS_OPT_COUNT; ++i)
                if (strcmp(SS_OPTS[i].key, "swanstation_Display_AspectRatio") == 0)
                    for (int v = 0; v < SS_OPTS[i].count; ++v)
                        if (strcmp(value, SS_OPTS[i].values[v]) == 0)
                            s->aspect_before_wide = v;
        }
        else if (strncmp(key, "swanstation_", 12) == 0)
        {
            /* a SwanStation core option, by name and value (so reordering the table keeps saved files valid) */
            for (int i = 0; i < SS_OPT_COUNT; ++i)
                if (strcmp(key, SS_OPTS[i].key) == 0)
                {
                    int v = ss_opt_find(i, value, true); /* a BIOS file not seen in the folder is kept by its name */
                    if (v >= 0)
                        s->ss_opt[i] = v;
                }
        }
        else if (strcmp(key, "smooth") == 0)
            s->smooth = as_bool(value);
        else if (strcmp(key, "show_fps") == 0)
            s->show_fps = as_bool(value);
        else if (strcmp(key, "region") == 0)
            s->region = atoi(value) % REGION_COUNT;
        else if (strcmp(key, "dithering") == 0)
            s->dithering = as_bool(value);
        else if (strcmp(key, "cd_speed") == 0)
            s->cd_speed = atoi(value) >= 1 && atoi(value) <= 10 ? atoi(value) : 1;
        else if (strcmp(key, "cd_fast") == 0) /* before 1.2.9: on was 4x */
            s->cd_speed = as_bool(value) ? 4 : 1;
        else if (strcmp(key, "analog") == 0)
            s->analog = as_bool(value);
        else if (strcmp(key, "state_slot") == 0)
            s->state_slot = atoi(value) % 10;
        else if (strcmp(key, "last_game") == 0)
            s->last_game = atoi(value);
        else if (strcmp(key, "stick_dpad") == 0)
            s->stick_dpad = atoi(value) % STICK_DPAD_COUNT;
#if defined(SwanStationPS5_STATION)
        /* the Saturn's pad is digital: the stick drives its D-pad (On) or not (Off); PS1's Always is On */
        if (strcmp(key, "stick_dpad") == 0 && s->stick_dpad == STICK_DPAD_ALWAYS)
            s->stick_dpad = STICK_DPAD_AUTO;
#endif
        else if (strcmp(key, "menu_combo") == 0)
            s->menu_combo = atoi(value) >= 0 && atoi(value) < 3 ? atoi(value) : 1;
#if defined(STATION_CHIHIRO)
        else if (strcmp(key, "hide_non_games") == 0) /* (its own key: hide_unlicensed was saved off before it was on) */
            s->hide_unlicensed = as_bool(value);
#else
        else if (strcmp(key, "hide_unlicensed") == 0)
            s->hide_unlicensed = as_bool(value);
#endif
        else if (strcmp(key, "setup_next_start") == 0)
            s->setup_next_start = as_bool(value);
        else if (strcmp(key, "menu_reminder") == 0)
            s->menu_reminder = as_bool(value);
        else if (strcmp(key, "xbased_scale") == 0) /* rc2's xbased_resolution (no Auto, written for every game) is left behind */
            s->xbased_res = atoi(value) >= 0 && atoi(value) < 5 ? atoi(value) : 0;
        else if (strcmp(key, "flycast_resolution") == 0) /* beta9's flycast_res, numbered without Automatic, is left behind */
            s->flycast_res = atoi(value) >= 0 && atoi(value) < 5 ? atoi(value) : 0;
        else if (strcmp(key, "game_help") == 0)
            s->game_help = atoi(value) >= 0 && atoi(value) < 5 ? atoi(value) : 2;
        else if (strcmp(key, "notice_time") == 0)
            s->notice_time = atoi(value) >= 0 && atoi(value) < 4 ? atoi(value) : 1;
        else if (strcmp(key, "menu_hold") == 0)
            s->menu_hold = atoi(value) >= 0 && atoi(value) < 3 ? atoi(value) : 1;
        else if (strcmp(key, "integer_scale") == 0)
            s->integer_scale = as_bool(value);
        else if (strcmp(key, "internal_scale") == 0)
        {
            int r = atoi(value);
            s->internal_res = r >= 1 && r <= 16 ? r : 1;
        }
        else if (strcmp(key, "internal_res") == 0) /* before 1.2.9: 1..5 = 1x, 2x, 4x, 8x, 16x */
        {
            static const int scales[] = {1, 1, 2, 4, 8, 16};
            int r = atoi(value);
            s->internal_res = r >= 1 && r <= 5 ? scales[r] : 1;
        }
        else if (strcmp(key, "upscale") == 0)
            s->upscale = atoi(value) >= 1 && atoi(value) <= 4 ? atoi(value) : 1;
        else if (strcmp(key, "upscale_filter") == 0)
            s->upscale_filter = atoi(value) % UPSCALE_FILTER_COUNT;
        else if (strcmp(key, "cover_style") == 0)
#if defined(STATION_ARCADE_SHELF)
            s->cover_style = atoi(value) & 3; /* Supermodel's shelf: the art shown (flyer, logo, cabinet, title) */
#else
            s->cover_style = atoi(value) % COVER_STYLE_COUNT;
#endif
        else if (strcmp(key, "cover_download") == 0)
            s->cover_download = as_bool(value);
        else if (strcmp(key, "local_art") == 0)
            s->local_art = as_bool(value);
        else if (strcmp(key, "test_notice") == 0)
            s->test_notice = as_bool(value);
        /* (art_logos, art_backs, art_spines: their old names, from when they were off by default: not read, so every
         * setup starts with them on) */
        else if (strcmp(key, "logos_shown") == 0) /* (logos_on, when they were on by default: not read) */
            s->art_logos = as_bool(value);
        else if (strcmp(key, "backs_on") == 0)
            s->art_backs = as_bool(value);
        else if (strcmp(key, "spines_on") == 0)
            s->art_spines = as_bool(value);
        else if (strcmp(key, "ui_sounds") == 0 && !as_bool(value))
            s->ui_sound = 5; /* older config: sounds off -> SFX_STYLE_OFF */
        else if (strcmp(key, "ui_sound") == 0)
            s->ui_sound = atoi(value) % 6;
        else if (strcmp(key, "language") == 0)
            s->language = atoi(value) % 5;
        else if (strcmp(key, "sound_latency") == 0)
            s->sound_latency = clamp_int(atoi(value), 0, 2);
        else if (strcmp(key, "ui_volume") == 0)
            s->ui_volume = atoi(value) % 4;
        else if (strcmp(key, "vibration") == 0)
        {
            s->vibration = atoi(value) % 5;
            seen_vibration = true;
        }
        else if (strcmp(key, "rumble") == 0) /* older files: an on/off and a strength */
            old_rumble = as_bool(value) ? 1 : 0;
        else if (strcmp(key, "rumble_strength") == 0)
            old_strength = atoi(value) % 4;
        else if (strcmp(key, "sort_mode") == 0)
            s->sort_mode = atoi(value) % 8;
        else if (strcmp(key, "widescreen") == 0)
            s->widescreen = as_bool(value);
        else if (strcmp(key, "multitap") == 0)
            s->multitap = as_bool(value);
        else if (strcmp(key, "renderer") == 0)
            s->renderer = atoi(value) % 2;
        else if (strcmp(key, "pgxp") == 0)
            s->pgxp = as_bool(value);
        else if (strcmp(key, "theme") == 0)
        {
            int theme = atoi(value); /* a number that is not a theme (an older or newer file) leaves the default */
#if defined(STATION_ARCADE_SHELF)
            if (theme >= 0 && theme < THEME_MAX) /* (a custom theme's: kept, its file read once the shares are up) */
#else
            if (theme >= 0 && theme < THEME_COUNT)
#endif
                s->theme = theme;
        }
        else if (strcmp(key, "hd_textures") == 0)
            s->hd_textures = as_bool(value);
        else if (strcmp(key, "shader") == 0)
            s->shader = atoi(value) % 17 == 3 || atoi(value) % 17 == 4 || atoi(value) % 17 == 11 ? 0 : atoi(value) % 17; /* 3, 4 and 11 are gone */
        else if (strcmp(key, "crop_edges") == 0)
            s->crop_edges = atoi(value) % 3;
        else if (strcmp(key, "manual_crop") == 0)
            s->manual_crop = as_bool(value);
        else if (strcmp(key, "mc_w") == 0)
            s->mc_w = clamp_int(atoi(value), 25, 150);
        else if (strcmp(key, "mc_h") == 0)
            s->mc_h = clamp_int(atoi(value), 25, 150);
        else if (strcmp(key, "mc_x") == 0)
            s->mc_x = clamp_int(atoi(value), -500, 500);
        else if (strcmp(key, "mc_y") == 0)
            s->mc_y = clamp_int(atoi(value), -500, 500);
        else if (strcmp(key, "ra_popups") == 0)
            s->ra_popups = as_bool(value);
        else if (strcmp(key, "ra_popup_sound") == 0)
            s->ra_popup_sound = as_bool(value);
        else if (strcmp(key, "ra_tracker") == 0)
            s->ra_tracker = as_bool(value);
        else if (strcmp(key, "ra_challenges") == 0)
            s->ra_challenges = as_bool(value);
        else if (strcmp(key, "ra_lb_tracker") == 0)
            s->ra_lb_tracker = as_bool(value);
        else if (strcmp(key, "ra_popup_style") == 0)
            s->ra_popup_style = atoi(value) % 3;
        else if (strcmp(key, "lightbar") == 0)
        {
            s->lightbar = atoi(value) % 4;
#if defined(SwanStationPS5_STATION)
            if (s->lightbar == 3) /* the DualShock's analog mode: the Saturn has none, player colours instead */
                s->lightbar = 1;
#endif
        }
        else if (strcmp(key, "stick_deadzone") == 0)
            s->stick_deadzone = atoi(value) % 5;
        else if (strcmp(key, "stick_response") == 0)
            s->stick_response = atoi(value) % 3;
        else if (strcmp(key, "free_play") == 0)
            s->free_play = atoi(value) != 0;
        else if (strcmp(key, "trigger_effects") == 0)
            {
            int v = atoi(value);
            s->trigger_effects = v >= 0 && v <= 5 ? v : 1;
#if SwanStationPS5_STATION
            s->trigger_effects = s->trigger_effects ? 1 : 0; /* YmirStation's setting is Off / On */
#endif
        }
        else if (strcmp(key, "racing_triggers") == 0)
            s->racing_triggers = as_bool(value);
        else if (strcmp(key, "rumble_feel") == 0)
            s->rumble_feel = atoi(value) % 4;
        else if (strcmp(key, "lightgun") == 0)
            s->lightgun = atoi(value) % 3;
        else if (strcmp(key, "overclock") == 0)
            s->overclock = atoi(value) % 3;
        else if (strcmp(key, "brightness") == 0)
            s->brightness = atoi(value) % 4;
        else if (strcmp(key, "colour") == 0)
            s->colour = atoi(value) % 6;
        else if (strcmp(key, "autosave") == 0)
            s->autosave = atoi(value) % 4;
        else if (strcmp(key, "bezel") == 0)
            s->bezel = as_bool(value);
        else if (strcmp(key, "msaa") == 0)
            s->msaa = atoi(value) % 5;
        else if (strcmp(key, "texture_filter") == 0)
            s->texture_filter = atoi(value) % 6;
        else if (strcmp(key, "filter_2d") == 0)
            s->filter_2d = as_bool(value);
        else if (strcmp(key, "supersampling") == 0)
            s->supersampling = as_bool(value);
        else if (strcmp(key, "deinterlace") == 0)
            s->deinterlace = atoi(value) % 3;
        else if (strcmp(key, "pal60") == 0)
            s->pal60 = as_bool(value);
        else if (strcmp(key, "game_fixes") == 0)
            s->game_fixes = as_bool(value);
        else if (strcmp(key, "fmv_smooth") == 0)
            s->fmv_smooth = as_bool(value);
        else if (strcmp(key, "true_colour") == 0)
            s->true_colour = as_bool(value);
        else if (strcmp(key, "boot_intro") == 0)
            s->boot_intro = as_bool(value);
        else if (strcmp(key, "sharpen") == 0)
            s->sharpen = atoi(value) % 3;
        else if (strcmp(key, "disc_in_tray") == 0)
            s->disc_in_tray = as_bool(value);
        else if (strcmp(key, "disc_animation") == 0)
            s->disc_animation = as_bool(value);
        else if (strcmp(key, "cart_animation") == 0)
            s->cart_animation = as_bool(value);
        else if (strcmp(key, "cart_in_case") == 0)
            s->cart_in_case = as_bool(value);
        else if (strcmp(key, "disc_ask") == 0)
            s->disc_ask = as_bool(value);
        else if (strcmp(key, "ntfs_enabled") == 0)
            s->ntfs_enabled = as_bool(value);
        else if (strcmp(key, "install_to_ext") == 0)
            s->install_to_ext = as_bool(value);
        else if (strcmp(key, "restart_after_game") == 0)
            s->restart_after_game = false; /* no longer offered: no app needs it (one turned on before is let go) */
        else if (strcmp(key, "jewel_cases") == 0)
            s->jewel_cases = as_bool(value);
        else if (strcmp(key, "case_style") == 0)
            s->case_style = atoi(value) % 3;
        else if (strcmp(key, "case_size") == 0)
            s->case_size = atoi(value) % 3;
#if defined(STATION_JEWEL_ONLY)
        if (strcmp(key, "case_size") == 0) /* every game in a CD jewel case (TurboStation: as HuCards and CDs came) */
            s->case_size = 1;
#endif
        else if (strcmp(key, "saturn_region") == 0)
            s->saturn_region = atoi(value) % 5;
        else if (strcmp(key, "saturn_cd_speed") == 0)
            s->saturn_cd_speed = atoi(value) % 4;
        else if (strcmp(key, "saturn_cart") == 0)
            s->saturn_cart = atoi(value) % 4;
        else if (strcmp(key, "saturn_sh2_cache") == 0)
            s->saturn_sh2_cache = as_bool(value);
        else if (strcmp(key, "saturn_deinterlace") == 0) /* before Automatic: on or off; off is Automatic now */
            s->saturn_deinterlace = as_bool(value) ? 2 : 0;
        else if (strcmp(key, "saturn_deinterlacing") == 0)
            s->saturn_deinterlace = atoi(value) % 3;
        else if (strcmp(key, "saturn_meshes") == 0)
            s->saturn_meshes = as_bool(value);
        else if (strcmp(key, "saturn_audio_interp") == 0)
            s->saturn_audio_interp = atoi(value) % 2;
        else if (strcmp(key, "saturn_controller1") == 0)
            s->saturn_pad1 = atoi(value) % 5;
        else if (strcmp(key, "saturn_controller2") == 0)
            s->saturn_pad2 = atoi(value) % 6;
        /* before Automatic (0.2.0): 0 Control Pad (the default, now Automatic), 1.. the others, one place on */
        else if (strcmp(key, "saturn_pad1") == 0)
            s->saturn_pad1 = atoi(value) % 4 ? atoi(value) % 4 + 1 : 0;
        else if (strcmp(key, "saturn_pad2") == 0)
            s->saturn_pad2 = atoi(value) % 3 ? atoi(value) % 3 + 1 : 0;
        else if (strcmp(key, "saturn_bup_shared") == 0)
            s->saturn_bup_shared = as_bool(value);
        else if (strcmp(key, "saturn_crosshair") == 0)
        {
            s->saturn_crosshair = as_bool(value);
            if (!s->saturn_crosshair)
                s->crosshair = 0; /* the crosshair turned off before it had styles */
        }
        else if (strcmp(key, "crosshair") == 0)
            s->crosshair = clamp_int(atoi(value), 0, 5);
        else if (strcmp(key, "crosshair_colour") == 0)
            s->crosshair_colour = clamp_int(atoi(value), 0, 5);
        else if (strcmp(key, "crosshair_size") == 0)
            s->crosshair_size = clamp_int(atoi(value), 0, 2);
        else if (strcmp(key, "pce_console") == 0)
            s->pce_console = atoi(value) & 3;
        else if (strcmp(key, "pce_cdrom") == 0)
            s->pce_cdrom = atoi(value) & 3;
        else if (strcmp(key, "pce_syscard") == 0)
            s->pce_syscard = atoi(value) & 3;
        else if (strcmp(key, "pce_sprite_limit") == 0)
            s->pce_sprite_limit = as_bool(value);
        else if (strcmp(key, "pce_six_button") == 0)
            s->pce_six_button = as_bool(value);
        else if (strcmp(key, "pce_turbo") == 0)
            s->pce_turbo = as_bool(value);
        else if (strcmp(key, "pce_turbo_rate") == 0)
            s->pce_turbo_rate = clamp_int(atoi(value), 0, 26);
        else if (strcmp(key, "emu_thread") == 0)
            s->emu_thread = clamp_int(atoi(value), 0, 2);
        else if (strcmp(key, "snes_aspect") == 0)
            s->snes_aspect = clamp_int(atoi(value), 0, 3);
        else if (strcmp(key, "snes_overscan") == 0)
            s->snes_overscan = as_bool(value);
        else if (strcmp(key, "snes_blur") == 0)
            s->snes_blur = as_bool(value);
        else if (strcmp(key, "snes_entropy") == 0)
            s->snes_entropy = clamp_int(atoi(value), 0, 2);
        else if (strcmp(key, "snes_hle") == 0)
            s->snes_hle = as_bool(value);
        else if (strcmp(key, "snes_mouse") == 0)
            s->snes_mouse = as_bool(value);
        else if (strcmp(key, "snes_scope") == 0)
            s->snes_scope = clamp_int(atoi(value), 0, 3);
        else if (strcmp(key, "md_gun") == 0)
            s->md_gun = clamp_int(atoi(value), 0, 3);
        else if (strcmp(key, "md_multitap") == 0)
            s->md_multitap = clamp_int(atoi(value), 0, 3);
        else if (strcmp(key, "vb_view") == 0)
            s->vb_view = clamp_int(atoi(value), 0, 4);
        else if (strcmp(key, "stereo_shift") == 0)
            s->stereo_shift = clamp_int(atoi(value), -24, 24);
        else if (strcmp(key, "fds_fast_load") == 0)
            s->fds_fast_load = as_bool(value);
        else if (strcmp(key, "vb_colour") == 0)
            s->vb_colour = clamp_int(atoi(value), 0, 4);
        else if (strcmp(key, "vb_right_dpad") == 0)
            s->vb_right_dpad = clamp_int(atoi(value), 0, 1);
        else if (strcmp(key, "vb_ab") == 0)
            s->vb_ab = clamp_int(atoi(value), 0, 2);
        else if (strcmp(key, "vr_enabled") == 0)
            s->vr_enabled = as_bool(value);
        else if (strcmp(key, "vr_size") == 0)
            s->vr_size = clamp_int(atoi(value), 0, 3);
        else if (strcmp(key, "vr_follow") == 0)
            s->vr_follow = as_bool(value);
        else if (strcmp(key, "vr_shelf3d") == 0)
            s->vr_shelf3d = as_bool(value);
        else if (strcmp(key, "vr_theme_bg") == 0)
            s->vr_theme_bg = as_bool(value);
        else if (strcmp(key, "vr_distance") == 0)
            s->vr_distance = clamp_int(atoi(value), 0, 2);
        else if (strcmp(key, "case_lighting") == 0)
            s->case_lighting = as_bool(value);
        else if (strcmp(key, "negcon") == 0)
            s->negcon = as_bool(value);
        else if (strcmp(key, "touch_mouse") == 0)
            s->touch_mouse = as_bool(value);
        else if (strcmp(key, "run_ahead") == 0)
            s->run_ahead = atoi(value) % 11;
#if defined(SwanStationPS5_STATION)
        if (strcmp(key, "run_ahead") == 0) /* not yet with Ymir's much larger states (Settings hides it) */
            s->run_ahead = 0;
#endif
        else if (strcmp(key, "fast_effects") == 0)
            s->fast_effects = as_bool(value);
        else if (strcmp(key, "nostalgia") == 0)
            s->nostalgia = as_bool(value);
        else if (strcmp(key, "frame_pacing") == 0)
            s->frame_pacing = as_bool(value);
        else if (strcmp(key, "black_frames") == 0)
            s->black_frames = as_bool(value);
        else if (strcmp(key, "black_frame_intensity") == 0)
            s->black_frame_intensity = clamp_int(atoi(value), 0, 100);
        else if (strcmp(key, "video_mode") == 0)
            s->video_out = clamp_int(atoi(value), 0, 2);
        else if (strcmp(key, "video_out") == 0 && atoi(value) == 1)
            s->video_out = 1; /* before 0.9.1: 120 Hz chosen (its 0 was the old default: Automatic now) */
        else if (strcmp(key, "framegen") == 0)
            s->framegen = as_bool(value) ? 1 : atoi(value) == 2 ? 2 : 0;
        else if (strcmp(key, "usb_folder") == 0)
        {
            snprintf(s->usb_folder, sizeof(s->usb_folder), "%s", value);
#if defined(SwanStationPS5_STATION)
            if (strcmp(value, "psx") == 0) /* SwanStationPS5's default, saved before: this system's */
                snprintf(s->usb_folder, sizeof(s->usb_folder), STATION_USB_FOLDER);
#endif
        }
        else if (strcmp(key, "nfs_disc_copies") == 0)
            s->nfs_disc_copies = atoi(value) >= 0 && atoi(value) <= 4 ? atoi(value) : 0;
        else if (strcmp(key, "nfs_whole_disc") == 0)
            s->nfs_whole_disc = atoi(value) != 0;
        else if (strcmp(key, "nfs_timeout") == 0)
            s->nfs_timeout = atoi(value) >= 0 && atoi(value) <= 4 ? atoi(value) : 2;
        else if (strcmp(key, "saturn_bios_japan") == 0)
            snprintf(s->saturn_bios[0], sizeof(s->saturn_bios[0]), "%s", value);
        else if (strcmp(key, "saturn_bios_overseas") == 0)
            snprintf(s->saturn_bios[1], sizeof(s->saturn_bios[1]), "%s", value);
        else if (strcmp(key, "md_bios_j") == 0 || strcmp(key, "md_bios_u") == 0 || strcmp(key, "md_bios_e") == 0)
        {
            const int r = key[8] == 'j' ? 0 : key[8] == 'u' ? 1 : 2;
            snprintf(s->md_bios[r], sizeof(s->md_bios[r]), "%s", value);
        }
        else if (strcmp(key, "nfs_shares") == 0)
            snprintf(s->nfs_shares, sizeof(s->nfs_shares), "%s", value);
        else if (strcmp(key, "game_folders") == 0)
            snprintf(s->game_folders, sizeof(s->game_folders), "%s", value);
        else if (strcmp(key, "fsr") == 0)
            s->fsr = as_bool(value);
        else if (strcmp(key, "rewind") == 0)
            s->rewind = as_bool(value);
#if defined(SwanStationPS5_STATION)
        if (strcmp(key, "rewind") == 0) /* not yet with Ymir's much larger states (Settings hides it) */
            s->rewind = false;
#endif
        else if (strcmp(key, "quick_resume") == 0)
            s->quick_resume = as_bool(value);
        else if (strcmp(key, "crt") == 0)
#if defined(SwanStationPS5_STATION)
            s->crt = 0; /* the Station apps have no CRT scanlines row: the Shader list's CRT shaders instead */
#else
            s->crt = atoi(value) % 3;
#endif
        else if (strcmp(key, "border") == 0)
            s->border = atoi(value) % 3;
        else if (strcmp(key, "remote") == 0)
            s->remote = as_bool(value);
        else if (strcmp(key, "update_check") == 0)
            s->update_check = as_bool(value);
        else if (strcmp(key, "background") == 0)
            s->background = clamp_int(atoi(value), 0,
#if defined(SwanStationPS5_STATION)
                                      2 /* Black too */
#else
                                      1
#endif
            );
        else if (strcmp(key, "shelf_category") == 0)
            s->shelf_category = atoi(value) % 32;
        else if (strcmp(key, "button_map") == 0)
        {
            char *p = value;
            for (int i = 0; i < 16 && *p; ++i)
            {
                int v = (int)strtol(p, &p, 10);
                s->button_map[i] = (int8_t)(v >= -1 && v < 16 ? v : i);
                if (*p == ',')
                    ++p;
            }
        }
    }
    fclose(f);
    if (!seen_vibration && (old_rumble >= 0 || old_strength >= 0))
    {
        bool on = old_rumble >= 0 ? old_rumble == 1 : s->vibration > 0;
        int strength = old_strength >= 0 ? old_strength : s->vibration > 0 ? s->vibration - 1 : 3;
        s->vibration = on ? strength + 1 : 0;
    }
    return true;
}

void config_load(Settings *s, const char *path)
{
    config_defaults(s);
    config_apply(s, path);
}

bool config_load_game(Settings *out, const Settings *global, const char *path)
{
    *out = *global;
    /* the file only lists the core options that differ from their default, so the rest are the default
     * and not whatever the console-wide settings hold */
    out->aspect_before_wide = -1;
    for (int i = 0; i < SS_OPT_COUNT; ++i)
        out->ss_opt[i] = SS_OPTS[i].def;
    if (!config_apply(out, path))
    {
        memcpy(out->ss_opt, global->ss_opt, sizeof(out->ss_opt));
        out->aspect_before_wide = global->aspect_before_wide;
        return false;
    }
    /* these always follow the console-wide settings */
    for (int i = 0; i < SS_OPT_COUNT; ++i)
        if (ss_opt_is_bios(i)) /* the console's BIOS is not the game's: the file neither lists nor changes it */
            out->ss_opt[i] = global->ss_opt[i];
    out->last_game = global->last_game;
    out->cover_style = global->cover_style;
    out->cover_download = global->cover_download;
    out->local_art = global->local_art;
    out->test_notice = global->test_notice;
    out->art_logos = global->art_logos;
    out->art_backs = global->art_backs;
    out->art_spines = global->art_spines;
    out->ui_sound = global->ui_sound;
    out->ui_volume = global->ui_volume;
    out->sound_latency = global->sound_latency;
    out->language = global->language;
    out->sort_mode = global->sort_mode;
    out->shelf_category = global->shelf_category;
    out->background = global->background;
    out->remote = global->remote;
    out->update_check = global->update_check;
    snprintf(out->usb_folder, sizeof(out->usb_folder), "%s", global->usb_folder);
    snprintf(out->nfs_shares, sizeof(out->nfs_shares), "%s", global->nfs_shares);
    snprintf(out->game_folders, sizeof(out->game_folders), "%s", global->game_folders);
    memcpy(out->md_bios, global->md_bios, sizeof(out->md_bios));
    memcpy(out->saturn_bios, global->saturn_bios, sizeof(out->saturn_bios));
    out->nfs_timeout = global->nfs_timeout;
    out->nfs_whole_disc = global->nfs_whole_disc;
    out->nfs_disc_copies = global->nfs_disc_copies;
    out->nostalgia = global->nostalgia;
    out->menu_reminder = global->menu_reminder;
    out->setup_next_start = global->setup_next_start;
    out->hide_unlicensed = global->hide_unlicensed;
    out->notice_time = global->notice_time;
    out->game_help = global->game_help;
    out->quick_resume = global->quick_resume;
    return true;
}

/* One setting read straight from a settings file, before the rest is loaded
 * (frame interpolation's 120 Hz mode is chosen when the screen opens) */
bool config_peek_bool(const char *path, const char *key)
{
    return config_peek_bool_or(path, key, false);
}

/* A text value from a settings file; false when it isn't there */
bool config_peek_string(const char *path, const char *key, char *out, size_t size)
{
    FILE *f = fopen(path, "r");
    if (!f)
        return false;
    char line[256];
    size_t n = strlen(key);
    bool found = false;
    while (fgets(line, sizeof(line), f))
        if (!strncmp(line, key, n) && line[n] == '=')
        {
            line[strcspn(line, "\r\n")] = '\0';
            snprintf(out, size, "%s", line + n + 1);
            found = true;
        }
    fclose(f);
    return found;
}

/* A whole number from a settings file, `otherwise` when it isn't there */
int config_peek_int(const char *path, const char *key, int otherwise)
{
    FILE *f = fopen(path, "r");
    if (!f)
        return otherwise;
    char line[256];
    size_t n = strlen(key);
    int value = otherwise;
    while (fgets(line, sizeof(line), f))
        if (!strncmp(line, key, n) && line[n] == '=')
            value = atoi(line + n + 1);
    fclose(f);
    return value;
}

/* The same, with the value for a file that doesn't have the key (or doesn't exist) */
bool config_peek_bool_or(const char *path, const char *key, bool otherwise)
{
    FILE *f = fopen(path, "r");
    if (!f)
        return otherwise;
    char line[256];
    size_t n = strlen(key);
    bool on = otherwise;
    while (fgets(line, sizeof(line), f))
        if (!strncmp(line, key, n) && line[n] == '=')
            on = atoi(line + n + 1) != 0;
    fclose(f);
    return on;
}

bool config_save(const Settings *s, const char *path)
{
    char temp[SwanStationPS5_PATH_MAX];
    snprintf(temp, sizeof(temp), "%s.tmp", path);
    FILE *f = fopen(temp, "w");
    if (!f)
        return false;
    fprintf(f,
            "# " SwanStationPS5_TITLE " settings\n"
            "smooth=%d\nshow_fps=%d\nregion=%d\n"
            "dithering=%d\ncd_speed=%d\nanalog=%d\nstate_slot=%d\nlast_game=%d\n"
            "cover_style=%d\ncover_download=%d\nui_sound=%d\nui_volume=%d\n"
            "integer_scale=%d\ninternal_scale=%d\nupscale=%d\nupscale_filter=%d\nstick_dpad=%d\nlanguage=%d\n"
            "vibration=%d\nsort_mode=%d\nshelf_category=%d\nbackground=%d\nmenu_combo=%d\nmenu_hold=%d\n",
            s->smooth, s->show_fps, s->region, s->dithering,
            s->cd_speed, s->analog, s->state_slot, s->last_game, s->cover_style,
            s->cover_download, s->ui_sound, s->ui_volume, s->integer_scale, s->internal_res, s->upscale,
            s->upscale_filter, s->stick_dpad, s->language, s->vibration,
            s->sort_mode, s->shelf_category, s->background, s->menu_combo, s->menu_hold);
    fprintf(f, "local_art=%d\ntest_notice=%d\nlogos_shown=%d\nbacks_on=%d\nspines_on=%d\n", s->local_art, s->test_notice,
            s->art_logos, s->art_backs, s->art_spines);
    fprintf(f, "widescreen=%d\nmultitap=%d\nrewind=%d\nquick_resume=%d\ncrt=%d\nborder=%d\nremote=%d\nupdate_check=%d\n",
            s->widescreen, s->multitap, s->rewind, s->quick_resume, s->crt, s->border, s->remote,
            s->update_check);
    fprintf(f, "ntfs_enabled=%d\nsound_latency=%d\n", s->ntfs_enabled, s->sound_latency);
    fprintf(f, "renderer=%d\nusb_folder=%s\nnfs_timeout=%d\nnfs_shares=%s\n", s->renderer, s->usb_folder, s->nfs_timeout, s->nfs_shares);
    fprintf(f, "nfs_whole_disc=%d\nnfs_disc_copies=%d\n", s->nfs_whole_disc ? 1 : 0, s->nfs_disc_copies);
    fprintf(f, "game_folders=%s\n", s->game_folders);
    fprintf(f, "md_bios_j=%s\nmd_bios_u=%s\nmd_bios_e=%s\n", s->md_bios[0], s->md_bios[1], s->md_bios[2]);
    fprintf(f, "saturn_bios_japan=%s\nsaturn_bios_overseas=%s\n", s->saturn_bios[0], s->saturn_bios[1]);
    fprintf(f, "version=%s\n", SwanStationPS5_VERSION); /* a newer version starts with clean settings (main.c) */
    fprintf(f, "pgxp=%d\nra_popups=%d\nra_tracker=%d\ncrop_edges=%d\n", s->pgxp, s->ra_popups, s->ra_tracker,
            s->crop_edges);
    fprintf(f, "ra_challenges=%d\nra_lb_tracker=%d\nra_popup_sound=%d\n", s->ra_challenges, s->ra_lb_tracker,
            s->ra_popup_sound);
    fprintf(f, "manual_crop=%d\nmc_w=%d\nmc_h=%d\nmc_x=%d\nmc_y=%d\n", s->manual_crop, s->mc_w, s->mc_h, s->mc_x, s->mc_y);
    fprintf(f, "ra_popup_style=%d\nlightbar=%d\nshader=%d\nhd_textures=%d\ntheme=%d\n", s->ra_popup_style,
            s->lightbar, s->shader, s->hd_textures, s->theme);
    fprintf(f, "free_play=%d\n", s->free_play ? 1 : 0);
    fprintf(f, "stick_deadzone=%d\nstick_response=%d\ntrigger_effects=%d\nracing_triggers=%d\nrumble_feel=%d\n",
            s->stick_deadzone, s->stick_response, s->trigger_effects, s->racing_triggers, s->rumble_feel);
    fprintf(f, "lightgun=%d\noverclock=%d\nbrightness=%d\ncolour=%d\nautosave=%d\nbezel=%d\n", s->lightgun,
            s->overclock, s->brightness, s->colour, s->autosave, s->bezel);
    fprintf(f, "msaa=%d\ntexture_filter=%d\nfilter_2d=%d\nsupersampling=%d\ndeinterlace=%d\npal60=%d\ngame_fixes=%d\n",
            s->msaa, s->texture_filter, s->filter_2d, s->supersampling, s->deinterlace, s->pal60, s->game_fixes);
    fprintf(f, "fmv_smooth=%d\ntrue_colour=%d\nboot_intro=%d\nsharpen=%d\ndisc_animation=%d\ndisc_in_tray=%d\nnegcon=%d\njewel_cases=%d\ncase_lighting=%d\ndisc_ask=%d\ninstall_to_ext=%d\nrestart_after_game=%d\n",
            s->fmv_smooth, s->true_colour, s->boot_intro, s->sharpen, s->disc_animation, s->disc_in_tray, s->negcon, s->jewel_cases, s->case_lighting, s->disc_ask, s->install_to_ext, s->restart_after_game);
    fprintf(f, "case_size=%d\ncase_style=%d\n", s->case_size, s->case_style);
    fprintf(f, "saturn_region=%d\nsaturn_cd_speed=%d\nsaturn_cart=%d\nsaturn_sh2_cache=%d\nsaturn_deinterlacing=%d\nsaturn_meshes=%d\nsaturn_audio_interp=%d\n",
            s->saturn_region, s->saturn_cd_speed, s->saturn_cart, s->saturn_sh2_cache, s->saturn_deinterlace,
            s->saturn_meshes, s->saturn_audio_interp);
    fprintf(f, "saturn_controller1=%d\nsaturn_controller2=%d\nsaturn_bup_shared=%d\nsaturn_crosshair=%d\n", s->saturn_pad1,
            s->saturn_pad2, s->saturn_bup_shared, s->saturn_crosshair);
#if defined(STATION_PCE)
    fprintf(f, "pce_console=%d\npce_cdrom=%d\npce_syscard=%d\npce_sprite_limit=%d\npce_six_button=%d\npce_turbo=%d\npce_turbo_rate=%d\n",
            s->pce_console, s->pce_cdrom, s->pce_syscard, s->pce_sprite_limit, s->pce_six_button, s->pce_turbo,
            s->pce_turbo_rate);
#endif
#if defined(STATION_EMU_THREAD)
    fprintf(f, "emu_thread=%d\n", s->emu_thread);
    fprintf(f, "snes_aspect=%d\nsnes_overscan=%d\nsnes_blur=%d\nsnes_entropy=%d\nsnes_hle=%d\nsnes_mouse=%d\n",
            s->snes_aspect, s->snes_overscan, s->snes_blur, s->snes_entropy, s->snes_hle, s->snes_mouse);
    fprintf(f, "snes_scope=%d\n", s->snes_scope);
#endif
#if defined(STATION_MD)
    fprintf(f, "md_gun=%d\nmd_multitap=%d\nstereo_shift=%d\n", s->md_gun, s->md_multitap, s->stereo_shift);
#endif
#if defined(STATION_VB)
    fprintf(f, "vb_view=%d\nvb_colour=%d\nvb_right_dpad=%d\nvb_ab=%d\n", s->vb_view, s->vb_colour, s->vb_right_dpad,
            s->vb_ab);
#endif
#if defined(STATION_STEREO)
    fprintf(f, "vb_view=%d\nstereo_shift=%d\nfds_fast_load=%d\nmd_gun=%d\n", s->vb_view, s->stereo_shift,
            s->fds_fast_load, s->md_gun);
#endif
#if defined(STATION_VR_UI)
    fprintf(f, "vr_enabled=%d\nvr_size=%d\nvr_distance=%d\nvr_follow=%d\nvr_shelf3d=%d\nvr_theme_bg=%d\n", s->vr_enabled,
            s->vr_size, s->vr_distance, s->vr_follow, s->vr_shelf3d, s->vr_theme_bg);
#endif
    fprintf(f, "cart_animation=%d\ncart_in_case=%d\n", s->cart_animation, s->cart_in_case);
    fprintf(f, "crosshair=%d\ncrosshair_colour=%d\ncrosshair_size=%d\n", s->crosshair, s->crosshair_colour,
            s->crosshair_size);
    fprintf(f, "black_frames=%d\n", s->black_frames);
    fprintf(f, "black_frame_intensity=%d\n", s->black_frame_intensity);
    fprintf(f, "flycast_resolution=%d\n", s->flycast_res);
    fprintf(f, "xbased_scale=%d\n", s->xbased_res);
    fprintf(f, "game_help=%d\n", s->game_help);
#if defined(STATION_CHIHIRO)
    fprintf(f, "menu_reminder=%d\nnotice_time=%d\nhide_non_games=%d\nsetup_next_start=%d\n", s->menu_reminder, s->notice_time, s->hide_unlicensed, s->setup_next_start);
#else
    fprintf(f, "menu_reminder=%d\nnotice_time=%d\nhide_unlicensed=%d\nsetup_next_start=%d\n", s->menu_reminder, s->notice_time, s->hide_unlicensed, s->setup_next_start);
#endif
    fprintf(f, "touch_mouse=%d\nrun_ahead=%d\nfast_effects=%d\nframegen=%d\nvideo_mode=%d\nfsr=%d\nframe_pacing=%d\nnostalgia=%d\n", s->touch_mouse, s->run_ahead,
            s->fast_effects, s->framegen, s->video_out, s->fsr, s->frame_pacing, s->nostalgia);
    for (int i = 0; i < SS_OPT_COUNT; ++i)
    {
        int v = s->ss_opt[i];
        if (v >= 0 && v < ss_opt_count(i) && v != SS_OPTS[i].def) /* only what differs from the default */
            fprintf(f, "%s=%s\n", SS_OPTS[i].key, ss_opt_value(i, v));
    }
    for (int i = 0; i < SS_OPT_COUNT && s->aspect_before_wide >= 0; ++i)
        if (strcmp(SS_OPTS[i].key, "swanstation_Display_AspectRatio") == 0 && s->aspect_before_wide < SS_OPTS[i].count)
            fprintf(f, "aspect_before_widescreen=%s\n", SS_OPTS[i].values[s->aspect_before_wide]);
    fprintf(f, "button_map=");
    for (int i = 0; i < 16; ++i)
        fprintf(f, i ? ",%d" : "%d", s->button_map[i]);
    fprintf(f, "\n");
    bool ok = fclose(f) == 0;
    return ok && rename(temp, path) == 0;
}

/* The settings file in `dir`: <name>.ini. SwanStationPS5.ini, the name the settings had before, is renamed to it once
 * (YmirStation), so the settings carry over. */
static void settings_file(char *out, size_t size, const char *dir)
{
    path_join(out, size, dir, SwanStationPS5_NAME ".ini");
    char old[SwanStationPS5_PATH_MAX];
    path_join(old, sizeof(old), dir, "SwanStationPS5.ini");
    if (strcmp(old, out) == 0)
        return;
    FILE *f = fopen(out, "rb");
    if (f)
    {
        fclose(f);
        return;
    }
    rename(old, out); /* nothing to do when there is no old one */
}

void config_paths(Paths *p, const char *root)
{
    str_copy(p->root, sizeof(p->root), root);
    path_join(p->games, sizeof(p->games), root, "games");
    path_join(p->cache, sizeof(p->cache), root, "cache");
    path_join(p->bios, sizeof(p->bios), root, "bios");
    path_join(p->saves, sizeof(p->saves), root, "saves");
    path_join(p->states, sizeof(p->states), root, "states");
    path_join(p->cheats, sizeof(p->cheats), root, "cheats");
    path_join(p->covers, sizeof(p->covers), root, "covers");
    path_join(p->logs, sizeof(p->logs), root, "logs");
#if defined(STATION_EMBEDDED)
    /* inside Supermodel's data folder: its own folders where they are the same thing, and no empty ones of ours
     * (bios, saves, states, cheats: Supermodel keeps its games' saves itself) */
    path_join(p->logs, sizeof(p->logs), root, "log");
    path_join(p->saves, sizeof(p->saves), root, "saves");
    str_copy(p->states, sizeof(p->states), p->saves);
    str_copy(p->bios, sizeof(p->bios), p->cache);
    str_copy(p->cheats, sizeof(p->cheats), p->cache);
#endif
    settings_file(p->config, sizeof(p->config), root);
    str_copy(p->user, sizeof(p->user), root);
}

void config_user_paths(Paths *p, const char *dir)
{
    str_copy(p->user, sizeof(p->user), dir);
    path_join(p->saves, sizeof(p->saves), dir, "saves");
    path_join(p->states, sizeof(p->states), dir, "states");
    settings_file(p->config, sizeof(p->config), dir);
}
