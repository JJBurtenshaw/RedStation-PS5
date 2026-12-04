#!/usr/bin/env python3
"""YmirStation's placeholder case art: repaints the parts of the 3D case's textures (assets/case_*.{jpg,png},
assets/case_disc.png, made by tools/make_case_textures.py) that carry another app's or another game's printing, with plain
original art, so the shelf shows no PlayStation-era labels and no third-party game:

 - the two spine cards at the case's right edge (case_back.jpg and case_front.png): black, with "YmirStation"
   down the spine, and a small ringed-planet mark (an original drawing) over a "YMIR" label on the other card;
 - the back cover (case_back.jpg): a dark slate sheet with the app's name and grey placeholder boxes;
 - the lid's back (case_lidback.png, and case_lidback_tall.png for the tall case), seen when a case opens: the
   app's logo (systems/saturn/art/ymirstation-logo.png), "YmirStation" and the credits;
 - a tall case's sides (case_spine.png): white with six light grey diagonal stripes, the logo at the top and
   "YmirStation" in black down the middle;
 - the CD (case_disc.png): a silver hub and rim instead of black (its printed ring stays clear for the game's cover).

The case's plastic, frame and tray are kept. The files keep their names, so any of them can be replaced by your own
picture of the same size. YmirStation's go to systems/saturn/assets, over the top-level assets (StubStation's,
the repository's own app, which --system stub writes). Run from the repository (running it again gives the same files):

  python3 tools/make-ymirstation-case-textures.py

TurboStation (--system pce) gets its own, in systems/pce/assets (copied over assets/ when SYSTEM=pce builds: Makefile,
APP_ASSETS_OVERLAY): the same pictures with its name, its credits and its logo (tools/make-turbostation-art.py), and
the HuCard that comes out of a HuCard game's case (case_hucard.png: a generic card; the game's cover is drawn on its
label) and the tray it lies in (case_inner_hucard.jpg). The disc has no printing and stays the Saturn's.

  python3 tools/make-ymirstation-case-textures.py --system pce

Another system (StubStation, or one tools/new-station.py made): --system <system> takes its name, credits and logo
from systems/<system>/station.txt and art/, and writes systems/<system>/assets (no HuCard, no tall case).
RedStation (--system vb) gets the dark Virtual Boy cartridge that rises out of its boxes (case_cart_vb.png).
CycleStation (--system snes) gets the Super Nintendo and Super Famicom cartridges that rise out of its boxes
(case_cart_snes.png, case_cart_sfc.png: generic grey cartridges, unbranded). StubStation (--system stub) gets all four
cartridges, for its snap case and cardboard box test games.
MegaStation (--system md) also gets the cartridges that come out of a cartridge game's snap case (case_cart_md.png and
case_cart_32x.png: generic black cartridges, unbranded; the game's cover is drawn on their label), and its tall cases'
sides (the Sega CD's) blue with darker blue stripes.

SPDX-License-Identifier: GPL-3.0-or-later
"""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
ASSETS = ROOT / "assets"
FONTS = Path("/usr/share/fonts/truetype/dejavu")
BOLD = FONTS / "DejaVuSans-Bold.ttf"
CONDENSED = FONTS / "DejaVuSansCondensed-Bold.ttf"
REGULAR = FONTS / "DejaVuSans.ttf"

NAME = "YmirStation"
CREDITS = ("YmirStation-PS5 by JJBurtenshaw", "Ymir by StrikerX3 - YmirPS5 by Wamphyre - interface by AngelXex")
LABEL = "YMIR"  # under the mark on the side card
SOURCE = ASSETS  # the textures repainted
SYSTEM = sys.argv[sys.argv.index("--system") + 1] if "--system" in sys.argv[:-1] else "saturn"
PCE = SYSTEM == "pce"
OWN = SYSTEM != "saturn"  # another app's: its logo for the marks, jewel cases only
LOGO = ROOT / "systems" / "saturn" / "art" / "ymirstation-logo.png"
if PCE:
    NAME = "TurboStation"
    CREDITS = ("TurboStation-PS5 by JJBurtenshaw", "Geargrafx by Ignacio Sanchez - interface by AngelXex")
    LABEL = "PCE"
    LOGO = ROOT / "systems" / "pce" / "art" / "turbostation-logo.png"
elif OWN:
    # a new system's (tools/new-station.py): its name and logo from systems/<system>/station.txt (StubStation's below)
    meta = dict(line.split("=", 1) for line in (ROOT / "systems" / SYSTEM / "station.txt").read_text().splitlines()
                if "=" in line and not line.startswith("#"))
    NAME = meta["name"]
    CREDITS = (meta["credit1"], meta["credit2"])
    LABEL = meta["label"]
    LOGO = ROOT / "systems" / SYSTEM / "art" / meta["logo"]
# written to the system's own folder (systems/<system>/assets, over the top-level assets when it builds); StubStation's
# are the top-level assets themselves (it is the repository's own app)
ASSETS = ROOT / "assets" if SYSTEM == "stub" else ROOT / "systems" / SYSTEM / "assets"
ASSETS.mkdir(parents=True, exist_ok=True)
# a system whose profile keeps every game in a jewel case gets no tall case's pictures (src/profiles/<system>.h)
PROFILE = ROOT / "src" / "profiles" / f"{SYSTEM}.h"
JEWEL_ONLY = PROFILE.exists() and any(line.startswith("#define STATION_JEWEL_ONLY") for line in PROFILE.read_text().splitlines())
ORANGE = (232, 96, 44)  # TurboStation's (its icon's)
CREAM = (250, 240, 228)
GOLD = (214, 176, 64)

# In the 1280x754 case atlases (tools/make_case_textures.py's 1698x1000 layout, scaled)
SPINE_CARD = (1099, 10, 1146, 745)  # the black card down the case's spine (inside its frame)
SIDE_CARD = (1165, 10, 1267, 745)  # the black card beside it
MARK_BOX = (1180, 24, 1253, 97)  # the square frame at the top of the side card
BACK_ART = (156, 13, 1078, 741)  # the back cover's printed sheet

INK = (14, 14, 16)
WHITE = (236, 236, 238)


def font(path, size):
    return ImageFont.truetype(str(path), size)


def vertical_text(img, box, text, path, max_size, colour=WHITE):
    """`text` down the middle of `box`, reading top to bottom (as an American spine), as large as fits."""
    x0, y0, x1, y1 = box
    size = max_size
    while size > 8:
        f = font(path, size)
        l, t, r, b = f.getbbox(text)
        if r - l <= (y1 - y0) and b - t <= (x1 - x0):
            break
        size -= 1
    l, t, r, b = f.getbbox(text)
    strip = Image.new("RGBA", (r - l + 4, b - t + 4), (0, 0, 0, 0))
    ImageDraw.Draw(strip).text((2 - l, 2 - t), text, font=f, fill=colour + (255,))
    strip = strip.rotate(-90, expand=True)
    px = x0 + ((x1 - x0) - strip.width) // 2
    py = y0 + ((y1 - y0) - strip.height) // 2
    img.alpha_composite(strip, (px, py))


def planet_mark(size, colour=WHITE):
    """An original mark: a planet with a tilted ring (supersampled)."""
    s = size * 4
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    c, r = s / 2, s * 0.24
    ring = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    rd = ImageDraw.Draw(ring)
    rd.ellipse((s * 0.08, c - s * 0.11, s * 0.92, c + s * 0.11), outline=colour + (255,), width=max(s // 28, 2))
    ring = ring.rotate(18, resample=Image.BICUBIC, center=(c, c))
    back = ring.crop((0, 0, s, int(c)))  # the far half of the ring, behind the planet
    img.alpha_composite(back, (0, 0))
    d.ellipse((c - r, c - r, c + r, c + r), fill=colour + (255,))
    front = ring.crop((0, int(c), s, s))  # the near half, over it
    gap = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    ImageDraw.Draw(gap).ellipse((s * 0.06, c - s * 0.13, s * 0.94, c + s * 0.13), outline=INK + (255,), width=max(s // 14, 4))
    gap = gap.rotate(18, resample=Image.BICUBIC, center=(c, c)).crop((0, int(c), s, s))
    planet_only = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    ImageDraw.Draw(planet_only).ellipse((c - r, c - r, c + r, c + r), fill=(255, 255, 255, 255))
    mask = planet_only.crop((0, int(c), s, s)).getchannel("A")
    gap.putalpha(Image.fromarray(np.minimum(np.asarray(gap.getchannel("A")), np.asarray(mask))))
    img.alpha_composite(gap, (0, int(c)))
    img.alpha_composite(front, (0, int(c)))
    return img.resize((size, size), Image.LANCZOS)


def app_mark(size, colour=WHITE):
    """The small mark on the cards and the back, in one ink (`colour`): YmirStation's planet, TurboStation's logo (its
    bright lines: the card's and the CD's silver edges, the swoosh)"""
    if not OWN:
        return planet_mark(size, colour)
    img = logo(size)
    arr = np.asarray(img).astype(np.float32)
    bright = np.clip((arr[..., :3].max(axis=2) - 70.0) / 110.0, 0.0, 1.0)
    ink = np.zeros(arr.shape, np.uint8)
    ink[..., :3] = colour[:3]
    ink[..., 3] = (bright * arr[..., 3]).astype(np.uint8)
    out = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    out.alpha_composite(Image.fromarray(ink, "RGBA"), (0, (size - img.height) // 2))
    return out


def hucard():
    """A HuCard game's card (case_hucard.png): a generic card, as tall as wide 1.575 times, seen from its label side, as
    the real ones are: white plastic with a slightly raised rim, the label's frame (its top 9% to 62%, 9% in from each
    side, where the game's cover is drawn: src/ui/case3d.c, draw_hucard), a few grip ridges below it, and the gold
    contacts at the bottom edge, unprinted. Its rounded corners are transparent."""
    k = 4
    w, h = 512 * k, 806 * k
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    r = round(w * 0.06)
    d.rounded_rectangle((0, 0, w - 1, h - 1), r, fill=(206, 206, 202, 255))  # the edge, in shade
    d.rounded_rectangle((w * 0.02, h * 0.013, w * 0.98, h * 0.987), r * 0.85, fill=(244, 244, 240, 255))
    d.rounded_rectangle((w * 0.07, h * 0.07, w * 0.93, h * 0.65), round(w * 0.03), fill=(222, 222, 218, 255))
    d.rectangle((w * 0.09, h * 0.09, w * 0.91, h * 0.62), fill=(250, 250, 248, 255))
    for i in range(6):  # grip ridges, moulded in
        y = h * (0.69 + i * 0.022)
        d.rounded_rectangle((w * 0.3, y, w * 0.7, y + h * 0.008), h * 0.004, fill=(214, 214, 210, 255))
        d.line((w * 0.3 + r * 0.2, y + h * 0.008, w * 0.7 - r * 0.2, y + h * 0.008), fill=(255, 255, 255, 255), width=k)
    d.rectangle((w * 0.06, h * 0.835, w * 0.94, h * 0.984), fill=(198, 198, 194, 255))  # the contacts' recess
    n = 19
    for i in range(n):  # the contacts
        x = w * (0.09 + i * 0.82 / n)
        d.rectangle((x, h * 0.86, x + w * 0.82 / n * 0.62, h * 0.984), fill=GOLD + (255,))
    small = img.resize((512, 806), Image.LANCZOS)
    small.save(ASSETS / "case_hucard.png", optimize=True)


def cart_outline(kind, aspect):
    """A cartridge's outline, as src/ui/case3d.c's cart_outline has it (the 3D cartridge's sides follow it, its picture
    is cut to it): (u, v) points, 0..1 across and down the picture, clockwise from the top left. 0 a Mega Drive cartridge
    (a low arch on top), 1 a 32X one (a higher arch), 2 a North American Super Nintendo one (stepped shoulders), 3 a
    Super Famicom one (round top corners). `aspect`: its height over its width."""
    if kind in (0, 1):
        arch = 0.035 if kind == 0 else 0.075
        pts = [(i / 12, arch * (2 * i / 12 - 1) ** 2) for i in range(13)]
        return pts + [(1.0, 0.975), (0.975, 1.0), (0.025, 1.0), (0.0, 0.975)]
    if kind == 2:
        return [(0.02, 0.0), (0.98, 0.0), (1.0, 0.03), (1.0, 0.56), (0.965, 0.62), (0.965, 1.0), (0.035, 1.0),
                (0.035, 0.62), (0.0, 0.56), (0.0, 0.03)]
    r = 0.17
    rv = r / aspect
    pts = [(r + r * math.cos(math.pi * (1 + 0.5 * i / 6)), rv + rv * math.sin(math.pi * (1 + 0.5 * i / 6))) for i in range(7)]
    pts += [(1 - r + r * math.cos(math.pi * (1.5 + 0.5 * i / 6)), rv + rv * math.sin(math.pi * (1.5 + 0.5 * i / 6)))
            for i in range(7)]
    return pts + [(1.0, 1.0), (0.0, 1.0)]


def cut_to_outline(img, kind, aspect):
    """The picture's alpha: inside the cartridge's outline only, and a darker rim just inside it (the edge's bevel)."""
    w, h = img.size
    pts = [(u * (w - 1), v * (h - 1)) for u, v in cart_outline(kind, aspect)]
    mask = Image.new("L", (w, h), 0)
    ImageDraw.Draw(mask).polygon(pts, fill=255)
    rim = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    ImageDraw.Draw(rim).line(pts + [pts[0]], fill=(0, 0, 0, 110), width=max(2, w // 90), joint="curve")
    img.alpha_composite(rim)
    img.putalpha(ImageChops.multiply(img.getchannel("A"), mask))
    return img


def cartridge(name, ratio, label_top, label_bottom, shoulder):
    """MegaStation's cartridge (src/ui/case3d.c, draw_cartridge): a generic black cartridge seen from its front, as tall as
    wide `ratio` times, with no maker's marks: a ridged grip across its top, the label's recess (7.5% in from each side,
    from `label_top` to `label_bottom` of its height: the game's cover is drawn there) and a bevelled edge. `shoulder`:
    the 32X's, a raised band across the grip. Its rounded corners are transparent."""
    k = 4
    w, h = 512 * k, round(512 * ratio) * k
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    r = round(w * 0.045)
    d.rounded_rectangle((0, 0, w - 1, h - 1), r, fill=(10, 10, 12, 255))  # the edge
    d.rounded_rectangle((w * 0.015, h * 0.012, w * 0.985, h * 0.988), r * 0.8, fill=(30, 31, 35, 255))
    # a soft light from above on the face
    shade = Image.linear_gradient("L").resize((w, h)).point(lambda v: 255 - v // 6)
    face = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    ImageDraw.Draw(face).rounded_rectangle((w * 0.015, h * 0.012, w * 0.985, h * 0.988), r * 0.8, fill=(46, 47, 52, 255))
    face.putalpha(Image.composite(shade, Image.new("L", (w, h), 0), face.getchannel("A")).point(lambda v: v // 3))
    img.alpha_composite(face)
    d = ImageDraw.Draw(img)
    grip_bottom = label_top - 0.03
    if shoulder:  # the raised band across the top
        d.rounded_rectangle((w * 0.05, h * 0.03, w * 0.95, h * (grip_bottom - 0.02)), r * 0.6, fill=(38, 39, 44, 255))
    n = 7 if shoulder else 5
    for i in range(n):  # the grip's ridges, moulded in, each lit along its top
        y = h * (0.045 + i * (grip_bottom - 0.07) / n)
        d.rounded_rectangle((w * 0.16, y, w * 0.84, y + h * 0.011), h * 0.005, fill=(20, 20, 23, 255))
        d.line((w * 0.17, y, w * 0.83, y), fill=(64, 65, 72, 255), width=k)
    # the label's recess: a step down round where the label sits
    x0, x1, y0, y1 = w * 0.075, w * 0.925, h * label_top, h * label_bottom
    d.rounded_rectangle((x0 - w * 0.012, y0 - h * 0.01, x1 + w * 0.012, y1 + h * 0.008), round(w * 0.02),
                        fill=(16, 16, 19, 255))
    d.line((x0 - w * 0.012, y1 + h * 0.008, x1 + w * 0.012, y1 + h * 0.008), fill=(70, 71, 78, 255), width=2 * k)
    d.rectangle((x0, y0, x1, y1), fill=(26, 27, 31, 255))
    # the grips down each side of the label, as the real cartridges have: short ridges, moulded in
    for side in (0, 1):
        gx0, gx1 = (w * 0.018, w * 0.055) if side == 0 else (w * 0.945, w * 0.982)
        for i in range(9):
            y = h * (label_top + 0.02 + i * 0.03)
            d.line((gx0, y, gx1, y), fill=(14, 14, 16, 255), width=2 * k)
            d.line((gx0, y + 2 * k, gx1, y + 2 * k), fill=(58, 59, 66, 255), width=k)
    img = cut_to_outline(img, 1 if shoulder else 0, ratio)
    small = img.resize((512, round(512 * ratio)), Image.LANCZOS)
    small.save(ASSETS / name, optimize=True)


def snes_cartridge(name, ratio, label, japanese):
    """CycleStation's cartridges (src/ui/case3d.c, BOX_CARTS): a generic grey Super Nintendo cartridge seen from its
    front, `ratio` times as high as wide, unbranded: ridges across its top, the label's recess (`label`: left, right,
    top, bottom, 0..1: the game's cover is drawn there). `japanese`: the Super Famicom's, lighter, its top corners
    rounded; the North American one's darker, square-shouldered with a grooved band. Transparent outside."""
    k = 4
    w, h = 512 * k, round(512 * ratio) * k
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    body = (172, 172, 178, 255) if japanese else (138, 138, 144, 255)
    edge = (118, 118, 124, 255) if japanese else (96, 96, 102, 255)
    groove = (146, 146, 152, 255) if japanese else (110, 110, 116, 255)
    light = (206, 206, 212, 255) if japanese else (170, 170, 176, 255)
    top_r = round(w * 0.16) if japanese else round(w * 0.03)
    d.rounded_rectangle((0, 0, w - 1, h - 1), top_r, fill=edge)
    d.rectangle((0, h * 0.5, w - 1, h - 1), fill=edge)  # square bottom corners
    d.rounded_rectangle((w * 0.012, h * 0.015, w * 0.988, h * 0.985), top_r * 0.9, fill=body)
    d.rectangle((w * 0.012, h * 0.5, w * 0.988, h * 0.985), fill=body)
    x0, x1, y0, y1 = (w * label[0], w * label[1], h * label[2], h * label[3])
    # the ridges across the top, above the label
    n = 6
    for i in range(n):
        y = h * (0.06 + i * (label[2] - 0.11) / n)
        d.rounded_rectangle((w * 0.14, y, w * 0.86, y + h * 0.018), h * 0.008, fill=groove)
        d.line((w * 0.15, y + h * 0.018, w * 0.85, y + h * 0.018), fill=light, width=k)
    if not japanese:  # the North American cartridge's band down each side of the label
        d.rectangle((w * 0.03, y0, w * 0.06, y1), fill=groove)
        d.rectangle((w * 0.94, y0, w * 0.97, y1), fill=groove)
    # the label's recess
    d.rounded_rectangle((x0 - w * 0.012, y0 - h * 0.012, x1 + w * 0.012, y1 + h * 0.010), round(w * 0.015), fill=edge)
    d.line((x0 - w * 0.012, y1 + h * 0.010, x1 + w * 0.012, y1 + h * 0.010), fill=light, width=2 * k)
    d.rectangle((x0, y0, x1, y1), fill=(60, 60, 66, 255))
    if not japanese:  # the shoulders stepping in to the part that goes into the console: a groove along the step
        d.line((0, h * 0.56, w * 0.035, h * 0.62), fill=edge, width=3 * k)
        d.line((w, h * 0.56, w * 0.965, h * 0.62), fill=edge, width=3 * k)
    img = cut_to_outline(img, 3 if japanese else 2, ratio)
    small = img.resize((512, round(512 * ratio)), Image.LANCZOS)
    small.save(ASSETS / name, optimize=True)


def vb_cartridge(name, ratio, label):
    """RedStation's cartridge (src/ui/case3d.c, BOX_CARTS): a generic dark Virtual Boy cartridge seen from its front,
    `ratio` times as high as wide (about 90 x 68 mm), unbranded: its top corners rounded, ridges across its top, the
    label's recess (`label`: left, right, top, bottom, 0..1: the game's cover is drawn there) taking most of its front.
    Transparent outside."""
    k = 4
    w, h = 512 * k, round(512 * ratio) * k
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    body, edge, groove, light = (44, 44, 49, 255), (22, 22, 25, 255), (32, 32, 36, 255), (78, 78, 86, 255)
    top_r = round(w * 0.12)
    d.rounded_rectangle((0, 0, w - 1, h - 1), top_r, fill=edge)
    d.rectangle((0, h * 0.5, w - 1, h - 1), fill=edge)  # square bottom corners
    d.rounded_rectangle((w * 0.012, h * 0.015, w * 0.988, h * 0.985), top_r * 0.9, fill=body)
    d.rectangle((w * 0.012, h * 0.5, w * 0.988, h * 0.985), fill=body)
    x0, x1, y0, y1 = (w * label[0], w * label[1], h * label[2], h * label[3])
    n = 5  # the grip's ridges across the top, above the label
    for i in range(n):
        y = h * (0.06 + i * (label[2] - 0.10) / n)
        d.rounded_rectangle((w * 0.18, y, w * 0.82, y + h * 0.02), h * 0.009, fill=groove)
        d.line((w * 0.19, y + h * 0.02, w * 0.81, y + h * 0.02), fill=light, width=k)
    d.rounded_rectangle((x0 - w * 0.012, y0 - h * 0.012, x1 + w * 0.012, y1 + h * 0.010), round(w * 0.015), fill=edge)
    d.line((x0 - w * 0.012, y1 + h * 0.010, x1 + w * 0.012, y1 + h * 0.010), fill=light, width=2 * k)
    d.rectangle((x0, y0, x1, y1), fill=(30, 30, 34, 255))
    img = cut_to_outline(img, 3, ratio)
    small = img.resize((512, round(512 * ratio)), Image.LANCZOS)
    small.save(ASSETS / name, optimize=True)


def square_cartridge(name, ratio, label, body, edge, groove, light, ridges, ridges_left=False):
    """StereoStation's cartridges (src/ui/case3d.c, CARTS and BOX_CARTS: outline 4, square, its corners cut a little):
    seen from the front, `ratio` times as high as wide, unbranded: the label's recess (`label`: left, right, top, bottom,
    0..1: the game's cover is drawn there), and ridges, across its top (`ridges`), or down its left (`ridges_left`, as an
    NES cartridge's grip is). Transparent outside."""
    k = 4
    w, h = 512 * k, round(512 * ratio) * k
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    r = round(w * 0.02)
    d.rounded_rectangle((0, 0, w - 1, h - 1), r, fill=edge)
    d.rounded_rectangle((w * 0.012, h * 0.012, w * 0.988, h * 0.988), r, fill=body)
    x0, x1, y0, y1 = (w * label[0], w * label[1], h * label[2], h * label[3])
    if ridges_left:  # the grip down the left, beside the label
        for i in range(22):
            y = h * (0.04 + i * 0.042)
            d.rectangle((w * 0.06, y, w * 0.32, y + h * 0.014), fill=groove)
            d.line((w * 0.06, y + h * 0.014, w * 0.32, y + h * 0.014), fill=light, width=k)
    else:
        for i in range(ridges):  # across the bottom, below the label
            y = h * (y1 / h + 0.06 + i * (0.9 - y1 / h - 0.06) / max(ridges, 1))
            d.rounded_rectangle((w * 0.1, y, w * 0.9, y + h * 0.02), h * 0.008, fill=groove)
            d.line((w * 0.11, y + h * 0.02, w * 0.89, y + h * 0.02), fill=light, width=k)
    d.rounded_rectangle((x0 - w * 0.012, y0 - h * 0.012, x1 + w * 0.012, y1 + h * 0.012), round(w * 0.012), fill=edge)
    d.line((x0 - w * 0.012, y1 + h * 0.012, x1 + w * 0.012, y1 + h * 0.012), fill=light, width=2 * k)
    d.rectangle((x0, y0, x1, y1), fill=(40, 40, 46, 255))
    small = img.resize((512, round(512 * ratio)), Image.LANCZOS)
    small.save(ASSETS / name, optimize=True)


def fds_disk(name):
    """StereoStation's Famicom Disk System disk (src/ui/case3d.c, fds_disk): a generic yellow disk, 76 x 90 mm,
    unbranded: its shutter's slot and the hub's window, the label's place (its lower part: the cover goes there) and a
    raised band along its bottom edge."""
    k = 4
    w, h = 456 * k, 540 * k
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    body, edge, shade = (236, 182, 40, 255), (196, 144, 22, 255), (214, 160, 30, 255)
    d.rounded_rectangle((0, 0, w - 1, h - 1), round(w * 0.03), fill=edge)
    d.rounded_rectangle((w * 0.012, h * 0.01, w * 0.988, h * 0.99), round(w * 0.03), fill=body)
    # the head's slot, down the middle, and the hub's round window
    d.rounded_rectangle((w * 0.44, h * 0.06, w * 0.56, h * 0.40), round(w * 0.02), fill=(60, 50, 30, 255))
    d.ellipse((w * 0.36, h * 0.40, w * 0.64, h * 0.56), fill=shade)
    d.ellipse((w * 0.43, h * 0.445, w * 0.57, h * 0.515), fill=(245, 245, 240, 255))
    # the corner marks and the write-protect notches
    for x in (0.08, 0.86):
        d.rectangle((w * x, h * 0.04, w * (x + 0.06), h * 0.10), fill=shade)
    # the label's place
    d.rectangle((w * 0.08, h * 0.58, w * 0.92, h * 0.86), fill=(250, 250, 248, 255))
    # the raised band along the bottom
    d.rectangle((w * 0.04, h * 0.89, w * 0.96, h * 0.975), fill=shade)
    d.line((w * 0.04, h * 0.89, w * 0.96, h * 0.89), fill=(250, 210, 90, 255), width=2 * k)
    small = img.resize((456, 540), Image.LANCZOS)
    small.save(ASSETS / name, optimize=True)


def hucard_tray():
    """A HuCard game's tray (case_inner_hucard.jpg, case_inner.jpg's place when the case holds a HuCard): the CD's round
    bed, its hub and its Compact Disc marks become plain black plastic with a recess the card's shape (where the card
    lies: the hub's centre, HUCARD_W x HUCARD_H in src/ui/case3d.c, the hub flattened there), finger notches either
    side of it and a tab holding it top and bottom. The tray's texture is not mapped evenly: the model's points and
    their places in it (case.obj, ntsc_case_inner) give the place of any point of the tray."""
    img = Image.open(SOURCE / "case_inner.jpg").convert("RGB")
    # the model's x and y on the tray, and their columns and rows in the 1280 x 754 texture
    xs, cols = [-26.6, -21.0, -10.5, 0.0, 2.1, 10.5, 21.0, 31.2], [219, 295, 440, 641, 642, 790, 926, 1077]
    ys, rows = [-27.4, -18.5, -9.3, 0.0, 9.3, 18.5, 27.2], [743, 625, 510, 377, 244, 130, 15]
    sx, sy = img.width / 1280, img.height / 754
    col = lambda x: float(np.interp(x, xs, cols)) * sx
    row = lambda y: float(np.interp(y, ys, rows)) * sy
    rng = np.random.default_rng(7)
    # the plain plastic: the tray's colour and grain
    x0, x1, y0, y1 = round(col(-26.6)), round(col(31.2)), round(row(27.2)), round(row(-27.4))
    grain = rng.normal(0.0, 5.0, (y1 - y0, x1 - x0, 1))
    plastic = np.clip(np.array([67.0, 62.0, 71.0]) + grain, 0, 255).astype(np.uint8)
    img.paste(Image.fromarray(plastic), (x0, y0))
    d = ImageDraw.Draw(img)
    # the card's recess, a little larger than the card (24 x 37.8 about the hub's centre, x 2.1)
    cx, hw, hh = 2.1, 12.7, 19.6
    l, r, t, b = col(cx - hw), col(cx + hw), row(hh), row(-hh)
    for x in (cx - hw, cx + hw):  # finger notches: half circles cut into the tray beside the card's middle
        nx, nr = col(x), (col(cx + 3.6) - col(cx))
        d.ellipse((nx - nr, row(0) - nr * 1.25, nx + nr, row(0) + nr * 1.25), fill=(30, 28, 33))
    d.rectangle((l, t, r, b), fill=(38, 36, 42))
    # its walls: lit along the bottom and right, in shadow along the top and left
    d.line((l, t, r, t), fill=(18, 17, 20), width=5)
    d.line((l, t, l, b), fill=(22, 21, 25), width=4)
    d.line((l, b, r, b), fill=(98, 94, 104), width=3)
    d.line((r, t, r, b), fill=(92, 88, 98), width=3)
    # the tabs holding the card, top and bottom
    for y, k in ((hh, 1), (-hh, -1)):
        tw = col(cx + 3.5) - col(cx)
        ty = row(y)
        d.rounded_rectangle((col(cx) - tw, ty - 9 * sy, col(cx) + tw, ty + 9 * sy), 6, fill=(84, 80, 90))
        d.line((col(cx) - tw + 4, ty + k * 7 * sy, col(cx) + tw - 4, ty + k * 7 * sy), fill=(110, 106, 116), width=2)
    # a soft floor grain inside the recess too
    inner = np.asarray(img.crop((round(l) + 5, round(t) + 5, round(r) - 3, round(b) - 3))).astype(float)
    inner += rng.normal(0.0, 3.0, inner.shape[:2] + (1,))
    img.paste(Image.fromarray(np.clip(inner, 0, 255).astype(np.uint8)), (round(l) + 5, round(t) + 5))
    img.save(ASSETS / "case_inner_hucard.jpg", quality=92)


def cards(img):
    """The spine's two cards: black, the app's name down the spine, the mark and a YMIR label beside it."""
    d = ImageDraw.Draw(img)
    d.rectangle(SPINE_CARD, fill=INK + (255,))
    d.rectangle(SIDE_CARD, fill=INK + (255,))
    x0, y0, x1, y1 = SPINE_CARD
    vertical_text(img, (x0 + 6, y0 + 70, x1 - 6, y1 - 70), NAME, CONDENSED, 40)
    mx0, my0, mx1, my1 = MARK_BOX
    d.rectangle(MARK_BOX, outline=(150, 150, 156, 255), width=2)
    mark = app_mark(mx1 - mx0 - 14)
    img.alpha_composite(mark, (mx0 + 7, my0 + 7))
    label = (mx0, my1 + 8, mx1, my1 + 26)
    d.rectangle(label, fill=WHITE + (255,))
    f = font(BOLD, 13)
    l, t, r, b = f.getbbox(LABEL)
    d.text(((label[0] + label[2] - (r - l)) / 2 - l, (label[1] + label[3] - (b - t)) / 2 - t), LABEL, font=f, fill=INK)


def back_sheet(img):
    """The back cover: dark slate, the name, a line, grey boxes where screenshots would be, and lines of 'text'."""
    x0, y0, x1, y1 = BACK_ART
    w, h = x1 - x0, y1 - y0
    grad = np.linspace(0, 1, h)[:, None]
    top, bottom = (np.array([40, 30, 34]), np.array([20, 16, 22])) if PCE else (np.array([34, 38, 52]), np.array([16, 18, 26]))
    sheet = (top * (1 - grad[..., None]) + bottom * grad[..., None]).repeat(w, axis=1).astype(np.uint8)
    sheet = Image.fromarray(sheet, "RGB").convert("RGBA")
    d = ImageDraw.Draw(sheet)
    f = font(BOLD, 64)
    l, t, r, b = f.getbbox(NAME)
    d.text(((w - (r - l)) / 2 - l, 44 - t), NAME, font=f, fill=WHITE)
    d.line((60, 140, w - 60, 140), fill=ORANGE if PCE else (90, 96, 120), width=2)
    for i in range(3):  # placeholder screenshots
        by = 180 + i * 150
        d.rectangle((60, by, 300, by + 120), fill=(58, 62, 78), outline=(96, 102, 126), width=2)
        for j in range(4):  # placeholder lines
            ly = by + 14 + j * 26
            d.rounded_rectangle((330, ly, w - 60 - (j == 3) * 220, ly + 10), 5, fill=(70, 76, 96))
    mark = app_mark(90, (120, 126, 150))
    sheet.alpha_composite(mark, (60, h - 130))
    small = font(REGULAR, 16)
    for i, line in enumerate(CREDITS):
        d.text((170, h - 110 + i * 26), line, font=small, fill=(140, 146, 168))
    img.alpha_composite(sheet, (x0, y0))


def logo(size):
    """The app's logo (systems/saturn/art/ymirstation-logo.png; TurboStation's systems/pce/art/turbostation-logo.png, made by
    tools/make-turbostation-art.py), `size` pixels wide, its transparency kept."""
    img = Image.open(LOGO).convert("RGBA")
    img = img.crop(img.getchannel("A").getbbox())
    h = round(img.height * size / img.width)
    # shrunk with premultiplied alpha, so its edge doesn't darken
    arr = np.asarray(img).astype(np.float32)
    arr[..., :3] *= arr[..., 3:] / 255.0
    pre = Image.fromarray(arr.astype(np.uint8), "RGBA").resize((size, h), Image.LANCZOS)
    out = np.asarray(pre).astype(np.float32)
    a = out[..., 3:]
    out[..., :3] = np.where(a > 0, out[..., :3] * 255.0 / np.maximum(a, 1), 0)
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8), "RGBA")


def lid_back_sheet(width, height, name):
    """The lid's paper seen from behind when a case opens: the logo, the name under it, the credits small below."""
    img = Image.new("RGBA", (width, height), (24, 22, 30, 255) if PCE else (22, 26, 38, 255))
    d = ImageDraw.Draw(img)
    size = round(min(width * 0.46, height * 0.42))
    mark = logo(size)
    f = font(BOLD, 96)
    l, t, r, b = f.getbbox(NAME)
    small = font(REGULAR, 26)
    block = mark.height + 40 + (b - t)  # the logo and the name, centred together a little above the middle
    y = (height - block) // 2 - height // 20
    img.alpha_composite(mark, ((width - mark.width) // 2, y))
    d.text(((width - (r - l)) / 2 - l, y + mark.height + 40 - t), NAME, font=f, fill=CREAM if PCE else WHITE)
    for i, line in enumerate(CREDITS):
        l, t, r, b = small.getbbox(line)
        d.text(((width - (r - l)) / 2 - l, height - 164 + i * 40 - t), line, font=small, fill=(150, 156, 178))
    img.convert("RGB").save(ASSETS / name, optimize=True)


def lid_back():
    lid_back_sheet(1024, 984, "case_lidback.png")  # a jewel case's window
    if not OWN or not JEWEL_ONLY:  # the apps with tall cases
        lid_back_sheet(1024, 1720, "case_lidback_tall.png")  # a tall case's (1.68 times as high as wide)


def stripes(width, height, count=6, paper=(255, 255, 255), ink=(229, 230, 232), share=0.5):
    """Paper with `count` diagonal stripes of `ink` rising to the right (about 35 degrees), `share` of each period wide
    (the Saturn's: six light grey ones on white, as wide as the gaps between them): the pattern of the striped spine the
    case was given, drawn here at any size (supersampled)."""
    k = 4
    yy, xx = np.mgrid[0 : height * k, 0 : width * k].astype(np.float32) / k
    period = height / count
    t = (yy + 0.705 * xx) % period
    grey = (t < period * share).astype(np.float32)
    level = grey.reshape(height, k, width, k).mean(axis=(1, 3))[..., None]
    rgb = np.array(paper) * (1 - level) + np.array(ink) * level
    return Image.fromarray(rgb.astype(np.uint8), "RGB").convert("RGBA")


def spine():
    """A tall case's two sides (case_spine.png): striped white paper, the logo at the top, the name down the middle. The side is about 9 times as
    high as deep; the picture is the side seen from outside, the case's back at its left on the left side."""
    width, height = 160, 1472
    if SYSTEM == "md":
        # MegaStation: the Sega CD's long cases, whose inserts had a blue band with six darker blue stripes, the Genesis
        # games' red one in the Sega CD's colour (from 1993); the name in white
        img = stripes(width, height, count=6, paper=(22, 96, 196), ink=(10, 58, 138), share=0.5)
        ink = WHITE
    else:
        img = stripes(width, height)
        ink = (0, 0, 0)
    mark = logo(width - 28)
    img.alpha_composite(mark, ((width - mark.width) // 2, 22))
    # the name down the middle, reading top to bottom (as an American spine)
    vertical_text(img, (24, 0, width - 24, height), NAME, ROOT / "assets" / "fonts" / "Montserrat-700.ttf", 96,
                  colour=ink)
    img.convert("RGB").save(ASSETS / "case_spine.png", optimize=True)


def dvd_spine():
    """A DVD case's spine (case_dvd_spine.png): its sleeve's strip down the case's left, black, the logo at the top and the
    name down the middle in white (read top to bottom). The spine is about 13 times as high as deep; the picture is the
    spine seen from outside, the case's back at its left."""
    width, height = 120, 1600
    img = Image.new("RGBA", (width, height), (12, 12, 14, 255))
    d = ImageDraw.Draw(img)
    d.rectangle((0, 0, width - 1, height - 1), outline=(46, 46, 52, 255), width=3)
    mark = logo(width - 26)
    img.alpha_composite(mark, ((width - mark.width) // 2, 26))
    vertical_text(img, (18, 0, width - 18, height), NAME, ROOT / "assets" / "fonts" / "Montserrat-700.ttf", 80)
    img.convert("RGB").save(ASSETS / "case_dvd_spine.png", optimize=True)


def disc():
    """The CD: its hub and its rim silver (the transparent printed ring, where the game's cover shows, is kept)."""
    img = np.asarray(Image.open(SOURCE / "case_disc.png").convert("RGBA")).astype(np.float32)
    size = img.shape[0]
    cx, cy = 513.5 * size / 1024, 512.6 * size / 1024
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32)
    r = np.hypot(xx - cx, yy - cy) * 1024 / size
    angle = np.arctan2(yy - cy, xx - cx)
    # brushed silver: a soft sweep around the disc, and fine rings
    sweep = 0.5 + 0.5 * np.cos(2 * angle - 0.6)
    grain = 0.5 + 0.5 * np.sin(r * 1.7)
    silver = 150 + 60 * sweep + 10 * grain
    level = silver.copy()
    level[(r >= 112) & (r < 135)] = silver[(r >= 112) & (r < 135)] * 0.92  # the stacking ring
    hub = (r >= 62) & (r < 112)
    level[hub] = 120 + 40 * sweep[hub]  # the clear plastic of the hub (shows grey)
    level[(r >= 54) & (r < 62)] = 90  # the hole's edge
    level[r < 54] = 26  # the hole
    edge = (r >= 444) & (r < 452)
    level[edge] = 215  # the disc's bright edge
    level[r >= 452] = 26  # outside the disc (not drawn)
    paint = img[..., 3] > 250  # opaque: hub, rim; the printed ring (transparent) and its soft edge stay
    out = img.copy()
    tint = np.stack([level, level, level * 1.03], axis=-1)
    out[..., :3][paint] = np.clip(tint[paint], 0, 255)
    Image.fromarray(out.astype(np.uint8), "RGBA").save(SOURCE / "case_disc.png", optimize=True)


def main():
    ASSETS.mkdir(parents=True, exist_ok=True)
    back = Image.open(SOURCE / "case_back.jpg").convert("RGBA")
    cards(back)
    back_sheet(back)
    back.convert("RGB").save(ASSETS / "case_back.jpg", quality=90, optimize=True)
    front = Image.open(SOURCE / "case_front.png").convert("RGBA")
    cards(front)
    front.save(ASSETS / "case_front.png", optimize=True)
    lid_back()
    names = ["case_back.jpg", "case_front.png", "case_lidback.png"]
    if PCE:
        hucard()
        hucard_tray()
        names += ["case_hucard.png", "case_inner_hucard.jpg"]
    elif OWN:
        dvd_spine()  # the DVD case's (case3d_style 1)
        names.append("case_dvd_spine.png")
        if SYSTEM in ("md", "stub"):  # the cartridges (Mega Drive and 32X) in the snap cases (StubStation: its tests): sizes and labels as in case3d.c
            cartridge("case_cart_md.png", 59.5 / 49.0, 0.215, 0.935, False)
            cartridge("case_cart_32x.png", 67.0 / 49.0, 0.285, 0.945, True)
            names += ["case_cart_md.png", "case_cart_32x.png"]
        if SYSTEM in ("snes", "stub"):  # the cartridges out of the boxes: sizes and labels as in case3d.c (BOX_CARTS)
            snes_cartridge("case_cart_snes.png", 41.6 / 53.3, (0.090, 0.910, 0.360, 0.930), False)
            snes_cartridge("case_cart_sfc.png", 39.1 / 57.8, (0.100, 0.900, 0.300, 0.920), True)
            names += ["case_cart_snes.png", "case_cart_sfc.png"]
        if SYSTEM == "stereo":  # StereoStation's: sizes and labels as in case3d.c (CARTS, BOX_CARTS, fds_disk)
            black, black_edge, black_groove, black_light = (34, 34, 38, 255), (14, 14, 16, 255), (24, 24, 28, 255), (70, 70, 78, 255)
            square_cartridge("case_cart_sms.png", 37.3 / 55.1, (0.035, 0.965, 0.035, 0.300), black, black_edge,
                             black_groove, black_light, 6)
            square_cartridge("case_cart_nes.png", 59.1 / 53.3, (0.400, 0.940, 0.040, 0.720), (142, 142, 146, 255),
                             (104, 104, 108, 255), (120, 120, 124, 255), (176, 176, 180, 255), 0, ridges_left=True)
            square_cartridge("case_cart_fc.png", 30.2 / 48.0, (0.070, 0.930, 0.080, 0.800), (47, 47, 51, 255),
                             (22, 22, 25, 255), (36, 36, 40, 255), (84, 84, 92, 255), 2)
            fds_disk("case_fds_disk.png")
            names += ["case_cart_sms.png", "case_cart_nes.png", "case_cart_fc.png", "case_fds_disk.png"]
        if SYSTEM in ("vb",):  # RedStation's cartridge out of its boxes: size and label as in case3d.c (BOX_CARTS)
            vb_cartridge("case_cart_vb.png", 30.2 / 40.0, (0.080, 0.920, 0.300, 0.930))
            names += ["case_cart_vb.png"]
        if not JEWEL_ONLY:  # tall cases too: their lid's back and sides, with this app's name
            spine()
            names += ["case_lidback_tall.png", "case_spine.png"]
    if not OWN:
        spine()  # the tall case's sides
        disc()
        names += ["case_lidback_tall.png", "case_spine.png"]
        print("wrote", SOURCE / "case_disc.png")  # the CD every app shares, in the top-level assets
    for name in names:
        print("wrote", ASSETS / name)


if __name__ == "__main__":
    main()
