<!-- ChihiroStation's README: the README.md of the ChihiroStation repository (release-station.sh copies it there; its paths
     are from the repository's root). -->
<p align="center">
  <img src="systems/chihiro/assets/logo.png" width="60%" alt="ChihiroStation for PlayStation 5" />
</p>

# ChihiroStation-PS5

**Sega Chihiro arcade games on a jailbroken PS5**, by JJBurtenshaw.

ChihiroStation runs the Chihiro emulation of [xbased](https://github.com/crazyriddler/xbased), crazyriddler's original
Xbox emulator, drawn with Vulkan and opening on a shelf of the games' title screens. The shelf is the interface the
Station apps share ([StubStation-PS5](https://github.com/JJBurtenshaw/StubStation-PS5), after
[SwanStationPS5](https://github.com/darkxex/SwanStationPS5) by AngelXex), built into the app.

Based on [xbased](https://github.com/crazyriddler/xbased) by crazyriddler, and licensed like it under the
[GPL-3.0](LICENSE).

> **No games are included.** You need your own dumps of games you own.

<p align="center">
  <img src="systems/chihiro/docs/screenshots/shelf.jpg" width="49%" alt="The shelf: each Chihiro game standing as its title screen">
  <img src="systems/chihiro/docs/screenshots/details.jpg" width="49%" alt="OutRun 2's details: its board, maker, year, versions and a gameplay picture">
  <img src="systems/chihiro/docs/screenshots/game-menu.jpg" width="49%" alt="The game menu over The House of the Dead III">
  <img src="systems/chihiro/docs/screenshots/gameplay.jpg" width="49%" alt="Virtua Cop 3 in play">
</p>

## The games

| Cabinet | Games |
|---|---|
| **Racing** | OutRun 2, OutRun 2 Special Tours, Wangan Midnight Maximum Tune, Wangan Midnight Maximum Tune 2 |
| **Light gun** | The House of the Dead III, Virtua Cop 3, Ghost Squad |
| **Other** | Crazy Taxi High Roller, Ollie King |

These are the nine games xbased plays. Each game's other sets (its revisions and regions) are in its version menu on
the shelf. The other Chihiro sets don't play: the Gundam Card Builders and Quest of D, which xbased doesn't run, and
the cabinet games that need a touch panel or a shop's network of cabinets (the Sega Golf Clubs, the Mahjong MJs and
Gundam Battle Operating Simulator). Settings > Library > Hide non-games, on at first, leaves them off the shelf.

## Highlights

- **xbased on the PS5**: its x86 translator, its Vulkan renderer, the media board and the JVS I/O board, with the
  games' own saved data kept for each game.
- **Sharp on a 4K TV**: Settings > Display > Internal resolution draws the games' 3D at 2, 3 or 4 times their 640x480.
  Auto, the default, picks 4x on a 4K screen, 3x on 1440p and 2x on 1080p, and each game can keep its own.
- **Quick starts**: the disc's folders are kept in memory and read at the media board's pace, so a game's first
  picture comes in a few seconds, with a loading card until then.
- **Coins as on a cabinet**: the touchpad puts a coin in and Options starts. Settings > Controls > Free play plays every
  game without coins.
- **DualSense controls**: every game's buttons named on the game menu's Buttons page, where each can be moved to
  another button for that game. The gun games are aimed with the motion sensor (Settings > Controls > Gyro aiming) or
  the left stick, and L3 centres the sight. L2 and R2 are analog pedals in the racing games.
- **Force feedback** on the DualSense's motors: OutRun 2 and OutRun 2 Special Tours (hits, rough ground, changes of road
  and spins, on the side they come from) and both Maximum Tunes (crashes and scraping a wall). The other games send
  none (Settings > Controls > Vibration).
- **Enable Test Menu** (game menu, off for every game at first): D-pad up presses the board's TEST button and D-pad
  down its SERVICE button, for the operator menus.
- **Save states** from the game menu. xbased loads a state only as its game starts, so loading one (or Reset) restarts
  the app into the game: a few seconds of black, then the game where it was saved.

## Also in the app

- **Games on NFS shares**, listed beside the console's own. A MAME ROMs folder and its CHDs folder can be added as two
  shares as they are: the shelf shows only the Chihiro sets.
- **Themes**: Xbox, Chihiro, Debug Kit, GD-ROM, Midnight (true black for OLED screens) and Crystal.
- **Trigger effects**: R2 and L2 firm up like pedals in the racing games, or give one feel in every game
  (Settings > Controls > Trigger effects).
- **Button help**: as each game starts, its buttons show at the bottom left for a few seconds (Settings > Controls >
  Help when a game starts).
- **The game pauses** under the game menu and the other screens over it.
- **Reset and Quit to shelf ask first**: press Cross to go ahead, so a stray press loses nothing.

## What you need

- **A jailbroken PS5** with [etaHEN](https://github.com/etaHEN/etaHEN) or kstuff loaded.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, loaded at every boot: it puts ChihiroStation on the
  home screen from `/data/homebrew/PPSA98662/`.
- **An FTP client**, such as etaHEN's FTP server on port 2121 with FileZilla.
- **Your own dumps, as MAME's Chihiro sets**: each game's zip with its disc's `.chd`. No BIOS is needed: xbased stands
  in for the board's own system software.

> **No ROMs, discs or game pictures are included with ChihiroStation-PS5, and none will be provided.**

## Getting started

1. **Download** `ChihiroStation-PS5-v<version>.zip` from the [latest release](../../releases/latest) and extract it: it
   holds the `PPSA98662` folder.
2. **Install the app**: copy the `PPSA98662` folder to `/data/homebrew/` over FTP, then set its permissions to `777`
   (in FileZilla: right-click the folder → *File permissions* → `777`, recurse into subdirectories). Without this, the
   PS5 says *"Can't start the game or app"* (CE-107750-0).
3. **Restart ShadowMountPlus** (or the console). ChihiroStation appears on the home screen.
4. **Start ChihiroStation once.** It creates its folders in `/data/ChihiroStation/`.
5. **Add your games** to `/data/ChihiroStation/games/` as MAME keeps them: the zip, and its disc in a folder named
   after the zip:
   ```text
   /data/ChihiroStation/games/outr2.zip
   /data/ChihiroStation/games/outr2/gdx-0004a.chd
   ```
6. **Restart ChihiroStation.** The shelf opens with your games.

### Folders

```text
/data/homebrew/PPSA98662/     the app
/data/ChihiroStation/
├── games/                    your games: MAME zips and their disc folders
├── saves/                    each game's saved data
├── states/                   save states
├── covers/                   title screens of your own
├── buttons/                  each game's buttons
├── logs/                     the logs (send them with bug reports)
└── xbased.log                the emulator's own log
```

Each game stands as its title screen: Skraper's `media/screenshottitle/<set>.png` beside the games, or a picture picked
in Details with Square. With none, it gets a poster with its name, maker and year.

## Controls

| Pad | Cabinet |
|---|---|
| Touchpad, or Insert coin in the game menu | Coin |
| Options | Start |
| Left stick | Wheel, or the gun's sight |
| Motion sensor | The gun's sight (Settings > Controls > Gyro aiming) |
| R2 / L2 | Accelerator / brake, or trigger in the gun games |
| Cross, Circle, Square, Triangle, L1, R1 | The game's buttons, named on the game menu's Buttons page |
| L3 + R3, held | The game menu (Settings > Controls changes it) |

In the gun games, a shot off the screen (or with L2 or Square held) reloads.

## Logs

The logs are `/data/ChihiroStation/logs/ChihiroStation.log` for the app and `/data/ChihiroStation/xbased.log` for the
emulator, each from the last run. To fetch them over etaHEN's FTP server (replace the address with your PS5's):

```bash
curl -sS --fail -o ChihiroStation.log "ftp://192.168.1.10:2121/data/ChihiroStation/logs/ChihiroStation.log"
curl -sS --fail -o xbased.log "ftp://192.168.1.10:2121/data/ChihiroStation/xbased.log"
```

## Building

This repository is StubStation-PS5's source with one more system, `chihiro`, as every Station app is
([`docs/STATION.md`](docs/STATION.md)). On Linux or WSL (Ubuntu 24.04):

```bash
git submodule update --init --recursive third_party/rcheevos
git submodule update --init third_party/swanstation
SYSTEM=chihiro bash tools/station/build-one.sh   # dist/PPSA98662/ and dist/ChihiroStation-PS5-v<version>.zip
```

- `tools/build-xbased.sh` fetches xbased 1.3.9 (into `XBASED_SOURCE`, `~/xbased` by default) and its third-party
  sources, applies `cores/xbased/patches/0001-ps5-host.patch` (every change made to xbased for the PS5), and builds it
  with the core (`cores/xbased/xbased_libretro.c`) with the PS5's clang for Zen 2.
- `RC=N` builds a release candidate, `X.Y.Z-rcN`.

## Not done yet

- The Chihiro games xbased doesn't run: the Gundam Card Builders, Quest of D, and the cabinet games that need a touch
  panel or a network of cabinets.
- The gun games have no recoil: xbased has no recoil output for them.

## Credits and licences

- [xbased](https://github.com/crazyriddler/xbased) by crazyriddler, GPL-3.0-or-later.
- The Station interface: [SwanStationPS5](https://github.com/darkxex/SwanStationPS5) by AngelXex, reworked by
  JJBurtenshaw as [StubStation-PS5](https://github.com/JJBurtenshaw/StubStation-PS5).
- Everything else, with its licence: [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md) and
  [`systems/chihiro/THIRD-PARTY.txt`](systems/chihiro/THIRD-PARTY.txt).

ChihiroStation is GPL-3.0-or-later. The release zip's `licenses/` folder holds the licences, xbased's PS5 patch and
`SOURCE.txt`, which says where the source of each build is. It plays no games by itself: use your own dumps of arcade
games you own.
