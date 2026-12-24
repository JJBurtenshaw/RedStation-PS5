# Hikaru in OdinStation

SEGA Hikaru support comes in two steps, because Odin draws the board's 3D and 2D on the GPU.

## Step 1 (in): the board runs, the screen is black

`cores/odin/odin_libretro.cpp` builds Odin's `Hikaru` board for the Hikaru sets (`airtrix`, `braveff`, `pharrier`,
`swracer`, `sgnascar`, `von4` and the two originals), with the shared sets `hikaru` and `mie` found in the games
folder or the BIOS folder. The two SH-4s run through Odin's x86-64 code generation, with the PS5's executable memory
(`cores/odin/ps5_exec_shim.h`). The ARM7, the Z80 of the MIE and the AICA sound run too, and the JVS cabinet is fed
from the pads (`HikaruBoard::Pad`). The core shows a black 640 × 480 picture at the board's frame rate.

What this step checks on the console:

- that the sets load and the board boots (sound from the attract mode, the test menu's beeps with L3);
- whether two SH-4s at 200 MHz keep up on Zen 2: the sound stutters, or doesn't, without any rendering cost;
- save states.

## Step 2 (in, untried on the console): Odin's Vulkan renderer through the Station host

Odin's renderer (`host/renderer/hikaru`, about 9,000 lines with its Vulkan half) draws through `HostGraphics`, its
own Vulkan device with a swapchain on an SDL window (`host/gfx/host_graphics_vk.cpp`). In OdinStation it has to draw
on the Station host's device instead and hand its picture over as libretro's Vulkan hardware rendering does:

1. **The host.** `src/core/host.c` accepts `RETRO_HW_CONTEXT_VULKAN` from SwanStation only; it is to accept it from
   Odin too, with the same negotiation (`create_device2`: the presenter's device is the core's).
2. **A `HostGraphics` for libretro.** A new backend in the core in place of `host_graphics_vk.cpp`: the device, the
   queue and the command buffers come from `retro_hw_render_interface_vulkan`, and the picture Odin would present
   to its swapchain is instead an image given to `set_image` each frame. No SDL, no window: `clear_window`,
   `show_window` and the like are left empty.
3. **The renderer in the build.** `tools/build-odin.sh` compiles `host/renderer/hikaru` (its Vulkan half) and its
   GLSL, which Odin's CMake turns into SPIR-V with glslangValidator at build time.
4. **The device's features.** The renderer asks for geometry shaders, fragment stores and atomics, independent
   blend and dynamic rendering. RADV has them, but the Station host creates its device with its own list: the
   negotiation has to add Odin's.
5. **Its pace.** `draw_frame` can run beside the next frame of the board. A first version draws in `retro_run`,
   after the board's frame; a thread comes later if the time is needed.

The PowerVR board (ATV Track, Smashing Drive) is drawn by the same renderer (`pmx_vk.cpp`), so it comes with this
step for little more.

### How step 2 went in

- `src/core/host.c` takes `SET_HW_RENDER` (Vulkan) from Odin's core as from SwanStation's.
- The core asks for it for the Hikaru only. Its `create_device` makes Odin's own device on the host's instance and
  card with `vk::Context::make_on`, which `cores/odin/patches/vk-common-host-device.patch` adds to Odin's
  `vk_common.cpp` (and builds that file without SDL). The host keeps the device; the core never destroys it.
- `LibretroGraphics` is the `HostGraphics` the renderer is made with: only `make_drawing` does anything.
- Each frame: `begin_frame`, the board's frame, `take_frame` and `draw_frame` at 640 x 480, then the card's window
  image is made readable, the commands sent, and the image handed over with `set_image`.
- `tools/build-odin.sh` compiles the renderer, its Vulkan half and the shaders (glslangValidator, as Odin's CMake
  does); Odin's lists of each game's mesh programs go to the app's assets, and the programs are made ready before
  the game starts. The pipeline cache is kept in `saves/odin-programs`.
- The save state holds the renderer's pictures (`HikaruBoard::Screen`), black when there is no renderer.
