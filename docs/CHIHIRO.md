# Sega Chihiro in ChihiroStation: xbased's core on the PS5

ChihiroStation runs Sega Chihiro games with the Chihiro emulation of [xbased](https://github.com/crazyriddler/xbased),
crazyriddler's original Xbox emulator (GPL-3.0, like the Station apps). The Chihiro is an Xbox inside (a Pentium III,
the NV2A GPU, the MCPX sound) with 128 MB, a media board that reads the GD-ROM into its DIMMs, and a JVS I/O board.
xbased doesn't emulate the Pentium: it translates the game's 32-bit x86 into x86-64 (`native/cpu/cpu_x86.cpp`, on
Zydis), stands in for the Xbox kernel (`native/kernel/`), draws the NV2A's work with Vulkan (`hw/xbox/hle/`) and
emulates the sound chip. The Chihiro's own parts are in `native/arcade/`: the media board, the GD-ROM (a `.chd` read as
MAME keeps it), the disc's key from the set's zip (`pic.c`), the JVS board (`jvs.c`) and the game list (`profiles.c`).

This is the plan, in steps, as `docs/HIKARU.md` was OdinStation's.

## Step 0 (in): the app

`make SYSTEM=chihiro` builds ChihiroStation (PPSA98662) with the test core in the emulator's place:

- `src/profiles/chihiro.h`: the arcade shelf (Supermodel-PS5's and NaomiStation's), MAME's sets as games, a game's
  versions in one menu, the buttons' help as a game starts, Hide non-games, the coin and Test buttons.
- `src/core/chihiro_games.c` and `.inc`: MAME's 41 Chihiro sets (`tools/make-chihiro-games.py`, from MAME's
  `chihiro.cpp` and xbased's `profiles.c`): title, version, maker, year, media, the disc's CHD, the media board, the
  cabinet's controls, a card reader, and whether xbased knows the game (it plays the GDX discs; the CDV discs, Quest of
  D and the Gundam Card Builders, it doesn't know).
- `src/ui/settings_chihiro.inc`: OdinStation's arcade rows, with gyro aiming for the gun games (`src/controls.c`).

The switches NaomiStation's code had under its name are now the profile's, so ChihiroStation shares them:
`STATION_ARCADE_SETS` (OdinStation too), `STATION_MAME_FOLDER` with `STATION_BIOS_SETS`, `STATION_ARCADE_PADS`,
`STATION_NON_GAMES`, `STATION_NO_QUICK_RESUME` and `STATION_GAME_HELP` (OdinStation's button help).

## What the PS5's compiler says of xbased today

Every core source compiled with `tooling/prospero-clang18 -fsyntax-only` (xbased at `2d7bb3e`, its dependencies from
`tools/fetch_deps.sh`): 99 of the 124 C and C++ files of the core and its renderer compile as they are. The rest:

| What | Files | The fix |
|---|---|---|
| Linux's own calls: `memfd_create`, `gettid`, `prctl`, `<linux/futex.h>`, `CLOCK_MONOTONIC_COARSE`, `pthread_setname_np`, `MAP_NORESERVE` | `core/vm.c`, `irq.c`, `core.c`, `dev/nv2a.c`, `kernel/ke.c`, `apu/apu.c`, `hle/util/thread.c`, `compat/linux/*`, `cpu/*.cpp` | a `compat/ps5` beside `compat/linux`: `shm_open(SHM_ANON)`, `thr_self`, `_umtx_op` (LindberghStation's futex), `CLOCK_MONOTONIC_FAST` |
| The signal context: `uc_mcontext.gregs[]` | `hle/glue.c`, the fault handler | FreeBSD's `mc_rip`, `mc_rax`...; the PS5's layout as Flycast's patch and LindberghStation found it |
| Savestate layouts checked by size (`static_assert`): a `pthread_mutex_t` is a pointer on FreeBSD | `dev/aci.c`, `nvnet.c`, `ohci.c` | their `.def` lists, or the asserts per platform |
| SDL3: the audio stream, the Vulkan surface, the Communicator's microphone | `dev/apu/out.c`, `hw/xbox/hle/vk/vkdev.c`, `swapchain.c`, `dev/communicator.c` | the libretro side (step 2): audio batches, the host's Vulkan device, no microphone |
| `_umonitor` (WAITPKG, not on Zen 2) | `hw/xbox/hle/vk/back.c` | the plain spin it falls back to on other CPUs |
| zlib's header | `arcade/pic.c`, `state/*.c` | the app's zlib (the SDK has it) |

## The hard part: guest memory on 16 KiB pages

xbased's guest memory (`core/vm.c`) is a 4 GiB reservation, the guest's address x at `base + x`, and the console's
RAM one shared memory object mapped at every address the guest's page tables put it, page by page, so a page written
at one address reads the same at another. Device registers, the GPU's dirty tracking and the JIT's return stack all
work by protecting pages and taking the fault.

Its pages are the Xbox's, 4 KiB. The PS5's are 16 KiB (LindberghStation found the same): a mapping or a protection
covers four Xbox pages at once. The ways through, cheapest first:

1. **Physical pages that match their addresses.** xbased's kernel picks the physical page for every virtual one
   (`kernel/mm.c`, `kernel/paging.c`). If it picks them so that a 16 KiB block of addresses always lands on one 16 KiB
   block of RAM (the physical address the same modulo 16 KiB as the virtual one, the four pages together), every
   mapping is a whole host page. The contiguous window (0x80000000) already is. What's left is a block the game maps
   only partly, or with different protections on its pages: those are rare (guard pages, the XBE's section edges) and
   can be handled in the fault handler, the access emulated.
2. **Dirty tracking and MMIO at 16 KiB**: more pages counted dirty than were written, which costs uploads, not
   correctness; device registers sit in their own blocks (0xFD000000 and up) already.
3. If 1 is too often wrong: a software check in the JIT's memory accesses for the few blocks that need it.

This is checked first, on the console, before anything else of xbased is ported: a payload that maps one shared object
at two addresses, protects a block and takes the fault, as `lindbergh-probe` did for LindberghStation.

## The steps

1. **The probe** (above): shared memory at two addresses, 16 KiB protection faults, the signal context's registers, the
   4 GiB reservation, and executable memory for the JIT. `cores/xbased/probe/xbased_probe.c`, built by
   `tools/build-xbased-probe.sh` into `dist/xbased-probe.elf`: send it to the ELF loader (`nc -q 1 <PS5 IP> 9021 <
   dist/xbased-probe.elf`); its report comes back over the connection and stays in
   `/data/ChihiroStation/xbased-probe.log`. On a PC (Linux) it passes all 16 of its checks.
2. **xbased's core as one archive** (`tools/build-xbased.sh`, as `tools/build-odin.sh`): `native/` without `app/`, and
   `hw/xbox/hle/`, compiled with the PS5's clang, with `compat/ps5`, its globals kept to itself (`ld.lld -r`, only the
   libretro functions exported). Its dependencies: Zydis, xxHash, volk, glslang, SPIRV-Reflect, libchdr. Not libslirp
   (no network play), libusb, GDOX, librashader or SDL3.
3. **A libretro core around it** (`cores/xbased/xbased_libretro.cpp`, as `cores/odin/odin_libretro.cpp`):
   - `retro_load_game` with the set's zip: its CHD from `<set>/<disc>.chd` beside it or in a `chds` folder
     (`chihiro_games.inc` has the disc's name), its key from the zip (`nc_arc_key`, given the zip itself rather than
     every zip in the folder);
   - Vulkan through the host (`RETRO_HW_CONTEXT_VULKAN`, as Odin's Hikaru renderer): xbased's `vkdev.c` takes the
     host's device, and its swapchain becomes an image handed to `set_image` each frame;
   - the sound from `apu_out_push` to the audio batch;
   - the JVS board fed from the pads (`nc_jvs_set_test`, the switches and analog channels), the gun games' sight
     from the host's light gun, the wheel from the stick and triggers;
   - the board's saved data (the media board's settings and records, `nc_chihiro_save_name`) in `saves/`, and save
     states through xbased's own (`native/state/`).
4. **The app**: `APP_CORE ?= xbased` for `SYSTEM=chihiro`, `STATION_TEST_CORE` out of the profile, the core's options
   (internal resolution, the frame rate) as settings rows.
5. **One game first**: OutRun 2 (`outr2`), then the gun games and the rest.

## Where a game's files are

As MAME keeps them, which is what xbased reads too:

```text
roms/outr2.zip            the PIC's dump (317-0372-com.data): the disc's key
roms/outr2/gdx-0004a.chd  the GD-ROM
chds/outr2/gdx-0004a.chd  ... or in MAME's CHDs folder beside the ROMs one
```

`chihiro.zip`, MAME's BIOS set, isn't needed: xbased stands in for the board's kernel and media board firmware.
