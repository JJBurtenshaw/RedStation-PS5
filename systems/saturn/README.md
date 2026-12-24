<p align="center"><img src="systems/saturn/art/ymirstation-logo.png" width="240" alt="YmirStation logo"></p>

# YmirStation-PS5

**Sega Saturn emulation for jailbroken PS5**, by JJBurtenshaw.

YmirStation runs [Ymir](https://github.com/ymir-emu/Ymir), the Sega Saturn emulator by StrikerX3, inside the interface
of [SwanStationPS5](https://github.com/darkxex/SwanStationPS5) by AngelXex, reworked for the Saturn. How Ymir runs on the
PS5 follows [YmirPS5](https://github.com/Wamphyre/YmirPS5) by Wamphyre, and YmirStation reads YmirPS5's game, BIOS and
settings folders, so an existing YmirPS5 setup shows up as it is.

<p align="center">
  <img src="systems/saturn/docs/screenshots/shelf.jpg" width="49%" alt="The shelf: Virtua Fighter 2's case open, its disc inside">
  <img src="systems/saturn/docs/screenshots/grid.jpg" width="49%" alt="The grid of covers, Sonic R chosen, in a light theme">
  <img src="systems/saturn/docs/screenshots/game-menu.jpg" width="49%" alt="The game menu over Saturn Bomberman, with its save state slots">
  <img src="systems/saturn/docs/screenshots/virtua-gun.jpg" width="49%" alt="A light-gun game with the Virtua Gun's crosshair">
</p>

## Accuracy first

YmirStation is built to play Saturn games as the console does:

- **The hardware, emulated**: [Ymir](https://github.com/ymir-emu/Ymir) runs the Saturn's two SH-2 CPUs (with their
  cache, for the games that rely on it: Settings > System), its two video chips, its sound and its CD drive, from your
  own BIOS.
- **Each game at its own pace**: every frame is shown when the game's own clock says, at the Saturn's refresh rate, not
  rounded to the TV's. On a TV with VRR the TV follows the game, so no frame is dropped or shown twice.
- **The CD at its real speed** by default (2x; Settings > System offers faster), as games timed their loading and
  streaming for.
- **Fixes to Ymir's emulation**, found while testing games: `tools/ymir-mainline-fixes.patch` (the CD drive finding
  the last sector of each track, where seeks and CD audio failed).

## Highlights

- **A shelf of Saturn cases** in 3D: tall North American cases and square Japanese and European ones, or every game in one
  size. Covers, title screens and gameplay pictures download by themselves.
- **Saturn controllers**: the Control Pad, the 3D Control Pad (the left stick, and the triggers as its analog L and R),
  the Virtua Gun (aim by pointing the DualSense, with a crosshair) and the Arcade Racer. **Automatic** picks the one
  the game's disc says it works with: the Virtua Gun for light-gun games, the 3D Control Pad for games that take it.
- **Cartridges**: RAM cartridges (1 and 4 MB, and the 6 MB development cartridge the Heart of Darkness prototype
  needs), the backup memory cartridge, and the ROM cartridges of The King of Fighters '95 and Ultraman, chosen by game
  from Ymir's game database.
- **Multi-disc games** as one game (an `.m3u` playlist, or a game's discs in its folder), with discs changed from the
  game menu.
- **Saves**: each game has its own Saturn backup memory (or one shared memory, as on a real Saturn). The Saves screen
  lists them, exports and imports `.bup` files, and copies, moves or deletes saves, several at a time.
- **Save states**, fast forward, screenshots, a speedrun timer, per-game settings, profiles and play time.
- **Games on an NFS server**, on USB drives and extended storage, as well as on the console.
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

- **Built for NFS shares**: games play straight from a NAS or PC on your network; a disc is read ahead into the
  console's memory as you play, so a game that jumps across its disc doesn't stutter (Settings > System).
- **Your scraped art**: covers, box backs, spines, screenshots, title screens and disc scans already scraped with
  Skraper, Skyscraper, ES-DE or RetroArch, beside your games, are used before anything downloaded (Settings > Library >
  Use scraped art beside games) (see *Covers: scrape your games with Skraper*).
- **Settings from your phone**: every setting is also on a page in your phone's or computer's browser, on the same
  network (turn it on in Settings > System > Settings from your phone, and scan its QR code); the first start's setup
  can be done from there too, a page at a time (each ends with Continue, the last with Done). A new NFS share
  starts with your last one's server and folder, as on the console.
- **Eight themes**: the Saturn's own four (Saturn, Saturn Grey, Dusk and Granite) and Arcade, Bubblegum, Midnight and
  Terminal, each with its own colours, fonts and shelf.

More detail: [`docs/FEATURES.md`](docs/FEATURES.md).

## What you need

- **A jailbroken PS5** with [etaHEN](https://github.com/etaHEN/etaHEN) and kstuff loaded.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, loaded at every boot: it puts YmirStation on the
  home screen from `/data/homebrew/PPSA98642/`.
- **An FTP client**, such as etaHEN's FTP server on port 2121 with FileZilla.
- **Your own Saturn BIOS**, dumped from your own console (512 KB). YmirStation can't start games without one.
- **Your own games**, dumped from discs you own. **CHD is recommended** (`.chd`); `.cue`/`.bin`, `.iso` and `.m3u`
  playlists work too.

> **No BIOS, games or other copyrighted data are included with YmirStation, and none will be provided.**

## BIOS files

Put them in `/data/YmirStation/bios/` under any names: YmirStation knows each one by its CRC-32 (the checksums MAME
lists), shows what it is in Settings > System > BIOS, and gives Japanese games a Japanese BIOS and the others an
overseas one. With several, Settings > System > Saturn BIOS (Japan / other regions) chooses; Automatic takes the newest.
A `.zip` there counts as the files in it: a BIOS pack can go in as it is, zipped.

| | File | Size | Known dumps (CRC-32) |
|---|---|---|---|
| **Required** (one at least) | Saturn BIOS, Japan | 512 KB | v1.01 `224B752C`, v1.003 `B3C63C25`, v1.00 `2ABA43C2` |
| | Saturn BIOS, overseas (North America, Europe, Asia) | 512 KB | v1.01a `4AFCF0FA`, v1.00a `F90F0089` |
| Optional | V-Saturn, Hi-Saturn BIOS (used after a Saturn's) | 512 KB | V-Saturn `E4D61811`, Hi-Saturn v1.02 `3408DBF4`, v1.01 `721E1B60` |
| Optional | ROM cartridge of The King of Fighters '95 | 2 MB | `mpr-18811-mx.ic1`, `90412E10` |
| Optional | ROM cartridge of Ultraman: Hikari no Kyojin Densetsu | 2 MB | `mpr-19367-mx.ic1`, `B9644B52` |

One BIOS is enough to start games; a Japanese one and an overseas one give each game the BIOS of the console it was
made for. A file that isn't a known dump is still used (after the known ones), and Settings > System says "not a known
dump".

## Getting started

1. **Download** `YmirStation-PS5-v<version>.zip` (for example `YmirStation-PS5-v1.1.0.zip`) from the
   [latest release](../../releases/latest) and extract it: it holds the `PPSA98642` folder.
2. **Install the app**: copy the `PPSA98642` folder to `/data/homebrew/` over FTP, then set its permissions to `777`
   (in FileZilla: right-click the folder → *File permissions* → `777`, recurse into subdirectories). Without this, the PS5
   says *"Can't start the game or app"* (CE-107750-0).
3. **Restart ShadowMountPlus** (or the console). YmirStation appears on the home screen.
4. **Start YmirStation once.** It creates its folders in `/data/YmirStation/` and opens a short setup: the language, then
   either the whole setup from your phone's or computer's browser (scan the QR code it shows, then *Finished setting
   up*) or the setup's pages one at a time on the console. Pressing Cross through every page keeps the usual choices.
5. **Add your BIOS** to `/data/YmirStation/bios/`, directly in the folder. Any name works: `saturn_bios.bin`,
   `sega_101.bin` and `mpr-17933.bin` are looked for first, then any file of exactly 512 KB.
6. **Add your games** to `/data/YmirStation/games/`, all together or in folders of your own: every `.chd`, `.cue` and
   `.m3u` is a game, and the discs of a game on several, named `(Disc 1)`, `(Disc 2)`..., are put together as one:
   ```text
   /data/YmirStation/games/NiGHTS into Dreams (USA).chd
   /data/YmirStation/games/Panzer Dragoon Saga (USA) (Disc 1).chd ... (Disc 4).chd    one game, four discs
   /data/YmirStation/games/Sega Rally Championship (USA).cue                          and its .bin tracks
   ```
7. **Restart YmirStation.** Covers download, then the shelf opens with your games.
   Better still: scrape your games with Skraper for their real box art (*Covers: scrape your games with Skraper*, below).

### Folders

```text
/data/homebrew/PPSA98642/     the app
/data/YmirStation/
├── games/                    your games, all together or in folders of your own
├── bios/                     your Saturn BIOS, and the ROM cartridge dumps of The King of Fighters '95 and Ultraman
│                             (2 MB each, any name; mpr-18811-mx.ic1 and mpr-19367-mx.ic1 in MAME's sets)
├── saves/                    the Saturn's backup memory: backup/<product number>.bup per game, ymir_internal.bup shared
├── saves-export/             saves exported from the Saves screen (.bup)
├── import/                   .bup saves to import
├── states/                   save states
├── covers/                   your own cover images, and the downloaded ones
├── logs/                     the session log (send it with bug reports)
└── YmirStation.ini           settings
```

Also read: `/data/YmirPS5/games/` and `/data/YmirPS5/bios/` (YmirPS5's), and on USB drives and extended storage
(`/mnt/usb0` to `/mnt/usb7`, `/mnt/ext0`, `/mnt/ext1`) a `YmirStation/games/` or `YmirPS5/games/` folder.

## Covers: scrape your games with Skraper

Your games look their best with real box art, so if you can, scrape them with [Skraper](https://www.skraper.net/) (art
from [ScreenScraper](https://www.screenscraper.fr/)) and keep its `media` folder beside your games: in the games'
folder, or the one above it. YmirStation uses it before anything it downloads, with downloads off too, from the console,
a drive or an NFS share (Settings > Library > Use scraped art beside games, on by default). Select these media in
Skraper (shown here for OutRun). Skraper's folder names don't always say what they hold, so the table below gives the
folder each one is saved in and where YmirStation uses it.

<p align="center">
  <img src="docs/screenshots/skraper-media.png" width="100%" alt="Skraper's media for OutRun: Box 2D, Box 2D (back), Box 2D (side), Support, Screenshot, Title screenshot and Wheel">
</p>

Set Skraper's image size to fit 1920×1080, keeping the ratio. Big box scans then come down to 1080 pixels high, the
most YmirStation uses, and smaller pictures stay as they are on ScreenScraper (they are never enlarged).

<p align="center">
  <img src="docs/screenshots/skraper-resize.png" width="63%" alt="Skraper's image size: Resize width to 1920, Resize height to 1080, Keep image ratio">
</p>

| In Skraper | Folder in `media` | What's in it | Where it shows |
|---|---|---|---|
| Box 2D | `box2dfront` (or `covers`), or `images` in Skraper's Recalbox layout (beside a `mix` folder, or named with a checksum) | box fronts | the front of each case on the shelf |
| Box 2D (back), Box 2D (side) | `boxes` (or `box2dback`, `box2dside`, `box2dtop`) | box backs and sides | L3 turns a case round to its back; the side goes down its spine (Settings > Library > Box backs, Spines) |
| Support | `support` | **disc scans** | the disc that comes out of the case when a game starts |
| Screenshot | `screenshot` | gameplay screenshots | a game's details |
| Title screenshot | `screenshottitle` (or `sstitle`) | title screens | a game's details |
| Wheel | `wheels` (or `wheel`) | logos | beside the selected game's name (Settings > Library > Game logos) |

ES-DE's folders (`covers`, `backcovers`, `physicalmedia`, `screenshots`, `titlescreens`, `marquees`) and RetroArch's
(`Named_Boxarts`, `Named_Snaps`, `Named_Titles`) work too. Anything missing is downloaded from libretro-thumbnails when
Settings > Library > Download missing covers is on.

## Controls

| DualSense | Saturn |
|---|---|
| Cross, Circle, R1 | A, B, C |
| Square, Triangle, L1 | X, Y, Z |
| L2, R2 | L, R (on the 3D Control Pad: analog) |
| Options | Start |
| D-pad (and the left stick on the Control Pad) | D-pad |
| Left stick | the 3D Control Pad's stick, the Arcade Racer's wheel |

**Virtua Gun:** point the DualSense at the screen to aim (motion sensor), R2 fires, L2 reloads, R3 re-centres the aim,
Options is Start. Two players: with a second controller connected, a light-gun game gets a second Virtua Gun in port 2,
aimed with player 2's controller the same way, its crosshair in the next colour along.

**During a game**, hold the touchpad and press: R2 fast forward, Square screenshot, Triangle start/pause the timer, Circle
reset it. The game menu (save states, discs, settings) opens with the buttons chosen in Settings > Controls > Game menu:
touchpad + R3, L3 + R3 or Options + touchpad.

## Settings worth knowing

- **Settings > System > Emulation**: region (Auto follows the disc; Europe runs at 50 Hz), CD read speed (2x is the
  real one), cartridge, backup memory (per game or shared), SH-2 cache emulation (for the few games that need it).
- **Settings > Graphics**: the Saturn's video options, deinterlacing and transparent meshes.
- **Settings > Controls**: each player's controller (Automatic by default), the Virtua Gun's crosshair (its style,
  colour and size), adaptive triggers (on: the Virtua Gun's trigger clicks; off: the triggers move freely).
- **Per game**: press the left and right triggers at the top of Settings to change a setting for one game only.
- **Settings > System > Reset to Factory Settings**: every setting back to how it was when YmirStation was installed,
  and every game's own settings removed (your games, saves and save states stay). It asks first. After an update
  your settings are kept; this is the way back if something goes wrong.

## Known limitations

- No real discs: USB disc drives aren't supported. CHD images are the way to play.
- No RetroAchievements, cheats, rewind or run-ahead yet.
- Save states belong to the Ymir version that made them: states from YmirPS5, or from another YmirStation version, may
  not load. Saturn saves (the backup memory) always carry over.
- The game information shows a game's serial, region, play time and discs; Saturn game lists don't have its genre,
  release date or players.
- Some games need a particular setting (SH-2 cache emulation, a RAM cartridge): Ymir's game database sets these for the
  games it knows.

## Building from source

On Linux or WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # the build downloads the PS5's Vulkan driver with gh
git clone <this repository> YmirStation && cd YmirStation
tools/station/build.sh saturn                            # -> dist/PPSA98642/ and YmirStation-PS5-v<version>.zip
```

`tools/station/build.sh` clones Ymir beside the repository (`~/Ymir`) at the commit this release was tested on, and
fetches everything else the build needs. `tools/build-ymir.sh` builds Ymir's core from a copy of the checkout with
`tools/ymir-mainline-ps5.patch` (what the PS5 needs: no iconv, its own thread names), `tools/ymir-mainline-fixes.patch`
(fixes to the emulation) and the commits in `tools/ymir-mainline-reverts.txt` undone. The libretro adapter is
`cores/ymir/ymir_libretro.cpp`; `cores/ymir/test` is a PC test of it.

## Credits

- **YmirStation-PS5**: JJBurtenshaw.
- **[Ymir](https://github.com/ymir-emu/Ymir)**, the Sega Saturn emulator: StrikerX3 and its contributors.
- **[YmirPS5](https://github.com/Wamphyre/YmirPS5)**, the PS5 port of Ymir that showed how to run it there: Wamphyre.
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, the interface: AngelXex.
- Covers, title screens and gameplay pictures from [libretro-thumbnails](https://github.com/libretro-thumbnails);
  bezels from [The Bezel Project](https://github.com/thebezelproject).
- Everything else, with its licence: [`systems/saturn/THIRD-PARTY.txt`](systems/saturn/THIRD-PARTY.txt).

**Made with AI.** YmirStation's changes to SwanStationPS5 were written with Anthropic's Claude, directed and tested on
a PS5 by JJBurtenshaw. The logo and the home screen background were made with AI image generation (Recraft and
ChatGPT).

## Legal

YmirStation is free software under the GNU General Public License v3 or later ([`LICENSE`](LICENSE)), as are Ymir and
SwanStationPS5. No BIOS or game is included: use dumps of your own. It is not affiliated with Sega or Sony. Sega Saturn
is a trademark of Sega; PlayStation and PS5 are trademarks of Sony Interactive Entertainment.
