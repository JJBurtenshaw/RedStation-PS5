#!/usr/bin/env python3
"""Station apps - writes the lists of how many players each game takes, for the shelf's "Players: X" pill
(src/ui/coverflow.c's players_of), from libretro-database's metadat/maxusers files:

  assets/<prefix>-players-index.txt   one game a line, "<its No-Intro / Redump name>.<players>"

The player count stands where a picture list has its ".png", so the app matches a game against these lists the way it
does against the picture lists (cheats_best_in_index), and reads the count after the name's last dot.

    python tools/make-players-index.py <system>    (snes, vb, pce, md, stereo; rerun now and then for new games)

A system without such lists (the Saturn, the Sega CD, the arcade boards) gets none, and its games show no pill.

SPDX-License-Identifier: GPL-3.0-or-later
"""
import pathlib
import re
import sys
import urllib.parse
import urllib.request

BASE = "https://raw.githubusercontent.com/libretro/libretro-database/master/metadat/maxusers/"

# by system, its lists: the prefix (the picture lists' own, src/art.c) and libretro-database's name for it
SYSTEMS = {
    "snes": [("snes", "Nintendo - Super Nintendo Entertainment System")],
    "vb": [("vb", "Nintendo - Virtual Boy")],
    "pce": [("pce", "NEC - PC Engine - TurboGrafx 16"), ("pcecd", "NEC - PC Engine CD - TurboGrafx-CD"),
            ("sgx", "NEC - PC Engine SuperGrafx")],
    "md": [("md", "Sega - Mega Drive - Genesis"), ("32x", "Sega - 32X")],
    "stereo": [("sms", "Sega - Master System - Mark III"), ("nes", "Nintendo - Nintendo Entertainment System"),
               ("fds", "Nintendo - Family Computer Disk System")],
}

GAME = re.compile(r'game \(\s*(?:name|comment) "((?:[^"\\]|\\.)*)"\s*users (\d+)', re.S)


def write(prefix, name):
    url = BASE + urllib.parse.quote(name) + ".dat"
    req = urllib.request.Request(url, headers={"User-Agent": "StationApps"})
    with urllib.request.urlopen(req, timeout=60) as r:
        text = r.read().decode("utf-8", "replace")
    games = {}
    for title, users in GAME.findall(text):
        title, users = title.replace('\\"', '"').strip(), int(users)
        if title and users > 0:
            games[title] = max(users, games.get(title, 0))
    if not games:
        raise RuntimeError(f"no games in {url}")
    out = pathlib.Path(__file__).resolve().parent.parent / "assets" / f"{prefix}-players-index.txt"
    out.write_text("".join(f"{title}.{games[title]}\n" for title in sorted(games)), encoding="utf-8")
    print(f"{out.name}: {len(games)} games")


def main():
    if len(sys.argv) != 2 or sys.argv[1] not in SYSTEMS:
        raise SystemExit("make-players-index.py <" + "|".join(SYSTEMS) + ">")
    failed = 0
    for prefix, name in SYSTEMS[sys.argv[1]]:
        try:
            write(prefix, name)
        except Exception as error:  # a network problem: that list only (its games show no pill)
            print(f"skipped {prefix}-players-index.txt: {error}")
            failed += 1
    if failed == len(SYSTEMS[sys.argv[1]]):
        raise SystemExit(f"no {sys.argv[1]} list could be written")


if __name__ == "__main__":
    main()
