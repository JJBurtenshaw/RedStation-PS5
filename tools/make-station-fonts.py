#!/usr/bin/env python3
"""The theme fonts of MegaStation, CycleStation, RedStation and StereoStation, and TurboStation's titles: fixed weights
(and widths) cut from Google Fonts' variable fonts, subset to the Latin characters the other theme fonts have (as
tools/make-turbostation-fonts.py does), written to systems/<system>/assets/fonts (copied over assets/fonts when that system builds) with their licences.

  MegaStation (md)
    Genesis      Exo 2 Medium and ExtraBold                SIL Open Font License 1.1
    Mega Drive   Titillium Web Regular and Bold            SIL Open Font License 1.1
    Sega CD      Rajdhani Medium and Bold                  SIL Open Font License 1.1
    32X          Saira SemiCondensed Medium and Bold       SIL Open Font License 1.1
  CycleStation (snes)
    Super Nintendo  Rubik Medium and Bold                  SIL Open Font License 1.1
    Super Famicom   Nunito Medium and ExtraBold            SIL Open Font License 1.1
    Mode 7          Lexend Regular and Bold                SIL Open Font License 1.1
    Satellaview     Barlow Medium and Bold                 SIL Open Font License 1.1
  RedStation (vb)
    Virtual Boy     Chakra Petch Medium and Bold           SIL Open Font License 1.1
    Booklet         Sora Regular and Bold                  SIL Open Font License 1.1
    Mirror Scan     Oxanium Medium and Bold                SIL Open Font License 1.1
    Tripod          Red Hat Display Medium and Bold        SIL Open Font License 1.1
  StereoStation (stereo)
    Stereo          Space Grotesk Medium and Bold          SIL Open Font License 1.1
    Anaglyph        Outfit Regular and SemiBold            SIL Open Font License 1.1
    SegaScope       Tomorrow Medium and SemiBold           SIL Open Font License 1.1
    Famicom 3D      Jura SemiBold and Bold                 SIL Open Font License 1.1
  TurboStation (pce)
    TurboGrafx's titles: Archivo ExtraBold, narrowed (Archivo Black, its first, ran too wide)

Each font is renamed (inside, and as a file) after the app and the theme: they are modified (cut and subset), and the
OFL keeps the original names for the originals. The sources come from github.com/google/fonts (downloaded to
~/.cache/station-fonts the first time), or a folder of them
(with each licence as OFL-<google folder>.txt): --from <folder>.

  python3 tools/make-station-fonts.py --system md        (snes, vb, stereo, pce)

SPDX-License-Identifier: GPL-3.0-or-later
"""
import sys
import urllib.request
from pathlib import Path

from fontTools.subset import Options, Subsetter
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

ROOT = Path(__file__).resolve().parent.parent
CACHE = Path.home() / ".cache" / "station-fonts"
GOOGLE = "https://raw.githubusercontent.com/google/fonts/main/ofl/"

# system: [(output file, family name inside, the source in google/fonts (folder, file), axes or None)]
FONTS = {
    "md": [
        ("GenesisSans-500.ttf", "MegaStation Genesis", ("exo2", "Exo2[wght].ttf"), {"wght": 500}),
        ("GenesisSans-800.ttf", "MegaStation Genesis", ("exo2", "Exo2[wght].ttf"), {"wght": 800}),
        ("MegaDriveSans-400.ttf", "MegaStation Mega Drive", ("titilliumweb", "TitilliumWeb-Regular.ttf"), None),
        ("MegaDriveSans-700.ttf", "MegaStation Mega Drive", ("titilliumweb", "TitilliumWeb-Bold.ttf"), None),
        ("SegaCdSans-500.ttf", "MegaStation Sega CD", ("rajdhani", "Rajdhani-Medium.ttf"), None),
        ("SegaCdSans-700.ttf", "MegaStation Sega CD", ("rajdhani", "Rajdhani-Bold.ttf"), None),
        ("ThirtyTwoXSans-500.ttf", "MegaStation 32X", ("saira", "Saira[wdth,wght].ttf"), {"wght": 500, "wdth": 87.5}),
        ("ThirtyTwoXSans-700.ttf", "MegaStation 32X", ("saira", "Saira[wdth,wght].ttf"), {"wght": 700, "wdth": 87.5}),
    ],
    "snes": [
        ("SnesSans-500.ttf", "CycleStation Super Nintendo", ("rubik", "Rubik[wght].ttf"), {"wght": 500}),
        ("SnesSans-700.ttf", "CycleStation Super Nintendo", ("rubik", "Rubik[wght].ttf"), {"wght": 700}),
        ("SfcSans-500.ttf", "CycleStation Super Famicom", ("nunito", "Nunito[wght].ttf"), {"wght": 500}),
        ("SfcSans-800.ttf", "CycleStation Super Famicom", ("nunito", "Nunito[wght].ttf"), {"wght": 800}),
        ("ModeSevenSans-400.ttf", "CycleStation Mode 7", ("lexend", "Lexend[wght].ttf"), {"wght": 400}),
        ("ModeSevenSans-700.ttf", "CycleStation Mode 7", ("lexend", "Lexend[wght].ttf"), {"wght": 700}),
        ("SatellaSans-500.ttf", "CycleStation Satellaview", ("barlow", "Barlow-Medium.ttf"), None),
        ("SatellaSans-700.ttf", "CycleStation Satellaview", ("barlow", "Barlow-Bold.ttf"), None),
    ],
    "vb": [
        ("VirtualBoySans-500.ttf", "RedStation Virtual Boy", ("chakrapetch", "ChakraPetch-Medium.ttf"), None),
        ("VirtualBoySans-700.ttf", "RedStation Virtual Boy", ("chakrapetch", "ChakraPetch-Bold.ttf"), None),
        ("BookletSans-400.ttf", "RedStation Booklet", ("sora", "Sora[wght].ttf"), {"wght": 400}),
        ("BookletSans-700.ttf", "RedStation Booklet", ("sora", "Sora[wght].ttf"), {"wght": 700}),
        ("MirrorScanSans-500.ttf", "RedStation Mirror Scan", ("oxanium", "Oxanium[wght].ttf"), {"wght": 500}),
        ("MirrorScanSans-700.ttf", "RedStation Mirror Scan", ("oxanium", "Oxanium[wght].ttf"), {"wght": 700}),
        ("TripodSans-500.ttf", "RedStation Tripod", ("redhatdisplay", "RedHatDisplay[wght].ttf"), {"wght": 500}),
        ("TripodSans-700.ttf", "RedStation Tripod", ("redhatdisplay", "RedHatDisplay[wght].ttf"), {"wght": 700}),
    ],
    "stereo": [
        ("StereoSans-500.ttf", "StereoStation Stereo", ("spacegrotesk", "SpaceGrotesk[wght].ttf"), {"wght": 500}),
        ("StereoSans-700.ttf", "StereoStation Stereo", ("spacegrotesk", "SpaceGrotesk[wght].ttf"), {"wght": 700}),
        ("AnaglyphSans-400.ttf", "StereoStation Anaglyph", ("outfit", "Outfit[wght].ttf"), {"wght": 400}),
        ("AnaglyphSans-600.ttf", "StereoStation Anaglyph", ("outfit", "Outfit[wght].ttf"), {"wght": 600}),
        ("SegaScopeSans-500.ttf", "StereoStation SegaScope", ("tomorrow", "Tomorrow-Medium.ttf"), None),
        ("SegaScopeSans-600.ttf", "StereoStation SegaScope", ("tomorrow", "Tomorrow-SemiBold.ttf"), None),
        ("Famicom3dSans-600.ttf", "StereoStation Famicom 3D", ("jura", "Jura[wght].ttf"), {"wght": 600}),
        ("Famicom3dSans-700.ttf", "StereoStation Famicom 3D", ("jura", "Jura[wght].ttf"), {"wght": 700}),
    ],
    "pce": [
        ("TurboTitle-800.ttf", "TurboStation Title", ("archivo", "Archivo[wdth,wght].ttf"), {"wght": 800, "wdth": 88}),
    ],
}
LICENCE_FILE = {"md": "LICENSE-megastation-fonts.txt", "snes": "LICENSE-cyclestation-fonts.txt",
                "vb": "LICENSE-redstation-fonts.txt",
                "stereo": "LICENSE-stereostation-fonts.txt",
                "pce": "LICENSE-turbostation-title-font.txt"}


def source(folder, file, local):
    """The source font, from --from's folder, the cache, or downloaded into the cache"""
    if local:
        return Path(local) / file
    path = CACHE / folder / file
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        url = GOOGLE + folder + "/" + file.replace("[", "%5B").replace("]", "%5D")
        print("downloading", url)
        urllib.request.urlretrieve(url, path)
    return path


def licence(folder, local):
    path = Path(local) / f"OFL-{folder}.txt" if local else CACHE / folder / "OFL.txt"
    if not path.exists() and not local:
        urllib.request.urlretrieve(GOOGLE + folder + "/OFL.txt", path)
    return path.read_text(encoding="utf-8")


def rename(font, family):
    style = "Bold" if font["OS/2"].usWeightClass >= 600 else "Regular"
    names = font["name"]
    for rec in list(names.names):
        if rec.nameID in (1, 3, 4, 6, 16, 17, 21, 22, 25):
            names.removeNames(nameID=rec.nameID)
    for nid, text in ((1, family), (2, style), (3, f"{family} {style}; Station"), (4, f"{family} {style}"),
                      (6, f"{family.replace(' ', '')}-{style}")):
        names.setName(text, nid, 3, 1, 0x409)
        names.setName(text, nid, 1, 0, 0)


def wanted_characters():
    chars = set()
    for name in ("DMSans-400.ttf", "Roboto-400.ttf", "Montserrat-500.ttf"):
        chars |= set(TTFont(ROOT / "assets" / "fonts" / name).getBestCmap())
    return chars


def main():
    system = sys.argv[sys.argv.index("--system") + 1] if "--system" in sys.argv[:-1] else "md"
    local = sys.argv[sys.argv.index("--from") + 1] if "--from" in sys.argv[:-1] else None
    out_dir = ROOT / "systems" / system / "assets" / "fonts"
    out_dir.mkdir(parents=True, exist_ok=True)
    chars = wanted_characters()
    notices, seen = [], set()
    for out, family, (folder, file), axes in FONTS[system]:
        font = TTFont(source(folder, file, local))
        if axes:
            font = instantiateVariableFont(font, axes)
        options = Options()
        options.layout_features = ["kern", "liga"]
        options.name_IDs = ["*"]
        options.notdef_outline = True
        sub = Subsetter(options)
        sub.populate(unicodes=sorted(c for c in chars if c in font.getBestCmap()))
        sub.subset(font)
        rename(font, family)
        font.save(out_dir / out)
        print("wrote", out_dir / out, (out_dir / out).stat().st_size, "bytes")
        if folder not in seen:
            seen.add(folder)
            notices.append(f"{out.split('-')[0]}-*.ttf: cut from {file} (github.com/google/fonts, ofl/{folder}), "
                           f"renamed \"{family}\"\n\n" + licence(folder, local))
    (out_dir / LICENCE_FILE[system]).write_text(("\n" + "=" * 78 + "\n\n").join(notices), encoding="utf-8")
    print("wrote", out_dir / LICENCE_FILE[system])


if __name__ == "__main__":
    main()
