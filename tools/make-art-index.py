#!/usr/bin/env python3
"""SwanStationPS5 - writes the lists of downloadable game art SwanStationPS5 matches a game
against (as it does for cheats), so it downloads just that one picture:
  assets/bezels-index.txt   The Bezel Project's PlayStation bezels
  assets/snaps-index.txt    libretro-thumbnails: gameplay pictures (Named_Snaps)
  assets/titles-index.txt   libretro-thumbnails: title screens (Named_Titles)
  assets/boxarts-index.txt  libretro-thumbnails: covers by name (Named_Boxarts), for discs
                            whose serial can't be read

    python tools/make-art-index.py        (rerun now and then for new art)

YmirStation: --saturn writes the Saturn's lists instead, as assets/saturn-*-index.txt (src/covers.c, src/art.c):
the same projects' Sega Saturn folders. A list whose folder can't be listed is skipped with a warning (its pictures
just aren't offered).

    python tools/make-art-index.py --saturn

TurboStation: --pce writes the PC Engine's, for each of its media (src/library.c's library_media): pce-*-index.txt
(HuCards), pcecd-*-index.txt (CDs) and sgx-*-index.txt (SuperGrafx cards).

    python tools/make-art-index.py --pce

MegaStation: --md writes md-*-index.txt (cartridges), mdcd-*-index.txt (Sega CD discs) and 32x-*-index.txt (32X
cartridges).

    python tools/make-art-index.py --md

StereoStation: --stereo writes sms-*-index.txt (Master System), nes-*-index.txt (NES and Famicom cartridges),
fds-*-index.txt (Famicom Disk System) and fbneo-*-index.txt (the arcade games, from its FBNeo folder: MAME's set names): covers, title screens and
gameplay pictures, no bezels.

    python tools/make-art-index.py --stereo

Another Station system (its profile's STATION_ART_PREFIX, STATION_THUMBNAILS, STATION_BEZELS and STATION_BEZEL_FOLDER):
--system writes <prefix>-*-index.txt from those folders (the bezels are left out without them).

    python tools/make-art-index.py --system md Sega_-_Mega_Drive_-_Genesis MegaDrive MegaDrive

SPDX-License-Identifier: GPL-3.0-or-later
"""
import json
import os
import pathlib
import urllib.parse
import urllib.request

SATURN_LISTS = [
    ("thebezelproject/bezelproject-Saturn", "retroarch/overlay/GameBezels/Saturn/", "saturn-bezels-index.txt"),
    ("libretro-thumbnails/Sega_-_Saturn", "Named_Snaps/", "saturn-snaps-index.txt"),
    ("libretro-thumbnails/Sega_-_Saturn", "Named_Titles/", "saturn-titles-index.txt"),
    ("libretro-thumbnails/Sega_-_Saturn", "Named_Boxarts/", "saturn-boxarts-index.txt"),
]

PCE_LISTS = []
for prefix, bezels, bezel_folder, thumbs in [
    ("pce", "PCEngine", "PCEngine", "NEC_-_PC_Engine_-_TurboGrafx_16"),
    ("pcecd", "PCE-CD", "PCE-CD", "NEC_-_PC_Engine_CD_-_TurboGrafx-CD"),
    ("sgx", "SuperGrafx", "SuperGrafx", "NEC_-_PC_Engine_SuperGrafx"),
]:
    PCE_LISTS += [
        (f"thebezelproject/bezelproject-{bezels}", f"retroarch/overlay/GameBezels/{bezel_folder}/", f"{prefix}-bezels-index.txt"),
        (f"libretro-thumbnails/{thumbs}", "Named_Snaps/", f"{prefix}-snaps-index.txt"),
        (f"libretro-thumbnails/{thumbs}", "Named_Titles/", f"{prefix}-titles-index.txt"),
        (f"libretro-thumbnails/{thumbs}", "Named_Boxarts/", f"{prefix}-boxarts-index.txt"),
    ]

# MegaStation: Mega Drive cartridges, Sega CD discs (the Sega CD 32X's are in the Mega-CD's folder too) and 32X
# cartridges (src/library.c's library_media)
MD_LISTS = []
for prefix, bezels, bezel_folder, thumbs in [
    ("md", "MegaDrive", "MegaDrive", "Sega_-_Mega_Drive_-_Genesis"),
    ("mdcd", "SegaCD", "SegaCD", "Sega_-_Mega-CD_-_Sega_CD"),
    ("32x", "Sega32X", "Sega32X", "Sega_-_32X"),
]:
    MD_LISTS += [
        (f"thebezelproject/bezelproject-{bezels}", f"retroarch/overlay/GameBezels/{bezel_folder}/", f"{prefix}-bezels-index.txt"),
        (f"libretro-thumbnails/{thumbs}", "Named_Snaps/", f"{prefix}-snaps-index.txt"),
        (f"libretro-thumbnails/{thumbs}", "Named_Titles/", f"{prefix}-titles-index.txt"),
        (f"libretro-thumbnails/{thumbs}", "Named_Boxarts/", f"{prefix}-boxarts-index.txt"),
    ]

# StereoStation: by library_media (src/library.c): no bezels (the eyes' pictures fill the view)
STEREO_LISTS = []
for prefix, thumbs in [
    ("sms", "Sega_-_Master_System_-_Mark_III"),
    ("nes", "Nintendo_-_Nintendo_Entertainment_System"),
    ("fds", "Nintendo_-_Family_Computer_Disk_System"),
    ("fbneo", "FBNeo_-_Arcade_Games"),
]:
    STEREO_LISTS += [(f"libretro-thumbnails/{thumbs}", f"Named_{kind}/", f"{prefix}-{kind.lower()}-index.txt")
                     for kind in ("Snaps", "Titles", "Boxarts")]

LISTS = [
    ("thebezelproject/bezelproject-PSX", "retroarch/overlay/GameBezels/PSX/", "bezels-index.txt"),
    ("libretro-thumbnails/Sony_-_PlayStation", "Named_Snaps/", "snaps-index.txt"),
    ("libretro-thumbnails/Sony_-_PlayStation", "Named_Titles/", "titles-index.txt"),
    ("libretro-thumbnails/Sony_-_PlayStation", "Named_Boxarts/", "boxarts-index.txt"),
]


def get(url):
    headers = {"User-Agent": "SwanStationPS5", "Accept": "application/vnd.github+json"}
    # GitHub answers 60 requests an hour without a token: building every app in one go asks for more than that
    token = os.environ.get("GITHUB_TOKEN") or os.environ.get("GH_TOKEN")
    if token:
        headers["Authorization"] = f"Bearer {token}"
    req = urllib.request.Request(url, headers=headers)
    with urllib.request.urlopen(req, timeout=60) as r:
        return json.load(r)


def listed_by_api(REPO, FOLDER):
    branch = get(f"https://api.github.com/repos/{REPO}")["default_branch"]
    # the folder alone (the whole repository's listing is too long to come back whole)
    folder = urllib.parse.quote(f"{branch}:{FOLDER.rstrip('/')}", safe="")
    tree = get(f"https://api.github.com/repos/{REPO}/git/trees/{folder}")
    if tree.get("truncated"):
        raise SystemExit("the folder listing was truncated")
    return branch, [e["path"] for e in tree["tree"] if e["type"] == "blob"]


def listed_by_git(REPO, FOLDER):
    """the same listing through git, when the API refuses (its 60 requests an hour, or a network that only lets git
    through): the newest commit's tree, without the pictures themselves"""
    import subprocess
    import tempfile
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(["git", "clone", "--quiet", "--depth", "1", "--filter=blob:none", "--no-checkout",
                        f"https://github.com/{REPO}.git", tmp], check=True)
        branch = subprocess.run(["git", "-C", tmp, "symbolic-ref", "--short", "HEAD"], check=True,
                                capture_output=True, text=True).stdout.strip()
        names = subprocess.run(["git", "-C", tmp, "ls-tree", "--name-only", f"HEAD:{FOLDER.rstrip('/')}"],
                               check=True, capture_output=True, text=True).stdout.splitlines()
    return branch, names


def write(REPO, FOLDER, file):
    try:
        branch, names = listed_by_api(REPO, FOLDER)
    except Exception as error:
        print(f"{REPO}: the API answered {error}; listing it through git instead")
        branch, names = listed_by_git(REPO, FOLDER)
    names = sorted(n for n in names if n.endswith(".png"))
    out = pathlib.Path(__file__).resolve().parent.parent / "assets" / file
    out.write_text(f"# {REPO} {branch}: {FOLDER} ({len(names)} files)\n" + "\n".join(names) + "\n",
                   encoding="utf-8", newline="\n")
    print(f"{len(names)} pictures -> {out}")


def station_lists(prefix, thumbs, bezels="", bezel_folder=""):
    """another Station system's lists, from its profile's folders"""
    lists = [(f"libretro-thumbnails/{thumbs}", f"Named_{kind}/", f"{prefix}-{kind.lower()}-index.txt")
             for kind in ("Snaps", "Titles", "Boxarts")]
    if bezels:
        lists.insert(0, (f"thebezelproject/bezelproject-{bezels}", f"retroarch/overlay/GameBezels/{bezel_folder or bezels}/",
                         f"{prefix}-bezels-index.txt"))
    return lists


def main():
    import sys
    system = ("saturn" if "--saturn" in sys.argv[1:] else "pce" if "--pce" in sys.argv[1:]
              else "md" if "--md" in sys.argv[1:] else "stereo" if "--stereo" in sys.argv[1:] else "")
    lists = {"saturn": SATURN_LISTS, "pce": PCE_LISTS, "md": MD_LISTS, "stereo": STEREO_LISTS}.get(system, LISTS)
    if "--system" in sys.argv[1:]:
        args = sys.argv[sys.argv.index("--system") + 1:]
        if len(args) < 2:
            raise SystemExit("--system <prefix> <libretro-thumbnails folder> [<bezel project> [<bezel folder>]]")
        system = args[0]
        lists = station_lists(*args[:4])
    saturn = bool(system)  # a Station system's lists: one that can't be written is skipped
    failed = 0
    for repo, folder, file in lists:
        if not saturn:
            write(repo, folder, file)
            continue
        try:
            write(repo, folder, file)
        except Exception as error:  # a missing folder or a network problem: that list only
            print(f"skipped {file}: {repo}/{folder}: {error}")
            failed += 1
    if saturn and failed == len(lists):
        raise SystemExit(f"no {system} list could be written")


if __name__ == "__main__":
    main()
