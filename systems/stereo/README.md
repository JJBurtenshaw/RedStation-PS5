<!-- StereoStation's README: the README.md of the StereoStation repository (release-station.sh copies it there; its paths
     are from the repository's root). -->
<p align="center"><img src="systems/stereo/art/stereostation-logo.png" width="240" alt="StereoStation logo"></p>

# StereoStation-PS5

**The 3D games of the Master System and the NES, in real 3D, for jailbroken PS5**, by JJBurtenshaw.

[Français](systems/stereo/docs/README.fr.md) · [Português](systems/stereo/docs/README.pt.md) ·
[Español](systems/stereo/docs/README.es.md) · [日本語](systems/stereo/docs/README.ja.md)

In the late 1980s Sega and Nintendo both sold 3D glasses: the SegaScope 3-D Glasses for the Master System and the
Famicom 3D System in Japan, shutter glasses that showed each eye its own picture, frame by frame. A handful of games
were made for them, and a few American NES games did the same with coloured lenses or one dark lens. StereoStation
runs those games with two accurate emulators, [Gearsystem](https://github.com/drhelius/Gearsystem) (Master System) and
[Mesen](https://github.com/SourMesen/Mesen) (NES and Famicom), inside the interface of
[SwanStationPS5](https://github.com/darkxex/SwanStationPS5) by AngelXex, and keeps the two eyes apart all the way to the
screen: in a PS VR2 headset, on a 3D TV, with anaglyph glasses, or in 2D on any TV. Every other Master System and NES
game runs too, in 2D.

> **Version 0.1: a first look.** The 3D games below are tested on a PC; testing on the PS5 and in a PS VR2 headset is
> under way.

## Accuracy first

- **The games' own 3D**: nothing is guessed, drawn twice or added. Each picture an eye sees is one the game drew for
  that eye, at the moment it drew it.
- **Every frame for its own eye**: the glasses flicked from one eye to the other 60 times a second, so each eye saw 30.
  StereoStation shows each eye every picture drawn for it, and never one meant for the other eye.
- **Two emulators known for accuracy**: Gearsystem (Ignacio Sanchez) for the Master System and Mesen (Sour) for the NES,
  the Famicom and the Famicom Disk System, each as a libretro core, chosen by the game's file.
- **The emulators left as they are**: Gearsystem's own SegaScope support is used unchanged. Mesen is changed in one
  place only, to note what the Famicom 3D System games tell their glasses (`tools/build-mesen.sh`,
  `cores/mesen/patches/`).

## The games, one by one

These are all the stereoscopic games made for the two consoles' 3D glasses up to 1991. The game is recognised by its
file's name (as the shelf shows it), so keep the title in it: `Rad Racer (USA).nes`, `Highway Star (Japan).nes`.

### Master System: the SegaScope 3-D Glasses

Before drawing each frame, a SegaScope game writes to the glasses' port (address `$FFF8`) which shutter to open.
Gearsystem watches that write and hands each frame to its eye; StereoStation keeps each eye's latest picture and shows
both together. Every Master System game also has the blank column most games leave at the left of the screen hidden,
and is shown at a TV's 4:3 shape.

| Game | What StereoStation does |
|---|---|
| Blade Eagle 3-D | nothing more: in 3D from the start |
| Maze Hunter 3-D | nothing more: in 3D from the start |
| Out Run 3-D | nothing more: in 3D from the start |
| Poseidon Wars 3-D | nothing more: in 3D from the start |
| Space Harrier 3-D | nothing more: in 3D from the start |
| Zaxxon 3-D | nothing more: in 3D from the start |
| Missile Defense 3-D | in 3D from the start; it's aimed with the Light Phaser gun, which StereoStation doesn't have yet, so it can be watched in 3D but not played |
| Line of Fire | has a hidden 3D mode, chosen by holding buttons 1 and 2 as the console starts: StereoStation holds them for you for the first second and a half (90 frames), so don't press anything until the title appears |

### Famicom: the Famicom 3D System

A Famicom 3D System game switches the glasses' shutters through the controller port's OUT1 line (bit 1 of each write to
`$4016`). The patched Mesen notes the line for each frame it draws, so StereoStation knows which eye the frame is for
and gives it to that eye. Several of these games start in 2D and only switch their 3D on with a button. StereoStation
switches it on for you, by keeping the game's own 3D setting set in its memory, so every one plays in 3D.

| Game | System | What StereoStation does |
|---|---|---|
| Attack Animal Gakuen | Famicom | nothing more: in 3D from the start |
| Cosmic Epsilon | Famicom | nothing more: in 3D from the start |
| Falsion | Famicom Disk System | nothing more: "3 Dimension Play" is already chosen on its title screen |
| Highway Star (Japan's Rad Racer) | Famicom | the game's 3D is switched with Select during a race: StereoStation keeps its 3D setting (`$E0`) on while a race runs (`$33` is 1) and off between races, where the menus and the course map would draw garbage with it on |
| JJ (Tobidase Daisakusen Part II) | Famicom | the game's 3D is switched with Select: StereoStation keeps its 3D setting (`$2A`) on from the start; the title and the demo are unaffected |
| Famicom Grand Prix II: 3D Hot Rally | Famicom Disk System | the game's 3D is switched with Select during a race: StereoStation keeps both its 3D settings (`$32`, `$33`) on |
| Fuuun Shourin Ken: Ankoku no Maou | Famicom Disk System | its 3D is chosen by holding A while pressing Start on the title screen: StereoStation keeps its 3D setting (`$C6`) on from the start; the intro, title and story screens are unaffected |

### NES and Disk System: red and blue by turns

The American 3-D WorldRunner and Rad Racer came with red and blue paper glasses instead of shutter glasses. In their
3D mode they draw a red picture for the left eye, then a cyan (green and blue) one for the right, by turns, 60 times
a second, and the glasses and the screen's afterglow did the rest. The Japanese Tobidase Daisakusen, on the Disk System,
does the same.

StereoStation watches how red each frame is. When the redness rises and falls frame after frame (six turns in a row),
it knows the game is in its 3D mode, and gives the red frame to the left eye and the cyan one to the right, each in grey
(made from its brightest colour, so the lens's colour is taken out and both eyes are equally bright). The 3D then works
without the flicker or the coloured lenses: in the headset, on a 3D TV, or with the anaglyph views. A few frames
after the game leaves its 3D mode, the picture goes back to both eyes, in colour.

| Game | System | What StereoStation does |
|---|---|---|
| 3-D WorldRunner | NES | the game's 3D is switched with Select: StereoStation keeps its 3D setting (`$2A`) on from the start; the red and blue frames go to each eye, in grey |
| Rad Racer | NES | the game's 3D is switched with Select during a race: StereoStation keeps it on during races (`$E0` while `$33` is 1), as for Highway Star; the red and blue frames go to each eye, in grey. Rad Racer II has no 3D and is left alone |
| Tobidase Daisakusen | Famicom Disk System | as 3-D WorldRunner, which it is: `$2A` kept on, the red and blue frames to each eye, in grey |

### Orb-3D: the Pulfrich effect

Orb-3D (NES) came with glasses that have a clear left lens and a dark right one, and nothing in the game is drawn twice.
It relies on the Pulfrich effect: the eye behind a dark lens gets less light, and the brain takes a little longer to see
a dim picture than a bright one, so the right eye sees everything a moment later than the left. Anything that moves
sideways is then in a slightly different place for each eye, and that difference reads as depth: moving one way it
stands out of the screen, moving the other way it sinks in. Orb-3D keeps its Orb swinging back and forth so that its
depth keeps changing.

StereoStation does in time what the lens did with light: the left eye sees the frame the game has just drawn and the
right eye the frame from two frames before (1/30 of a second), both at full brightness and in full colour. No dark lens
is needed, the delay is the same for every player (with real glasses it depends on the lens and the room's light), and
it works in the headset, on a 3D TV and with the anaglyph views.

### Every other game

Every other Master System, NES, Famicom and Famicom Disk System game runs as it always did, in 2D (the same picture in
both eyes in the headset). Disk System games ask for a disk side now and then: Mesen puts in the side the game asks for.

## The 3D views

Settings > Display > 3D view chooses how both eyes reach you:

| View | For | What you see |
|---|---|---|
| **PS VR2** (Settings > PS VR2) | a PS VR2 headset | each eye its own picture, on a screen floating in the dark |
| **2D** | any TV | the left eye's picture, flat |
| **Red/cyan glasses**, **Red/blue glasses** | anaglyph glasses | both eyes at once, in 3D |
| **3D TV** | a 3D TV or monitor in its side-by-side mode | both eyes side by side, each in its half of the screen |
| **Cross-eyed** | your own eyes | both side by side, the right eye's on the left: cross your eyes until they meet. Not recommended, as it strains the eyes |

With Use PS VR2 on, the 3D is the headset's: 3D view is locked and the TV shows the 2D picture. Turn Use PS VR2 off to
choose a TV view again.

**PS VR2**: turn on Settings > PS VR2 > Use PS VR2 (or on the first start's PS VR2 page). Whenever a headset is plugged
in and switched on, the game is in it, each eye on its own screen in the dark; the TV keeps showing the game. The screen
stays put in the room, in front of where you faced when the headset came on, so you can turn your head and look around
it; hold Options for a second to bring it in front of you again. Screen size (36 to 72 degrees wide), Distance (the
games' own 3D sits in front of and behind the screen) and Screen (Fixed in the room, or Follows your head) are beside
it. The shelf and the menus are in the headset too, the shelf's cases in 3D on black (Settings > PS VR2 > 3D shelf,
Background). Switch the headset off and the game carries on on the TV.

## What you need

- **A jailbroken PS5** with [etaHEN](https://github.com/etaHEN/etaHEN) and kstuff loaded.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, loaded at every boot: it puts StereoStation on the
  home screen from `/data/homebrew/PPSA98648/`.
- **An FTP client**, such as etaHEN's FTP server on port 2121 with FileZilla.
- **Your own games**, dumped from cartridges and disks you own: `.sms` (or `.bin`), `.nes` (or `.unf`), `.fds`, zipped
  or not.
- **For Famicom Disk System games only**: its BIOS, `disksys.rom`, in `/data/StereoStation/bios/`.
- **For the 3D**: a PS VR2 headset, a 3D TV or monitor with a side-by-side mode, or red/cyan or red/blue glasses.

> **No games, BIOS or other copyrighted data are included with StereoStation, and none will be provided.**

## Getting started

1. **Download** `StereoStation-PS5-v<version>.zip` from the [latest release](../../releases/latest) and extract it: it
   holds the `PPSA98648` folder.
2. **Install the app**: copy the `PPSA98648` folder to `/data/homebrew/` over FTP, then set its permissions to `777`
   (in FileZilla: right-click the folder → *File permissions* → `777`, recurse into subdirectories).
3. **Restart ShadowMountPlus** (or the console). StereoStation appears on the home screen.
4. **Start StereoStation once.** It creates its folders in `/data/StereoStation/` and opens a short setup, with its
   PS VR2 page.
5. **Add your games** to `/data/StereoStation/games/`, all together or in folders of your own, and `disksys.rom` to
   `/data/StereoStation/bios/` for Disk System games.
6. **Restart StereoStation.** The shelf opens with your games.

### Folders

```text
/data/homebrew/PPSA98648/     the app
/data/StereoStation/
├── games/                    your games, all together or in folders of your own
├── bios/                     disksys.rom, for Famicom Disk System games
├── saves/                    battery saves: <game>.sav
├── saves-export/             saves exported from the Saves screen (.sav)
├── import/                   .sav saves to import
├── states/                   save states
├── covers/                   your own cover images
├── logs/                     the session log (send it with bug reports)
└── StereoStation.ini         settings
```

Also read: on USB drives and extended storage (`/mnt/usb0` to `/mnt/usb7`, `/mnt/ext0`, `/mnt/ext1`) a `stereo/` or
`StereoStation/` folder (Settings > System > Games folder on drives), and the NFS shares of Settings > System > NFS
shares.

## The shelf

- **Each game in its own case, at its real size**: a Master System game in its snap case, an NES game in its cardboard
  box, a Famicom game in its smaller Japanese box, and a Disk System game in its clear case, the cover behind its
  front and the yellow disk at the bottom. When a game starts its cartridge comes out of its case or box; a Disk System
  case's front flips down to the disk inside.
- **Tabs**: All games, Recently played, Favorites, **Sega** (the Master System games), **Nintendo** (the NES, Famicom
  and Disk System games), and by region. L1 and R1 move between them.
- **Tidy names**: names in the TOSEC style, such as `Rad Racer (1987-10)(Nintendo)(US)`, show as `Rad Racer (US)`; a
  Disk System game counts as Japanese. Each game's tags say what it comes on: Master System cartridge, NES cartridge,
  Famicom cartridge or Disk System disk.
- **Your scraped art**: covers, box backs, screenshots, title screens and logos already scraped with
  [Skraper](https://www.skraper.net/), Skyscraper, ES-DE or RetroArch and kept beside your games are used on the cases
  and in each game's details (Settings > Library > Use scraped art beside games). StereoStation doesn't download art
  yet: scrape your games for their covers. The game's logo shows beside its name (Settings > Library > Game logos).

## Themes

Four of its own, and four shared ones:

| Theme | Look |
|---|---|
| **Stereo** (the default) | deep space and the logo's blue: the cases on a dark floor |
| **Anaglyph** | white paper and the glasses' red and cyan: light, the covers in a grid |
| **SegaScope** | the SegaScope glasses' black and the Master System's red: the cases on a glowing red grid |
| **Famicom 3D** | the Famicom's deep red and gold: the cases on stone |
| Arcade, Bubblegum, Midnight, Terminal | synthwave; candy colours; true black for OLED screens; green phosphor |

Each has its own font: Space Grotesk, Outfit, Tomorrow and Jura.

## Controls

| DualSense | Master System | NES and Famicom |
|---|---|---|
| D-pad (or the left stick) | D-pad | D-pad |
| Cross, Circle | 1, 2 | B, A |
| Create | | Select |
| Options | Pause (on the console) | Start |

**During a game**, hold the touchpad and press: R2 fast forward, Square screenshot, Triangle start/pause the timer,
Circle reset it. The game menu (save states, settings) opens with the buttons chosen in Settings > Controls > Game menu.
In the headset, hold Options for a second to bring the screen in front of you.

## Also in the app

- **Saves**: each game's battery save, written only when the game changes it, on a thread of its own so the game never
  waits on the storage. The Saves screen lists them, exports and imports them, and deletes them.
- **Save states**, fast forward, screenshots, a speedrun timer, per-game settings, profiles and play time.
- **Games on NFS servers**, on USB drives and extended storage, as well as on the console.
- **Settings from your phone**: every setting is also on a page in your phone's or computer's browser, on the same
  network (Settings > System > Settings from your phone).
- In English, French, Portuguese, Spanish and Japanese.

## Building from source

On Linux or WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # the build downloads the PS5's Vulkan driver with gh
git clone <this repository> StereoStation && cd StereoStation
SYSTEM=stereo tools/station/build-one.sh                 # -> dist/PPSA98648/ and StereoStation-PS5-v<version>.zip
```

The build clones Gearsystem (`~/Gearsystem`) and Mesen (`~/Mesen`) beside the repository, at the commits this release
was tested on. `tests/stereo_cores_test.c` runs both emulators on a PC and counts each eye's frames
(`tools/make-stereo-test-roms.py` makes two small test cartridges that flash a different colour in each eye).
[docs/STEREOSTATION-3D.md](docs/STEREOSTATION-3D.md) tells how each kind of 3D is found and where the code is.

## Credits

- **StereoStation-PS5**: JJBurtenshaw.
- **[Gearsystem](https://github.com/drhelius/Gearsystem)**, the Master System emulator, with its SegaScope 3-D Glasses
  support: Ignacio Sanchez (drhelius).
- **[Mesen](https://github.com/SourMesen/Mesen)**, the NES and Famicom emulator: Sour.
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, the interface: AngelXex.
- **PS VR2**: the headset library, hmd2, from [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr) by Papyszoo.
  In it: the headset's setup and frame submission from [PS5VR](https://github.com/theghostonline/PS5VR) (Husam Osman);
  the frame pacing from [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2) (theghostonline); and the eye
  buffers' tiled memory layout from [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan)'s CPU renderer
  (mpereiraesaa), which StereoStation's own eye drawing uses too.
- **Theme fonts**: Space Grotesk, Outfit, Tomorrow and Jura, SIL Open Font License 1.1.
- Third-party licences: [THIRD-PARTY.txt](systems/stereo/THIRD-PARTY.txt).
