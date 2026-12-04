#!/usr/bin/env python3
"""Every Station app's interface text, as each app is built, checked against the translations (src/i18n.c).

tools/i18n_missing.py reads the source as it is written; this one expands it the way the compiler does for each app
(its profile, SwanStationPS5_TITLE, a row's text joined from several pieces, the settings_<system>.inc of each, and
src/i18n.c's own app-only blocks), so a row whose translation the app doesn't get is found too. Names that read the
same in every language (people, fonts, chips, button combinations) are listed with the rest: look over the list.

  python3 tools/i18n_check_apps.py            every app
  python3 tools/i18n_check_apps.py vb snes    those only

SPDX-License-Identifier: GPL-3.0-or-later
"""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STRING = r'"((?:[^"\\]|\\.)*)"'
SYSTEMS = {"saturn": None, "pce": "STATION_SYSTEM_PCE", "md": "STATION_SYSTEM_MD", "snes": "STATION_SYSTEM_SNES",
           "vb": "STATION_SYSTEM_VB", "stereo": "STATION_SYSTEM_STEREO", "stub": "STATION_SYSTEM_STUB"}
SOURCES = ["src/ui/settings_screen.c", "src/ui/setup_screen.c", "src/main.c", "src/ui/coverflow.c"]


def includes():
    paths = ["src", "third_party/swanstation/dep/libretro-common/include", "third_party/stb", "third_party/rcheevos/include",
             "third_party/swanstation/dep/libchdr/include", "examples/update-check", ".deps/native/radv-release/include"]
    sdl = sorted(ROOT.glob(".deps/pacbrew/*/sysroot/user/homebrew/include"))
    paths += [str(p.relative_to(ROOT)) for p in sdl[-1:]]
    return ["-I" + p for p in paths]


def expand(source, define):
    args = ["clang-18", "-E", "-P", "-DSwanStationPS5_VULKAN=1", "-DSwanStationPS5_HAVE_CURL=1"]
    args += ["-D" + define + "=1"] if define else []
    r = subprocess.run(args + includes() + [source], cwd=ROOT, capture_output=True, text=True)
    if r.returncode:
        sys.exit(f"{source}: {r.stderr.strip().splitlines()[0]}")
    return re.sub(r'"\s*\n?\s*"', "", r.stdout)  # adjacent literals joined, as the compiler joins them


def main():
    chosen = [s for s in sys.argv[1:] if s in SYSTEMS] or list(SYSTEMS)
    missing = {}
    for system in chosen:
        define = SYSTEMS[system]
        keys = set(re.findall(r"\{\{" + STRING, expand("src/i18n.c", define)))
        for source in SOURCES:
            for text in re.findall(STRING, expand(source, define)):
                # interface sentences and names: a capital (or a button) first, a space in them, no format codes
                if len(text) < 4 or not re.match(r"^[A-Z{]", text) or " " not in text or "%" in text or "\\n" in text:
                    continue
                if text not in keys:
                    missing.setdefault(text, set()).add(system)
    for text, systems in sorted(missing.items()):
        print(f"[{', '.join(sorted(systems))}] {text}")
    print(f"-- {len(missing)} without a translation in at least one app")


if __name__ == "__main__":
    main()
