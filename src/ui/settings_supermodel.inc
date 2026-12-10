/*
 * Supermodel's shelf (STATION_EMBEDDED, src/profiles/supermodel.h) - Settings' rows, included by settings_screen.c.
 * The shelf only picks the game: Supermodel runs it, with its own settings in its own menu (the touchpad in a game).
 * So the shelf keeps its look, library, NFS shares and people, and none of the rows about playing (the Display,
 * Graphics and Controls tabs are left out in settings_screen.c, and the playing rows below).
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

static const Row SUPERMODEL_VERSION[] = {
    {SwanStationPS5_TITLE, "Version", "Supermodel-PS5's shelf: StubStation's interface by JJBurtenshaw, for Supermodel's games. Supermodel's own settings are here too, and in a game's menu ({L3} + {R3} held).",
     K_INFO, APPLY_NOW, SP_VERSION, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const Row SUPERMODEL_COVERS_ALL[] = {
    {NULL, "Look for missing covers", "Goes through the whole library now, in the background, looking again for each game's title screen on the console and your NFS shares (Skraper's screenshottitle, or its screenshot when there's none). Folders added since are seen too. Another picture (a flyer, a logo) can be picked by hand: on the shelf, Details, then {Square}.", K_ACTION,
     APPLY_NOW, SP_COVERS_ALL, true, NO_FIELD, NULL, 0, 0, NULL},
    {NULL, "Export pictures", "Puts every game's pictures kept on the console in one zip in /data/supermodel: the title screens and the shelf's pictures you picked (media/screenshottitle), gameplay pictures and saved screenshots (media/screenshot), cabinets (media/support), named as the shelf finds them. Unzip it into the folder that holds your ROMs, on your NFS share or another console, and the shelf there shows them.", K_ACTION,
     APPLY_NOW, SP_EXPORT_ART, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const Row SUPERMODEL_CREDITS[] = {
    {NULL, "Made by", "Supermodel-PS5, by JJBurtenshaw.", K_INFO, APPLY_NOW, SP_CREDIT, true, NO_FIELD,
     (const char *const[]){"JJBurtenshaw"}, 1, 0, NULL},
    {NULL, "Interface", "The interface, SwanStationPS5's, by AngelXex.", K_INFO, APPLY_NOW, SP_CREDIT, true, NO_FIELD,
     (const char *const[]){"AngelXex"}, 1, 0, NULL},
};

static const Row SUPERMODEL_PEOPLE[] = {
    {"People", "Who's playing", "Profiles: each person keeps their own play time and favourites on the shelf. Games and covers are shared.",
     K_ACTION, APPLY_NOW, SP_WHO, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const StationSwap STATION_SWAPS[] = {
    DROP(LIBRARY, "Memory cards"),
    /* the games are posters (coverflow.c's draw_poster): no cases, discs or boxes */
    DROP(LIBRARY, "Disc animation"),
    DROP(LIBRARY, "Disc in tray"),
    DROP(LIBRARY, "Jewel cases"),
    DROP(LIBRARY, "Case size"),
    DROP(LIBRARY, "Box backs"),
    DROP(LIBRARY, "Game logos"), /* (the shelf shows the title screens, which have the logo) */
    DROP(LIBRARY, "Spines"),
    DROP(LIBRARY, "Cover lighting"), /* (no cases to light) */
#if defined(STATION_JEWEL_ONLY) || defined(STATION_DVD_ONLY)
    DROP(LIBRARY, "Case size"),
#endif
    DROP(LIBRARY, "Ask when a disc is put in"),
    DROP(LIBRARY, "Install to external memory"),
    DROP(LIBRARY, "Restart after a game"),
    DROP(LIBRARY, "Load whole disc into memory"),
    DROP(LIBRARY, "Keep disc copies on the console"),
    DROP(SYSTEM, "Start BIOS"),
    DROP(SYSTEM, "Region"),
    DROP(SYSTEM, "Fast CD loading"),
    DROP(SYSTEM, "PS1 startup intro"),
    DROP(SYSTEM, "Known game fixes"),
    DROP(SYSTEM, "Quick resume"),
    DROP(SYSTEM, "Rewind"),
    DROP(SYSTEM, "Run-ahead"),
    DROP(SYSTEM, "Auto-save"),
    DROP(SYSTEM, "Ask when a disc is put in"),
    DROP(SYSTEM, "Install to external memory"),
    DROP(SYSTEM, "Restart after a game"),
    DROP(SYSTEM, "Load whole disc into memory"),
    DROP(SYSTEM, "Keep disc copies on the console"),
    DROP(SYSTEM, "Unlock /data with etaHEN"),
    SWAP(SYSTEM, "Who's playing", SUPERMODEL_PEOPLE),
    DROP(SOUND, "Sound delay"),
    DROP(LIBRARY, "Download missing covers"),
    SWAP(LIBRARY, "Look for every missing cover", SUPERMODEL_COVERS_ALL),
    SWAP(ABOUT, "Version", SUPERMODEL_VERSION),
    DROP(ABOUT, "BIOS"),
    DROP(ABOUT, "Setup at next start"),
    DROP(ABOUT, "Run setup again"),
    SWAP(ABOUT, "Created by", SUPERMODEL_CREDITS),
    DROP(ABOUT, "Check for updates"),
    DROP(ABOUT, "Check when " SwanStationPS5_TITLE " starts"),
};

static const StationAdd STATION_ADDS[] = {
    ADD(ABOUT, true, STATION_CREDITS_FIRST),
};
