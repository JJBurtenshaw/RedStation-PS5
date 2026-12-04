<!-- StereoStation's README: the README.md of the StereoStation repository (release-station.sh copies it there; its paths
     are from the repository's root). -->
<p align="center"><img src="systems/stereo/art/stereostation-logo.png" width="240" alt="StereoStation logo"></p>

# StereoStation-PS5

**Play the Master System's and NES's 3D games in real 3D on a jailbroken PS5**, by JJBurtenshaw.

[Français](systems/stereo/docs/README.fr.md) · [Português](systems/stereo/docs/README.pt.md) ·
[Español](systems/stereo/docs/README.es.md) · [日本語](systems/stereo/docs/README.ja.md)

- **The games:** in the late 1980s, Sega sold the SegaScope 3-D Glasses for the Master System, and Nintendo sold the
  Famicom 3D System in Japan. A few American NES games used red and blue glasses, or one dark lens, instead.
- **Where you see the 3D:** in a PS VR2 headset, on a 3D TV, or with red/cyan or red/blue glasses. On a normal TV the
  games play in 2D.
- **The emulators:** [Gearsystem](https://github.com/drhelius/Gearsystem) (Master System) and
  [Mesen](https://github.com/SourMesen/Mesen) (NES, Famicom and Famicom Disk System), both accurate.
- **The interface:** [SwanStationPS5](https://github.com/darkxex/SwanStationPS5) by AngelXex.
- **Other games:** every other Master System and NES game works too, in 2D.

> **Version 0.1: early release.** The 3D games below are tested on a PC. Testing on the PS5 and on PS VR2 is ongoing.

## Accuracy first

- **The 3D is the game's own.** StereoStation doesn't add depth or guess it. The left eye sees exactly what the game drew
  for the left eye, and the right eye what it drew for the right.
- **No frames lost.** The original glasses switched eyes 60 times a second. StereoStation shows every frame to the eye it
  was meant for.
- **Accurate emulators, barely changed.** Gearsystem's own SegaScope support is used as it is. Mesen has one small
  addition so it can report which eye each Famicom 3D frame is for (`cores/mesen/patches/`).

## Supported 3D games

These are all the 3D games made for these consoles up to 1991.

- StereoStation recognises them by file name, so keep the game's title in the name, for example `Rad Racer (USA).nes`
  or `Highway Star (Japan).nes`.
- Some games start in 2D and expect you to switch 3D on with a button. StereoStation switches it on for you, so they all
  play in 3D straight away.

### Master System (SegaScope 3-D Glasses)

| Game | What StereoStation does |
|---|---|
| Blade Eagle 3-D | Nothing extra: it's 3D from the start |
| Maze Hunter 3-D | Nothing extra: it's 3D from the start |
| Out Run 3-D | Nothing extra: it's 3D from the start |
| Poseidon Wars 3-D | Nothing extra: it's 3D from the start |
| Space Harrier 3-D | Nothing extra: it's 3D from the start |
| Zaxxon 3-D | Nothing extra: it's 3D from the start |
| Missile Defense 3-D | It's 3D from the start, but it needs the Light Phaser gun, which isn't supported yet. You can watch it but not play it |
| Line of Fire | Its 3D mode is hidden: you hold buttons 1 and 2 while the console starts. StereoStation does this for you, so don't press anything until the title screen appears |

- All Master System games also have the blank strip on the left of the screen hidden, and are shown in 4:3.

### Famicom (Famicom 3D System)

| Game | System | What StereoStation does |
|---|---|---|
| Attack Animal Gakuen | Famicom | Nothing extra: it's 3D from the start |
| Cosmic Epsilon | Famicom | Nothing extra: it's 3D from the start |
| Falsion | Disk System | Nothing extra: 3D is already selected on the title screen |
| Highway Star (Japan's Rad Racer) | Famicom | Turns the game's 3D on during races. It's left off on the menus and the course map, which look wrong in 3D |
| JJ (Tobidase Daisakusen Part II) | Famicom | Turns the game's 3D on from the start |
| Famicom Grand Prix II: 3D Hot Rally | Disk System | Turns the game's 3D on. The game only draws its status bar for the right eye, so StereoStation copies it to the left eye too |
| Fuuun Shourin Ken: Ankoku no Maou | Disk System | Turns the game's 3D on from the start (normally you hold A while pressing Start on the title screen) |

### NES and Disk System (red and blue glasses)

- These games show a red picture for the left eye and a blue one for the right, one after the other.
- StereoStation spots this and sends the red frames to the left eye and the blue frames to the right, both in grey.
- You get the 3D without the flicker or the coloured glasses.
- When the game leaves its 3D mode, the picture goes back to normal colour.

| Game | System | What StereoStation does |
|---|---|---|
| 3-D WorldRunner | NES | Turns the game's 3D on from the start, and splits the red and blue frames |
| Rad Racer | NES | Turns the game's 3D on during races (as for Highway Star), and splits the red and blue frames. Rad Racer II has no 3D and is left alone |
| Tobidase Daisakusen | Disk System | The Japanese 3-D WorldRunner: the same as above |

### Orb-3D (NES): the Pulfrich effect

- Orb-3D came with glasses that had one clear lens and one dark lens. The game itself is flat.
- The dark lens makes that eye see everything a split second late, so anything moving sideways seems to be at a
  different depth.
- StereoStation creates the same effect without the dark lens: the right eye sees the picture from two frames earlier
  (1/30 of a second).
- Both eyes get the full, bright picture.

### Every other game

- All other Master System, NES, Famicom and Disk System games play normally, in 2D.

## Watching in 3D

Choose how you see the 3D in **Settings > Display > 3D view**:

| 3D view | Use it with | What you see |
|---|---|---|
| **PS VR2** (Settings > PS VR2) | a PS VR2 headset | the game in 3D on a big screen in front of you |
| **2D** | any TV | the game, flat |
| **Red/cyan glasses**, **Red/blue glasses** | anaglyph glasses | the game in 3D |
| **3D TV** | a 3D TV or monitor in side-by-side mode | the game in 3D |
| **Cross-eyed** | no glasses | two pictures side by side: cross your eyes until they overlap. Not recommended, as it strains your eyes |

### Using PS VR2

- **Turn it on:** Settings > PS VR2 > Use PS VR2 (or on the PS VR2 page the first time you start the app).
- **Then:** whenever the headset is plugged in and switched on, the game shows in it.
- **The TV** keeps showing the game in 2D. The 3D view setting is locked until you turn Use PS VR2 off.
- **The screen** stays in place in the room, so you can look around it. Hold **Options** for a second to bring it back
  in front of you.
- **Screen size, Distance and Screen** (fixed in the room, or following your head) are in the same settings.
- **The shelf and the menus** show in the headset too, with the game cases in 3D.
- **Switch the headset off** and the game carries on on the TV.
- **Firmware:** the headset works on firmware 5.50 to 13.60 (tested on 13.40). On other firmware, the game shows on the
  TV as usual.

### If the background looks doubled

- Open the game menu while playing and go to **Settings > Display > Eye alignment**.
- Move the slider until the background lines up.
- Each game remembers its own setting.

## What you need

- **A jailbroken PS5** with [etaHEN](https://github.com/etaHEN/etaHEN) and kstuff loaded.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, loaded at every boot. It puts StereoStation on the
  home screen.
- **An FTP client**, such as FileZilla, connected to etaHEN's FTP server (port 2121).
- **Your own games**, dumped from cartridges and disks you own: `.sms` or `.bin` (Master System), `.nes` or `.unf` (NES
  and Famicom), `.fds` (Disk System). Zipped or not.
- **For Disk System games only**: the Disk System BIOS, `disksys.rom`.
- **For 3D**: a PS VR2 headset, a 3D TV or monitor with side-by-side mode, or red/cyan or red/blue glasses.

> **No games, BIOS or other copyrighted files come with StereoStation, and none will be provided.**

## Installing

1. **Download** `StereoStation-PS5-v<version>.zip` from the [latest release](../../releases/latest) and unzip it. Inside
   is a folder called `PPSA98648`.
2. **Copy the `PPSA98648` folder** to `/data/homebrew/` on the PS5 over FTP.
3. **Set the folder's permissions to `777`.** In FileZilla: right-click the folder, choose *File permissions*, enter
   `777`, and tick the option to apply it to subfolders.
4. **Restart ShadowMountPlus** (or the console). StereoStation appears on the home screen.
5. **Start StereoStation once.** It creates its folders in `/data/StereoStation/` and walks you through a short setup.
6. **Copy your games** into `/data/StereoStation/games/`. You can use subfolders. For Disk System games, also copy
   `disksys.rom` into `/data/StereoStation/bios/`.
7. **Restart StereoStation.** Your games are on the shelf.

- **Other places for games:** a USB drive or extended storage, in a folder called `StereoStation` or `stereo`, or a
  network share (Settings > System > NFS shares).

### Folders

```text
/data/homebrew/PPSA98648/     the app
/data/StereoStation/
├── games/                    your games
├── bios/                     disksys.rom, for Disk System games
├── saves/                    save files
├── saves-export/             saves exported from the Saves screen
├── import/                   .sav files to import
├── states/                   save states
├── covers/                   your own cover pictures
├── logs/                     the log (send it with bug reports)
└── StereoStation.ini         settings
```

## Controls

| DualSense | Master System | NES and Famicom |
|---|---|---|
| D-pad (or left stick) | D-pad | D-pad |
| Cross, Circle | 1, 2 | B, A |
| Create | Pause | Select |
| Options | 1 (to start a game) | Start |

- **During a game**, hold the touchpad and press:
  - R2: fast forward
  - Square: screenshot
  - Triangle: start or pause the speedrun timer; Circle: reset it
- **The game menu** (save states, settings) opens with the buttons set in Settings > Controls > Game menu.
- **In the headset**, hold Options for a second to bring the screen back in front of you.

## Useful settings

- **Eye alignment** (Settings > Display): fixes a doubled-looking background. Set it per game from the game menu.
- **Fast disk loading** (Settings > System, on by default): Disk System loading screens and disk changes go by about ten
  times faster.
- **Game logos** (Settings > Library): shows the game's logo next to its name.

## The shelf

- **Every game in its real case, at its real size**: Master System games in snap cases, NES games in cardboard boxes,
  Famicom games in the smaller Japanese boxes, and Disk System games in clear cases with the yellow disk inside. When you
  start a game, the cartridge slides out (or the Disk System case flips open).
- **Tabs**: All games, Recently played, Favorites, **Sega**, **Nintendo**, and one per region. Switch with L1 and R1.
- **Clean names**: long file names like `Rad Racer (1987-10)(Nintendo)(US)` show as `Rad Racer (US)`.
- **Box art**: StereoStation doesn't download covers yet. If you scrape your games with
  [Skraper](https://www.skraper.net/) (or Skyscraper, ES-DE or RetroArch) and keep the pictures next to your games, it
  uses the covers, box backs, screenshots, title screens and logos.

## Themes

| Theme | Look |
|---|---|
| **Stereo** (default) | dark blue space, the cases on a dark floor |
| **Anaglyph** | light: white with red and cyan, covers in a grid |
| **SegaScope** | black and red, the cases on a glowing red grid |
| **Famicom 3D** | deep red and gold, the cases on stone |
| Arcade, Bubblegum, Midnight, Terminal | synthwave, candy colours, pure black for OLED screens, green-screen terminal |

## Saves

- **None of the 3D games** uses a save battery.
- **Disk System games** can save to their own disk, and some keep high scores or best times that way. These are kept in
  the `saves` folder as `<game>.ips`, and put back on the disk the next time you play.
- **Save states** work in every game.
- **Other games** with a save battery save to `<game>.sav` in the `saves` folder. The Saves screen can export, import
  and delete them.

## Also in the app

- Save states, fast forward, screenshots, a speedrun timer, per-game settings, profiles, and play time.
- Games on network shares, USB drives and extended storage, as well as on the console.
- Change any setting from your phone's or computer's browser (Settings > System > Settings from your phone).
- English, French, Portuguese, Spanish and Japanese.

## Building from source

On Linux or WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # the build downloads the PS5's Vulkan driver with gh
git clone <this repository> StereoStation && cd StereoStation
SYSTEM=stereo tools/station/build-one.sh                 # -> dist/PPSA98648/ and StereoStation-PS5-v<version>.zip
```

- The build downloads Gearsystem (`~/Gearsystem`) and Mesen (`~/Mesen`) at the versions this release was tested with.
- `tests/stereo_cores_test.c` runs both emulators on a PC.
- [docs/STEREOSTATION-3D.md](docs/STEREOSTATION-3D.md) explains how each kind of 3D works in the code.

## Credits

- **StereoStation-PS5**: JJBurtenshaw.
- **[Gearsystem](https://github.com/drhelius/Gearsystem)**, the Master System emulator, including its SegaScope
  support: Ignacio Sanchez (drhelius).
- **[Mesen](https://github.com/SourMesen/Mesen)**, the NES and Famicom emulator: Sour.
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, the interface: AngelXex.
- **PS VR2 support**: hmd2, the headset library from [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr) by
  Papyszoo, which builds on [PS5VR](https://github.com/theghostonline/PS5VR) (Husam Osman),
  [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2) (theghostonline) and
  [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan) (mpereiraesaa).
- **Theme fonts**: Space Grotesk, Outfit, Tomorrow and Jura (SIL Open Font License 1.1).
- Third-party licences: [THIRD-PARTY.txt](systems/stereo/THIRD-PARTY.txt).
