<p align="center"><img src="systems/pce/art/turbostation-logo.png" width="240" alt="TurboStation logo"></p>

# TurboStation-PS5

**PC Engine / TurboGrafx-16 emulation for jailbroken PS5**, by JJBurtenshaw.

TurboStation runs [Geargrafx](https://github.com/drhelius/Geargrafx), the PC Engine emulator by Ignacio Sanchez, inside
the interface of [SwanStationPS5](https://github.com/darkxex/SwanStationPS5) by AngelXex, reworked for the PC Engine:
HuCards, the CD-ROM² (Super CD-ROM² and Arcade CD-ROM² too) and the SuperGrafx.

<p align="center">
  <img src="systems/pce/docs/screenshots/shelf.jpg" width="49%" alt="The shelf: Bonk's Revenge in front, its spine scraped">
  <img src="systems/pce/docs/screenshots/open-case.jpg" width="49%" alt="Final Lap Twin's case open, its HuCard inside">
  <img src="systems/pce/docs/screenshots/details.jpg" width="49%" alt="Lords of Thunder's details: its disc scan, title screen and gameplay">
  <img src="systems/pce/docs/screenshots/game-menu.jpg" width="49%" alt="The game menu over Akumajou Dracula X, with its save state slots">
</p>

## Accuracy first

TurboStation is built to play games as the consoles do:

- **A very accurate emulator**: [Geargrafx](https://github.com/drhelius/Geargrafx), whose author describes it as very
  accurate, supporting the entire HuCard catalogue, with the CD-ROM², Super CD-ROM², Arcade CD-ROM² and SuperGrafx.
- **The real System Card**: CD games start from your own dump of the System Card they were made for (System Card 3
  for Super CD-ROM², the Games Express card for its games), found by its checksum, as on the hardware.
- **Each game at its own pace**: every frame is shown when the game's own clock says, at the PC Engine's refresh rate,
  not rounded to the TV's. On a TV with VRR the TV follows the game, so no frame is dropped or shown twice.

## Highlights

- **A shelf of jewel cases** in 3D. A HuCard game's case opens on a HuCard, a CD game's on its disc. Covers, title
  screens and gameplay pictures download by themselves, the Japanese cover for a Japanese game.
- **HuCards, CDs and the SuperGrafx**: the console, the CD unit and the System Card each game needs are chosen by
  themselves. The shelf sorts games by region, and the SuperGrafx's into a tab of their own.
- **System Cards found by their contents**: put your dumps in the BIOS folder under any name, and each CD game gets
  the right one (System Card 3 for Super CD-ROM² and Arcade games, the Games Express card for its games), or the one
  you set for a game.
- **Controllers**: the two-button pad with **turbo buttons** (Square and Triangle, at a rate you choose), the Avenue
  Pad 6 for the six-button games, and the **Turbo Tap** for up to 4 players (in by itself when a second controller is connected).
- **Saves**: each game's backup memory (the CD-ROM²'s and the Tennokoe's) in its own `.sav` file. The Saves screen lists
  them, exports and imports them, and deletes them.
- **Save states**, fast forward, screenshots, a speedrun timer, per-game settings, profiles and play time.
- **Games on NFS servers** (several shares: your HuCards in one, your CDs in another), on USB drives and extended
  storage, as well as on the console.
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
- **Your scraped art**: covers, box backs, spines, screenshots, title screens and disc and HuCard scans already
  scraped with Skraper, Skyscraper, ES-DE or RetroArch, beside your games, are used before anything downloaded
  (Settings > Library > Use scraped art beside games) (see *Covers: scrape your games with Skraper*).
- **Zipped HuCards and System Card packs**: a zipped HuCard plays as it is, and a zip in the BIOS folder counts as
  the files in it.
- **Settings from your phone**: every setting is also on a page in your phone's or computer's browser, on the same
  network (turn it on in Settings > System > Settings from your phone, and scan its QR code); the first start's setup
  can be done from there too, a page at a time (each ends with Continue, the last with Done). A new NFS share
  starts with your last one's server and folder, as on the console.
- **Eight themes**: TurboStation's own four (TurboGrafx, from the TurboGrafx-16 and TurboGrafx-CD boxes; PC Engine,
  from the PC Engine's white box; Dawn and Slate) and Arcade, Bubblegum, Midnight and Terminal, each with its own
  colours, fonts and shelf.

More detail: [`docs/FEATURES.md`](docs/FEATURES.md).

## What you need

- **A jailbroken PS5** with [etaHEN](https://github.com/etaHEN/etaHEN) and kstuff loaded.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, loaded at every boot: it puts TurboStation on the
  home screen from `/data/homebrew/PPSA98643/`.
- **An FTP client**, such as etaHEN's FTP server on port 2121 with FileZilla.
- **Your own games**, dumped from HuCards and discs you own: HuCards as `.pce` (SuperGrafx cards as `.sgx`), zipped or
  not, CDs as `.chd` (recommended) or `.cue`/`.bin`, and `.m3u` playlists. (CD games in zips aren't supported: use CHD.)
- **For CD games, your own System Card**, dumped from your own card (System Card 3, `syscard3.pce`, plays nearly every
  CD game). HuCards need none.

> **No BIOS, games or other copyrighted data are included with TurboStation, and none will be provided.**

## BIOS files

Put them in `/data/TurboStation/bios/` under any names: TurboStation knows each card by its CRC-32 (Geargrafx's list)
and puts in the one each CD game needs. HuCards need none. A `.zip` there counts as the files in it: a BIOS pack can go
in as it is, zipped.

| | Card | Size | Known dumps (CRC-32) |
|---|---|---|---|
| **Required** for CD games | Super CD-ROM System 3.0 (Japan) or Super System Card 3.0 (USA) | 256 KB | Japan `6D9A73EF` (NuFont `0ECEA1F3`), USA `2B5B75FE` |
| Optional | CD-ROM System 2.1 / 2.0, System Card 2.0 (USA), CD-ROM System 1.0 | 256 KB | 2.1 `283B74E0`, 2.0 `52520BC6`, 2.0 USA `FF2A5EC3`, 1.0 `3F9F95A4` |
| Optional | Games Express card (for the Games Express games) | 32 KB | `51A12D90`, `16AAF05A` |

System Card 3 plays nearly every CD game, Super CD-ROM² and Arcade CD-ROM² ones included (Arcade games also need the
Arcade Card, which is emulated). The older cards are for a game set to one in Settings > System > System Card.

## Getting started

1. **Download** `TurboStation-PS5-v<version>.zip` (for example `TurboStation-PS5-v1.1.0.zip`) from the
   [latest release](../../releases/latest) and extract it: it holds the `PPSA98643` folder.
2. **Install the app**: copy the `PPSA98643` folder to `/data/homebrew/` over FTP, then set its permissions to `777`
   (in FileZilla: right-click the folder → *File permissions* → `777`, recurse into subdirectories). Without this, the PS5
   says *"Can't start the game or app"* (CE-107750-0).
3. **Restart ShadowMountPlus** (or the console). TurboStation appears on the home screen.
4. **Start TurboStation once.** It creates its folders in `/data/TurboStation/` and opens a short setup: the language, then
   either the whole setup from your phone's or computer's browser (scan the QR code it shows, then *Finished setting
   up*) or the setup's pages one at a time on the console. Pressing Cross through every page keeps the usual choices.
5. **Add your System Card** (for CD games) to `/data/TurboStation/bios/`, directly in the folder, under any name: they
   are recognised by their contents. Add the Games Express card there too if you have its games.
6. **Add your games** to `/data/TurboStation/games/`, all together or in folders of your own (HuCards in one, CDs
   in another): every `.pce`, `.sgx`, `.chd`, `.cue` and `.m3u` file is a game, and the discs of a game on several,
   named `(Disc 1)`, `(Disc 2)`..., are put together as one:
   ```text
   /data/TurboStation/games/Bonk's Adventure (USA).pce
   /data/TurboStation/games/Ys Book I & II (USA).chd
   /data/TurboStation/games/Gate of Thunder (USA).cue        and its .bin tracks
   ```
7. **Restart TurboStation.** Covers download, then the shelf opens with your games.
   Better still: scrape your games with Skraper for their real box art (*Covers: scrape your games with Skraper*, below).

### Folders

```text
/data/homebrew/PPSA98643/     the app
/data/TurboStation/
├── games/                    your games, all together or in folders of your own
├── bios/                     your System Cards (any name), and gexpress.pce for the Games Express games
├── saves/                    each game's backup memory: <game file's name>.sav
├── saves-export/             saves exported from the Saves screen (.sav)
├── import/                   .sav saves to import
├── states/                   save states
├── covers/                   your own cover images, and the downloaded ones
├── logs/                     the session log (send it with bug reports)
└── TurboStation.ini          settings
```

Also read: on USB drives and extended storage (`/mnt/usb0` to `/mnt/usb7`, `/mnt/ext0`, `/mnt/ext1`) a `pce/` folder, and the NFS shares of Settings > System > NFS shares.
Settings > System > Games folders adds folders of your own, by their full path: `/data/roms` on the console or
`/mnt/usb0/roms/pce` on one drive, for example (up to 8).

## Covers: scrape your games with Skraper

Your games look their best with real box art, so if you can, scrape them with [Skraper](https://www.skraper.net/) (art
from [ScreenScraper](https://www.screenscraper.fr/)) and keep its `media` folder beside your games: in the games'
folder, or the one above it. TurboStation uses it before anything it downloads, with downloads off too, from the
console, a drive or an NFS share (Settings > Library > Use scraped art beside games, on by default). Select these media
in Skraper (shown here for OutRun). Skraper's folder names don't always say what they hold, so the table below gives the
folder each one is saved in and where TurboStation uses it.

<p align="center">
  <img src="docs/screenshots/skraper-media.png" width="100%" alt="Skraper's media for OutRun: Box 2D, Box 2D (back), Box 2D (side), Support, Screenshot, Title screenshot and Wheel">
</p>

Set Skraper's image size to fit 1920×1080, keeping the ratio. Big box scans then come down to 1080 pixels high, the
most TurboStation uses, and smaller pictures stay as they are on ScreenScraper (they are never enlarged).

<p align="center">
  <img src="docs/screenshots/skraper-resize.png" width="63%" alt="Skraper's image size: Resize width to 1920, Resize height to 1080, Keep image ratio">
</p>

| In Skraper | Folder in `media` | What's in it | Where it shows |
|---|---|---|---|
| Box 2D | `box2dfront` (or `covers`), or `images` in Skraper's Recalbox layout (beside a `mix` folder, or named with a checksum) | box fronts | the front of each case on the shelf |
| Box 2D (back), Box 2D (side) | `boxes` (or `box2dback`, `box2dside`, `box2dtop`) | box backs and sides | L3 turns a case round to its back; the side goes down its spine (Settings > Library > Box backs, Spines) |
| Support | `support` | **HuCard and disc scans** | the HuCard or disc that comes out of the case when a game starts |
| Screenshot | `screenshot` | gameplay screenshots | a game's details |
| Title screenshot | `screenshottitle` (or `sstitle`) | title screens | a game's details |
| Wheel | `wheels` (or `wheel`) | logos | beside the selected game's name (Settings > Library > Game logos) |

ES-DE's folders (`covers`, `backcovers`, `physicalmedia`, `screenshots`, `titlescreens`, `marquees`) and RetroArch's
(`Named_Boxarts`, `Named_Snaps`, `Named_Titles`) work too. Anything missing is downloaded from libretro-thumbnails when
Settings > Library > Download missing covers is on.

## Controls

| DualSense | PC Engine |
|---|---|
| Circle, Cross | I, II |
| Square, Triangle | with Turbo buttons on: turbo II, turbo I; on the six-button pad: III, IV |
| L1, R1 | the six-button pad's V, VI |
| Options | Run |
| Touchpad (pressed alone) | Select |
| D-pad (and the left stick, if Left stick as D-pad is on) | D-pad |

**During a game**, hold the touchpad and press: R2 fast forward, Square screenshot, Triangle start/pause the timer, Circle
reset it. The game menu (save states, discs, settings) opens with the buttons chosen in Settings > Controls > Game menu:
touchpad + R3, L3 + R3 or Options + touchpad.

## Settings worth knowing

- **Settings > System > Emulation**: the console (Automatic, PC Engine, SuperGrafx, TurboGrafx-16), the CD unit
  (Automatic, CD-ROM², Super CD-ROM², Arcade CD-ROM²), the System Card (Automatic, or one card for a game that wants an
  older one) and No sprite limit (no flicker).
- **Settings > Controls**: the six-button pad, the turbo buttons and their rate, the Turbo Tap, the left stick as a
  D-pad.
- **Settings > System > NFS shares**: the list of your NFS shares, to add, change or remove one.
- **Settings > Library**: Background (the theme's own, or the cover's colours), the launch animation.
- **Per game**: press the left and right triggers at the top of Settings to change a setting for one game only.
- **Settings > System > Reset to Factory Settings**: every setting back to how it was when TurboStation was installed,
  and every game's own settings removed (your games, saves and save states stay). It asks first. After an update
  your settings are kept; this is the way back if something goes wrong.

## Known limitations

- No real discs: USB disc drives aren't supported. CHD images are the way to play.
- No RetroAchievements, cheats, rewind or run-ahead yet.
- Save states belong to the Geargrafx version that made them: states from another TurboStation version may not load.
  Saves (the backup memory) always carry over.
- Each game has its own backup memory, where a real CD-ROM² has one for every game: a game that reads another game's
  save (a sequel picking up its predecessor's) won't find it.
- PC Engine games have no serials: a game's region comes from its file name (No-Intro's `(USA)`, `(Japan)` or TOSEC's
  `(US)`, `(JP)`), and the game information has no genre, release date or players.

## Building from source

On Linux or WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # the build downloads the PS5's Vulkan driver with gh
git clone <this repository> TurboStation && cd TurboStation
tools/station/build.sh pce                               # -> dist/PPSA98643/ and TurboStation-PS5-v<version>.zip
```

`tools/station/build.sh` clones Geargrafx beside the repository (`~/Geargrafx`) at the release this one was tested on,
and fetches everything else the build needs. `tools/build-geargrafx.sh` builds Geargrafx's own libretro core,
unchanged, as one static archive whose symbols stay out of the interface's way; `tools/test-geargrafx.sh` tests it on a
PC. `tools/make-turbostation-art.py` makes the icon, the home screen background and the no-cover picture from
`systems/pce/art/`, `tools/make-turbostation-fonts.py` the themes' fonts.

## Credits

- **TurboStation-PS5**: JJBurtenshaw.
- **[Geargrafx](https://github.com/drhelius/Geargrafx)**, the PC Engine / TurboGrafx-16 emulator: Ignacio Sanchez
  (drhelius) and its contributors.
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, the interface: AngelXex.
- Covers, title screens and gameplay pictures from [libretro-thumbnails](https://github.com/libretro-thumbnails);
  bezels from [The Bezel Project](https://github.com/thebezelproject).
- Everything else, with its licence: [`systems/pce/THIRD-PARTY.txt`](systems/pce/THIRD-PARTY.txt).

**Made with AI.** TurboStation's changes to SwanStationPS5 were written with Anthropic's Claude, directed and tested on
a PS5 by JJBurtenshaw. The logo and the home screen background were made with AI image generation.

## Legal

TurboStation is free software under the GNU General Public License v3 or later ([`LICENSE`](LICENSE)), as are Geargrafx
and SwanStationPS5. No BIOS or game is included: use dumps of your own. It is not affiliated with NEC, Hudson Soft,
Konami or Sony. PC Engine, TurboGrafx, SuperGrafx and CD-ROM² are trademarks of their owners; PlayStation and PS5 are
trademarks of Sony Interactive Entertainment.
