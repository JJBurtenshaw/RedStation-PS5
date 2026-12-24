#!/usr/bin/env python3
"""Starts a new Station app from StubStation's: a profile, settings rows, a systems/ folder with its own placeholder
art, and the build's hooks, so `make SYSTEM=<system>` builds it at once, running the built-in test core. Then the
emulator goes in (docs/STATION.md, "Plugging in an emulator").

  python3 tools/new-station.py <system> <AppName> <TITLE_ID> [--accent '#e03a3a'] [--usb <folder>] [--no-art]

  python3 tools/new-station.py gb PocketStation PPSA98648 --accent '#8bc34a'

<system>     the short name, lower case: the profile src/profiles/<system>.h, `make SYSTEM=<system>`, systems/<system>/
<AppName>    the app's name: its title on the home screen, its data folder /data/<AppName>, its .ini and log
<TITLE_ID>   PPSA and five digits, not one already used (YmirStation PPSA98642, TurboStation PPSA98643, StubStation
             PPSA98644, MegaStation PPSA98645, CycleStation PPSA98646, RedStation PPSA98647)

It writes:
  src/profiles/<system>.h              from profiles/stub.h: names, title ID, folders, version 0.1.0, the test core
  src/ui/settings_<system>.inc         from settings_stub.inc
  systems/<system>/station.txt         its name, title ID, accent colour (for the art scripts)
  systems/<system>/sce_sys/param.json  the PS5's (title ID, content ID, name)
  systems/<system>/THIRD-PARTY.txt     from StubStation's (add the emulator's licence when it is in)
  systems/<system>/README.md           a README to fill in, from docs/README-template.md
  systems/<system>/art, assets, sce_sys pictures   placeholders (tools/make-station-art.py, the case textures)
and adds the system to src/SwanStationPS5.h and the Makefile at their NEW-STATION marks.

SPDX-License-Identifier: GPL-3.0-or-later
"""
import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
USED_IDS = {"PPSA98642", "PPSA98643", "PPSA98644", "PPSA98645", "PPSA98646", "PPSA98647", "PPSA98648", "PPSA98649", "PPSA98660", "PPSA98661", "PPSA98638", "PPSA98720"}


def fail(message):
    sys.exit(f"new-station: {message}")


def replace_once(text, old, new, what):
    if text.count(old) != 1:
        fail(f"couldn't find the place for {what} (\"{old.strip()[:60]}\")")
    return text.replace(old, new)


def main():
    ap = argparse.ArgumentParser(description="Start a new Station app from StubStation's.")
    ap.add_argument("system")
    ap.add_argument("name")
    ap.add_argument("title_id")
    ap.add_argument("--accent", default="#4fa3ff", help="the placeholder art's colour (#rrggbb)")
    ap.add_argument("--usb", help="the games folder on USB drives (default: the system's name)")
    ap.add_argument("--no-art", action="store_true", help="skip the placeholder pictures (about 30 s)")
    args = ap.parse_args()

    system, name, title_id = args.system, args.name, args.title_id.upper()
    if not re.fullmatch(r"[a-z][a-z0-9]{1,15}", system):
        fail("the system is lower-case letters and digits, 2 to 16 of them (md, scd, gb...)")
    if system in ("saturn", "pce", "md", "snes", "vb", "stub"):
        fail(f"{system} is already a system")
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9]{2,23}", name):
        fail("the app's name is letters and digits, 3 to 24 of them (MegaStation)")
    if not re.fullmatch(r"PPSA\d{5}", title_id):
        fail("the title ID is PPSA and five digits (PPSA98648)")
    if title_id in USED_IDS:
        fail(f"{title_id} is already used")
    if not re.fullmatch(r"#?[0-9a-fA-F]{6}", args.accent):
        fail("--accent is a colour as #rrggbb")
    usb = args.usb or system
    upper = system.upper()
    profile = ROOT / "src" / "profiles" / f"{system}.h"
    folder = ROOT / "systems" / system
    if profile.exists() or folder.exists():
        fail(f"{profile.relative_to(ROOT)} or {folder.relative_to(ROOT)} is already there")

    # the profile
    text = (ROOT / "src" / "profiles" / "stub.h").read_text()
    head_end = text.index("#ifndef STATION_PROFILE_H")
    text = (f"/*\n * {name} - the {system} profile (make SYSTEM={system}), started from StubStation's by tools/new-station.py:\n"
            f" * the test core runs until the emulator is in (docs/STATION.md).\n * SPDX-License-Identifier: GPL-3.0-or-later\n */\n"
            + text[head_end:])
    for old, new in [
        ("#define STATION_STUB 1 ", f"#define STATION_{upper} 1 "),
        ("#if defined(STATION_STUB)", f"#if defined(STATION_{upper})"),
        ('"StubStation"', f'"{name}"'),
        ('"PPSA98644"', f'"{title_id}"'),
        ('"/data/StubStation"', f'"/data/{name}"'),
        ('#define STATION_SYSTEM_NAME "Stub"', f'#define STATION_SYSTEM_NAME "{name.replace("Station", "") or name}"'),
        ('#define STATION_USB_FOLDER "stub"', f'#define STATION_USB_FOLDER "{usb}"'),
        ('/mnt/usb0/stub...', f'/mnt/usb0/{usb}...'),
        ('also in sce_sys/param.json', f'also in systems/{system}/sce_sys/param.json'),
        ('as cartridges (\';\' between several) */', 'as cartridges (\';\' between several): TODO, the system\'s */'),
        ('#define STATION_ART_PREFIX "stub"', f'#define STATION_ART_PREFIX "{system}"'),
        ('"settings_stub.inc"', f'"settings_{system}.inc"'),
        ('"Also: StubStation or stub folders in /mnt/usb0, /mnt/ext1"', f'"Also: {name} or {usb} folders in /mnt/usb0, /mnt/ext1"'),
    ]:
        if old not in text:
            fail(f"profiles/stub.h has changed: no {old}")
        text = text.replace(old, new)
    profile.write_text(text)

    # the settings rows
    rows = (ROOT / "src" / "ui" / "settings_stub.inc").read_text()
    rows = rows.replace("STUB_", f"{upper}_").replace(
        " * StubStation - Settings' rows for the test core", f" * {name} - Settings' rows (from StubStation's)")
    (ROOT / "src" / "ui" / f"settings_{system}.inc").write_text(rows)

    # systems/<system>/
    for sub in ("sce_sys", "assets", "art"):
        (folder / sub).mkdir(parents=True, exist_ok=True)
    (folder / "station.txt").write_text(
        f"# {name}'s own details, read by tools/make-station-art.py and tools/make-ymirstation-case-textures.py --system {system}\n"
        f"name={name}\ntitle_id={title_id}\nlabel={system.upper()[:5]}\ncredit1={name}-PS5 by JJBurtenshaw\n"
        f"credit2=the Station interface by AngelXex\nlogo=station-logo.png\naccent=#{args.accent.lstrip('#').lower()}\n")
    param = json.loads((ROOT / "sce_sys" / "param.json").read_text())  # StubStation's
    content_name = re.sub(r"[^A-Z0-9]", "", name.upper())[:16].ljust(16, "0")
    param.update(conceptId=title_id[4:], titleId=title_id, contentId=f"IV0000-{title_id}_00-{content_name}",
                 contentVersion="00.001.000")
    param["localizedParameters"]["en-US"]["titleName"] = name
    (folder / "sce_sys" / "param.json").write_text(json.dumps(param, indent=2) + "\n")
    third = (ROOT / "systems" / "stub" / "THIRD-PARTY.txt").read_text().replace("StubStation", name)
    (folder / "THIRD-PARTY.txt").write_text(third)
    readme = (ROOT / "docs" / "README-template.md").read_text()
    readme = readme.replace("StubStation", name).replace("PPSA98644", title_id).replace("SYSTEM=stub", f"SYSTEM={system}")
    readme = readme.replace("systems/stub/", f"systems/{system}/").replace("/stub", f"/{usb}")
    (folder / "README.md").write_text(readme)

    # the hooks
    header = ROOT / "src" / "SwanStationPS5.h"
    header.write_text(replace_once(
        header.read_text(), "/* NEW-STATION: tools/new-station.py adds a new system's profile here */\n",
        f"#elif defined(STATION_SYSTEM_{upper})\n#include \"profiles/{system}.h\"\n"
        "/* NEW-STATION: tools/new-station.py adds a new system's profile here */\n", "the profile's #include"))
    makefile = ROOT / "Makefile"
    makefile.write_text(replace_once(
        makefile.read_text(), "# NEW-STATION: a new system's block goes here (tools/new-station.py writes it)\n",
        f"else ifeq ($(SYSTEM),{system})\n# {name} (tools/new-station.py): the test core until its emulator is in (docs/STATION.md)\n"
        f"STATION_DEFINITIONS := STATION_SYSTEM_{upper}=1\nAPP_CORE ?= stub\n"
        f"APP_PARAM ?= systems/{system}/sce_sys/param.json\nAPP_SCE_SYS ?= systems/{system}/sce_sys\n"
        "# NEW-STATION: a new system's block goes here (tools/new-station.py writes it)\n", "the Makefile's block"))

    if not args.no_art:
        subprocess.run([sys.executable, str(ROOT / "tools" / "make-station-art.py"), system], check=True)
        subprocess.run([sys.executable, str(ROOT / "tools" / "make-ymirstation-case-textures.py"), "--system", system],
                       check=True)
    print(f"""
{name} ({system}, {title_id}) is ready to build with the test core:

    make SYSTEM={system}                      (dist/{title_id}/)

Next (docs/STATION.md): the game files it opens (STATION_ROM_EXTENSIONS in src/profiles/{system}.h), its art folders,
then its emulator: a libretro core built into an archive (tools/build-geargrafx.sh is the example), declared in
src/core/host.c, and STATION_TEST_CORE taken out of the profile.""")


if __name__ == "__main__":
    main()
