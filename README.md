<p align="center"><img src="systems/vb/art/redstation-logo.png" width="240" alt="RedStation logo"></p>

# RedStation-PS5

**Virtual Boy emulation for jailbroken PS5, made for PS VR2**, by JJBurtenshaw.

RedStation runs [Beetle VB](https://github.com/libretro/beetle-vb-libretro), Mednafen's Virtual Boy emulator, inside the
interface of [SwanStationPS5](https://github.com/darkxex/SwanStationPS5) by AngelXex, reworked for the Virtual Boy. It
was made for the PS VR2 and tested with it: put the headset on and the Virtual Boy's games are in 3D in front of you,
red on black, as in the Virtual Boy's own visor. Without a headset, they play on a 3D TV, with anaglyph glasses, or in 2D
on any TV.

<p align="center">
  <img src="systems/vb/docs/screenshots/shelf.jpg" width="49%" alt="The shelf: Red Alarm in front, with its logo, between its Japanese box and SD Gundam Dimension War">
  <img src="systems/vb/docs/screenshots/vr-settings.jpg" width="49%" alt="Settings > PS VR2: a Medium screen 2 m away, fixed in the room, the 3D shelf on black">
  <img src="systems/vb/docs/screenshots/details.jpg" width="49%" alt="Nester's Funky Bowling's details, its cartridge up out of the box, with its title screen and a screenshot">
  <img src="systems/vb/docs/screenshots/game-menu.jpg" width="49%" alt="The game menu over Virtual Boy Wario Land, with its save state slots">
</p>

## Accuracy first

RedStation is built to play games as the console does:

- **The accurate CPU**: Beetle VB's V810 is timed instruction by instruction, its pipeline included, instead of the fast
  approximation. The Virtual Boy is a small machine, so this costs the PS5 almost nothing.
- **The game's own 3D**: the emulator always draws the picture for both eyes, as the console's two displays showed it.
  The colour and the 3D view are chosen afterwards, so changing them never changes how the game runs.
- **Each game at its own pace**: the Virtual Boy refreshes 50.27 times a second, not 60. Every frame is shown when the
  game's own clock says. On a TV with VRR the TV follows the game, so no frame is dropped or shown twice.

## Made for PS VR2

RedStation was designed around the PS VR2 and tested with it (firmware 13.40):

- **The Virtual Boy, as it was meant to be seen**: the game in 3D on a big screen in the dark, red on black.
- **Easy to start**: turn on Settings > PS VR2 > Use PS VR2 (or on the first start's PS VR2 page). Whenever the headset
  is plugged in and switched on, the game is in it. The TV keeps showing the game in 2D.
- **A screen fixed in the room**: look around it as you like. Hold Options for a second to bring it back in front of you.
- **Your size and distance**: Screen size (36 to 72 degrees wide), Distance (1, 2 or 4 m) and Screen (fixed in the room,
  or following your head).
- **The whole app in the headset**: the shelf and the menus are there too, the game boxes in 3D (Settings > PS VR2 >
  3D shelf, Background).
- **Switch the headset off** and the game carries on on the TV.
- **Firmware**: the headset works on firmware 5.50 to 13.60. On other firmware, or with no headset, the game plays on
  the TV as usual.

## Highlights

- **3D without a headset too** (Settings > Display > 3D view): red/cyan or red/blue glasses, a 3D TV's side-by-side
  mode, cross-eyed viewing (not recommended: it strains the eyes), or 2D on any TV.
- **The LEDs' colour**: the Virtual Boy's red, or white, green, amber or blue.
- **A shelf of Virtual Boy boxes** in 3D. When a game starts, its cartridge rises out of the box. Covers, title screens
  and gameplay pictures download by themselves.
- **Both D-pads**: the right stick is the Virtual Boy's right D-pad, or the face buttons can be (Settings > Controls).
- **Saves**: each game's battery save, written only when the game changes it. The Saves screen lists them, exports and
  imports them, and deletes them.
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

## Also in the app

- **Your scraped art**: covers, box backs and sides, cartridge scans, screenshots, title screens and logos already
  scraped with Skraper, Skyscraper, ES-DE or RetroArch, beside your games, are used before anything downloaded
  (Settings > Library > Use scraped art beside games) (see *Covers: scrape your games with Skraper*).
- **Settings from your phone**: every setting is also on a page in your phone's or computer's browser, on the same
  network (turn it on in Settings > System > Settings from your phone, and scan its QR code); the first start's setup
  can be done from there too, a page at a time (each ends with Continue, the last with Done). A new NFS share
  starts with your last one's server and folder, as on the console.
- **Eight themes**: RedStation's own four (Virtual Boy, the console's black and red; Booklet, light, like an
  instruction booklet; Mirror Scan, a red glow with the boxes' spines under a lamp; Tripod, matte black and grey, on
  stone) and Arcade, Bubblegum, Midnight and Terminal, each with its own colours, fonts and shelf.

## What you need

- **A jailbroken PS5** with [etaHEN](https://github.com/etaHEN/etaHEN) and kstuff loaded.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, loaded at every boot: it puts RedStation on the
  home screen from `/data/homebrew/PPSA98647/`.
- **An FTP client**, such as etaHEN's FTP server on port 2121 with FileZilla.
- **Your own games**, dumped from cartridges you own: `.vb` (or `.vboy`), zipped or not.
- **A PS VR2 headset**, for the 3D it was made for (or a 3D TV, or anaglyph glasses).
- **No BIOS**: the Virtual Boy has none.

> **No games or other copyrighted data are included with RedStation, and none will be provided.**

## Getting started

1. **Download** `RedStation-PS5-v<version>.zip` (for example `RedStation-PS5-v1.0.0.zip`) from the
   [latest release](../../releases/latest) and extract it: it holds the `PPSA98647` folder.
2. **Install the app**: copy the `PPSA98647` folder to `/data/homebrew/` over FTP, then set its permissions to `777`
   (in FileZilla: right-click the folder → *File permissions* → `777`, recurse into subdirectories). Without this, the PS5
   says *"Can't start the game or app"* (CE-107750-0).
3. **Restart ShadowMountPlus** (or the console). RedStation appears on the home screen.
4. **Start RedStation once.** It creates its folders in `/data/RedStation/` and opens a short setup: the language, the
   PS VR2 page, then either the whole setup from your phone's or computer's browser (scan the QR code it shows, then
   *Finished setting up*) or the setup's pages one at a time on the console. Pressing Cross through every page keeps
   the usual choices.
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

The Virtual Boy's controller has two D-pads, one for each thumb.

| DualSense | Virtual Boy |
|---|---|
| D-pad (and the left stick, if Left stick as D-pad is on) | left D-pad |
| Right stick | right D-pad |
| Cross, Circle | B, A |
| L1, R1 | L, R (the triggers on the back) |
| Touchpad (a tap), Options | Select, Start |

**Face buttons as the right D-pad** (Settings > Controls > Right D-pad): Triangle, Cross, Square and Circle are the
right D-pad (up, down, left, right), and A, B, L and R move to the shoulder buttons, as Settings > Controls > A and B
chooses:

- A on R2, B on L2 (L and R on L1 and R1)
- A on R1, B on L1 (L and R on L2 and R2)
- A on R1, B on R2 (L and R on L1 and L2)

The right stick is the right D-pad either way.

**During a game**, hold the touchpad and press: R2 fast forward, Square screenshot, Triangle start/pause the timer, Circle
reset it. The game menu (save states, settings) opens with the buttons chosen in Settings > Controls > Game menu:
touchpad + R3, L3 + R3 or Options + touchpad. In the headset, hold Options for a second to bring the screen in front of
you.

## Settings worth knowing

- **Settings > PS VR2**: Use PS VR2, the screen's size and distance, fixed in the room or following your head, the 3D
  shelf and its background.
- **Settings > Display**: the 3D view on the TV (2D, red/cyan, red/blue, 3D TV, cross-eyed) and the LEDs' colour.
- **Settings > Controls**: the right D-pad (the right stick, or the face buttons) and where A and B go.
- **Settings > Library**: the game logos, box backs and spines, the cartridge animation.
- **Per game**: press the left and right triggers at the top of Settings to change a setting for one game only.
- **Settings > System > Reset to Factory Settings**: every setting back to how it was when RedStation was installed,
  and every game's own settings removed (your games, saves and save states stay). It asks first. After an update
  your settings are kept; this is the way back if something goes wrong.

## Known limitations

- The headset needs a firmware from 5.50 to 13.60 (tested on 13.40). On other firmware, the game plays on the TV.
- No cheats, rewind or run-ahead yet.
- Save states belong to the Beetle VB version that made them: states from another RedStation version may not load.
  Saves (battery saves) always carry over.
- Virtual Boy games have no serials: a game's region comes from its file name (No-Intro's `(USA)`, `(Japan)`).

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
- **[Beetle VB](https://github.com/libretro/beetle-vb-libretro)**, the Virtual Boy emulator: the Mednafen Team
  ([Mednafen](https://mednafen.github.io)), as a libretro core by the libretro team.
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, the interface: AngelXex.
- **PS VR2**: the headset library, hmd2, from [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr) by Papyszoo.
  In it: the headset's setup and frame submission from [PS5VR](https://github.com/theghostonline/PS5VR) (Husam Osman);
  the frame pacing from [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2) (theghostonline); and the eye
  buffers' tiled memory layout from [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan)'s CPU renderer
  (mpereiraesaa), which RedStation's own eye drawing uses too.
- Covers, title screens and gameplay pictures from [libretro-thumbnails](https://github.com/libretro-thumbnails);
  bezels from [The Bezel Project](https://github.com/thebezelproject).
- Everything else, with its licence: [`systems/vb/THIRD-PARTY.txt`](systems/vb/THIRD-PARTY.txt).

**Made with AI.** RedStation's changes to SwanStationPS5 were written with Anthropic's Claude, directed and tested on a
PS5 and a PS VR2 by JJBurtenshaw. The logo and the home screen background were made with AI image generation.

## Legal

RedStation is free software under the GNU General Public License v3 or later ([`LICENSE`](LICENSE)), as is
SwanStationPS5; Beetle VB is under the GNU GPL v2 or later. No game is included: use dumps of your own. It is not
affiliated with Nintendo or Sony. Virtual Boy is a trademark of Nintendo; PlayStation, PS5 and PS VR2 are trademarks of
Sony Interactive Entertainment.
