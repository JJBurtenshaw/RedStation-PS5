<p align="center"><img src="systems/md/art/megastation-logo.png" width="240" alt="MegaStation logo"></p>

# MegaStation-PS5

**Mega Drive / Genesis, Sega CD / Mega-CD and 32X emulation for jailbroken PS5**, by JJBurtenshaw.

MegaStation runs [BlastEm](https://www.retrodev.com/blastem/), the accurate Mega Drive emulator by Michael Pavone,
inside the interface of [SwanStationPS5](https://github.com/darkxex/SwanStationPS5) by AngelXex, reworked for Sega's
16-bit consoles.

<p align="center">
  <img src="systems/md/docs/screenshots/shelf.jpg" width="49%" alt="The shelf: Sonic the Hedgehog 2 in front, Sonic 1 and 3 beside it">
  <img src="systems/md/docs/screenshots/32x-cd.jpg" width="49%" alt="Night Trap for the Sega CD 32X, in its own case">
  <img src="systems/md/docs/screenshots/box-back.jpg" width="49%" alt="Space Harrier II's box turned to its back, with its details">
  <img src="systems/md/docs/screenshots/game-menu.jpg" width="49%" alt="The game menu over Kolibri for the 32X, with its save state slots">
</p>

## Accuracy first

MegaStation is built to play games as the consoles do:

- **Cycle by cycle**: [BlastEm](https://www.retrodev.com/blastem/) emulates the hardware clock cycle by clock cycle,
  with its 68000 and Z80 interpreters (its recompilers, which write x86 code at run time, aren't used).
- **The real BIOS**: Sega CD and 32X games start from your own dumps of the consoles' BIOS, as on the hardware, nothing
  standing in for them.
- **Each game at its own pace**: every frame is shown when the game's own clock says (59.92 frames a second for an
  NTSC game, 49.70 for a PAL one), not rounded to the TV's refresh. On a TV with VRR the TV follows the game, so no
  frame is dropped or shown twice.
- **Tested on the hardest**: Titan's *Overdrive 2*, a demo built on the Mega Drive's timing edge cases that its authors
  said no emulator could run, plays from start to finish (PAL, as it requires), every scene through the end credits.
- **Fixes to BlastEm's emulation**, each found on a game that went wrong (`cores/blastem/patches`):
  - the Sega CD's data transfers keep a word the BIOS acknowledges mid-transfer (*Tomcat Alley* didn't boot without it);
  - the main CPU reading word RAM brings the Sega CD's CPU up to date first, as the BIOS's boot hand-off expects;
  - the 68000's run loop keeps to its cycle budget, and a byte written to memory isn't written twice;
  - the 32X's SH-2 moves 16 bytes at a time when a game asks it to (32X CD video played at half its height without it);
  - CD audio from CHD images starts where the disc's does (their pregaps read as `chdman` stores them).
  - a branch in another branch's delay slot raises the SH-2's slot illegal exception, as the chip does, instead of
    running (*Surgical Strike* crashed just past its license screen without it; PicoDrive has done this since 2017);
  - the console's Reset sends the 32X's SH-2s their reset interrupt, and a reset SH-2 starts with an empty prefetch
    (*After Burner*, *Spider-Man: Web of Fire*, *BC Racers* and *Blackthorne* froze or went wrong on Reset);
  - a Sega CD disc with "32X" in its volume name is a 32X CD, as *Surgical Strike*'s is though its header says otherwise;
  - an emulation error stops the game and goes back to the shelf with a message, instead of closing the app.

## Highlights

- **A shelf of cases** in 3D: each Mega Drive and 32X game in a black snap case, a cartridge coming out of it as the
  game starts; each Sega CD game in a jewel case (a tall one for a tall cover), its disc spinning out. Covers, title
  screens and gameplay pictures download by themselves.
- **Every Sega 16-bit format**: Mega Drive / Genesis cartridges, 32X cartridges, Sega CD / Mega-CD discs and Sega CD
  32X discs. The shelf's tabs sort them: USA, Europe, Japan, Cart, Disc, 32X, 32X Disc and Multi-disc.
- **Controllers**: the six-button pad, up to four players (Sega's Team Player, EA's 4 Way Play and the J-Cart), and
  Sega's Menacer and Konami's Justifier light guns, aimed by pointing the DualSense, with a crosshair. Each multitap and
  each gun goes to the games made for it by itself.
- **PS VR2** (Settings > PS VR2): the game on a big screen in the headset, fixed in the room, and the shelf in 3D.
  *Nuclear Rush*, made in 1993 for Sega's unreleased VR headset, plays as it was meant to: in 3D, looking where you turn
  your head (see *Sega VR: Nuclear Rush*).
- **Multi-disc games** as one game, with discs changed from the game menu.
- **Saves**: each cartridge's battery save, and the Sega CD's backup RAM for each region. The Saves screen lists them,
  exports and imports them, and deletes them.
- **Save states**, fast forward, screenshots, a speedrun timer, per-game settings, profiles and play time.
- **Games on NFS servers**, on USB drives and extended storage, as well as on the console.
- In English, French, Brazilian Portuguese, Spanish and Japanese.

## What's new

The interface's latest round of improvements, shared by every Station app:

- **Brazilian Portuguese** throughout: the Portuguese translation is Português (Brasil), every line reread (tela,
  console, arquivo, controle, salvar).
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
- **Your scraped art**: covers, box backs, spines, screenshots, title screens and disc and cartridge scans already
  scraped with Skraper, Skyscraper, ES-DE or RetroArch, beside your games, are used before anything downloaded
  (Settings > Library > Use scraped art beside games) (see *Covers: scrape your games with Skraper*).
- **Zipped cartridges and BIOS packs**: a zipped cartridge plays as it is, and a zip in the BIOS folder counts as the
  files in it.
- **Settings from your phone**: every setting is also on a page in your phone's or computer's browser, on the same
  network (turn it on in Settings > System > Settings from your phone, and scan its QR code); the first start's setup
  can be done from there too, a page at a time (each ends with Continue, the last with Done). A new NFS share
  starts with your last one's server and folder, as on the console.
- **Eight themes**: MegaStation's own four (Genesis, from the Genesis boxes; Mega Drive, from the European boxes; Sega
  CD and 32X) and Arcade, Bubblegum, Midnight and Terminal, each with its own colours, fonts and shelf.

More detail: [`docs/FEATURES.md`](docs/FEATURES.md).

## What you need

- **A jailbroken PS5** with [etaHEN](https://github.com/etaHEN/etaHEN) and kstuff loaded.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, loaded at every boot: it puts MegaStation on the
  home screen from `/data/homebrew/PPSA98645/`.
- **An FTP client**, such as etaHEN's FTP server on port 2121 with FileZilla.
- **Your own games**, dumped from cartridges and discs you own: cartridges as `.md`, `.bin`, `.gen`, `.smd` or `.32x`,
  zipped or not; discs as `.chd` (recommended), `.cue`/`.bin` or `.iso`, and `.m3u` playlists. (CD games in zips
  aren't supported: use CHD.)
- **For Sega CD games, your own Sega CD / Mega-CD BIOS**, one for each region whose games you play. **For 32X games,
  the 32X's BIOS.** Mega Drive cartridges need none.

> **No BIOS, games or other copyrighted data are included with MegaStation, and none will be provided.**

## BIOS files

Put them in `/data/MegaStation/bios/` under any names: MegaStation knows each one by its CRC-32 (the checksums MAME
lists), puts it in for the right region, and shows what it is in Settings > System > BIOS. With several for a region,
Left / Right there chooses; Automatic takes a Sega CD / Mega-CD's before another machine's, the newest first. Mega
Drive cartridges need no BIOS. A `.zip` there counts as the files in it: a BIOS pack can go in as it is, zipped.

| | For | Size | Known dumps (CRC-32) |
|---|---|---|---|
| **Required** for Sega CD games of that region | Sega CD (USA) | 128 KB | Model 2 v2.11X `2E49D72C`, v2.00W `9F6F6276`, v2.00 `8AF65F58`; Model 1 v1.10 `C6D10268` |
| | Mega-CD (Europe) | 128 KB | Mega-CD 2 v2.11X, v2.00W, v2.00; Model 1 v1.00 `529AC15A` |
| | Mega-CD (Japan) | 128 KB | Mega-CD 2 v2.00C; v1.11 `4BE18FF6`; v1.00P `9D2DA8F2`, v1.00C `41AF44C4`, v1.00G, v1.00L, v1.00O, v1.00S |
| Optional | Other machines' (used after a Sega CD's) | 128 KB | Aiwa CSD-GM1, LaserActive, X'EYE `290F8E33`, Wondermega, CDX `D48C44B5`, Multi-Mega `AACB851E` |
| **Required** for 32X games | 32X Master SH-2 BIOS | 2 KB | `DD9C46B8` |
| | 32X Slave SH-2 BIOS | 1 KB | `BFDA1FE5` |
| Optional | 32X 68000 BIOS | 256 bytes | `5C12EAE8` |

The Mega-CD 2 and most Japanese revisions are known by the checksum of their image in the 68000's byte order; one in the
other order is put right. Beware names: in a common BIOS pack, "Mega-CD (J(E)) v1.00s" is the Asian Mega-CD (a PAL
machine; Automatic takes it last for Japan) and "LaserActive v1.05 (JP)" is a Wondermega. A file that isn't a known dump
is still used, after the known ones, by the region its header gives.

## Getting started

1. **Download** `MegaStation-PS5-v<version>.zip` (for example `MegaStation-PS5-v1.1.0.zip`) from the
   [latest release](../../releases/latest) and extract it: it holds the `PPSA98645` folder.
2. **Install the app**: copy the `PPSA98645` folder to `/data/homebrew/` over FTP, then set its permissions to `777`
   (in FileZilla: right-click the folder → *File permissions* → `777`, recurse into subdirectories). Without this, the PS5
   says *"Can't start the game or app"* (CE-107750-0).
3. **Restart ShadowMountPlus** (or the console). MegaStation appears on the home screen.
4. **Start MegaStation once.** It creates its folders in `/data/MegaStation/` and opens a short setup: the language, then
   either the whole setup from your phone's or computer's browser (scan the QR code it shows, then *Finished setting
   up*) or the setup's pages one at a time on the console. Pressing Cross through every page keeps the usual choices.
5. **Add your BIOS** (for Sega CD and 32X games) to `/data/MegaStation/bios/`, directly in the folder, under any name:
   they are recognised by their contents.
6. **Add your games** to `/data/MegaStation/games/`, all together or in folders of your own (cartridges in one, discs
   in another). A `.bin` can be a cartridge or a disc: the shelf goes by its size, and a game with "32X" in its name or
   folder is a 32X one:
   ```text
   /data/MegaStation/games/Sonic the Hedgehog 2 (World).md
   /data/MegaStation/games/Knuckles' Chaotix (Japan, USA).32x
   /data/MegaStation/games/Snatcher (USA).chd
   ```
7. **Restart MegaStation.** Covers download, then the shelf opens with your games.
   Better still: scrape your games with Skraper for their real box art (*Covers: scrape your games with Skraper*, below).

### Folders

```text
/data/homebrew/PPSA98645/     the app
/data/MegaStation/
├── games/                    your games, all together or in folders of your own
├── bios/                     your Sega CD and 32X BIOS dumps (any names)
├── saves/                    cartridge saves (<game>.sav) and the Sega CD's backup RAM (scd_U.brm, scd_E.brm, scd_J.brm)
├── saves-export/             saves exported from the Saves screen
├── import/                   saves to import
├── states/                   save states
├── covers/                   your own cover images, and the downloaded ones
├── logs/                     the session log (send it with bug reports)
└── MegaStation.ini           settings
```

Also read: on USB drives and extended storage (`/mnt/usb0` to `/mnt/usb7`, `/mnt/ext0`, `/mnt/ext1`) an `md/` or
`MegaStation/` folder, and the NFS shares of Settings > System > NFS shares.
Settings > System > Games folders adds folders of your own, by their full path: `/data/roms` on the console or
`/mnt/usb0/roms/md` on one drive, for example (up to 8).

## Covers: scrape your games with Skraper

Your games look their best with real box art, so if you can, scrape them with [Skraper](https://www.skraper.net/) (art
from [ScreenScraper](https://www.screenscraper.fr/)) and keep its `media` folder beside your games: in the games'
folder, or the one above it. MegaStation uses it before anything it downloads, with downloads off too, from the console,
a drive or an NFS share (Settings > Library > Use scraped art beside games, on by default). Select these media in
Skraper (shown here for OutRun). Skraper's folder names don't always say what they hold, so the table below gives the
folder each one is saved in and where MegaStation uses it.

<p align="center">
  <img src="docs/screenshots/skraper-media.png" width="100%" alt="Skraper's media for OutRun: Box 2D, Box 2D (back), Box 2D (side), Support, Screenshot, Title screenshot and Wheel">
</p>

Set Skraper's image size to fit 1920×1080, keeping the ratio. Big box scans then come down to 1080 pixels high, the
most MegaStation uses, and smaller pictures stay as they are on ScreenScraper (they are never enlarged).

<p align="center">
  <img src="docs/screenshots/skraper-resize.png" width="63%" alt="Skraper's image size: Resize width to 1920, Resize height to 1080, Keep image ratio">
</p>

| In Skraper | Folder in `media` | What's in it | Where it shows |
|---|---|---|---|
| Box 2D | `box2dfront` (or `covers`), or `images` in Skraper's Recalbox layout (beside a `mix` folder, or named with a checksum) | box fronts | the front of each case on the shelf |
| Box 2D (back), Box 2D (side) | `boxes` (or `box2dback`, `box2dside`, `box2dtop`) | box backs and sides | L3 turns a case round to its back; the side goes down its spine (Settings > Library > Box backs, Spines) |
| Support | `support` | **cartridge and disc scans** | the cartridge or disc that comes out of the case when a game starts |
| Screenshot | `screenshot` | gameplay screenshots | a game's details |
| Title screenshot | `screenshottitle` (or `sstitle`) | title screens | a game's details |
| Wheel | `wheels` (or `wheel`) | logos | beside the selected game's name (Settings > Library > Game logos) |

ES-DE's folders (`covers`, `backcovers`, `physicalmedia`, `screenshots`, `titlescreens`, `marquees`) and RetroArch's
(`Named_Boxarts`, `Named_Snaps`, `Named_Titles`) work too. Anything missing is downloaded from libretro-thumbnails when
Settings > Library > Download missing covers is on.

## Sega VR: Nuclear Rush

Sega announced a VR headset for the Genesis in 1993 and never released it. *Nuclear Rush*, one of the games made for
it, was released as a prototype in 2020 by the Video Game History Foundation and Gaming Alexandria, from source code its
developer Kenneth Hurley kept. MegaStation emulates the headset, so with a PS VR2 the game is in 3D and turning your head
looks around, as it was meant to be played.

1. Get the game from [Rich Whitehouse's release](https://github.com/DickBlackshack/SegaVR-NuclearRush/releases) and put
   it in your games folder. The zip holds two builds: unzip it, so each is a game of its own on the shelf. *Sync Fix*
   keeps the eyes in step and is likely the more comfortable.
2. Turn on Settings > PS VR2 > Use PS VR2, put the headset on, and start the game. The game finds the headset by itself
   ("HEAD TRACKER FOUND"); started with PS VR2 off, it plays in 2D on the TV, with a controller. Sega's driver waits
   about 6 seconds while it checks for the headset ("Checking for head tracker... please wait"); MegaStation runs
   through that wait fast, so it takes under a second.
3. Straight ahead is where the screen is: hold Options for a second to bring the screen, and straight ahead, to where
   you face.
4. If the background looks doubled, open the game menu and move Settings > PS VR2 > Eye alignment: it moves the two
   eyes' pictures apart (+) or together (−), a pixel at a time, until the background lines up.

The game runs at 15 frames a second in 3D, as it did on the Genesis, and the screen stays fixed in the room, so moving
your head doesn't move the picture. Take a break if it's uncomfortable.

## Controls

| DualSense | Mega Drive |
|---|---|
| Square, Cross, Circle | A, B, C |
| L1, Triangle, R1 | X, Y, Z |
| Options | Start |
| Touchpad (a tap) | Mode |
| D-pad (and the left stick, if Left stick as D-pad is on) | D-pad |

**Light guns:** the Menacer and the Justifier go in port 2. Point the DualSense at the screen to aim (motion sensor),
R2 fires, R3 re-centres the aim, hold L2 or Square to aim off the screen (a Justifier reload). The Menacer also has
Cross and Circle (A and B) and Options (Start). In Lethal Enforcers the menus are worked from the pad in port 1; its
Gun Adjust screen fits the aim to you. The Justifiers come as a pair: player 2 aims the second (the pink one) with the
second controller, its crosshair in the next colour along. BlastEm has no light guns of its own: MegaStation adds them
(`cores/blastem/patches`), the way Genesis Plus GX emulates them.

**Four players:** each PS5 controller is a player. Players 3 and 4 play through a multitap in port 1, Sega's Team
Player or EA's 4 Way Play, which goes to the games made for it by itself (Settings > Controls > Multitap chooses one for
a game not known); the J-Cart games (Micro Machines 2, Pete Sampras Tennis) need none. BlastEm emulates both multitaps
and the J-Cart; MegaStation hands them all four controllers (`cores/blastem/patches`).

**During a game**, hold the touchpad and press: R2 fast forward, Square screenshot, Triangle start/pause the timer, Circle
reset it. The game menu (save states, discs, settings) opens with the buttons chosen in Settings > Controls > Game menu:
touchpad + R3, L3 + R3 or Options + touchpad.

## Settings worth knowing

- **Settings > System > BIOS**: the BIOS each region's Sega CD games and the 32X's games use (Automatic, or one of
  yours).
- **Settings > Controls**: the multitap for players 3 and 4 (Automatic, off, Team Player or EA 4 Way Play), the light gun (Automatic gives each gun to its games; Menacer, Justifier or off), its
  crosshair (its style, colour and size), adaptive triggers, the left stick as a D-pad.
- **Settings > Library**: the case style (jewel cases, DVD cases, or by cover), the disc and cartridge animations.
- **Per game**: press the left and right triggers at the top of Settings to change a setting for one game only.
- **Settings > System > Reset to Factory Settings**: every setting back to how it was when MegaStation was installed,
  and every game's own settings removed (your games, saves and save states stay). It asks first. After an update
  your settings are kept; this is the way back if something goes wrong.

## Known limitations

- No real discs: USB disc drives aren't supported. CHD images are the way to play.
- No RetroAchievements, cheats, rewind or run-ahead yet.
- Save states belong to the BlastEm version that made them: states from another MegaStation version may not load.
  Saves (battery saves and backup RAM) always carry over.

## Building from source

On Linux or WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # the build downloads the PS5's Vulkan driver with gh
git clone <this repository> MegaStation && cd MegaStation
tools/station/build.sh md                                # -> dist/PPSA98645/ and MegaStation-PS5-v<version>.zip
```

`tools/station/build.sh` clones BlastEm beside the repository (`~/BlastEm`) at the commit this release was tested on,
and fetches everything else the build needs. `tools/build-blastem.sh` applies MegaStation's changes to BlastEm
(`cores/blastem/patches`) to a copy; the first build takes a while, as BlastEm generates its CPU interpreters as C, tens
of megabytes of it. `tools/test-blastem.sh` tries the emulator on a PC first (`MD_BIOS=<folder> tools/test-blastem.sh
game.chd` for a Sega CD disc).

## Credits

- **MegaStation-PS5**: JJBurtenshaw.
- **[BlastEm](https://www.retrodev.com/blastem/)**, the Mega Drive / Genesis, Sega CD and 32X emulator: Michael Pavone;
  its libretro core from [libretro/blastem](https://github.com/libretro/blastem).
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, the interface: AngelXex.
- **Sega VR**: the headset emulated from Sega of America's own driver, in *Nuclear Rush*'s source as
  [Kenneth Hurley](https://github.com/OldSkoolCode/Sega-Nuclear-Rush) released it, and Rich Whitehouse's
  [account of the headset](https://www.richwhitehouse.com/index.php?postid=76) and
  [buildable Nuclear Rush](https://github.com/DickBlackshack/SegaVR-NuclearRush); the prototype released by the
  [Video Game History Foundation](https://gamehistory.org/segavr/) and Gaming Alexandria.
- **PS VR2**: the headset library, hmd2, from [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr) by Papyszoo.
  In it: the headset's setup and frame submission from [PS5VR](https://github.com/theghostonline/PS5VR) (Husam Osman);
  the frame pacing from [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2) (theghostonline); and the eye
  buffers' tiled memory layout from [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan)'s CPU renderer
  (mpereiraesaa), which MegaStation's own eye drawing uses too.
- Covers, title screens and gameplay pictures from [libretro-thumbnails](https://github.com/libretro-thumbnails);
  bezels from [The Bezel Project](https://github.com/thebezelproject).
- Everything else, with its licence: [`systems/md/THIRD-PARTY.txt`](systems/md/THIRD-PARTY.txt).

**Made with AI.** MegaStation's changes to SwanStationPS5 were written with Anthropic's Claude, directed and tested on
a PS5 by JJBurtenshaw. The logo and the home screen background were made with AI image generation.

## Legal

MegaStation is free software under the GNU General Public License v3 or later ([`LICENSE`](LICENSE)), as are BlastEm
and SwanStationPS5. No BIOS or game is included: use dumps of your own. It is not affiliated with Sega or Sony. Sega,
Mega Drive, Genesis, Sega CD and Mega-CD are trademarks of Sega; PlayStation and PS5 are trademarks of Sony Interactive
Entertainment.
