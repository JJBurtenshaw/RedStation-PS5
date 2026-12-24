<!-- NaomiStation's README: the README.md of the NaomiStation repository (release-station.sh copies it there; its paths
     are from the repository's root). tools/new-station.py starts a new system's README from it. -->
<p align="center">
  <img src="systems/naomi/assets/logo.png" width="60%" alt="NaomiStation for PlayStation 5" />
</p>

# NaomiStation-PS5

**Sega Naomi, Naomi 2 and Atomiswave arcade games on a jailbroken PS5**, by JJBurtenshaw, with
[Flycast](https://github.com/flyinghead/flycast) as the emulator and the interface of
[YmirStation](https://github.com/JJBurtenshaw/YmirStation-PS5) and
[TurboStation](https://github.com/JJBurtenshaw/TurboStation-PS5).

The interface is [SwanStationPS5](https://github.com/darkxex/SwanStationPS5)'s, by AngelXex, as the Station apps
share it: each app is a profile of the same code, chosen when building (`make SYSTEM=naomi`, `saturn`, `pce`...).

**Beta.** Flycast runs without its JIT memory tricks (fastmem) for now, so some heavier games may be slow. Vertical
games (Ikaruga, for one) are turned upright by the app.

### What it does

- **An arcade shelf** of each game's title screen, one game for all its sets (regions and revisions), with pills for
  its system, what it came on and how many play at once. A tab filters by system (Naomi, Naomi 2, Atomiswave).
- **Pictures found for you**: libretro-thumbnails first, then ArcadeDB, then an art pack on the console or a USB drive.
  Blank frames and BIOS error screens are skipped.
- **A loading screen** while a game's ROMs load, with a progress bar (a GD-ROM game's bar fills as its disc is read).
- **A clean start for each game**: leaving a game starts the app again, so the next game always has all the memory
  Flycast needs.
- **Its own themes**: Naomi Orange (the default, over a galaxy), Naomi 2, Atomiswave, GD-ROM, Midnight and Cabinet.
- **A help panel** as a game starts, with its cabinet's controls (Settings > Controls).
- **Crackin' DJ's turntables** on the sticks and its fader on the triggers.

## What you need

- **A jailbroken PS5** with [etaHEN](https://github.com/etaHEN/etaHEN) and kstuff loaded.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, loaded at every boot: it puts NaomiStation on the
  home screen from `/data/homebrew/PPSA98661/`.
- **An FTP client**, such as etaHEN's FTP server on port 2121 with FileZilla.
- **Your own BIOS and game dumps** (MAME's romsets: Flycast's are the same files).

## BIOS files

Put them, still zipped, in `/data/NaomiStation/bios/`:

| File | For |
|---|---|
| `naomi.zip` | Naomi cartridge and GD-ROM games |
| `naomi2.zip` | Naomi 2 games |
| `awbios.zip` | Atomiswave games |

They can also be on an NFS share with the games: in the games' folder, in a `bios` folder inside it, or in a `bios`
folder beside it (`/naomi/games` and `/naomi/bios`, say). The shelf leaves BIOS zips out.

## Games

Each game is its MAME zip in `/data/NaomiStation/games/` or on an NFS share (Settings > System). A GD-ROM game also has its `.chd` disc, in a folder named
after the zip:

```text
/data/NaomiStation/games/
├── dolphin.zip            Dolphin Blue (Atomiswave, a cartridge)
├── ikaruga.zip            Ikaruga (Naomi GD-ROM): the zip...
└── ikaruga/
    └── gdl-0010.chd       ...and its disc
```

## Names and pictures

The shelf names each game from its set (`ikaruga.zip` is *Ikaruga*, Treasure, 2001), with pills for its system
(Naomi, Naomi 2 or Atomiswave) and what it came on (cartridge or GD-ROM). A game's other sets (its regions and
revisions, `cvs2mf.zip` beside `cvs2.zip`) are one game on the shelf, offered as it starts. The list is
`src/core/naomi_games.inc`, made by `tools/make-naomi-games.py` from Flycast's and MAME's.

Each game stands as its title screen, as on Supermodel's shelf: Skraper's `media/screenshottitle/<set>.png` beside the
games (or `media/screenshot/`), or a picture picked in Details with Square. With none of those, its title screen is
downloaded from libretro-thumbnails (its Sega - Naomi, Sega - Naomi 2 and Atomiswave folders), and Details shows a
gameplay picture from there too (or ArcadeDB's, through its scraper service, for a game libretro-thumbnails lacks:
scraping using Arcade Database by motoschifo, https://adb.arcadeitalia.net), while Settings > Library > Download
missing covers is on. The sets' pictures are listed in `src/core/naomi_art.inc`, made by
`tools/make-naomi-art.py`. ArcadeDB's picture of a game MAME doesn't run is often a black frame or the BIOS's error
screen: a picture that is nearly one colour isn't used.

**Art packs.** For games neither source has (many medal, card and network games), put an art pack in MAME's layout,
such as progettoSNAPS's, in `/data/NaomiStation/artwork/`, in `NaomiStation/artwork/` on a USB drive, or in
`artwork/` at the top of a drive:

```text
artwork/
├── titles/<set>.png     title screens (also Named_Titles/)
└── snap/<set>.png       gameplay pictures (also snaps/, Named_Snaps/)
```

They are used after the downloads, and even with downloads off. A game with no picture anywhere gets a poster with its
name, maker and year.

**Choosing and clearing pictures.** In Details, Square opens the picture menu: the game's pictures beside it, its title
screen and gameplay picture kept on the console, and the screenshots you saved. Triangle, pressed twice, deletes a
picture kept on the console (never one on a share or a drive); on Automatic, it clears the game's downloaded pictures,
so they are fetched again.

### A whole MAME ROMs folder

NaomiStation can use MAME's own folders as they are: add two NFS shares, the ROMs folder and the CHDs folder beside it
(`nfs://nas/games/mame/roms` and `nfs://nas/games/mame/chds`). The shelf shows only the Naomi, Naomi 2 and Atomiswave
sets (and finds the BIOS sets among them), and a GD-ROM game's disc is looked for in `chds/<set>/` too.

## Getting started

1. **Build it** (see *Building from source*), or take the release zip: it has the `PPSA98661` folder.
2. **Install the app**: copy the `PPSA98661` folder to `/data/homebrew/` over FTP, then set its permissions to `777`
   (in FileZilla: right-click the folder → *File permissions* → `777`, recurse into subdirectories).
3. **Restart ShadowMountPlus** (or the console), and start NaomiStation once: it creates `/data/NaomiStation/`.
4. **Copy the BIOS zips and the games** in as above, and restart NaomiStation.
5. **Start a game**, press the touchpad to insert a coin, and press Options to start.

### Folders

```text
/data/homebrew/PPSA98661/     the app
/data/NaomiStation/
├── games/                    the games: MAME zips (and GD-ROM folders)
├── bios/                     naomi.zip, naomi2.zip, awbios.zip
├── saves/                    each game's settings and high scores (Flycast's NVRAM and EEPROM)
├── states/                   save states
├── covers/                   your own cover images, and the downloaded title screens
├── artwork/                  an art pack (titles/, snap/), if you have one
├── logs/                     the session log
└── NaomiStation.ini          settings
```

## Controls

| DualSense | Arcade |
|---|---|
| Touchpad press (alone) | insert coin |
| Options | start |
| D-pad, left stick | joystick |
| Cross, Circle, Square, Triangle | buttons 1 to 4 |
| R1, L1, R2, L2 | buttons 5 to 8 |
| D-pad up, with **Enable Test Menu** on | test (the operator menu) |
| D-pad down, with **Enable Test Menu** on | service |
| R3 | service |
| Left stick | a trackball or dial (Dynamic Golf, Shootout Pool, Kick '4' Cash), as far as it is pushed |
| Left stick up / down, right stick up / down | Crackin' DJ's left and right turntables |
| L2 / R2 | Crackin' DJ's fader: L2 slides it left, R2 right, as far as each is pressed |

**During a game**, hold the touchpad and press: R2 fast forward, Square screenshot. The game menu (save states,
settings) opens with the buttons chosen in Settings > Controls > Game menu: touchpad + R3, L3 + R3 or Options +
touchpad.

**Enable Test Menu** in the game menu (off for every game at first, kept for each game) turns the D-pad into the
cabinet's test and service buttons: a press of up is test, a press of down is service. Off, the D-pad presses neither.

## Building from source

On Linux or WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake
git clone <this repository> NaomiStation && cd NaomiStation
git submodule update --init --recursive third_party/rcheevos
git submodule update --init third_party/swanstation      # its libretro headers
git clone --recursive https://github.com/flyinghead/flycast third_party/flycast
SYSTEM=naomi make                                         # -> dist/PPSA98661/ and NaomiStation-PS5-v<version>.zip
```

`tools/build-flycast.sh` copies Flycast to `build/flycast-src`, applies `tools/flycast-ps5.patch` and builds it into
one archive the app links. `tools/test-flycast.sh <game.zip> <BIOS folder>` runs a game on a PC (Vulkan through Mesa's
lavapipe) to check the core without a console.

## Credits

- **NaomiStation-PS5**: JJBurtenshaw.
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, the interface: AngelXex.
- Everything else, with its licence: [`systems/naomi/THIRD-PARTY.txt`](systems/naomi/THIRD-PARTY.txt).

**Made with AI.** The Station apps' changes to SwanStationPS5 were written with Anthropic's Claude, directed and tested
on a PS5 by JJBurtenshaw.

## Legal

NaomiStation is free software under the GNU General Public License v3 or later ([`LICENSE`](LICENSE)), as is
SwanStationPS5. It is not affiliated with Sony. PlayStation and PS5 are trademarks of Sony Interactive Entertainment.
