/*
 * SwanStationPS5 - what SwanStationPS5 does with the controller while a game runs: stick dead
 * zone and response, gas and brake on the triggers in racing games, the
 * DualSense as a light gun, and the adaptive triggers.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef SwanStationPS5_CONTROLS_H
#define SwanStationPS5_CONTROLS_H

#include "library.h"
#include "SwanStationPS5.h"

enum GameKind
{
    KIND_GUNCON = 1,
    KIND_JUSTIFIER = 2,
    KIND_RACING = 4, /* Cross gas, Square brake: our list */
    KIND_PEDAL = 8,  /* a racing game (the database): only the trigger feel */
};

/* KIND_* bits for a game, from assets/game-kinds.txt. */
int controls_kind(const Game *g);
/* The light gun a game gets with these settings: 0 none, 1 GunCon, 2 Justifier. */
int controls_gun_for(const Game *g, const Settings *s);
/* Whether player 2 holds a gun too (with player 1's: controls_gun_for), aimed by the second controller: the Justifiers'
 * pair (CycleStation, MegaStation), a second Virtua Gun (YmirStation) */
bool controls_gun2_for(const Game *g, const Settings *s);
#if defined(STATION_MD)
/* MegaStation: the multitap in port 1 a game gets with these settings: 0 none, 1 Sega's Team Player, 2 EA's 4 Way Play */
int controls_md_multitap_for(const Game *g, const Settings *s);
#endif

/* YmirStation: the Saturn controller connected in port `player` (0 or 1): the one chosen in Settings > Controls, or
 * for Automatic the one the game's disc says it works with; for the game playing (as of controls_start), or for `g` */
enum
{
    SATURN_CONTROL_PAD,
    SATURN_3D_PAD,
    SATURN_VIRTUA_GUN,
    SATURN_ARCADE_RACER,
    SATURN_NO_PAD /* port 2: nothing plugged in */
};
int controls_saturn_pad(int player, const Settings *s);
int controls_saturn_pad_for(int player, const Game *g, const Settings *s);
/* player 2's on Automatic: plugged in only while a second controller is connected to the PS5 (host.c follows it) */
bool controls_saturn_pad2_automatic(const Settings *s);
/* Other controllers: 0 pads, 1 NeGcon (racing games that take one), 2 the
 * touchpad as a mouse (mouse games); from DuckStation's database. */
int controls_special_for(const Game *g, const Settings *s);
/* Before the game loads, and when it stops (the triggers go back to normal). */
void controls_start(const Game *g, const Settings *s);
void controls_stop(void);
/* Each frame, on the buttons the game will see. */
void controls_apply(PadState pads[SwanStationPS5_MAX_PADS], const Settings *s, float dt);
bool controls_gun_active(void);
/* Station: the light gun's crosshair (Settings > Controls > Crosshair), over the game's picture at x, y, w, h on the
 * screen, where the controller aims */
void controls_draw_crosshair(const Settings *s, int x, int y, int w, int h);
/* A setting that picks the controller changed while a game runs. */
void controls_reconfigure(const Game *g, const Settings *s);
void controls_recenter(void);
/* Player `player`'s light gun (0 or 1) aimed again from where the controller points now: L3 */
void controls_recenter_player(int player);

#endif
