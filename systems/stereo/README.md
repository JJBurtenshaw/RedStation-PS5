<!-- StereoStation's README: the README.md of the StereoStation repository (release-station.sh copies it there; its paths
     are from the repository's root). Its translations, systems/stereo/docs/README.*.md, follow it: change them with
     it. -->
<p align="center"><img src="systems/stereo/art/stereostation-logo.png" width="240" alt="StereoStation logo"></p>

# StereoStation-PS5

**The 3D games of the Master System, the NES and the arcade, in 3D on jailbroken PS5, made for PS VR2**, by
JJBurtenshaw.

English · [Français](systems/stereo/docs/README.fr.md) · [Português](systems/stereo/docs/README.pt.md) ·
[Español](systems/stereo/docs/README.es.md) · [日本語](systems/stereo/docs/README.ja.md)

StereoStation runs [Gearsystem](https://github.com/drhelius/Gearsystem) (Master System),
[Mesen](https://github.com/SourMesen/Mesen) (NES, Famicom and Famicom Disk System) and
[MAME](https://www.mamedev.org/) (arcade) inside the interface of
[SwanStationPS5](https://github.com/darkxex/SwanStationPS5) by AngelXex.

In the late 1980s, Sega and Nintendo both sold
3D glasses for their consoles, and a few American NES games came with red and blue glasses or one dark lens. In the
arcades, four games had their 3D built into the cabinet: a viewer or glasses with shutters, or two monitors and a
mirror. StereoStation was made for the PS VR2 and tested with it: put the headset on and all of these games are in 3D
in front of you, without the flicker or the coloured lenses. Without a headset, they play on a 3D TV, with anaglyph
glasses, or in 2D on any TV. StereoStation plays these 3D games only: it isn't a general Master System, NES or arcade emulator.

## Accuracy first

StereoStation is built to play games as the consoles and cabinets do:

- **Three accurate emulators**: Gearsystem by Ignacio Sanchez for the Master System, Mesen by Sour for the NES, the
  Famicom and the Famicom Disk System, and MAME by MAMEdev for the arcade games.
- **The games' own 3D**: nothing is added or guessed. The left eye sees exactly what the game drew for the left eye, and
  the right eye what it drew for the right.
- **No frames lost**: the original glasses switched eyes 60 times a second. StereoStation shows every frame to the eye
  it was meant for.
- **The emulators barely changed**: Gearsystem's own SegaScope support is used as it is. Mesen has one small addition,
  so it can say which eye each Famicom 3D frame is for (`cores/mesen/patches/`). MAME already knows each arcade
  game's shutters: it gets each game's 3D switch on by default, and Wyvern F-0's two monitors drawn apart
  (`cores/mame/patches/`).

## Made for PS VR2

StereoStation was designed around the PS VR2 and tested with it (firmware 13.40):

- **Real 3D, the way the glasses meant it**: the game on a big screen in the dark, in 3D.
- **Easy to start**: turn on Settings > PS VR2 > Use PS VR2 (or on the first start's PS VR2 page). Whenever the headset
  is plugged in and switched on, the game is in it. The TV keeps showing the game in 2D.
- **A screen fixed in the room**: look around it as you like. Hold Options for a second to bring it back in front of you.
- **Your size and distance**: Screen size (36 to 72 degrees wide), Distance (1, 2 or 4 m) and Screen (fixed in the room,
  or following your head).
- **Eye alignment** (Settings > Display): if a game's background looks doubled, move the slider from the game menu until
  it lines up. Each game keeps its own.
- **The whole app in the headset**: the shelf and the menus are there too, the game cases in 3D (Settings > PS VR2 >
  3D shelf, Background).
- **Switch the headset off** and the game carries on on the TV.
- **Firmware**: the headset works on firmware 5.50 to 13.60. On other firmware, or with no headset, the game plays on
  the TV as usual.

## What's new

The interface's latest round of improvements, shared by every Station app:

- **Brazilian Portuguese** throughout: the Portuguese translation is Português (Brasil), every line reread (tela,
  console, arquivo, controle, salvar).
- **Drives' free space** shows on consoles where it read nothing before: it's read again through the system's own file
  calls, and never guessed.
- **Settings > Library**: Background and Sort by sit with Theme, in the Shelf group at the top.
- **One interface for every app**: this app's interface is the one every Station app shares, also used as the shelf of a
  Supermodel (Sega Model 3) port in progress, so every app gets the same fixes.

## How the 3D glasses worked

<p align="center">
  <img src="systems/stereo/docs/shutter-glasses.svg" width="85%" alt="How LCD shutter glasses work: the TV shows the left eye's picture while the right lens is dark, then the right eye's picture while the left lens is dark">
</p>

- **Two pictures, one screen**: a 3D game draws each scene twice, once for each eye, from slightly different angles,
  and shows them one after the other: left, right, left, right, one per television field, 60 fields a second (50 on
  European TVs).
- **Lenses that turn dark**: each lens of the glasses is a small LCD panel. Sent a voltage, it goes black; without one,
  it's clear.
- **In step with the game**: the game tells the glasses which picture is on screen. The SegaScope plugs into the
  Master System's card slot, the Famicom 3D System into the Famicom's expansion port. The arcade games had their
  shutters built into the cabinet. While the left eye's picture is
  showing, the right lens is dark, and the other way round.
- **The brain does the rest**: each eye only ever sees its own picture, and the brain joins the two into one picture
  with depth.
- **The catch**: each eye sees only 30 fields a second (25 in Europe), with black in between, so the picture flickers.
  In a PS VR2 headset, StereoStation shows both pictures at once, one to each eye, so there's no flicker.

## Supported 3D games

These are all the 3D games released for these consoles, and the arcade's that used shutters or mirrors:

- **Found by file name**: keep the game's title in its file's name, for example `Rad Racer (USA).nes` or
  `Highway Star (Japan).nes`, and MAME's names for the arcade zips (`subroc3d.zip`). Only these games are listed on
  the shelf; any other game in the folder is left out.
- **3D from the start**: some games start in 2D and wait for you to switch 3D on with a button. StereoStation switches it
  on for you.

### Master System: SegaScope 3-D Glasses

| Game | What StereoStation does |
|---|---|
| Blade Eagle 3-D | Nothing extra: it's 3D from the start |
| Maze Hunter 3-D | Nothing extra: it's 3D from the start |
| Out Run 3-D | Nothing extra: it's 3D from the start |
| Poseidon Wars 3-D | Nothing extra: it's 3D from the start |
| Space Harrier 3-D | Nothing extra: it's 3D from the start |
| Zaxxon 3-D | Nothing extra: it's 3D from the start |
| Missile Defense 3-D | It's 3D from the start. It's played with Sega's Light Phaser gun: StereoStation plugs one in for you, aimed by tilting the controller (see *Light Phaser*, below) |
| Line of Fire | Its 3D mode is hidden: you hold buttons 1 and 2 as the console starts. StereoStation does this for you, so don't press anything until the title screen |

### Famicom: Famicom 3D System

| Game | System | What StereoStation does |
|---|---|---|
| Attack Animal Gakuen | Famicom | Nothing extra: it's 3D from the start |
| Cosmic Epsilon | Famicom | Nothing extra: it's 3D from the start |
| Falsion | Disk System | Nothing extra: 3D is already chosen on the title screen |
| Highway Star (Japan's Rad Racer) | Famicom | Turns the game's 3D on during races. It stays off on the menus and the course map, which look wrong in 3D |
| JJ (Tobidase Daisakusen Part II) | Famicom | Turns the game's 3D on from the start |
| Famicom Grand Prix II: 3D Hot Rally | Disk System | Turns the game's 3D on. The game draws its status bar for the right eye only, so StereoStation copies it to the left eye |
| Fuuun Shourin Ken: Ankoku no Maou | Disk System | Turns the game's 3D on from the start (normally you hold A while pressing Start on the title screen) |

### NES and Disk System: red and blue glasses

- **How they work**: these games show a red picture for the left eye and a blue one for the right, one after the other.
- **What StereoStation does**: it sends the red frames to the left eye and the blue frames to the right, both in grey.
  You get the 3D without the flicker or the coloured lenses.
- **Back to colour**: when the game leaves its 3D mode, the picture goes back to normal.

| Game | System | What StereoStation does |
|---|---|---|
| 3-D WorldRunner | NES | Turns the game's 3D on from the start, and splits the red and blue frames |
| Rad Racer | NES | Turns the game's 3D on during races (as for Highway Star), and splits the red and blue frames. Rad Racer II has no 3D and is left alone |
| Tobidase Daisakusen | Disk System | The Japanese 3-D WorldRunner: the same |

### Orb-3D (NES): the Pulfrich effect

- **How it works**: Orb-3D came with glasses that had one clear lens and one dark lens. The dark lens makes that eye see
  everything a split second late, so anything moving sideways seems nearer or further away.
- **What StereoStation does**: the same without the dark lens. The right eye sees the picture from two frames earlier
  (1/30 of a second), and both eyes get the full, bright picture.

### Arcade: shutter glasses and a mirror

Four arcade games were made in 3D. They play through a third emulator, [MAME](https://www.mamedev.org/) (0.289), built
with just these four games.

| Game | Zip | Its 3D | What StereoStation does |
|---|---|---|---|
| SubRoc-3D (Sega, 1982) | `subroc3d.zip` | A periscope viewer on the cabinet, its shutters in step with the screen | Each frame to the eye the game drew it for; the game's 3D setting on |
| 3-D Thunder Ceptor II (Namco, 1986) | `tceptor2.zip`, with `tceptor.zip` beside it | LCD shutter goggles on the cabinet | The same |
| Continental Circus (Taito, 1987) | `contcirc.zip`, `contcircu.zip`, `contcircua.zip`, `contcircj.zip` | LCD shutter glasses on the cabinet | The same, once a race starts |
| Wyvern F-0 (Taito, 1985) | `wyvernf0.zip`, `wyvernf0a.zip` | Two monitors mixed by a half-silvered mirror: the ground on one, your jet and the air's enemies floating over it on the other | Draws the two monitors apart and puts the air's layer nearer, as in the cabinet |

- **The zips**: MAME 0.289's sets, with MAME's names, as above.
- **One game per title**: a game's other ROM sets (Continental Circus's World, USA and Japan sets) are one game on the
  shelf. As it starts, a menu asks which version, on the World or USA set.
- **SubRoc-3D's sounds are samples**: put MAME's `subroc3d.zip` samples set in a `samples` folder beside the game's zip
  (or in `/data/StereoStation/samples/`). Without it the game is silent.
- **On the shelf**: an Arcade tab, each game on a poster (its flyer), and its cabinet when you start it, if your scraped
  art has one.
- **Controls**: a tap of the touchpad inserts a coin, Options is Start. Continental Circus steers with the left stick,
  R2 accelerates and L2 brakes.

## Highlights

- **3D without a headset too** (Settings > Display > 3D view): red/cyan or red/blue glasses, a 3D TV's side-by-side
  mode, cross-eyed viewing (not recommended: it strains the eyes), or 2D on any TV.
- **A shelf of real cases** in 3D, each at its real size: Master System snap cases, NES cardboard boxes, the smaller
  Famicom boxes, and the Disk System's clear cases with the yellow disk inside. When a game starts, its cartridge slides
  out, or the Disk System case flips open. The arcade games stand as posters, their flyers.
- **The Light Phaser** for Missile Defense 3-D, aimed by tilting the controller, its crosshair in the headset too.
- **Tabs**: Sega, Nintendo, Arcade, and by region; the chosen tab says how many games it has.
- **Each game's details**: who made it and when, its system, its kind of 3D, and a few lines about it.
- **Fast disk loading**: Disk System loading screens and disk changes go by about ten times faster.
- **Disk saves**: what Disk System games write to their disks (3D Hot Rally's best times) is kept by itself, as
  `<game>.ips` in the saves folder. None of the 3D cartridges has a battery save.
- **Save states**, fast forward, screenshots, a speedrun timer, per-game settings, profiles and play time.
- **Games on NFS servers**, on USB drives and extended storage, as well as on the console.
- In English, French, Brazilian Portuguese, Spanish and Japanese.

## Also in the app

- **Your scraped art**: covers, box backs, screenshots, title screens and logos already scraped with Skraper,
  Skyscraper, ES-DE or RetroArch, beside your games, are used on the cases and in each game's details (Settings >
  Library > Use scraped art beside games) (see *Covers: scrape your games with Skraper*).
- **Covers downloaded**: box art, title screens and gameplay pictures from libretro-thumbnails, for whatever your
  scraped art doesn't have (see *Covers*).
- **Tidy names**: the tags in a file's name are left out, so `Highway Star (Japan) (En) (Famicom 3D System)` and
  `Rad Racer (1987-10)(Nintendo)(US)` show as `Highway Star` and `Rad Racer`. The region is shown below the name; for
  a file named without one, it's the region the game came out in.
- **Settings from your phone**: every setting is also on a page in your phone's or computer's browser, on the same
  network (turn it on in Settings > System > Settings from your phone, and scan its QR code); the first start's setup
  can be done from there too, a page at a time (each ends with Continue, the last with Done). A new NFS share
  starts with your last one's server and folder, as on the console.
- **Eight themes**: StereoStation's own four (Stereo, deep space and the logo's blue; Anaglyph, light, red and cyan;
  SegaScope, black and red on a glowing grid; Famicom 3D, deep red and gold, on stone) and Arcade, Bubblegum, Midnight
  and Terminal, each with its own colours, fonts and shelf.

## What you need

- **A jailbroken PS5** with [etaHEN](https://github.com/etaHEN/etaHEN) and kstuff loaded.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, loaded at every boot: it puts StereoStation on the
  home screen from `/data/homebrew/PPSA98648/`.
- **An FTP client**, such as etaHEN's FTP server on port 2121 with FileZilla.
- **Your own games**, dumped from cartridges, disks and arcade boards you own: `.sms` (or `.bin`), `.nes` (or `.unf`)
  and `.fds`, zipped or not, and the arcade games as MAME 0.289's zips.
- **A PS VR2 headset**, for the 3D it was made for (or a 3D TV, or anaglyph glasses).
- **For Disk System games, the Disk System BIOS**, dumped from your own: `disksys.rom`. Master System, NES and Famicom
  games need none.

> **No BIOS, games or other copyrighted data are included with StereoStation, and none will be provided.**

## BIOS files

Put it in `/data/StereoStation/bios/`:

| | File | For |
|---|---|---|
| **Required** for Disk System games | `disksys.rom` (the Famicom Disk System's BIOS, 8 KB) | Famicom Disk System games (`.fds`) |

## Getting started

1. **Download** `StereoStation-PS5-v<version>.zip` (for example `StereoStation-PS5-v0.1.0.zip`) from the
   [latest release](../../releases/latest) and extract it: it holds the `PPSA98648` folder.
2. **Install the app**: copy the `PPSA98648` folder to `/data/homebrew/` over FTP, then set its permissions to `777`
   (in FileZilla: right-click the folder → *File permissions* → `777`, recurse into subdirectories). Without this, the PS5
   says *"Can't start the game or app"* (CE-107750-0).
3. **Restart ShadowMountPlus** (or the console). StereoStation appears on the home screen.
4. **Start StereoStation once.** It creates its folders in `/data/StereoStation/` and opens a short setup: the language,
   the PS VR2 page, then either the whole setup from your phone's or computer's browser (scan the QR code it shows, then
   *Finished setting up*) or the setup's pages one at a time on the console. Pressing Cross through every page keeps
   the usual choices.
5. **Add the Disk System BIOS** (for Disk System games) to `/data/StereoStation/bios/`, as `disksys.rom`.
6. **Add your games** to `/data/StereoStation/games/`, all together or in folders of your own:
   ```text
   /data/StereoStation/games/Space Harrier 3-D (USA, Europe).sms
   /data/StereoStation/games/Rad Racer (USA).nes
   /data/StereoStation/games/Tobidase Daisakusen (Japan).fds
   /data/StereoStation/games/subroc3d.zip
   ```
7. **Restart StereoStation.** The shelf opens with your games, and their covers are downloaded. Better still: scrape
   them with Skraper for their real box art (*Covers: scrape your games with Skraper*, below).

### Folders

```text
/data/homebrew/PPSA98648/     the app
/data/StereoStation/
├── games/                    your games, all together or in folders of your own
├── bios/                     disksys.rom, for Disk System games
├── samples/                  subroc3d.zip, SubRoc-3D's samples, if not beside the game
├── saves/                    Disk System games' writes to their disks: <game>.ips
├── states/                   save states
├── covers/                   your own cover images
├── logs/                     the session log (send it with bug reports)
└── StereoStation.ini         settings
```

Also read: on USB drives and extended storage (`/mnt/usb0` to `/mnt/usb7`, `/mnt/ext0`, `/mnt/ext1`) a `stereo/` or
`StereoStation/` folder, and the NFS shares of Settings > System > NFS
shares.
Settings > System > Games folders adds folders of your own, by their full path: `/data/roms` on the console or
`/mnt/usb0/roms/stereo` on one drive, for example (up to 8).

## Covers: scrape your games with Skraper

Your games look their best with real box art, so if you can, scrape them with [Skraper](https://www.skraper.net/) (art
from [ScreenScraper](https://www.screenscraper.fr/)) and keep its `media` folder beside your games: in the games'
folder, or the one above it. StereoStation uses it before anything it downloads, with downloads off too, from the
console, a drive or an NFS share (Settings > Library > Use scraped art beside games, on by default). Select these media
in Skraper (shown here for OutRun). Skraper's folder names don't always say what they hold, so the table below gives the
folder each one is saved in and where StereoStation uses it.

<p align="center">
  <img src="docs/screenshots/skraper-media.png" width="100%" alt="Skraper's media for OutRun: Box 2D, Box 2D (back), Box 2D (side), Support, Screenshot, Title screenshot and Wheel">
</p>

Set Skraper's image size to fit 1920×1080, keeping the ratio. Big box scans then come down to 1080 pixels high, the
most StereoStation uses, and smaller pictures stay as they are on ScreenScraper (they are never enlarged).

<p align="center">
  <img src="docs/screenshots/skraper-resize.png" width="63%" alt="Skraper's image size: Resize width to 1920, Resize height to 1080, Keep image ratio">
</p>

| In Skraper | Folder in `media` | What's in it | Where it shows |
|---|---|---|---|
| Box 2D | `box2dfront` (or `covers`), or `images` in Skraper's Recalbox layout (beside a `mix` folder, or named with a checksum) | box fronts (an arcade game's flyer) | the front of each case on the shelf (an arcade game's poster) |
| Box 2D (back), Box 2D (side) | `boxes` (or `box2dback`, `box2dside`, `box2dtop`) | box backs and sides | L3 turns a case round to its back; the side goes down its spine (Settings > Library > Box backs, Spines) |
| Support | `support` | **cartridge and disk scans** (an arcade game's cabinet) | the cartridge that comes out of the case when a game starts (an arcade game's cabinet, as it starts or with Show cabinet) |
| Screenshot | `screenshot` | gameplay screenshots | a game's details |
| Title screenshot | `screenshottitle` (or `sstitle`) | title screens | a game's details |
| Wheel | `wheels` (or `wheel`) | logos | beside the selected game's name (Settings > Library > Game logos) |

ES-DE's folders (`covers`, `backcovers`, `physicalmedia`, `screenshots`, `titlescreens`, `marquees`) and RetroArch's
(`Named_Boxarts`, `Named_Snaps`, `Named_Titles`) work too. Anything missing is downloaded from libretro-thumbnails when
Settings > Library > Download missing covers is on: the Master System's, the NES's (the Famicom's cartridges too), the
Disk System's, and the arcade flyers.

## Controls

| DualSense | Master System | NES and Famicom |
|---|---|---|
| D-pad (and the left stick, if Left stick as D-pad is on) | D-pad | D-pad |
| Cross, Circle | 1, 2 | B, A |
| Touchpad (a tap) | Pause (on the console) | Select |
| Options | 1 (the games start with it) | Start |

**Light Phaser:** Missile Defense 3-D gets the gun by itself (Settings > Controls > Light gun).
Point the DualSense at the screen to aim (motion sensor), R2 fires, hold L2 or Square to aim off the screen, R3
re-centres the aim. The crosshair is drawn into the game's picture, so it shows in the headset too.

**Arcade games:** a tap of the touchpad inserts a coin, Options is Start, Cross and Circle are the game's buttons 1 and 2.
Continental Circus steers with the left stick, R2 accelerates and L2 brakes.

**During a game**, hold the touchpad and press: R2 fast forward, Square screenshot, Triangle start/pause the timer, Circle
reset it. The game menu (save states, settings) opens with the buttons chosen in Settings > Controls > Game menu:
touchpad + R3, L3 + R3 or Options + touchpad. In the headset, hold Options for a second to bring the screen in front of
you.

## Settings worth knowing

- **Settings > PS VR2**: Use PS VR2, the screen's size and distance, fixed in the room or following your head, the 3D
  shelf and its background.
- **Settings > Display**: the 3D view on the TV (2D, red/cyan, red/blue, 3D TV, cross-eyed), and Eye alignment, per
  game, for a background that looks doubled.
- **Settings > System**: Fast disk loading (on by default), the NFS shares.
- **Settings > Controls**: the Light Phaser (Automatic, on, or off) and its crosshair.
- **Settings > Library**: the game logos, box backs, the cartridge animation.
- **Per game**: press the left and right triggers at the top of Settings to change a setting for one game only.
- **Settings > System > Reset to Factory Settings**: every setting back to how it was when StereoStation was installed,
  and every game's own settings removed (your games, saves and save states stay). It asks first. After an update
  your settings are kept; this is the way back if something goes wrong.

## Known limitations

- The headset needs a firmware from 5.50 to 13.60 (tested on 13.40). On other firmware, the game plays on the TV.
- The 3D games are found by their file names: a game renamed without its title isn't listed (the arcade games: by
  their zips' names).
- No cheats, rewind or run-ahead yet.
- Save states belong to the emulator version that made them: states from another StereoStation version may not load.
  Saves always carry over.

## Building from source

On Linux or WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # the build downloads the PS5's Vulkan driver with gh
git clone <this repository> StereoStation && cd StereoStation
SYSTEM=stereo tools/station/build-one.sh                 # -> dist/PPSA98648/ and StereoStation-PS5-v<version>.zip
```

The build clones Gearsystem (`~/Gearsystem`), Mesen (`~/Mesen`) and MAME (`~/MAME`, libretro's) beside the repository
at the commits this release was tested on, and builds just the drivers of the four arcade games from MAME
(`tools/build-mame.sh`, about 1000 files: it takes a while). `tests/stereo_cores_test.c` runs Gearsystem and Mesen on a
PC and counts each eye's frames; `tests/mame_stereo_test.c` does the same for the arcade games.
[`docs/STEREOSTATION-3D.md`](docs/STEREOSTATION-3D.md) explains how each kind of 3D works in the code.

## Credits

- **StereoStation-PS5**: JJBurtenshaw.
- **[Gearsystem](https://github.com/drhelius/Gearsystem)**, the Master System emulator, with its SegaScope 3-D Glasses
  support: Ignacio Sanchez (drhelius).
- **[Mesen](https://github.com/SourMesen/Mesen)**, the NES and Famicom emulator: Sour.
- **[MAME](https://www.mamedev.org/)** ([libretro's](https://github.com/libretro/mame)), the arcade emulator: the MAME
  team, under the GPL (version 2 or later).
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, the interface: AngelXex.
- **PS VR2**: the headset library, hmd2, from [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr) by Papyszoo.
  In it: the headset's setup and frame submission from [PS5VR](https://github.com/theghostonline/PS5VR) (Husam Osman);
  the frame pacing from [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2) (theghostonline); and the eye
  buffers' tiled memory layout from [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan)'s CPU renderer
  (mpereiraesaa), which StereoStation's own eye drawing uses too.
- **Theme fonts**: Space Grotesk, Outfit, Tomorrow and Jura, SIL Open Font License 1.1.
- Everything else, with its licence: [`systems/stereo/THIRD-PARTY.txt`](systems/stereo/THIRD-PARTY.txt).

**Made with AI.** StereoStation's changes to SwanStationPS5 were written with Anthropic's Claude, directed and tested on
a PS5 and a PS VR2 by JJBurtenshaw. The logo and the home screen background were made with AI image generation.

## Legal

StereoStation is free software under the GNU General Public License v3 or later ([`LICENSE`](LICENSE)), as are
Gearsystem, Mesen and SwanStationPS5; MAME is under the GPL v2 or later. No BIOS or game is included: use dumps of your
own. It is not affiliated with Sega, Nintendo, Namco, Taito or Sony. Sega, Master System and SegaScope are trademarks
of Sega; Nintendo, NES, Famicom and Famicom Disk System are trademarks of Nintendo; Namco is a trademark of Bandai Namco
Entertainment; Taito is a trademark of Taito Corporation; PlayStation, PS5 and PS VR2 are trademarks of Sony
Interactive Entertainment.
