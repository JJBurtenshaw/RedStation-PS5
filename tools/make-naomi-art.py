#!/usr/bin/env python3
# NaomiStation's title screens and gameplay pictures (src/core/naomi_art.inc): for each set of src/core/naomi_games.inc,
# the file libretro-thumbnails keeps of it in its "Sega - Naomi", "Sega - Naomi 2" and "Atomiswave" folders
# (Named_Titles, Named_Snaps), matched by the game's name and version. The app downloads just those, when the shelf or
# Details shows the game (src/covers.c, src/art.c).
#
#   python3 tools/make-naomi-art.py          (rerun now and then for new pictures)
#
# A set without a match is listed at the end, to look at by hand.
#
# SPDX-License-Identifier: GPL-3.0-or-later
import pathlib
import re
import subprocess
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
REPOS = ["Sega_-_Naomi", "Sega_-_Naomi_2", "Atomiswave"]  # (the order of the app's NAOMI_ART_REPOS)
SYSTEM_REPO = {"Naomi": 0, "Naomi 2": 1, "Atomiswave": 2}
KINDS = ["Named_Titles", "Named_Snaps"]
# names libretro-thumbnails spells otherwise than MAME: the set's game -> its file there
ALIASES = {"Shootout Pool Prize": "Shootout Pool.png",
           "Cyber Troopers Virtual-On: Oratorio Tangram M.S.B.S. ver 5.66 2000 Edition":
               "Virtual On Oratorio Tangram M.S.B.S. ver5.66 2000 Edition.png",
           "Kasei Channel Mars TV": "Mars TV (Japan).png"}


def listing(repo):
    """{kind: [file names]} of a libretro-thumbnails folder, through git (the newest commit's tree, no pictures)"""
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(["git", "clone", "--quiet", "--depth", "1", "--filter=blob:none", "--no-checkout",
                        f"https://github.com/libretro-thumbnails/{repo}.git", tmp], check=True)
        out = {}
        for kind in KINDS:
            names = subprocess.run(["git", "-C", tmp, "ls-tree", "--name-only", f"HEAD:{kind}"], capture_output=True,
                                   text=True).stdout.splitlines()
            out[kind] = sorted(n for n in names if n.endswith(".png"))
        return out


def games():
    row = re.compile(r'\{"([^"]*)", "([^"]*)", "((?:[^"\\]|\\.)*)", "((?:[^"\\]|\\.)*)"(?:, [^,]*){3}, "([^"]*)"')
    for m in row.finditer((ROOT / "src/core/naomi_games.inc").read_text(encoding="utf-8")):
        yield {"set": m.group(1), "parent": m.group(2), "title": m.group(3).replace('\\"', '"'),
               "version": m.group(4).replace('\\"', '"'), "system": m.group(5)}


def thumb(s):
    """the file name libretro-thumbnails gives a name: &*/:`<>?\\|" as _"""
    return re.sub(r'[&*/:`<>?\\|"]', "_", s)


def norm(s):
    return re.sub(r"[^a-z0-9]", "", s.lower())


def stem(file):
    """'Border Down (Rev A) (GDL-0023A).png' -> 'Border Down', and its brackets' words"""
    base = file[:-4]
    m = re.match(r"^(.*?)\s*((?:\([^()]*\)\s*)*)$", base)
    return m.group(1), {norm(w) for w in re.findall(r"[^(),\s]+", m.group(2))}


def best(files, title, version):
    for game, file in ALIASES.items():
        if title.startswith(game) and file in files:
            return file
    want = thumb(title)
    for name in ([f"{want} ({thumb(version)}).png"] if version else []) + [f"{want}.png"]:
        if name in files:
            return name
    # the same name with other words in brackets: the one sharing most of the version's words (the fewest others)
    words = {norm(w) for w in re.findall(r"[^(),\s]+", version)}
    picks = []
    for f in files:
        s, extra = stem(f)
        if norm(s) == norm(title) or norm(s) == norm(title.split(" / ")[0]):
            picks.append((-len(words & extra), len(extra), f))
    return min(picks)[2] if picks else ""


def main():
    lists = [listing(r) for r in REPOS]
    rows, missing, seen = [], [], set()
    for g in games():
        if g["set"] in seen:
            continue
        seen.add(g["set"])
        order = [SYSTEM_REPO.get(g["system"], 0)] + [i for i in range(len(REPOS)) if i != SYSTEM_REPO.get(g["system"], 0)]
        found = None
        for r in order:
            picks = [best(lists[r][k], g["title"], g["version"]) for k in KINDS]
            if any(picks):
                found = (r, picks)
                break
        if not found:
            missing.append(f'{g["set"]}: {g["title"]} ({g["version"]})')
            continue
        rows.append((g["set"], found[0], found[1][0], found[1][1]))

    def q(s):
        return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'

    out = ROOT / "src/core/naomi_art.inc"
    out.write_text("/* NaomiStation's pictures from libretro-thumbnails, made by tools/make-naomi-art.py: set, folder "
                   "(NAOMI_ART_REPOS), title\n * screen (Named_Titles), gameplay picture (Named_Snaps). */\n" +
                   "".join(f"    {{{q(s)}, {r}, {q(t)}, {q(p)}}},\n" for s, r, t, p in rows),
                   encoding="utf-8", newline="\n")
    print(f"{len(rows)} sets with pictures -> {out}")
    for m in missing:
        print("none:", m)


if __name__ == "__main__":
    main()
