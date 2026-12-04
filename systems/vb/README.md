<p align="center"><img src="systems/vb/art/redstation-logo.png" width="240" alt="RedStation logo"></p>

# RedStation-PS5

**Accurate Virtual Boy emulation in 3D for jailbroken PS5**, by JJBurtenshaw.

- **The emulator:** [Beetle VB](https://github.com/libretro/beetle-vb-libretro), Mednafen's Virtual Boy emulator.
- **The interface:** [SwanStationPS5](https://github.com/darkxex/SwanStationPS5) by AngelXex, reworked for the Virtual
  Boy.
- **Where you see the 3D:** in a PS VR2 headset, on a 3D TV, or with red/cyan or red/blue glasses. On a normal TV the
  games play in 2D.

<p align="center">
  <img src="systems/vb/docs/screenshots/shelf.jpg" width="49%" alt="The shelf: Red Alarm in front, with its logo, between its Japanese box and SD Gundam Dimension War">
  <img src="systems/vb/docs/screenshots/vr-settings.jpg" width="49%" alt="Settings > PS VR2: a Medium screen 2 m away, fixed in the room, the 3D shelf on black">
  <img src="systems/vb/docs/screenshots/details.jpg" width="49%" alt="Nester's Funky Bowling's details, its cartridge up out of the box, with its title screen and a screenshot">
  <img src="systems/vb/docs/screenshots/game-menu.jpg" width="49%" alt="The game menu over Virtual Boy Wario Land, with its save state slots">
</p>

> **Got a PS VR2?** Turn on Settings > PS VR2 > Use PS VR2, then plug in the headset and switch it on. The game, the
> shelf and the menus all show in it. Hold Options to bring the screen back in front of you.

## Accuracy first

- **The accurate CPU mode.** Beetle VB times the Virtual Boy's processor instruction by instruction, instead of using
  the faster shortcut. The Virtual Boy is a small machine, so this costs the PS5 almost nothing.
- **The game's own 3D.** The emulator always draws the picture for both eyes, exactly as the console's two screens
  showed it. The colour and the 3D view are chosen afterwards, so changing them never affects the game and never needs a
  restart.
- **The game's real speed.** The Virtual Boy runs at 50.27 frames a second, not a TV's 60. Each frame is shown when the
  game's own clock says. On a TV with VRR, no frame is dropped or doubled.

## Watching in 3D

Choose how you see the 3D in **Settings > Display > 3D view**:

| 3D view | Use it with | What you see |
|---|---|---|
| **PS VR2** (Settings > PS VR2) | a PS VR2 headset | the game in 3D on a big screen in the dark, like the Virtual Boy's visor |
| **2D** | any TV | the game, flat, red on black |
| **Red/cyan glasses**, **Red/blue glasses** | anaglyph glasses | the game in 3D |
| **3D TV** | a 3D TV or monitor in side-by-side mode | the game in 3D |
| **Cross-eyed** | no glasses | two pictures side by side: cross your eyes until they overlap. Not recommended, as it strains your eyes |

- **Colour** (Settings > Display): the Virtual Boy's red, or white, green, amber or blue. The anaglyph views use the
  glasses' colours.

### Using PS VR2

- **Turn it on:** Settings > PS VR2 > Use PS VR2 (or on the PS VR2 page the first time you start the app).
- **Then:** whenever the headset is plugged in and switched on, the game shows in it.
- **The TV** keeps showing the game in 2D. The 3D view setting is locked until you turn Use PS VR2 off.
- **The screen** stays in place in the room, so you can look around it. Hold **Options** for a second to bring it back
  in front of you.
- **Screen size** (36 to 72 degrees wide), **Distance** (1, 2 or 4 m) and **Screen** (fixed in the room, or following
  your head) are in the same settings.
- **The shelf and the menus** show in the headset too, with the game boxes in 3D (Settings > PS VR2 > 3D shelf,
  Background).
- **Switch the headset off** and the game carries on on the TV.
- **Firmware:** the headset works on firmware 5.50 to 13.60 (tested on 13.40). On other firmware, the game shows on the
  TV as usual.

## What you need

- **A jailbroken PS5** with [etaHEN](https://github.com/etaHEN/etaHEN) and kstuff loaded.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, loaded at every boot. It puts RedStation on the
  home screen.
- **An FTP client**, such as FileZilla, connected to etaHEN's FTP server (port 2121).
- **Your own games**, dumped from cartridges you own: `.vb` or `.vboy`, zipped or not.
- **No BIOS**: the Virtual Boy doesn't have one.

> **No games or other copyrighted files come with RedStation, and none will be provided.**

## Installing

1. **Download** `RedStation-PS5-v<version>.zip` from the [latest release](../../releases/latest) and unzip it. Inside is
   a folder called `PPSA98647`.
2. **Copy the `PPSA98647` folder** to `/data/homebrew/` on the PS5 over FTP.
3. **Set the folder's permissions to `777`.** In FileZilla: right-click the folder, choose *File permissions*, enter
   `777`, and tick the option to apply it to subfolders. Without this, the PS5 says *"Can't start the game or app"*
   (CE-107750-0).
4. **Restart ShadowMountPlus** (or the console). RedStation appears on the home screen.
5. **Start RedStation once.** It creates its folders in `/data/RedStation/` and walks you through a short setup. You can
   do the setup on the console, or scan the QR code and do it from your phone. Pressing Cross on every page keeps the
   usual choices.
6. **Copy your games** into `/data/RedStation/games/`. You can use subfolders. For example:
   ```text
   /data/RedStation/games/Wario Land (Japan, USA).vb
   /data/RedStation/games/Red Alarm (USA).vb
   ```
7. **Restart RedStation.** It downloads covers, then your games are on the shelf.

- **Other places for games:** a USB drive or extended storage, in a folder called `RedStation` or `vb`, or a network
  share (Settings > System > NFS shares).

### Folders

```text
/data/homebrew/PPSA98647/     the app
/data/RedStation/
├── games/                    your games
├── saves/                    save files (<game>.sav)
├── saves-export/             saves exported from the Saves screen
├── import/                   .sav files to import
├── states/                   save states
├── covers/                   your own cover pictures, and the downloaded ones
├── logs/                     the log (send it with bug reports)
└── RedStation.ini            settings
```

## Box art: scrape your games with Skraper

RedStation downloads basic covers by itself. For the real boxes, scrape your games with
[Skraper](https://www.skraper.net/) first.

- **Where to put it:** keep Skraper's `media` folder next to your games (in the games folder, or the folder above it).
  This works on the console, a USB drive or a network share.
- **What to select in Skraper:** the media shown below (here for OutRun).
- **Image size:** set Skraper to fit 1920×1080 and keep the ratio. Large scans are shrunk to 1080 pixels high, the most
  RedStation uses. Smaller pictures are left as they are.
- **It's on by default** (Settings > Library > Use scraped art beside games). Scraped art is always used before
  downloaded art.

<p align="center">
  <img src="docs/screenshots/skraper-media.png" width="100%" alt="Skraper's media for OutRun: Box 2D, Box 2D (back), Box 2D (side), Support, Screenshot, Title screenshot and Wheel">
</p>

<p align="center">
  <img src="docs/screenshots/skraper-resize.png" width="63%" alt="Skraper's image size: Resize width to 1920, Resize height to 1080, Keep image ratio">
</p>

| In Skraper | Saved in `media/` as | What it is | Where RedStation uses it |
|---|---|---|---|
| Box 2D | `box2dfront` or `covers` (`images` in Skraper's Recalbox layout) | box fronts | the front of each box on the shelf |
| Box 2D (back), Box 2D (side) | `boxes`, or `box2dback`, `box2dside`, `box2dtop` | box backs, sides and tops | L3 turns a box round; sides and tops show with Spines on (Settings > Library) |
| Support | `support` | cartridge scans | the cartridge that comes out of the box when a game starts |
| Screenshot | `screenshot` | gameplay screenshots | a game's details |
| Title screenshot | `screenshottitle` or `sstitle` | title screens | a game's details |
| Wheel | `wheels` or `wheel` | logos | next to the selected game's name (Settings > Library > Game logos) |

- **ES-DE and RetroArch folders work too:** `covers`, `backcovers`, `physicalmedia`, `screenshots`, `titlescreens`,
  `marquees`; `Named_Boxarts`, `Named_Snaps`, `Named_Titles`.
- **Anything missing** is downloaded from libretro-thumbnails, if Settings > Library > Download missing covers is on.

## Controls

The Virtual Boy controller has two D-pads, one for each thumb.

| DualSense | Virtual Boy |
|---|---|
| D-pad (or left stick) | left D-pad |
| Right stick | right D-pad |
| Cross, Circle | B, A |
| L1, R1 | L, R (the triggers on the back) |
| Create, Options | Select, Start |

- **Prefer buttons for the right D-pad?** Set Settings > Controls > Right D-pad to **Face buttons**:
  - Triangle, Cross, Square and Circle become the right D-pad (up, down, left, right).
  - A, B, L and R move to the shoulder buttons. Settings > Controls > A and B chooses where:
    - A on R2, B on L2 (L and R on L1 and R1)
    - A on R1, B on L1 (L and R on L2 and R2)
    - A on R1, B on R2 (L and R on L1 and L2)
  - The right stick still works as the right D-pad.
- **During a game**, hold the touchpad and press:
  - R2: fast forward
  - Square: screenshot
  - Triangle: start or pause the speedrun timer; Circle: reset it
- **The game menu** (save states, settings) opens with touchpad + R3, L3 + R3 or Options + touchpad, as set in
  Settings > Controls > Game menu.

## Also in the app

- **Saves:** each game's save is written only when the game changes it, without slowing the game down, and once more
  when you quit. The Saves screen can export, import and delete them.
- **Save states**, fast forward, screenshots, a speedrun timer, per-game settings, profiles and play time.
- **Games anywhere:** on the console, a USB drive, extended storage or a network share.
- **Virtual Boy boxes on the shelf**, in 3D. When a game starts, its cartridge rises out of the box.
- **Four themes of its own:**
  - Virtual Boy: the console's black and red
  - Booklet: light, like an instruction booklet
  - Mirror Scan: red glow, the boxes' spines under a lamp
  - Tripod: matte black and grey, on stone
  - Plus the shared Arcade, Bubblegum, Midnight and Terminal.
- **Settings from your phone:** change any setting from your phone's or computer's browser (Settings > System > Settings
  from your phone).
- **Languages:** English, French, Brazilian Portuguese, Spanish and Japanese.

## Building from source

On Linux or WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # the build downloads the PS5's Vulkan driver with gh
git clone <this repository> RedStation && cd RedStation
SYSTEM=vb tools/station/build-one.sh                     # -> dist/PPSA98647/ and RedStation-PS5-v<version>.zip
```

- The build downloads Beetle VB (`~/beetle-vb`) at the version this release was tested with.
- `tools/test-beetle-vb.sh game.vb` tries a game on a PC first. It checks both eyes are drawn, and saves each 3D view as
  a picture (`build/beetle-vb-test/view-*.ppm`).

## Credits

- **RedStation-PS5**: JJBurtenshaw.
- **[Beetle VB](https://github.com/libretro/beetle-vb-libretro)**, the Virtual Boy emulator: the Mednafen Team
  ([Mednafen](https://mednafen.github.io)), as a libretro core by the libretro team.
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, the interface: AngelXex.
- **PS VR2 support**: hmd2, the headset library from [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr) by
  Papyszoo, which builds on [PS5VR](https://github.com/theghostonline/PS5VR) (Husam Osman),
  [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2) (theghostonline) and
  [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan) (mpereiraesaa).
- **Covers, title screens and screenshots** from [libretro-thumbnails](https://github.com/libretro-thumbnails); bezels
  from [The Bezel Project](https://github.com/thebezelproject).
