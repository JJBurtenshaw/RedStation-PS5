#!/usr/bin/env python3
"""Every Station app's icon on the PS5 home screen, made the same way so they sit together on the shelf: the app's logo
alone (no name: the home screen shows it), its widest side 468 of the 512 pixels, centred both ways, on a transparent
background (the home screen shows through around it). Used by tools/make-station-art.py, make-turbostation-art.py and make-ymirstation-art.py; run alone, it
makes one app's icon again from its logo:

  python3 tools/station_icon.py <system>      (stub, saturn, pce, md, snes...)

SPDX-License-Identifier: GPL-3.0-or-later
"""
import shutil
import sys
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SIZE = 512
LOGO_SIDE = 468  # the logo's widest side


def make_icon(logo):
    """The icon (512x512, RGBA, transparent around the logo) from a logo transparent around it"""
    logo = logo.convert("RGBA")
    a = np.asarray(logo)
    box = Image.fromarray(((a[..., 3] > 8) * 255).astype(np.uint8)).getbbox()
    if box:
        logo = logo.crop(box)
    scale = LOGO_SIDE / max(logo.size)
    size = (max(1, round(logo.width * scale)), max(1, round(logo.height * scale)))
    # shrunk with premultiplied alpha, so the transparent pixels' colour doesn't fringe the edges
    small = logo.convert("RGBa").resize(size, Image.LANCZOS).convert("RGBA")
    icon = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    icon.paste(small, ((SIZE - small.width) // 2, (SIZE - small.height) // 2))
    return icon


def logo_of(system):
    """The app's logo (systems/<system>/art/, as its station.txt names it)"""
    art = ROOT / "systems" / system / "art"
    meta = art.parent / "station.txt"
    name = {"saturn": "ymirstation-logo.png", "pce": "turbostation-logo.png"}.get(system, "station-logo.png")
    if meta.exists():
        for line in meta.read_text(encoding="utf-8").splitlines():
            if line.startswith("logo="):
                name = line[5:].strip()
    return art / name


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    system = sys.argv[1]
    sce = ROOT / "systems" / system / "sce_sys"
    make_icon(Image.open(logo_of(system))).save(sce / "icon0.png", optimize=True)
    print("wrote", sce / "icon0.png")
    if system == "stub":  # StubStation's are the top-level sce_sys's too: the repository's own app's
        shutil.copyfile(sce / "icon0.png", ROOT / "sce_sys" / "icon0.png")


if __name__ == "__main__":
    main()
