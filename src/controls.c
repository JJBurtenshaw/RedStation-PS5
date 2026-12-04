/*
 * SwanStationPS5 - what SwanStationPS5 does with the controller while a game runs.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The light gun: the DualSense's orientation (from its motion sensor) is
 * turned into a point on the picture, relative to where the controller was
 * pointing when the game started (R3 re-centres). Without the sensor, the
 * right stick moves the crosshair.
 */
#include "controls.h"

#include "cheats.h"
#include "core/host.h"
#include "gamedb.h"
#include "platform/platform.h"
#include "ui/draw.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(STATION_SNES)
#define STATION_GUN_NAME "Super Scope"
#define STATION_GUN2_NAME "Justifier"
#elif defined(STATION_MD)
#define STATION_GUN_NAME "Menacer"
#define STATION_GUN2_NAME "Justifier"
#else
#define STATION_GUN2_NAME "Justifier"
#define STATION_GUN_NAME "GunCon"
#endif

/* ---------------------------------------------------------------- which games */

static char *kinds;
static bool kinds_tried;

static void load_kinds(void)
{
    if (kinds_tried)
        return;
    kinds_tried = true;
    char path[SwanStationPS5_PATH_MAX];
    plat_asset_path(path, sizeof(path), "game-kinds.txt");
    FILE *f = fopen(path, "rb");
    if (!f)
        return;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    kinds = size > 0 ? malloc((size_t)size + 1) : NULL;
    if (kinds)
        kinds[fread(kinds, 1, (size_t)size, f)] = '\0';
    fclose(f);
}

/* lower-case words of letters and digits */
static int split_words(const char *s, char out[][24], int max)
{
    int n = 0;
    while (*s && n < max)
    {
        while (*s && !isalnum((unsigned char)*s))
            ++s;
        int len = 0;
        while (*s && isalnum((unsigned char)*s))
        {
            if (len < 23)
                out[n][len++] = (char)tolower((unsigned char)*s);
            ++s;
        }
        if (len)
            out[n++][len] = '\0';
    }
    return n;
}

/* every word of the series name is in the title */
static bool series_match(const char *series, const char *title)
{
    char a[16][24], b[24][24];
    int na = split_words(series, a, 16), nb = split_words(title, b, 24);
    if (!na)
        return false;
    for (int i = 0; i < na; ++i)
    {
        bool found = false;
        for (int j = 0; j < nb && !found; ++j)
            found = strcmp(a[i], b[j]) == 0;
        if (!found)
            return false;
    }
    return true;
}

int controls_kind(const Game *g)
{
    load_kinds();
    if (!g)
        return 0;
    int found = 0;
    /* DuckStation's database: which controllers the disc takes */
    const GameInfo *info = gamedb_get(g->serial);
    if (info)
    {
        /* some games list a gun they only tolerate (Silent Hill, a music disc): they are not light gun games */
        const bool gun_game = !strstr(info->genre, "Survival Horror") && !strstr(info->genre, "Music");
        if (gun_game && (info->flags & GDB_JUSTIFIER))
            found |= KIND_JUSTIFIER;
        else if (gun_game && (info->flags & GDB_GUNCON))
            found |= KIND_GUNCON;
        if ((info->flags & GDB_NEGCON) || strstr(info->genre, "Racing") || strstr(info->genre, "Driving"))
            found |= KIND_PEDAL;
    }
    if (!kinds)
        return found;
    bool listed_gun = false;
    for (const char *line = kinds; line && *line; line = strchr(line, '\n') ? strchr(line, '\n') + 1 : NULL)
    {
        if (*line == '#' || *line == '\n' || *line == '\r')
            continue;
        char buf[200];
        size_t len = strcspn(line, "\r\n");
        if (len >= sizeof(buf))
            continue;
        memcpy(buf, line, len);
        buf[len] = '\0';
        char *title = strchr(buf, '\t');
        if (!title)
            continue;
        *title++ = '\0';
        int kind = !strcmp(buf, "guncon") ? KIND_GUNCON : !strcmp(buf, "justifier") ? KIND_JUSTIFIER
                   : !strcmp(buf, "racing")  ? KIND_RACING
                                             : 0;
        size_t tl = strlen(title);
        bool hit;
        if (tl && title[tl - 1] == '*')
        {
            title[tl - 1] = '\0';
            hit = series_match(title, g->title) || series_match(title, g->disc_name);
        }
        else
            hit = titles_match(title, g->title) || titles_match(title, g->disc_name);
        if (hit)
        {
            /* the list's gun beats the database's; the first entry wins ("Die Hard
             * Trilogy 2" before "Die Hard Trilogy") */
            if (kind & (KIND_GUNCON | KIND_JUSTIFIER))
            {
                if (!listed_gun)
                    found = (found & ~(KIND_GUNCON | KIND_JUSTIFIER)) | kind;
                listed_gun = true;
            }
            else
                found |= kind;
        }
    }
    return found;
}

int controls_special_for(const Game *g, const Settings *s)
{
#if defined(STATION_SNES)
    /* CycleStation: the SNES Mouse in port 1, on the touchpad: Settings, or a game that needs it */
    return s->snes_mouse || (g && (strstr(g->title, "Mario Paint") || strstr(g->title, "Mario & Wario"))) ? 2 : 0;
#elif defined(SwanStationPS5_STATION)
    (void)g, (void)s;
    return 0; /* the NeGcon and the PlayStation Mouse are the PS1's */
#endif
    if (controls_gun_for(g, s))
        return 0;
    const GameInfo *info = gamedb_get(g->serial);
    if (!info)
        return 0;
    if (s->negcon && (info->flags & GDB_NEGCON))
        return 1;
    if (s->touch_mouse && (info->flags & GDB_MOUSE))
        return 2;
    return 0;
}

#if defined(SwanStationPS5_CORE_YMIR)
/* The controllers a game's disc says it works with (its header's codes: G the Virtua Gun, E the 3D Control Pad, A an
 * analog controller...), read by the core; kept for the last game asked about */
bool ymir_retro_dp(const char *path, char *out, size_t size);

static const char *saturn_codes(const Game *g)
{
    static char path[SwanStationPS5_PATH_MAX], codes[20];
    if (!g || !g->path[0])
        return "";
    if (strcmp(path, g->path) != 0)
    {
        str_copy(path, sizeof(path), g->path);
        if (!ymir_retro_dp(g->path, codes, sizeof(codes)))
            codes[0] = '\0';
        SwanStationPS5_log("controls: %s works with \"%s\"", g->path, codes);
    }
    return codes;
}

static char playing_codes[20]; /* the game playing's (controls_start) */

static int saturn_pad_from(int player, const char *codes, const Settings *s)
{
    const int choice = player == 0 ? s->saturn_pad1 : player == 1 ? s->saturn_pad2 : 1;
    if (choice > 0) /* chosen: the settings' order, Automatic first (player 2 has no gun) */
        return player == 1 && choice == 3 ? SATURN_ARCADE_RACER : player == 1 && choice == 4 ? SATURN_NO_PAD : choice - 1;
    /* Automatic: a gun game gets the gun (player 1), a game that takes the 3D Control Pad ('E', the "multi
     * controller") gets it, the others the Control Pad. 'A' is the Mission Stick, which isn't the 3D Control Pad: a
     * game made for the stick and the pad only (Blast Chamber, "JAT") doesn't see the 3D Control Pad at all. */
    if (player == 0 && strchr(codes, 'G'))
        return SATURN_VIRTUA_GUN;
    if (strchr(codes, 'E'))
        return SATURN_3D_PAD;
    return SATURN_CONTROL_PAD;
}

int controls_saturn_pad_for(int player, const Game *g, const Settings *s)
{
    return saturn_pad_from(player, saturn_codes(g), s);
}

int controls_saturn_pad(int player, const Settings *s)
{
    return saturn_pad_from(player, playing_codes, s);
}

bool controls_saturn_pad2_automatic(const Settings *s)
{
    return s->saturn_pad2 == 0;
}
#endif

int controls_gun_for(const Game *g, const Settings *s)
{
#if defined(STATION_SNES)
    /* CycleStation: the Super Scope, aimed by tilting player 1's controller (Settings > Controls: Automatic gives it
     * to the games made for it) */
    if (s->snes_scope == 2)
        return 0;
    if (s->snes_scope == 1 || s->snes_scope == 3)
        return s->snes_scope == 3 ? 2 : 1; /* 1 the Super Scope, 2 the Justifier */
    if (g && strstr(g->title, "Lethal Enforcers"))
        return 2;
    static const char *const scope_games[] = {"Super Scope 6", "Battle Clash", "Metal Combat", "Yoshi's Safari",
                                              "X-Zone", "Bazooka Blitzkrieg", "Operation Thunderbolt", "Tin Star",
                                              "T2 - The Arcade Game", "Hunt for Red October"};
    for (size_t i = 0; g && i < sizeof(scope_games) / sizeof(scope_games[0]); ++i)
        if (strstr(g->title, scope_games[i]))
            return 1;
    return 0;
#elif defined(STATION_MD)
    /* MegaStation: Sega's Menacer or Konami's Justifier in port 2 (BlastEm, cores/blastem/patches), aimed by tilting
     * player 1's controller; Automatic gives each to the games made for it */
    if (s->md_gun == 2)
        return 0;
    if (s->md_gun == 1 || s->md_gun == 3)
        return s->md_gun == 3 ? 2 : 1; /* 1 the Menacer, 2 the Justifier */
    static const char *const justifier_games[] = {"Lethal Enforcers", "Snatcher"};
    for (size_t i = 0; g && i < sizeof(justifier_games) / sizeof(justifier_games[0]); ++i)
        if (strstr(g->title, justifier_games[i]))
            return 2;
    static const char *const menacer_games[] = {"Menacer", "T2 - The Arcade Game", "Body Count", "Corpse Killer",
                                                "Crime Patrol", "Mad Dog McCree", "Mad Dog II", "Who Shot Johnny Rock",
                                                "Space Pirates", "Ultimate Qix"};
    for (size_t i = 0; g && i < sizeof(menacer_games) / sizeof(menacer_games[0]); ++i)
        if (strstr(g->title, menacer_games[i]))
            return 1;
    return 0;
#elif defined(SwanStationPS5_CORE_YMIR)
    /* player 1 holds the Virtua Gun (Settings > Controls, or Automatic for a gun game) */
    return controls_saturn_pad_for(0, g, s) == SATURN_VIRTUA_GUN ? 1 : 0;
#elif defined(STATION_STEREO)
    /* StereoStation: Sega's Light Phaser in the Master System's port 1, aimed by tilting player 1's controller (only the
     * Master System's games: Gearsystem's); Automatic gives it to the games made for it alone (the ones that also play
     * with the pad, Operation Wolf, Laser Ghost..., keep the pad unless it's chosen) */
    if (s->md_gun == 2 || !g)
        return 0; /* (an NES game given it plays with its pad: host.c gives the Light Phaser to Gearsystem only) */
    if (s->md_gun == 1)
        return 1;
    static const char *const phaser_games[] = {"Missile Defense", "Marksman Shooting", "Shooting Gallery",
                                               "Safari Hunt", "Gangster Town", "Rambo III", "Wanted",
                                               "Rescue Mission", "Space Gun"};
    for (size_t i = 0; i < sizeof(phaser_games) / sizeof(phaser_games[0]); ++i)
        if (strstr(g->title, phaser_games[i]))
            return 1;
    return 0;
#elif defined(SwanStationPS5_STATION)
    (void)g, (void)s;
    return 0; /* no light gun on this system */
#endif
    if (s->lightgun == 1)
        return 0;
    int k = controls_kind(g);
    if (k & KIND_JUSTIFIER)
        return 2;
    if ((k & KIND_GUNCON) || s->lightgun == 2)
        return 1;
    return 0;
}

/* ---------------------------------------------------------------- state */

static struct
{
    int gun;           /* 0 none, 1 GunCon, 2 Justifier: player 1 holds it */
    bool racing;       /* Cross is the gas and Square the brake: they can go on R2 / L2 */
    bool pedal;        /* a racing game: R2 feels like a pedal */
    int special;       /* 1 NeGcon (analog gas and brake), 2 a mouse on the touchpad */
    bool was_touching;
    uint16_t last_x, last_y;
    bool centred;      /* centre holds the orientation that aims at the middle */
    float centre[4];
    float x, y;        /* the aim, -1..1 across the picture */
    bool offscreen;
    uint32_t prev;     /* player 1's buttons last frame */
} C;

void controls_start(const Game *g, const Settings *s)
{
    memset(&C, 0, sizeof(C));
#if defined(SwanStationPS5_CORE_YMIR)
    str_copy(playing_codes, sizeof(playing_codes), saturn_codes(g));
#endif
    C.gun = controls_gun_for(g, s);
    int kind = controls_kind(g);
    C.racing = (kind & KIND_RACING) != 0;
    C.pedal = (kind & (KIND_RACING | KIND_PEDAL)) != 0;
    C.special = controls_special_for(g, s);
    plat_pad_motion(C.gun != 0);
    plat_pad_touch(C.special == 2);
    if (C.gun || C.pedal)
        SwanStationPS5_log("controls: %s%s", C.gun ? (C.gun == 1 ? STATION_GUN_NAME " " : STATION_GUN2_NAME " ") : "",
                  C.racing ? "racing" : C.pedal ? "pedal" : "");
}

void controls_stop(void)
{
    PlatTrigger off = {0};
    for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
        plat_pad_triggers(i, off, off);
    plat_pad_motion(false);
    plat_pad_touch(false);
    memset(&C, 0, sizeof(C));
}

void controls_reconfigure(const Game *g, const Settings *s)
{
    int gun = controls_gun_for(g, s), special = controls_special_for(g, s);
    controls_stop();
    controls_start(g, s);
    host_set_gun(gun);
    host_set_special(special);
    host_apply_devices(s);
}

bool controls_gun_active(void)
{
    return C.gun != 0;
}

void controls_recenter(void)
{
    C.centred = false;
    C.x = C.y = 0;
}

/* ---------------------------------------------------------------- sticks */

static int16_t clamp16(float v)
{
    return (int16_t)(v > 32767.0f ? 32767.0f : v < -32767.0f ? -32767.0f : v);
}

static void shape_stick(int16_t *x, int16_t *y, int deadzone, int response)
{
    if (!deadzone && !response)
        return;
    float fx = *x / 32767.0f, fy = *y / 32767.0f, m = sqrtf(fx * fx + fy * fy);
    float dz = deadzone * 0.05f;
    if (m <= dz || m < 0.0001f)
    {
        *x = *y = 0;
        return;
    }
    float k = (m - dz) / (1.0f - dz);
    if (k > 1.0f)
        k = 1.0f;
    if (response == 1)
        k = powf(k, 1.8f); /* precise: small moves stay small */
    else if (response == 2)
        k = powf(k, 0.6f); /* quick: a little tilt goes far */
    float scale = k / m * 32767.0f;
    *x = clamp16(fx * scale);
    *y = clamp16(fy * scale);
}

/* ---------------------------------------------------------------- the gun */

static void quat_mul(const float a[4], const float b[4], float out[4])
{
    /* x, y, z, w */
    out[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    out[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
    out[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
    out[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
}

/* Where the controller points, relative to the centre: the motion sensor's
 * axes are x right, y up, z towards the player, so it points along -z. */
static void aim_from_motion(const float q[4], float *ax, float *ay)
{
    float inv[4] = {-C.centre[0], -C.centre[1], -C.centre[2], C.centre[3]}, r[4];
    quat_mul(inv, q, r);
    /* v = r * (0, 0, -1) * conj(r) */
    float x = r[0], y = r[1], z = r[2], w = r[3];
    float vx = -(2.0f * (x * z + w * y));
    float vy = -(2.0f * (y * z - w * x));
    float vz = -(1.0f - 2.0f * (x * x + y * y));
    float yaw = atan2f(vx, -vz);
    float pitch = asinf(vy < -1.0f ? -1.0f : vy > 1.0f ? 1.0f : vy);
    const float yaw_range = 0.42f, pitch_range = 0.26f; /* about 24 and 15 degrees to the edges */
    *ax = yaw / yaw_range;
    *ay = -pitch / pitch_range;
}

static void update_gun(PadState *p, float dt)
{
    uint32_t newly = p->buttons & ~C.prev;
    C.prev = p->buttons;
    if (newly & BIT(BTN_R3))
        controls_recenter();
    float tx, ty;
    if (p->motion)
    {
        if (!C.centred)
        {
            memcpy(C.centre, p->quat, sizeof(C.centre));
            C.centred = true;
        }
        aim_from_motion(p->quat, &tx, &ty);
        /* a little smoothing against the sensor's jitter */
        float k = dt * 40.0f;
        if (k > 1.0f)
            k = 1.0f;
        C.x += (tx - C.x) * k;
        C.y += (ty - C.y) * k;
    }
    else
    {
        /* no motion sensor: the right stick moves the crosshair */
        float sx = p->rx / 32767.0f, sy = p->ry / 32767.0f;
        if (fabsf(sx) < 0.15f)
            sx = 0;
        if (fabsf(sy) < 0.15f)
            sy = 0;
        C.x += sx * dt * 1.6f;
        C.y += sy * dt * 1.6f;
        C.x = C.x < -1.0f ? -1.0f : C.x > 1.0f ? 1.0f : C.x;
        C.y = C.y < -1.0f ? -1.0f : C.y > 1.0f ? 1.0f : C.y;
    }
    C.offscreen = fabsf(C.x) > 1.0f || fabsf(C.y) > 1.0f;
    p->gun_x = clamp16(C.x * 32767.0f);
    const float crop = plat_game_crop();
    p->gun_y = clamp16(((crop + (C.y + 1.0f) * 0.5f * (1.0f - 2.0f * crop)) * 2.0f - 1.0f) * 32767.0f);
    p->gun_offscreen = C.offscreen || (p->buttons & (BIT(BTN_L2) | BIT(BTN_SQUARE)));
}

/* ---------------------------------------------------------------- the crosshair */

void controls_draw_crosshair(const Settings *s, int x, int y, int w, int h)
{
    if (!C.gun || C.offscreen || s->crosshair <= 0 || w <= 0 || h <= 0)
        return;
    static const uint32_t colours[] = {0xfff4f4f4u, 0xffff3b30u, 0xff34d058u, 0xffffd60au, 0xff3ad6ffu, 0xffff4fd8u};
    const uint32_t ink = colours[(unsigned)s->crosshair_colour % 6], edge = 0xb0000000u;
    const float cx = x + (C.x + 1.0f) * 0.5f * w, cy = y + (C.y + 1.0f) * 0.5f * h;
    const float r = h * (s->crosshair_size == 0 ? 0.022f : s->crosshair_size == 2 ? 0.05f : 0.033f);
    const float t = fmaxf(h / 360.0f, 2.0f); /* the line: a little over a game pixel */
    /* each mark twice: a dark edge under it, so it shows on any picture */
    for (int pass = 0; pass < 2; ++pass)
    {
        const uint32_t c = pass ? ink : edge;
        const float th = pass ? t : t + 2.5f;
        switch (s->crosshair)
        {
        case 1: /* a cross, open in the middle */
        case 3: /* a ring and the cross through it */
        {
            const float gap = s->crosshair == 1 ? r * 0.3f : r * 0.45f, reach = s->crosshair == 1 ? r : r * 1.45f;
            draw_line(cx - reach, cy, cx - gap, cy, th, c);
            draw_line(cx + gap, cy, cx + reach, cy, th, c);
            draw_line(cx, cy - reach, cx, cy - gap, th, c);
            draw_line(cx, cy + gap, cx, cy + reach, th, c);
            if (s->crosshair == 3)
                draw_ring(cx, cy, r, th, c);
            break;
        }
        case 2: /* a ring, a dot in it */
            draw_ring(cx, cy, r, th, c);
            draw_circle(cx, cy, pass ? t * 0.9f : t * 0.9f + 1.5f, c);
            break;
        case 4: /* a dot */
            draw_circle(cx, cy, pass ? r * 0.32f : r * 0.32f + 1.5f, c);
            break;
        case 5: /* four corners round the aim */
        {
            const float a = r, b = r * 0.45f;
            for (int i = 0; i < 4; ++i)
            {
                const float sx = i & 1 ? 1.0f : -1.0f, sy = i & 2 ? 1.0f : -1.0f;
                draw_line(cx + sx * a, cy + sy * a, cx + sx * (a - b), cy + sy * a, th, c);
                draw_line(cx + sx * a, cy + sy * a, cx + sx * a, cy + sy * (a - b), th, c);
            }
            draw_circle(cx, cy, pass ? t * 0.8f : t * 0.8f + 1.5f, c);
            break;
        }
        default: break;
        }
    }
}

/* ---------------------------------------------------------------- each frame */

/* Settings > Controls > Trigger effects: 2.. is one feel for both triggers in every game */
static PlatTrigger trigger_feel(int choice)
{
    switch (choice)
    {
    case 2: return (PlatTrigger){TRIGGER_WEAPON, {3, 5, 8}};                   /* click: resists, then gives */
    case 3: return (PlatTrigger){TRIGGER_WEAPON, {4, 6, 3}};                   /* light click */
    case 4: return (PlatTrigger){TRIGGER_FEEDBACK, {1, 7}};                    /* firm all the way */
    case 5: return (PlatTrigger){TRIGGER_VIBRATION, {1, 5, 40}};               /* buzz */
    }
    return (PlatTrigger){0};
}

static void update_triggers(int port, const Settings *s)
{
    PlatTrigger l2 = {0}, r2 = {0};
    float rumble = host_rumble_level(port);
    if (s->vibration && s->rumble_feel == 3 && rumble > 0.05f)
    {
        /* the game's rumble in the triggers too */
        PlatTrigger v = {TRIGGER_VIBRATION, {2, (uint8_t)(1 + rumble * 7.0f), (uint8_t)(30 + rumble * 120.0f)}};
        l2 = r2 = v;
    }
    else if (s->trigger_effects >= 2)
        l2 = r2 = trigger_feel(s->trigger_effects);
    else if (s->trigger_effects == 1 && C.gun && port == 0)
    {
        PlatTrigger click = {TRIGGER_WEAPON, {3, 6, 6}}; /* a gun's trigger: resists, then gives */
        l2 = r2 = click;
    }
    else if (s->trigger_effects == 1 && C.pedal && (C.special == 1 || s->racing_triggers))
    {
        PlatTrigger pedal = {TRIGGER_FEEDBACK, {1, 5}};  /* firm from early on */
        PlatTrigger brake = {TRIGGER_FEEDBACK, {2, 6}};
        r2 = pedal;
        l2 = brake;
    }
    plat_pad_triggers(port, l2, r2);
}

void controls_apply(PadState pads[SwanStationPS5_MAX_PADS], const Settings *s, float dt)
{
    for (int i = 0; i < SwanStationPS5_MAX_PADS; ++i)
    {
        PadState *p = &pads[i];
        if (!p->connected)
            continue;
        shape_stick(&p->lx, &p->ly, s->stick_deadzone, s->stick_response);
        shape_stick(&p->rx, &p->ry, s->stick_deadzone, s->stick_response);
        /* in every game when it's on; with a NeGcon the triggers are analog already: no digital remap */
        if (s->racing_triggers && C.special != 1 && !(C.gun && i == 0))
        {
            /* a swap: R2 presses Cross and Cross presses R2, L2 and Square the same */
            uint32_t b = p->buttons, swapped = b & ~(BIT(BTN_R2) | BIT(BTN_CROSS) | BIT(BTN_L2) | BIT(BTN_SQUARE));
            swapped |= (b & BIT(BTN_R2) ? BIT(BTN_CROSS) : 0) | (b & BIT(BTN_CROSS) ? BIT(BTN_R2) : 0);
            swapped |= (b & BIT(BTN_L2) ? BIT(BTN_SQUARE) : 0) | (b & BIT(BTN_SQUARE) ? BIT(BTN_L2) : 0);
            p->buttons = swapped;
        }
        if (C.gun && i == 0)
            update_gun(p, dt);
        if (C.special == 2 && i == 0)
        {
            /* the touchpad moves the pointer by how far the finger slid; the
             * right stick works too */
            float dx = 0, dy = 0;
            if (p->touching && C.was_touching)
            {
                dx = ((int)p->touch_x - (int)C.last_x) * 0.4f;
                dy = ((int)p->touch_y - (int)C.last_y) * 0.4f;
            }
            C.was_touching = p->touching;
            C.last_x = p->touch_x;
            C.last_y = p->touch_y;
            float sx = p->rx / 32767.0f, sy = p->ry / 32767.0f;
            if (fabsf(sx) > 0.15f)
                dx += sx * dt * 500.0f;
            if (fabsf(sy) > 0.15f)
                dy += sy * dt * 500.0f;
            p->mouse_dx = (int16_t)(dx > 127 ? 127 : dx < -127 ? -127 : dx);
            p->mouse_dy = (int16_t)(dy > 127 ? 127 : dy < -127 ? -127 : dy);
        }
        update_triggers(i, s);
    }
}
