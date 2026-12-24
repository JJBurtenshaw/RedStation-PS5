<p align="center"><img src="systems/snes/art/cyclestation-logo.png" width="240" alt="CycleStation logo"></p>

# CycleStation-PS5

**Cycle-accurate Super Nintendo / Super Famicom emulation for jailbroken PS5**, by JJBurtenshaw.

CycleStation runs [bsnes](https://github.com/bsnes-emu/bsnes), Near's accuracy-first Super Nintendo emulator, inside
the interface of [SwanStationPS5](https://github.com/darkxex/SwanStationPS5) by AngelXex, reworked for the Super
Nintendo.

<p align="center">
  <img src="systems/snes/docs/screenshots/shelf.jpg" width="49%" alt="The shelf: Mega Man X3's box in front">
  <img src="systems/snes/docs/screenshots/open-box.jpg" width="49%" alt="Kirby's Dream Land 3's box open, its cartridge out in front, with its details">
  <img src="systems/snes/docs/screenshots/yoshis-island.jpg" width="49%" alt="Yoshi's Island running at 60 frames a second, the Super FX 2 chip emulated">
  <img src="systems/snes/docs/screenshots/game-menu.jpg" width="49%" alt="The game menu over A.S.P. Air Strike Patrol, with its save state slots">
</p>

## Accuracy first

bsnes can run in two ways: with shortcuts (a scanline renderer, a faster sound chip, coprocessors a step behind the CPU)
or emulating every part of the console clock cycle by clock cycle. CycleStation always runs the second way:

- **The cycle-based PPU** (the picture chip): mid-scanline effects come out as on hardware.
- **The cycle-accurate DSP** (the sound chip).
- **The coprocessors** (SA-1, Super FX, DSP, Cx4...) in step with the CPU, and run from their own firmware when you have
  it. No overclocking, no hotfixes, no run-ahead.
- **Each game at its own pace**: every frame is shown when the game's own clock says (60.10 frames a second for an
  American or Japanese game, 50.01 for a European one), not rounded to the TV's refresh. On a TV with VRR the TV follows
  the game, so no frame is dropped or shown twice.

It costs several times the processing of the fast way; the PS5 has room for it.

### Tested against hardware

CycleStation's bsnes is checked with [gilyon's snes-tests](https://github.com/gilyon/snes-tests), test cartridges
whose author verified them on real consoles, each run from power-on at every power-on randomness the app offers (None,
Low, High): all 9 runs pass.

| Test cartridge | What it tests | Result |
|---|---|---|
| cputest-full | 65C816 CPU: every instruction in every addressing mode, emulation-mode wrapping | pass (3 of 3) |
| cputest-basic | 65C816 CPU: every instruction in every addressing mode | pass (3 of 3) |
| spctest | SPC-700 (the sound CPU): every instruction | pass (3 of 3) |

`tools/test-snes-accuracy.py --roms <folder>` runs them again.

## Highlights

- **A shelf of cardboard boxes** in 3D, each game's cover printed on the front (a Super Famicom box lower, as its cover's
  shape makes it). When a game starts its cartridge comes up out of the box: a Super Nintendo one, or a Super Famicom one
  for a Japanese game. Covers, title screens and gameplay pictures download by themselves.
- **Every cartridge**: `.sfc` and `.smc` (with or without a copier header), enhancement chips included: SA-1, Super FX,
  DSP, Cx4, S-DD1, SPC7110, OBC-1, ST010/011/018.
- **Controllers**: the Super Nintendo pad, the Super Multitap for up to four players, the Super Scope and Konami's
  Justifier light guns (aimed by pointing the DualSense, with a crosshair), and the Super NES Mouse on the touchpad.
  Each goes to the games made for it by itself (Mario Paint gets the mouse).
- **Saves**: each game's battery save. Every 2 seconds the app compares the game's save memory with the copy it last
  wrote, in memory, and writes the file only when the game has changed it, on a thread of its own so the game never
  waits on the storage; the last change is written when you quit. The Saves screen lists them, exports and imports
  them, and deletes them.
- **Save states**, fast forward, screenshots, a speedrun timer, per-game settings, profiles and play time.
- **Games on NFS servers**, on USB drives and extended storage, as well as on the console.
- In English, French, Brazilian Portuguese, Spanish and Japanese.

## What's new

The interface's latest round of improvements, shared by every Station app:

- **Brazilian Portuguese** throughout: the Portuguese translation is Português (Brasil), every line reread (tela,
  console, arquivo, controle, salvar).
- **Battery saves written on a thread of their own**: a game that changes its save often no longer delays a frame each
  time it's written.
- **Video output** says plainly what's known about VRR, without the 60 Hz figures that made a 120 Hz TV look as if it
  weren't working.
- **Covers**: Skraper's box fronts in `media/images` (its Recalbox layout) are found, and *Look for every missing cover*
  looks beside your games first, so it works with downloads off too.
- A zipped folder of scraped pictures beside the games (`media.zip`, `images.zip`...) is no longer listed as a game.
- **After an update**, a notice gives the new version and says your settings were kept; *Reset to Factory Settings* is
  in Settings > System, asked first. The game menu's *Reset* asks first too, so a stray press doesn't lose your
  progress.
- **The shelf's tabs**: the chosen tab says how many games it holds, whichever tab it is.
- **Settings from your phone**: a page at a time, each ending with Continue and the last with Done; the keyboard stays
  open while you type, and a new NFS share starts with your last one's server and folder.
- **Drives' free space** shows on consoles where it read nothing before: it's read again through the system's own file
  calls, and never guessed.
- **Settings > Library**: Background and Sort by sit with Theme, in the Shelf group at the top.
- **One interface for every app**: this app's interface is the one every Station app shares, also used as the shelf of a
  Supermodel (Sega Model 3) port in progress, so every app gets the same fixes.

## Also in the app

- **Built for NFS shares**: games play straight from a NAS or PC on your network, each read whole as it starts, so
  nothing waits for the network while you play.
- **Your scraped art**: covers, box backs, spines, box tops, screenshots, title screens and cartridge scans already
  scraped with Skraper, Skyscraper, ES-DE or RetroArch, beside your games, are used before anything downloaded
  (Settings > Library > Use scraped art beside games) (see *Covers: scrape your games with Skraper*).
- **Zipped games and firmware packs**: a zipped game plays as it is, and a zip in the BIOS folder counts as the files
  in it.
- **Settings from your phone**: every setting is also on a page in your phone's or computer's browser, on the same
  network (turn it on in Settings > System > Settings from your phone, and scan its QR code); the first start's setup
  can be done from there too, a page at a time (each ends with Continue, the last with Done). A new NFS share
  starts with your last one's server and folder, as on the console.
- **Eight themes**: CycleStation's own four (Super Nintendo, from the American console's purple; Super Famicom; Mode 7
  and Satellaview) and Arcade, Bubblegum, Midnight and Terminal, each with its own colours, fonts and shelf.

More detail: [`docs/FEATURES.md`](docs/FEATURES.md).

## What you need

- **A jailbroken PS5** with [etaHEN](https://github.com/etaHEN/etaHEN) and kstuff loaded.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, loaded at every boot: it puts CycleStation on the
  home screen from `/data/homebrew/PPSA98646/`.
- **An FTP client**, such as etaHEN's FTP server on port 2121 with FileZilla.
- **Your own games**, dumped from cartridges you own: `.sfc` or `.smc`, zipped or not.
- **No BIOS**: the Super Nintendo has none. A few games' coprocessors play best with dumps of their firmware (below).

> **No firmware, games or other copyrighted data are included with CycleStation, and none will be provided.**

## BIOS files

The Super Nintendo has no BIOS: **nothing is required**. A few games carry a coprocessor with firmware of its own
(Pilotwings and Super Mario Kart's DSP1, Mega Man X2 and X3's Cx4, and so on). For the most accurate emulation, put
dumps of your own in `/data/CycleStation/bios/` under any names: CycleStation knows each part by its CRC-32
(libretro-database's System.dat), alone or a chip's program and data in one file, and Settings > System > Coprocessor
firmware shows what it found. Firmware already on the end of a game file is used first. A `.zip` there counts as the
files in it: a firmware pack can go in as it is, zipped.

| Chip (games) | Without it | Program (CRC-32) | Data (CRC-32) |
|---|---|---|---|
| DSP1 (Pilotwings, Lock On...) | high-level DSP | 6 KB `DB9A4C92` | 2 KB `C8347CBD` |
| DSP1B (Super Mario Kart, Pilotwings...) | high-level DSP | 6 KB `66A73998` | 2 KB `37A252C6` |
| DSP2 (Dungeon Master) | high-level DSP | 6 KB `0C1CF838` | 2 KB `B3893C70` |
| DSP3 (SD Gundam GX) | **won't run** | 6 KB `F29BE51C` | 2 KB `8B41A2BD` |
| DSP4 (Top Gear 3000) | high-level DSP | 6 KB `14B77AE3` | 2 KB `EFA8B9B2` |
| Cx4 (Mega Man X2, X3) | high-level Cx4 | - | 3 KB `B6E76A6A` |
| ST010 (F1 ROC II) | high-level ST010 | 48 KB `691CBB4F` | 4 KB `216081B2` |
| ST011 (Hayazashi Nidan Morita Shougi) | **won't run** | 48 KB `A741E9FB` | 4 KB `803256A7` |
| ST018 (Hayazashi Nidan Morita Shougi 2) | **won't run** | 128 KB `F73D5E10` | 32 KB `B5255459` |

Without its firmware, a DSP1, DSP2, DSP4, ST010 or Cx4 game uses bsnes's high-level emulation of the chip (a notice says
so when the game starts). The SA-1, Super FX (Star Fox, Yoshi's Island), S-DD1 and SPC7110 games need nothing: those
chips have no firmware to dump. Files named as bsnes names them (`dsp1b.program.rom`, `cx4.data.rom`, `st018.rom`...)
are used too, known or not.

## Getting started

1. **Download** `CycleStation-PS5-v<version>.zip` (for example `CycleStation-PS5-v1.1.0.zip`) from the
   [latest release](../../releases/latest) and extract it: it holds the `PPSA98646` folder.
2. **Install the app**: copy the `PPSA98646` folder to `/data/homebrew/` over FTP, then set its permissions to `777`
   (in FileZilla: right-click the folder → *File permissions* → `777`, recurse into subdirectories). Without this, the PS5
   says *"Can't start the game or app"* (CE-107750-0).
3. **Restart ShadowMountPlus** (or the console). CycleStation appears on the home screen.
4. **Start CycleStation once.** It creates its folders in `/data/CycleStation/` and opens a short setup: the language, then
   either the whole setup from your phone's or computer's browser (scan the QR code it shows, then *Finished setting
   up*) or the setup's pages one at a time on the console. Pressing Cross through every page keeps the usual choices.
5. **Add any coprocessor firmware** to `/data/CycleStation/bios/`, directly in the folder, under any name: it is
   recognised by its contents. (Optional: most games need none.)
6. **Add your games** to `/data/CycleStation/games/`, all together or in folders of your own: every `.sfc` and `.smc`
   (zipped or not) is a game:
   ```text
   /data/CycleStation/games/Super Metroid (Japan, USA).sfc
   /data/CycleStation/games/Super Mario Kart (USA).sfc
   /data/CycleStation/games/Seiken Densetsu 3 (Japan).zip
   ```
7. **Restart CycleStation.** Covers download, then the shelf opens with your games.
   Better still: scrape your games with Skraper for their real box art (*Covers: scrape your games with Skraper*, below).

### Folders

```text
/data/homebrew/PPSA98646/     the app
/data/CycleStation/
├── games/                    your games, all together or in folders of your own
├── bios/                     coprocessor firmware, if you have it (any names)
├── saves/                    battery saves: <game>.sav
├── saves-export/             saves exported from the Saves screen (.sav)
├── import/                   .sav saves to import
├── states/                   save states
├── covers/                   your own cover images, and the downloaded ones
├── logs/                     the session log (send it with bug reports)
└── CycleStation.ini          settings
```

Also read: on USB drives and extended storage (`/mnt/usb0` to `/mnt/usb7`, `/mnt/ext0`, `/mnt/ext1`) a `snes/` or
`CycleStation/` folder, and the NFS shares of Settings > System > NFS
shares.
Settings > System > Games folders adds folders of your own, by their full path: `/data/roms` on the console or
`/mnt/usb0/roms/snes` on one drive, for example (up to 8).

## Covers: scrape your games with Skraper

Your games look their best with real box art, so if you can, scrape them with [Skraper](https://www.skraper.net/) (art
from [ScreenScraper](https://www.screenscraper.fr/)) and keep its `media` folder beside your games: in the games'
folder, or the one above it. CycleStation uses it before anything it downloads, with downloads off too, from the
console, a drive or an NFS share (Settings > Library > Use scraped art beside games, on by default). Select these media
in Skraper (shown here for OutRun). Skraper's folder names don't always say what they hold, so the table below gives the
folder each one is saved in and where CycleStation uses it.

<p align="center">
  <img src="docs/screenshots/skraper-media.png" width="100%" alt="Skraper's media for OutRun: Box 2D, Box 2D (back), Box 2D (side), Support, Screenshot, Title screenshot and Wheel">
</p>

Set Skraper's image size to fit 1920×1080, keeping the ratio. Big box scans then come down to 1080 pixels high, the
most CycleStation uses, and smaller pictures stay as they are on ScreenScraper (they are never enlarged).

<p align="center">
  <img src="docs/screenshots/skraper-resize.png" width="63%" alt="Skraper's image size: Resize width to 1920, Resize height to 1080, Keep image ratio">
</p>

| In Skraper | Folder in `media` | What's in it | Where it shows |
|---|---|---|---|
| Box 2D | `box2dfront` (or `covers`), or `images` in Skraper's Recalbox layout (beside a `mix` folder, or named with a checksum) | box fronts | the front of each box on the shelf |
| Box 2D (back), Box 2D (side) | `boxes` (or `box2dback`, `box2dside`, `box2dtop`) | box backs, sides and tops | L3 turns a box round to its back; the side goes down its spine and the top on the box's top end (Settings > Library > Box backs, Spines) |
| Support | `support` | **cartridge scans** | the cartridge that comes up out of the box when a game starts |
| Screenshot | `screenshot` | gameplay screenshots | a game's details |
| Title screenshot | `screenshottitle` (or `sstitle`) | title screens | a game's details |
| Wheel | `wheels` (or `wheel`) | logos | beside the selected game's name (Settings > Library > Game logos) |

ES-DE's folders (`covers`, `backcovers`, `physicalmedia`, `screenshots`, `titlescreens`, `marquees`) and RetroArch's
(`Named_Boxarts`, `Named_Snaps`, `Named_Titles`) work too. Anything missing is downloaded from libretro-thumbnails when
Settings > Library > Download missing covers is on.

## Controls

| DualSense | Super Nintendo |
|---|---|
| Cross, Circle | B, A |
| Square, Triangle | Y, X |
| L1, R1 | L, R |
| Touchpad (a tap), Options | Select, Start |
| D-pad (or the left stick) | D-pad |

**Light guns:** for a Super Scope or Justifier game, point the DualSense at the screen to aim (motion sensor), R2 fires,
R3 re-centres the aim, and the menus are worked from the pad as usual. The Justifiers come as a pair: in Lethal
Enforcers player 2 aims the second (the pink one) with the second controller, its crosshair in the next colour along. With Adaptive triggers on, R2 resists and then
gives way like a gun's trigger. A game looks for its gun when it's switched on, so start it over rather than resume it
if it was last played without one. In Lethal Enforcers, shoot the middle of the target on the Adjust Aim screen first:
that shot sets your aim.

**During a game**, hold the touchpad and press: R2 fast forward, Square screenshot, Triangle start/pause the timer, Circle
reset it. The game menu (save states, settings) opens with the buttons chosen in Settings > Controls > Game menu:
touchpad + R3, L3 + R3 or Options + touchpad.

## Settings worth knowing

- **Settings > Display**: the aspect ratio (4:3 as on a TV, 8:7 square pixels, or NTSC or PAL pixels), overscan,
  hi-res blending. Video output shows the mode in use and whether VRR was detected.
- **Settings > Controls**: the light gun (the Super Scope or the Justifier, given to their games by Automatic) and its
  crosshair (its style, colour and size, or off), the Super NES Mouse, the Super Multitap (Players).
- **Settings > System**: the emulation thread (Automatic: heavy games, such as Super FX and SA-1 ones, on a CPU core of
  their own), the console's power-on state, high-level coprocessors, and Coprocessor firmware (what was found, or that
  it's missing).
- **Per game**: press the left and right triggers at the top of Settings to change a setting for one game only.
- **Settings > System > Reset to Factory Settings**: every setting back to how it was when CycleStation was installed,
  and every game's own settings removed (your games, saves and save states stay). It asks first. After an update
  your settings are kept; this is the way back if something goes wrong.

## Known limitations

- No RetroAchievements, cheats, rewind or run-ahead yet.
- Save states belong to the bsnes version that made them: states from another CycleStation version may not load.
  Battery saves always carry over.
- DSP3, ST011 and ST018 games don't run without their coprocessor's firmware (BIOS files, above).

## Building from source

On Linux or WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # the build downloads the PS5's Vulkan driver with gh
git clone <this repository> CycleStation && cd CycleStation
tools/station/build.sh snes                              # -> dist/PPSA98646/ and CycleStation-PS5-v<version>.zip
```

`tools/station/build.sh` clones bsnes beside the repository (`~/bsnes`) at the commit this release was tested on, and
fetches everything else the build needs. `tools/build-bsnes.sh` applies CycleStation's changes to bsnes
(`cores/bsnes/patches`) to a copy; `tools/test-bsnes.sh` tries the emulator on a PC first (`tools/test-bsnes.sh
game.sfc` for a game of your own) and says how fast it runs.

## Credits

- **CycleStation-PS5**: JJBurtenshaw.
- **[bsnes](https://github.com/bsnes-emu/bsnes)**, the Super Nintendo emulator: Near (byuu) and its contributors, with
  its libretro core.
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, the interface: AngelXex.
- Covers, title screens and gameplay pictures from [libretro-thumbnails](https://github.com/libretro-thumbnails);
  bezels from [The Bezel Project](https://github.com/thebezelproject).
- Everything else, with its licence: [`systems/snes/THIRD-PARTY.txt`](systems/snes/THIRD-PARTY.txt).

**Made with AI.** CycleStation's changes to SwanStationPS5 were written with Anthropic's Claude, directed and tested on
a PS5 by JJBurtenshaw. The logo and the home screen background were made with AI image generation.

## Legal

CycleStation is free software under the GNU General Public License v3 or later ([`LICENSE`](LICENSE)), as are bsnes and
SwanStationPS5. No firmware or game is included: use dumps of your own. It is not affiliated with Nintendo or Sony.
Super Nintendo, Super NES and Super Famicom are trademarks of Nintendo; PlayStation and PS5 are trademarks of Sony
Interactive Entertainment.
