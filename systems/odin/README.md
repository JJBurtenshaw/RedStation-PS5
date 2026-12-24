<!-- OdinStation's README: the README.md of the OdinStation repository (release-station.sh copies it there; its paths
     are from the repository's root). -->
<p align="center"><img src="systems/odin/art/station-logo.png" width="240" alt="OdinStation logo"></p>

# OdinStation-PS5

> **Work in progress.** The Gaelco 3D games run at full speed on a PS5 (Radikal Bikers, Speed Up and Surf Planet tried);
> Rolling Extreme is in, untried; the GPU boards aren't in yet.

**Odin's arcade emulation for jailbroken PS5**, by JJBurtenshaw. It runs
[Odin](https://github.com/Tovarichtch/Odin) by Réda Chérif-Touil (the SEGA Hikaru and Gaelco 3D arcade emulator)
inside the Station interface that YmirStation, TurboStation, MegaStation and CycleStation share.

## Where it stands

| Board | Games | State |
|---|---|---|
| **Gaelco 3D** | Radikal Bikers, Speed Up, Surf Planet, Football Power | Runs at full speed on a PS5 (Radikal Bikers, Speed Up, Surf Planet). Ball kicks, link and force feedback not in yet. |
| Gaelco C82 | Rolling Extreme | Runs at full speed on a PS5 (an old dump of `roe.ic17` with one bad bit is repaired on the fly). Its TMS320C82 runs through Odin's x86-64 code generation, given the PS5's executable memory (`cores/odin/ps5_exec_shim.h`). |
| Gaelco PowerVR | ATV Track, Smashing Drive, Gaelco Football | In, not yet tried on a PS5: Odin's Vulkan drawing of the Neon 250 on the host's GPU, as the Hikaru's. Gaelco Football's balls and the woofer channel not in yet. |
| SEGA Hikaru | Air Trix, Brave Firefighters, NASCAR, Planet Harriers, Star Wars Racer, Virtual-On Force | Runs at full speed (Air Trix). Odin's Vulkan renderer is in, not yet tried on the console ([`docs/HIKARU.md`](docs/HIKARU.md)). Needs the shared sets `hikaru` and `mie`. |

The Gaelco 3D board draws its own picture on the CPU (576 × 432, as Odin does at 1x), so it needs nothing beyond
what every Station app already has. The other boards need Odin's Vulkan renderer moved onto the Station's
presenter, which is the larger job (see *Next steps*).

## Games

Odin opens MAME sets: copy `<set>.zip` (for example `radikalb.zip`) to `/data/OdinStation/games/`. The Gaelco 3D
games also need the boot program of their TMS320C31, `c31boot.bin`. Odin takes it from the game's own set when the
set has it, and otherwise from a shared set (`tms320c31.zip`) in the games folder or the BIOS folder. Odin's game
list (`odin-games.json`) comes with the app, so the sets are checked against the files and CRCs Odin expects.

### Controls (Gaelco 3D)

| Pad | Cabinet |
|---|---|
| Select | Coin |
| Start | Start |
| Left stick | Handlebar, wheel or stick |
| R2 / L2 | Accelerator / brake (analog when the game has a pedal) |
| Cross, Circle, Square, Triangle, L1, R1 | Buttons 1 to 6 as Odin's game list names them (where the list gives a button its own pad input, that one instead) |
| D-pad up, held 1 s | TEST (operator menu); in it, D-pad down is SERVICE (the next item) |
| R3 | SERVICE |

Football Power's ball kicks, the cabinet link, force feedback and the operator settings Odin keeps between runs aren't
in yet.

## Building

This repository is StubStation-PS5's source with one more system, `odin`, as every Station app is
([`docs/STATION.md`](docs/STATION.md)).

```bash
git submodule update --init --depth 1 third_party/odin third_party/rcheevos third_party/swanstation
git -C third_party/odin submodule update --init --depth 1 3rdparty/jansson
gh auth login                    # the build downloads the PS5's Vulkan driver with gh
make SYSTEM=odin                 # dist/PPSA98649/ and dist/OdinStation-PS5-v<version>.zip
```

- `tools/build-odin.sh` builds Odin's machine code and the core (`cores/odin/odin_libretro.cpp`) with the PS5's
  clang for Zen 2, packs them into `build/odin-ps5/libodin.a` with only `odin_retro_*` exported, and copies Odin's
  game list into the app's assets.
- `tools/test-odin.sh` builds the same core for the PC and checks it, without a game (what it refuses) or with one:
  `tools/test-odin.sh ~/roms radikalb 1800` runs 30 s and writes the last frame to `build/odin-pc/radikalb.ppm`.
- `make SYSTEM=odin APP_CORE=stub` builds the app with StubStation's test core instead.

Title ID: PPSA98649. Data folder: `/data/OdinStation`.

## Next steps

1. **Finish checking the Gaelco 3D games** on the PS5: Surf Planet and Football Power, sound, save states, and the
   pad mapping of each cabinet.
2. **The rest of the Gaelco 3D cabinet**: Football Power's ball kicks (Odin's `BallKick`), the operator settings
   Odin keeps in `kept.bin`, and force feedback for Speed Up.
3. **Rolling Extreme** (Gaelco C82): try it on the PS5 (its speed rests on Odin's code generation working there).
   It learns its handlebar's travel at each start: turn the left stick to both ends once. Its cabinet link and
   handlebar motor aren't in yet.
4. **The GPU boards** (Hikaru, then PowerVR): Odin's Vulkan renderer through the Station host's libretro Vulkan
   interface ([`docs/HIKARU.md`](docs/HIKARU.md)). Hikaru also has to keep up with two SH-4s at 200 MHz on Zen 2,
   which step 1 shows.

## Credits and licences

- [Odin](https://github.com/Tovarichtch/Odin) by Réda Chérif-Touil, GPL-3.0-or-later (`third_party/odin`).
- The Station interface: [SwanStationPS5](https://github.com/darkxex/SwanStationPS5) by AngelXex, reworked by
  JJBurtenshaw; see [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md) and `systems/odin/THIRD-PARTY.txt`.

OdinStation is GPL-3.0-or-later. It plays no games by itself: use your own dumps of arcade boards you own.
