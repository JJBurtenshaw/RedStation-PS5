#!/usr/bin/env python3
# NaomiStation's game list (src/core/naomi_games.inc): every game Flycast knows (its core/hw/naomi/naomi_roms.cpp), with
# its system (Naomi, Naomi 2, Atomiswave), its media (cartridge or GD-ROM), and its name, maker and year as MAME's
# drivers give them (src/mame/sega/naomi.cpp and dc_atomiswave.cpp).
#
#   python3 tools/make-naomi-games.py third_party/flycast/core/hw/naomi/naomi_roms.cpp naomi.cpp dc_atomiswave.cpp
#
# SPDX-License-Identifier: GPL-3.0-or-later
import re
import sys

BIOSES = {"naomi", "naomigd", "naomi2", "awbios", "hod2bios", "f355dlx", "f355bios", "airlbios", "naomi2gd", "triforce"}


def c_string(token):
    token = token.strip()
    if token in ("nullptr", "NULL", "0"):
        return ""
    m = re.fullmatch(r'"((?:[^"\\]|\\.)*)"', token)
    return m.group(1) if m else None


def flycast_games(path):
    text = open(path, encoding="utf-8", errors="replace").read()
    text = text[text.index("const Game Games[]"):]
    # each game opens with: { "name", parent, "description", size, key, bios, CARTTYPE, ROT...
    entry = re.compile(r'\{\s*("[^"]*")\s*,\s*("[^"]*"|nullptr|NULL)\s*,\s*("(?:[^"\\]|\\.)*")\s*,\s*[^,]+,\s*[^,]+,'
                       r'\s*("[^"]*"|nullptr|NULL)\s*,\s*(\w+)\s*,\s*(ROT\d+)')
    games = []
    for m in entry.finditer(text):
        games.append({"name": c_string(m.group(1)), "parent": c_string(m.group(2)), "desc": c_string(m.group(3)),
                      "bios": c_string(m.group(4)) or "naomi", "cart": m.group(5)})
    return games


def mame_games(paths):
    line = re.compile(r'GAME\s*\(\s*([0-9?]+)\s*,\s*(\w+)\s*,\s*(\w+)\s*,\s*(\w+)\s*,[^,]*,[^,]*,[^,]*,\s*\w+\s*,'
                      r'\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"')
    games = {}
    for path in paths:
        for m in line.finditer(open(path, encoding="utf-8", errors="replace").read()):
            year = int(m.group(1)) if m.group(1).isdigit() else 0
            games[m.group(2)] = {"year": year, "parent": "" if m.group(3) == "0" else m.group(3), "machine": m.group(4),
                                 "maker": m.group(5), "desc": m.group(6)}
    return games


def split_title(desc):
    """'Capcom Vs. SNK (Rev A) (USA)' -> ('Capcom Vs. SNK', 'Rev A, USA')"""
    m = re.match(r"^(.*?)\s*((?:\([^()]*\)\s*)+)$", desc)
    if not m or not m.group(1):
        return desc, ""
    return m.group(1), ", ".join(re.findall(r"\(([^()]*)\)", m.group(2)))


# not a game to play: a firmware or update disc, a setup or test utility, the satellite or server unit of a linked
# cabinet (Settings > Library > Hide non-games)
NON_GAME = re.compile(r"DIMM FIRM|firmware|Update Disc|\bupdater?\b|\bsetup\b|\btest\b|\bchecker\b|diagnostic|"
                      r"\binstaller\b|\bsatellite\b|\bserver\b", re.I)


def c_quote(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__ or "usage: make-naomi-games.py naomi_roms.cpp <MAME drivers...>")
    flycast = flycast_games(sys.argv[1])
    mame = mame_games(sys.argv[2:])
    names = {g["name"] for g in flycast}
    out = []
    files = {}  # a set's own parent set (the ROMs it shares) and its BIOS set, as Flycast loads them
    for g in flycast:
        if g["name"] in BIOSES:
            continue
        info = mame.get(g["name"], {})
        title, version = split_title(info.get("desc") or g["desc"])
        parent = g["parent"] or (info.get("parent", "") if info.get("parent", "") not in BIOSES else "")
        if parent and parent not in names:
            parent = ""
        system = "Atomiswave" if g["cart"] == "AW" or g["bios"] == "awbios" else \
                 "Naomi 2" if g["bios"].startswith("naomi2") or info.get("machine", "").startswith("naomi2") else "Naomi"
        media = "GD-ROM" if g["cart"] == "GD" else "Cartridge"
        out.append((g["name"], parent, title, version, info.get("maker", ""), info.get("year", 0), system, media))
        files[g["name"]] = (g["parent"], g["bios"])
    # a clone's title is its parent's, so the shelf shows one game
    by_name = {o[0]: o for o in out}
    fixed = []
    for name, parent, title, version, maker, year, system, media in sorted(out):
        if parent in by_name and by_name[parent][2] != title:
            version = ", ".join(v for v in (title if title != by_name[parent][2] else "", version) if v)
            title = by_name[parent][2]
        fixed.append((name, parent, title, version, maker, year, system, media))
    # the versions of one game are one game on the shelf: every set with its title shares the key of the title's first
    # parent set (MAME keeps some versions as parents of their own: f355 and f355twin, vtennis and vtennisg)
    key_of = {}
    for name, parent, title, *_ in sorted(fixed, key=lambda r: (r[1] != "", r[0])):
        key_of.setdefault(title, parent or name)
    rows = []
    for name, parent, title, version, maker, year, system, media in fixed:
        key = key_of[title]
        if key != (parent or name):
            parent = key  # (another parent set of the same game: its key)
        non_game = 1 if NON_GAME.search(title) or NON_GAME.search(version) else 0
        rom_parent, bios = files[name]
        rows.append(f"    {{{c_quote(name)}, {c_quote(parent)}, {c_quote(title)}, {c_quote(version)}, {c_quote(maker)}, "
                    f"{year}, {c_quote(system)}, {c_quote(media)}, {non_game}, {c_quote(rom_parent)}, {c_quote(bios)}}},")
    sys.stdout.write("/* NaomiStation's game list, made by tools/make-naomi-games.py from Flycast's naomi_roms.cpp and\n"
                     " * MAME's naomi.cpp and dc_atomiswave.cpp: set, parent set, title, version, maker, year, system,\n"
                     " * media, not a game (1: a firmware, update or setup disc, a satellite or server unit), the parent set whose ROMs it\n"
                     " * shares (Flycast's), its BIOS set. */\n" + "\n".join(rows) + "\n")
    print(f"{len(rows)} games ({sum(1 for o in out if o[0] in mame)} with MAME's maker and year)", file=sys.stderr)


if __name__ == "__main__":
    main()
