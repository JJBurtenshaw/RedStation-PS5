<p align="center"><img src="systems/vb/art/redstation-logo.png" width="240" alt="RedStation logo"></p>

# RedStation-PS5

**Accurate Virtual Boy emulation for jailbroken PS5, in 3D**, by JJBurtenshaw.

RedStation runs [Beetle VB](https://github.com/libretro/beetle-vb-libretro), Mednafen's Virtual Boy emulator, inside
the interface of [SwanStationPS5](https://github.com/darkxex/SwanStationPS5) by AngelXex, reworked for the Virtual Boy.
The Virtual Boy showed each eye its own picture: RedStation keeps them apart from the emulator to the screen, for a
PS VR2 headset, a 3D TV or anaglyph glasses, or in 2D on any TV.

<p align="center">
  <img src="systems/vb/docs/screenshots/shelf.jpg" width="49%" alt="The shelf: Red Alarm in front, with its logo, between its Japanese box and SD Gundam Dimension War">
  <img src="systems/vb/docs/screenshots/vr-settings.jpg" width="49%" alt="Settings > PS VR2: a Medium screen 2 m away, fixed in the room, the 3D shelf on black">
  <img src="systems/vb/docs/screenshots/details.jpg" width="49%" alt="Nester's Funky Bowling's details, its cartridge up out of the box, with its title screen and a screenshot">
  <img src="systems/vb/docs/screenshots/game-menu.jpg" width="49%" alt="The game menu over Virtual Boy Wario Land, with its save state slots">
</p>

> **With a PS VR2 headset:** turn on Settings > PS VR2 > Use PS VR2, then plug the headset in and switch it on. The game,
> the shelf and the menus are all in it, and holding Options recentres the screen in front of you.

## Accuracy first

- **The accurate CPU**: Beetle VB's V810 is timed instruction by instruction, its pipeline included, instead of the fast
  approximation. The Virtual Boy is a small machine, so this costs the PS5 almost nothing.
- **Both eyes, always**: the emulator always draws both eyes, as the console's two displays did, each pixel as bright as
  the game set that LED. Colour, 3D view and headset are chosen after that, so changing them never changes how the game
  runs, and never needs a restart.
- **Each game at its own pace**: the Virtual Boy refreshes 50.27 times a second, far from a TV's 60. Every frame is shown
  when the game's own clock says, not rounded to the TV's refresh. On a TV with VRR the TV follows the game, so no frame
  is dropped or shown twice.

## The 3D views

The Virtual Boy shows depth through parallax: each eye's picture is drawn a little to the side of the other's. Settings
> Display > 3D view chooses how both reach you:

| View | For | What you see |
|---|---|---|
| **PS VR2** (Settings > PS VR2) | a PS VR2 headset | each eye its own picture, on a screen floating in the dark, as in the Virtual Boy's visor |
| **2D** | any TV | the left eye's picture, flat, red on black |
| **Red/cyan glasses**, **Red/blue glasses** | anaglyph glasses | both eyes at once, in 3D |
| **3D TV** | a 3D TV or monitor in its side-by-side mode | both eyes side by side, each in its half of the screen |
| **Cross-eyed** | your own eyes | both side by side, the right eye's on the left: cross your eyes until they meet. Not recommended, as it strains the eyes |

With Use PS VR2 on, the 3D is the headset's: 3D view is locked and the TV shows the 2D picture. Turn Use PS VR2
off to choose a TV view again.

**PS VR2**: turn on Settings > PS VR2 > Use PS VR2 (or on the first start's PS VR2 page). Whenever a headset is plugged
in and switched on, the game is in it, each eye on its own screen in the dark; the TV keeps showing the game. The screen
stays put in the room, in front of where you faced when the headset came on, so you can turn your head and look around
it; hold Options for a second to bring it in front of you again, as in the headset's own games. Screen size (36 to 72 degrees wide), Distance (1, 2 or 4 m: the
game's own 3D sits in front of and behind it) and Screen (Fixed in the room, or Follows your head, staying in front of
your eyes wherever you look) are beside it. Switch the headset off and the game carries on on the TV. The shelf and the
menus are in the headset too, the shelf's boxes in 3D on black (Settings > PS VR2 > 3D shelf, Background). It needs a firmware whose VR libraries the headset code knows
(5.50 to 13.60; tested on 13.40). On any other, or with no headset, the game is on the TV as usual.

**Colour**: the LEDs' red as on the Virtual Boy, or white, green, amber or blue (the anaglyph views use the glasses'
colours).

## What you need

- **A jailbroken PS5** with [etaHEN](https://github.com/etaHEN/etaHEN) and kstuff loaded.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, loaded at every boot: it puts RedStation on the
  home screen from `/data/homebrew/PPSA98647/`.
- **An FTP client**, such as etaHEN's FTP server on port 2121 with FileZilla.
- **Your own games**, dumped from cartridges you own: `.vb` (or `.vboy`), zipped or not.
- **No BIOS**: the Virtual Boy has none.

> **No games or other copyrighted data are included with RedStation, and none will be provided.**

## Getting started

1. **Download** `RedStation-PS5-v<version>.zip` (for example `RedStation-PS5-v1.0.0.zip`) from the [latest release](../../releases/latest) and extract it: it holds
   the `PPSA98647` folder.
2. **Install the app**: copy the `PPSA98647` folder to `/data/homebrew/` over FTP, then set its permissions to `777`
   (in FileZilla: right-click the folder → *File permissions* → `777`, recurse into subdirectories). Without this, the PS5
   says *"Can't start the game or app"* (CE-107750-0).
3. **Restart ShadowMountPlus** (or the console). RedStation appears on the home screen.
4. **Start RedStation once.** It creates its folders in `/data/RedStation/` and opens a short setup: the language, then
   either the whole setup from your phone's or computer's browser (scan the QR code it shows, then *Finished setting
   up*) or the setup's pages one at a time on the console. Pressing Cross through every page keeps the usual choices.
5. **Add your games** to `/data/RedStation/games/`, all together or in folders of your own:
   ```text
   /data/RedStation/games/Wario Land (Japan, USA).vb
   /data/RedStation/games/Red Alarm (USA).vb
   ```
6. **Restart RedStation.** Covers download, then the shelf opens with your games.
   Better still: scrape your games with Skraper for their real box art (*Covers: scrape your games with Skraper*, below).

### Folders

```text
/data/homebrew/PPSA98647/     the app
/data/RedStation/
├── games/                    your games, all together or in folders of your own
├── saves/                    battery saves: <game>.sav
├── saves-export/             saves exported from the Saves screen (.sav)
├── import/                   .sav saves to import
├── states/                   save states
├── covers/                   your own cover images, and the downloaded ones
├── logs/                     the session log (send it with bug reports)
└── RedStation.ini            settings
```

Also read: on USB drives and extended storage (`/mnt/usb0` to `/mnt/usb7`, `/mnt/ext0`, `/mnt/ext1`) a `vb/` or
`RedStation/` folder (Settings > System > Games folder on drives), and the NFS shares of Settings > System > NFS shares.

## Covers: scrape your games with Skraper

Your games look their best with real box art, so if you can, scrape them with [Skraper](https://www.skraper.net/) (art
from [ScreenScraper](https://www.screenscraper.fr/)) and keep its `media` folder beside your games: in the games'
folder, or the one above it. RedStation uses it before anything it downloads, with downloads off too, from the console,
a drive or an NFS share (Settings > Library > Use scraped art beside games, on by default). Select these media in
Skraper (shown here for OutRun). Skraper's folder names don't always say what they hold, so the table below gives the
folder each one is saved in and where RedStation uses it.

<p align="center">
  <img src="docs/screenshots/skraper-media.png" width="100%" alt="Skraper's media for OutRun: Box 2D, Box 2D (back), Box 2D (side), Support, Screenshot, Title screenshot and Wheel">
</p>

Set Skraper's image size to fit 1920×1080, keeping the ratio. Big box scans then come down to 1080 pixels high, the
most RedStation uses, and smaller pictures stay as they are on ScreenScraper (they are never enlarged).

<p align="center">
  <img src="docs/screenshots/skraper-resize.png" width="63%" alt="Skraper's image size: Resize width to 1920, Resize height to 1080, Keep image ratio">
</p>

| In Skraper | Folder in `media` | What's in it | Where it shows |
|---|---|---|---|
| Box 2D | `box2dfront` (or `covers`), or `images` in Skraper's Recalbox layout (beside a `mix` folder, or named with a checksum) | box fronts | the front of each box on the shelf |
| Box 2D (back), Box 2D (side) | `boxes` (or `box2dback`, `box2dside`, `box2dtop`) | box backs, sides and tops | L3 turns a box round to its back; its left side and its top show when Spines is on (Settings > Library > Box backs, Spines) |
| Support | `support` | **cartridge scans** | the cartridge that comes up out of the box when a game starts |
| Screenshot | `screenshot` | gameplay screenshots | a game's details |
| Title screenshot | `screenshottitle` (or `sstitle`) | title screens | a game's details |
| Wheel | `wheels` (or `wheel`) | logos | beside the selected game's name (Settings > Library > Game logos) |

ES-DE's folders (`covers`, `backcovers`, `physicalmedia`, `screenshots`, `titlescreens`, `marquees`) and RetroArch's
(`Named_Boxarts`, `Named_Snaps`, `Named_Titles`) work too. Anything missing is downloaded from libretro-thumbnails when
Settings > Library > Download missing covers is on.

## Controls

The Virtual Boy's controller has two D-pads, one for each hand.

| DualSense | Virtual Boy |
|---|---|
| D-pad (or the left stick) | left D-pad |
| Right stick | right D-pad |
| Cross, Circle | B, A |
| L1, R1 | L, R (the triggers on the back) |
| Create, Options | Select, Start |

Or, in Settings > Controls > Right D-pad, **Face buttons**: Triangle, Cross, Square and Circle are the right D-pad (up,
down, left, right), and A, B, L and R go on the shoulder buttons, as Settings > Controls > A and B chooses: A on R2 and B
on L2 (L and R on L1 and R1), A on R1 and B on L1 (L and R on L2 and R2), or A on R1 and B on R2 (L and R on L1 and L2).
The right stick is the right D-pad either way.

**During a game**, hold the touchpad and press: R2 fast forward, Square screenshot, Triangle start/pause the timer, Circle
reset it. The game menu (save states, settings) opens with the buttons chosen in Settings > Controls > Game menu:
touchpad + R3, L3 + R3 or Options + touchpad.

## Also in the app

- **Saves**: each game's battery save. Every 2 seconds the app compares the game's save memory with the copy it last
  wrote, in memory, and writes the file only when the game has changed it, on a thread of its own so the game never
  waits on the storage; the last change is written when you quit. The Saves screen lists them, exports and imports
  them, and deletes them.
- **Save states**, fast forward, screenshots, a speedrun timer, per-game settings, profiles and play time.
- **Games on NFS servers**, on USB drives and extended storage, as well as on the console.
- **Your scraped art**: covers, box backs and sides, cartridge scans, screenshots, title screens and logos already
  scraped with Skraper, Skyscraper, ES-DE or RetroArch, beside your games, are used before anything downloaded (see
  *Covers: scrape your games with Skraper*).
- **Four themes of its own**: Virtual Boy (the console's black and its LEDs' red), Booklet (an instruction booklet's
  paper, light), Mirror Scan (the scanning mirrors' red glow, the boxes' spines under a lamp) and Tripod (the stand's
  matte black and grey, on stone), and the shared Arcade, Bubblegum, Midnight and Terminal.
- **A shelf of Virtual Boy boxes** in 3D, each game's cover printed on the front; when a game starts its cartridge comes
  up out of the box. Box backs, spines, tops and cartridge scans already scraped beside your games go on them.
- **Settings from your phone**: every setting is also on a page in your phone's or computer's browser, on the same
  network (Settings > System > Settings from your phone).
- In English, French, Brazilian Portuguese, Spanish and Japanese.

## Building from source

On Linux or WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # the build downloads the PS5's Vulkan driver with gh
git clone <this repository> RedStation && cd RedStation
SYSTEM=vb tools/station/build-one.sh                     # -> dist/PPSA98647/ and RedStation-PS5-v<version>.zip
```

The build clones Beetle VB beside the repository (`~/beetle-vb`) at the commit this release was tested on.
`tools/test-beetle-vb.sh game.vb` tries the emulator on a PC first: it checks both eyes come out, and writes each 3D
view of the last frame as a picture (`build/beetle-vb-test/view-*.ppm`).

## Credits

- **RedStation-PS5**: JJBurtenshaw.
- **[Beetle VB](https://github.com/libretro/beetle-vb-libretro)**, the Virtual Boy emulator: Mednafen Team
  ([Mednafen](https://mednafen.github.io)), as a libretro core by the libretro team.
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, the interface: AngelXex.
- **PS VR2**: the headset library, hmd2, from [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr) by Papyszoo.
  In it: the headset's setup and frame submission from [PS5VR](https://github.com/theghostonline/PS5VR) (Husam Osman);
  the frame pacing from [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2) (theghostonline); and the eye
  buffers' tiled memory layout from [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan)'s CPU renderer
  (mpereiraesaa), which RedStation's own eye drawing uses too.
- Covers, title screens and gameplay pictures from [libretro-thumbnails](https://github.com/libretro-thumbnails);
  bezels from [The Bezel Project](https://github.com/thebezelproject).
