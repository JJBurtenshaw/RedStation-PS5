/*
 * The arcade shelf's game list from embed_game_info: the host's inside another app (STATION_EMBEDDED), OdinStation's
 * (src/library.c, from odin_titles.h). NaomiStation has its own (src/core/naomi_games.c).
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "SwanStationPS5.h"
#if defined(STATION_ARCADE_SHELF) && (defined(STATION_EMBEDDED) || defined(STATION_ODIN))
#include "arcade.h"
#include "embed.h"

#include <string.h>

bool arcade_game_info(const char *path, ArcadeGame *out)
{
    EmbedGame info;
    memset(&info, 0, sizeof(info));
    if (!out || !embed_game_info(path, &info))
        return false;
    memset(out, 0, sizeof(*out));
    str_copy(out->title, sizeof(out->title), info.title);
    str_copy(out->set, sizeof(out->set), info.set);
    str_copy(out->version, sizeof(out->version), info.version);
    str_copy(out->maker, sizeof(out->maker), info.maker);
    out->year = info.year;
    out->rank = info.rank;
    str_copy(out->board, sizeof(out->board), info.board);
    str_copy(out->about, sizeof(out->about), info.about);
    str_copy(out->controls, sizeof(out->controls), info.controls);
    out->buttons = info.buttons;
    out->players = info.players;
    return true;
}
#endif
