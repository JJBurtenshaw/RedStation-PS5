# RedStation in a PS VR2 headset

RedStation is the Virtual Boy with Beetle VB. It wasn't to be released until its PS VR2 view worked without fault: this
is how it was built towards that, and how it works in 1.0.0.

## Where it stands

**Stage 1, the TV (0.1.0).** The app, the emulator and the two eyes:

- Beetle VB always draws both eyes side by side, in white (`apply_vb_options` in `src/core/host.c`): its accurate CPU,
  its own OpenGL VR view left out of the build (`tools/build-beetle-vb.sh`).
- `src/core/stereo.c` splits each frame into a picture for each eye (384 x 224 brightnesses), and those two pictures
  are the frame from then on. The TV's views are made from them: 2D (the left eye's), red/cyan and red/blue anaglyph, a 3D
  TV's side by side (each eye centred in its half of a 16:9 picture, so the TV's stretch keeps the game's parallax), and
  cross-eyed; coloured red on black, or white, green, amber or blue. None of it touches the emulator, so any view can be
  chosen while a game runs, paused or not.
- Tested on a PC: `tools/test-beetle-vb.sh game.vb` runs the core as the app does and writes every view of the last
  frame (`build/beetle-vb-test/view-*.ppm`); `make test-stereo` checks the views pixel by pixel.

**Stage 2, the headset (tested on the console, firmware 13.40, for 1.0.0).** Each eye's picture goes to its own screen in the
headset:

- Settings > PS VR2 (its own tab: Use PS VR2, Screen size, Distance; the last two locked while it's off), and the same
  on the first start's PS VR2 page, in the BIOS page's place. StubStation has the tab and the page without the code
  (STATION_VR_UI without STATION_VR), so a new system started from it has them ready.
- `src/platform/vr/vr.cpp`: a thread of its own. Off: nothing loaded. On: `hmd2::init`, then a cheap probe every 4 s
  while there's no headset; in a session, each frame the eyes (`stereo_copy_eyes`, whole frames only) are drawn on a
  screen placed by the headset's field of view, each eye's 31.5 mm to the nose's side at the chosen
  distance, nearest-neighbour (the pixels sharp), in the LEDs' colour. A buffer is drawn again only when the game drew a
  new frame. The headset switched off ends the session; the TV goes on.
- `third_party/hmd2` is Photo Splat VR's library, unchanged, built only into RedStation (`hmd2_build.cpp`). The
  headset's modules are loaded at run time; the title's only new import is libSceSysmodule.

Two things the PS5 needs before a title gets a headset session at all (photo-splat-vr's and HLA-PSVR2's findings; the
first test, without them, failed loading libSceHmd2 and the PS5 showed the app flat in its cinematic mode):

- the PS VR2 identity in `systems/vb/sce_sys/param.json`: `attribute` 0x62000000, `attribute3` 0x4080c40 (PS VR2 app,
  VR-only, 120 Hz and VRR, hand tracking), exactly as Photo Splat VR 0.7 ships it, which still plays on the TV alone;
- the VR system modules loaded first thing in `main`, before the storage is unlocked (`vr_preload`).

Since the first working test:

- Each eye's buffer is 2048 a side (the library's default is 1024): at Medium the screen is about 700 pixels wide for
  the Virtual Boy's 384, where at 1024 it was about 350, fewer than the columns it showed (some were dropped, others
  doubled, differently in each eye). It's scaled "sharp bilinear": every source pixel a flat square, only the line
  between two blended, so every column is as wide as the next; worked out once a game frame, then copied.
- The interface in the headset: whenever the game isn't on screen (the shelf, Settings, the game menu), the TV's picture
  is scaled down on the GPU every other frame (960x540, `src/platform/vk/vk_mirror.inc`) and shown flat on a 16:9
  screen of the same size, the same in both eyes; the game in 3D as soon as it's back.
- The 3D shelf (Settings > PS VR2 > 3D shelf, on by default): while nothing but the interface is on the screen, it is
  drawn twice more for the headset, once for each eye (two 960x540 passes into images of the screen's format, blitted
  side by side into the mirror). The shelf's boxes are already 3D, projected by the CPU (`src/ui/case3d.c`), so each
  case is drawn three times into the interface's list (`plat_draw_view`, the batches' views in `vk_ui.inc`): for the
  TV as before, and for each eye with the camera moved half of 12 model units (the case is ~63 wide, the camera 95
  away) to that side and turned so the case's own plane stays put (a point at depth z moves by
  `shift * scale * (1 - persp)`), plus the shelf's depth: the cases beside the middle one up to 60 canvas pixels
  further back as they shrink (`SHELF_DEPTH_PX`, coverflow.c). Text, menus and the background are drawn once, seen by
  everyone, at the screen's plane. The TV's picture is unchanged.
  The eyes' background is black by default (Settings > PS VR2 > Background: `shelf_backdrop` draws the theme's
  background for the TV alone and black for each eye), so the covers stand out in the dark; As on the TV keeps it.
- The screen fixed in the room (Settings > PS VR2 > Screen, the default): a flat, upright rectangle in the room, at the
  chosen distance in front of where the head was, facing where it faced (its heading only). Each frame both eyes are
  drawn as they see it from where they are (the pose hmd2 predicted, the one the frame is submitted with): per pixel, the
  eye's ray met with the screen's plane, sharp bilinear as before, a black texel round the picture to smooth its edges.
  So reprojection only corrects the last few milliseconds and never shows anything from beyond the picture. (A first
  try submitted every frame as drawn from one fixed pose and let reprojection turn it: looking away showed the other
  eye's half of the buffer, its edges stretched, and the picture upside down behind.) The tracker starts in a frame of
  its own and re-anchors a second or two later with a jump of about 90 degrees (Photo Splat VR's logs, and the first
  test: the screen 90 degrees to the right), so the screen is placed once the pose has held still for half a second,
  and again whenever a sample turns faster than a head can (25 degrees at 1200 degrees a second). Until then it
  follows the head. Options held for a second places it in front again (`vr_recentre`), as in the headset's own games;
  a shorter press goes on as Options when it's let go. Follows your head submits the predicted pose, as before.

**To test on the console** (the log, `/data/RedStation/logs/`, has a `vr:` line for each step):

1. Settings > PS VR2 > Use PS VR2 on, headset off: nothing changes, `vr: no headset session (PSVR2 is off ...)`.
2. Headset on: within about 4 s the notice "PS VR2: the game is in the headset"; a dim red screen with no game, the game
   in it once one starts. `vr: session open` and `vr: screen ...` give the sizes.
3. The depth: a near thing must look near. If the depth feels inside out, the eyes are swapped (tell me).
4. Screen size and Distance while playing: they change at once.
5. The shelf in the headset: the middle box stands out from the screen, the others further back; turning a box
   (right stick) shows its depth. 3D shelf off: the flat picture, as before. In the game's menu (the game picture
   behind it): flat.
6. Turn your head: the screen stays put (`vr: the screen placed in the room ...`), nothing beside or behind it; Options
   held for a second brings it in front again; Screen > Follows your head keeps it in front of your eyes. The log's
   `vr: the screen in the room drawn in ... ms` every 10 s: under about 8 ms.
7. Headset switched off and on, Use PS VR2 off and on, during a game: the game never stops.

## How the headset part fits

The headset needs exactly what stereo.c already keeps: `stereo_eye(STEREO_LEFT / STEREO_RIGHT)`, one picture an eye,
with a frame counter. Nothing about the emulator changes for VR.

The PS VR2 side comes from [photo-splat-vr](https://github.com/Papyszoo/photo-splat-vr) (GPL-3.0, credited, with what
it credits: PS5VR by Husam Osman, HLA-PSVR2 by theghostonline, and the tiled memory layout of
[ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan)'s CPU renderer by mpereiraesaa): its `platform/ps5/hmd2` library, about 2,500 lines, which

- loads the PS5's own VR modules (libSceHmd2, libSceVrTracker2) at run time, with each firmware's export table
  (5.50 to 13.60);
- opens the headset's VideoOut port (bus 32) with three eye buffers, side by side, in the headset's tiled layout, that RedStation fills from the CPU;
- submits each frame through the PS5's reprojection at the headset's 120 Hz, with the head pose it was drawn for;
- says when the headset is put on, taken off, switched on or off.

The plan, step by step, each one tried on the console before the next:

1. **Bring the library in** as `src/platform/vr/` (C++, compiled into every app's build like the rest of `src/`, but only
   called by RedStation), with a C header of our own: `vr_open`, `vr_frame(left, right)`, `vr_close`, `vr_headset_on`.
   No other app's code changes.
2. **A test scene first**: Settings > Display > 3D view gets *PS VR2*. With it, the first test only puts a fixed grey
   frame and a crosshair in each eye: proof that the session opens, the frames arrive at 120 Hz, and the TV keeps
   RedStation's own picture (the app's Vulkan output on the main VideoOut port, beside the headset's on bus 32; this is
   the one thing photo-splat-vr doesn't do the same way, as it writes the TV's picture itself).
3. **The game in the headset**: each frame, each eye's picture is drawn, red on black, onto a screen in the dark, its
   size and distance as in the Virtual Boy's visor (a comfortable default, then Settings to make it larger, nearer or
   further). The screen stays fixed in the room (or, a setting, in front of your eyes wherever you look, as the Virtual Boy's
   visor did).
4. **Its own pace in both**: the game runs at 50.27 Hz, the headset at 120 Hz. Reprojection shows the newest frame at
   every refresh, so no frame is skipped; the TV keeps its VRR.
5. **Put on, taken off**: headset on during a game, the game moves to the headset; off, back to the TV, the game never
   stopping. The menus show on the TV and, flat, in the headset.
6. **Every firmware the library knows**: tried on yours first (which firmware is it?), then on as many others as testers
   have.

## What "without fault" means here

Before release, each of these is checked on the console:

- A whole game played in the headset (Wario Land, an hour), no frame dropped, no judder, nothing uncomfortable: both
  eyes always the same frame, never one eye a frame behind.
- The depth right: the right picture in the right eye (a test of the eyes swapped is on the list: it's easy to get
  backwards and it hurts).
- Put on and taken off ten times during a game, switched off and on, with no crash and the game never stopping.
- Every 3D view on the TV still right, and every other Station app unchanged.
- Starting with no headset, with one plugged in but off, and on a firmware the library doesn't know: the TV, as now.

## What was decided in the headset

- The screen's defaults: Medium (48 degrees) at 2 m, judged in the headset.
- Fixed in the room by default (look around it; Options held brings it in front again), with Follows your head (as the
  Virtual Boy did) a setting.
- The shelf in 3D (each eye's view of the boxes) on black by default, the theme's background a setting.

## Still open

- Whether to offer a "big screen in VR" for the other Station apps (the same library, a flat picture instead of two;
  the 3D shelf's code is the apps' shared interface already).
