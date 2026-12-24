#!/usr/bin/env python3
# ChihiroStation's game list (src/core/chihiro_games.inc): every Sega Chihiro set in MAME's driver
# (src/mame/sega/chihiro.cpp), with its title, version, maker and year, its disc (the CHD MAME keeps in a folder of the
# set's name) and the media it came on, and what xbased knows of it (native/arcade/profiles.c: the cabinet's controls,
# the media board, a card reader).
#
#   python3 tools/make-chihiro-games.py chihiro.cpp xbased/native/arcade/profiles.c > src/core/chihiro_games.inc
#
# SPDX-License-Identifier: GPL-3.0-or-later
import re
import sys

BIOSES = {"chihiro"}

# xbased's NC_ARC_* kinds: the cabinet's controls, as Details says them
CONTROLS = {
    "NC_ARC_DRIVE": "Steering wheel, pedals, shifter",
    "NC_ARC_GUN": "Light guns",
    "NC_ARC_BOARD": "Skateboard",
    "NC_ARC_TWIN": "Twin levers",
    "NC_ARC_GOLF": "Shot controller",
    "NC_ARC_NONE": "",
}

# not a game to play: a firmware or update disc, a region change or check disc (Settings > Library > Hide non-games)
NON_GAME = re.compile(r"firmware|update|change region|check disk|\btest\b", re.I)


def mame_games(text):
    """The GAME lines MAME builds (not those commented out), in the driver's order."""
    line = re.compile(r'^(?:/\*[^*]*\*/)?\s*GAME\s*\(\s*([0-9?]+)\s*,\s*(\w+)\s*,\s*(\w+)\s*,\s*(\w+)\s*,[^,]*,[^,]*,'
                      r'[^,]*,\s*\w+\s*,\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"', re.M)
    for m in line.finditer(text):
        yield {"year": int(m.group(1)) if m.group(1).isdigit() else 0, "name": m.group(2),
               "parent": "" if m.group(3) in ("0", "chihiro") else m.group(3), "maker": m.group(5),
               "desc": m.group(6)}


def discs(text):
    """Each set's disc: the CHD's name in its DISK_IMAGE_READONLY."""
    out = {}
    for m in re.finditer(r"ROM_START\(\s*(\w+)\s*\)(.*?)ROM_END", text, re.S):
        d = re.search(r'DISK_IMAGE_READONLY\(\s*"([^"]+)"', m.group(2))
        if d:
            out[m.group(1)] = d.group(1)
    return out


def xbased_games(text):
    """xbased's profiles: {number: (kind, media board, card)}."""
    out = {}
    for m in re.finditer(r'\{(\d+),\s*"(?:[^"\\]|\\.)*",\s*"\w+",\s*(\d),\s*(NC_ARC_\w+),\s*(true|false),\s*'
                         r'(true|false)\}', text):
        out[int(m.group(1))] = (m.group(3), int(m.group(2)), m.group(5) == "true")
    return out


def split_title(desc):
    """'OutRun 2 Special Tours (Japan, Rev A) (GDX-0011A)' -> ('OutRun 2 Special Tours', 'Japan, Rev A', 'GDX-0011A')"""
    m = re.match(r"^(.*?)\s*((?:\([^()]*\)\s*)+)$", desc)
    if not m or not m.group(1):
        return desc, "", ""
    parts = re.findall(r"\(([^()]*)\)", m.group(2))
    serial = parts.pop() if parts and re.fullmatch(r"(GDX|CDV|611)-\w+", parts[-1]) else ""
    return m.group(1), ", ".join(parts), serial


def c_quote(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: make-chihiro-games.py chihiro.cpp profiles.c > src/core/chihiro_games.inc")
    text = open(sys.argv[1], encoding="utf-8", errors="replace").read()
    xbased = xbased_games(open(sys.argv[2], encoding="utf-8", errors="replace").read())
    disc = discs(text)
    games = [g for g in mame_games(text) if g["name"] not in BIOSES]
    rows = {}
    for g in games:
        title, version, serial = split_title(g["desc"])
        media = "GD-ROM" if serial.startswith(("GDX", "611")) else "CD / DVD-ROM" if serial.startswith("CDV") else ""
        version = ", ".join(v for v in (version, serial) if v)
        number = int(re.match(r"GDX-(\d+)", serial).group(1)) if serial.startswith("GDX") else 0
        kind, board, card = xbased.get(number, ("", 0, False))
        rows[g["name"]] = [g["name"], g["parent"], title, version, g["maker"], g["year"], media,
                           1 if NON_GAME.search(g["desc"]) else 0, disc.get(g["name"], ""), number,
                           CONTROLS.get(kind, ""), board, 1 if card else 0, 1 if kind else 0]
    # a clone's title is its parent's, so the shelf shows one game; what it says differently goes in its version
    for row in rows.values():
        parent = rows.get(row[1])
        if parent and parent[2] != row[2]:
            own = row[2][len(parent[2]):].strip() if row[2].startswith(parent[2]) else row[2]
            row[3] = ", ".join(v for v in (own, row[3]) if v)
            row[2] = parent[2]
    print("/* ChihiroStation's game list, made by tools/make-chihiro-games.py from MAME's chihiro.cpp and xbased's\n"
          " * native/arcade/profiles.c: set, parent set, title, version, maker, year, media, not a game (1: a firmware,\n"
          " * update or region disc), the disc's CHD (in a folder of the set's name), its GDX number (0: not a GDX disc),\n"
          " * its cabinet's controls, its media board (1 or 3, 0 unknown), a card reader, xbased knows it. */")
    for r in sorted(rows.values()):
        print("    {%s, %s, %s, %s, %s, %d, %s, %d, %s, %d, %s, %d, %d, %d}," % (
            c_quote(r[0]), c_quote(r[1]), c_quote(r[2]), c_quote(r[3]), c_quote(r[4]), r[5], c_quote(r[6]), r[7],
            c_quote(r[8]), r[9], c_quote(r[10]), r[11], r[12], r[13]))


if __name__ == "__main__":
    main()
