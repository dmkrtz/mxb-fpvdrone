# Architecture

State: Stable version 1.4.1 (`FPV_VERSION`, December 2026; it contains everything since 1.3.2). `FPV_BUILD_LABEL` names a development build in the log; later development (Preview channel) continues on `master`. Game: MX Bikes (64-bit, OpenGL, fixed-function style GL calls).

## Two modules

| Module | File | Lifetime | Contains |
|---|---|---|---|
| Loader | `plugins/mxb_fpvdrone.dlo` (`loader.cpp`, `camhook.h`, `pad_route.cpp`, `race_host.h`) | whole game session | everything that must survive a reload: the plugin interface callbacks (race data), the GL import hooks, the camera code hook, controller routing |
| Core | `plugins/mxb_fpvdrone/fpvdrone_core.dll` (`core.cpp` and the headers below) | hot-reloaded | the drone itself: flight, follower, HUD, shadow, model, audio, settings |

The loader watches the core file. When it changes, it copies it to `core-<pid>-<n>.dll`, loads the copy and swaps it in; the old core gets `detach()` first and saves its state into `Persist`. So `./build.ps1 -Publish` updates a running game within a second. The loader can only be replaced with the game closed (`./build.ps1 -Install`).

The interface between the two is `core_api.h` (`Host`, `Core`, `Camera`, `Frame3D`, `Persist`). `CORE_ABI` is 8 (4: `Frame3D::fovScale`; 5: camera raw copy and game FOV write; 6: `Host::spectate`; 7: `Host::event`; 8: `Host::net` / `netStart`). The core also accepts loaders with ABI 3 / 4 / 5 and then runs with less (no FOV control on 3), so a core update never forces a game restart.

## Rules (keep them)

- **The core installs no hooks.** Hooks live in the loader. The core may read and write plain game memory.
- **Track data only from live game memory or the plugin interface.** Never open PKZ or track files.
- **Do not clear the rider render flag at rider +0x50C4.** It caused rider jitter and audio stutter.
- **No callbacks into the core from other modules** (MXB-UI settings use `Poll()`): a callback would pin a stale module after a reload.
- GL state the core changes must be put back, including pixel-store state and the texture matrix (not covered by `glPushAttrib`).
- `__try` must not share a function with C++ objects that need unwinding (split it out, see `hud.h` `pingScan`).
- The drone only changes the local camera, so it can be used online. Other players only see it if the player agrees (F8 > Online, off by default): `online.h` talks to our own relay, see `relay/PROTOCOL.md`.

## What the loader does

- **Race data** (`race_host.h`): official plugin interface - `RaceTrackPosition` (rider id, position, yaw, lap progress, crashed), `RaceAddEntry` (names), `TrackCenterline` (segments). Exposed to the core as `readRace` / `riderName`.
- **Camera** (`camhook.h`): code hook on the game's per-pass view setup at `exe+0x249790`. `ctx+0x30` points to the camera, `camera+0x60` is the world matrix. The main pass is recognised by `ctx - camera == 0xE8` (rider / shadow passes: `0xF0`). Replacing the matrix there makes the game itself render, cull and LOD from the drone. The first 16 bytes are compared before installing; on mismatch the hook is not installed.
- **GL import hooks** (`loader.cpp`): `SwapBuffers` (calls `core->frame`), `glMatrixMode`, `glLoadMatrixf`, `glFrustum`, `glOrtho`, `glLightfv`.
  - The first frustum of a frame with the screen aspect is the main view; its projection goes to `Frame3D::proj`.
  - `Frame3D::fovScale` (ABI 4) scales every frustum with the screen aspect: the drone's field of view.
  - The sun direction is taken from `GL_LIGHT0` (`GL_POSITION` with w = 0) into `Frame3D::sun`.
  - `Frame3D::hideUi`: from the first `glOrtho` after the main frustum, colour writes are masked until the next frustum - this hides the game's 2D UI. The game never calls `glColorMask` itself.
- **Controller** (`pad_route.cpp`): while the drone flies, the game's XInput adapter gets neutral input; the system and other UIs are not touched.
- **Stage** (`Host::stage`): 0 menu, 1 event (spectating / replay), 2 riding.

## Core files

| File | Purpose |
|---|---|
| `core.cpp` | per-frame entry, order of drawing, `GetCore` |
| `drone.h` | input, free flight, viewpoints, third person, builds the camera matrix |
| `acro.h` | Acro / Angle flight: attitude, rates, thrust, L1/R1 roll latch - see ACRO.md |
| `chase.h` | lock, follower, rider switching, idle orbit, centerline helpers - see FOLLOWER.md |
| `depth.h` | collision surface from the game's depth buffer (readback through pixel buffers with fences: mapped only when the GPU is done, never waited for; every 2nd/4th frame, none while the view stands still, all buffers freed when the drone is off): per 1 m cell the latest surface height and the highest surface (`top`), `zbuf::wall()` |
| `ground.h` | ground height and collision for moving the drone (depth buffer, then centerline, then riders) |
| `hud.h` | bottom HUD, rasterised with GDI into one texture; ping lookup |
| `shadow.h` | drone shadow: one quad with a precomputed silhouette texture |
| `model.h` | third-person drone model, lit in software |
| `spatial.h` | game audio: listener at the drone, distance-based gain focus |
| `buzz.h` | drone sound: 4 motors synthesised in an own thread, played with XAudio2 - see SOUND.md |
| `tune.h` | settings and presets in MXB-UI (F8), MXB-UI interface hiding (plugin API 3), plugin window and input capture (API 4), reads the events of the main-menu button (API 5) |
| `i18n.h` | translations: `tr` / `tw`, language files `lang/<code>.json`, the OSD's extra characters - see I18N.md |
| `share.h` | settings export / import: one page as a text code `FPVD1;<page>;key=value;...`, validated on import (used by `tune.h`) |
| `hwwatch.h` | developer tool: hardware watchpoint on a game address (`hwwatch.flag`) |
| `mxbui_plugin_api.h` | MXB-UI plugin API (copied from the mxb-ui repo, API 5: menu button, scene focus) |
| `menufocus.h` | the drone button in MXB-UI's main menu bar (`SetMenuButton`) and the camera / depth of field on the menu drone (`SetSceneFocus`); only the plugin says where to look, the camera is MXB-UI's. Needs MXB-UI with plugin API 5 |
| `showroom.h` | the own drone hovering beside the own rider (setting `show_ride`) and holding still in the menu; display only |
| `online.h` / `netwatch.h` | online room: token from servers.mxb-mods.com, WebSocket relay at fpv.mxb-mods.com, other players' drones (cached `rtmodel` files); the game server's address from the socket table - see `relay/PROTOCOL.md` |
| `rtmodel.h` / `parametric_*.h` | runtime drone models: `mxbfpv1` parts lists and the native `mxbfpv2-parametric` format (geometry, LED glow `parametric_draw.h`, lighting) - see `PARAMETRIC-ALPHA-7.2.md`, `LED.md` |
| `qmenu.h` | Quick Menu (hold F6 / Select): model, navigation, operating-mode plans; pure logic, works without MXB-UI |
| `input_core.h` / `input.h` / `state.h` / `cfg.h` / `rig.h` | 1.4 input layer, state axes, tolerant settings file, motion reference and camera rig - see `INPUT.md`, `STATE-CONFIG.md`, `RIG.md` |
| `stable_target.h` / `switch_plan.h` / `tele_filter.h` / `handover.h` / `shots.h` | follower pieces of the 1.4 line: stable target, smooth rider switching, telemetry buffer, hand-over when leaving Watch / Follow, Broadcast / Hybrid presets (pure C++, natively tested in `tools/`) |
| `fovmem.h` / `replaycam.h` / `resume.h` | field of view through the game's own camera, replay camera on Free Roam, keeping the event identity across a core reload |

## Frame order in the core

1. Read the race feed, sample the depth buffer (`depth.h`).
2. `drone::update`: input, follower or free flight, write the camera world matrix to `Host::camera` (used by the game for the *next* frame).
3. `buzz::update`: drone motion -> motor speeds for the sound thread (a few floats, no audio work here).
4. Draw into the finished frame: shadow, model, then the HUD. The pose the image on screen was drawn with is kept in `drone::drawn` / `drone::drawnView`, so overlays match the picture and not the newer drone state.

## Build and release

- Visual Studio 2022 with C++ tools; `build.ps1` configures with CMake, builds, runs the controller routing test.
- `-Publish`: copy the core next to the plugin (stage file, then rename). `-Install`: also the loader, game closed.
- Settings file: `fpvdrone_settings8.ini`. The number is raised whenever defaults change, so new defaults take effect (user values are reset).
- Log: `plugins/mxb_fpvdrone/fpvdrone.log`.
- Releases through MXB-UI's updater: see `MXBUI-UPDATES.md`; from GitHub (workflow `release.yml`, key as secret): `docs/RELEASE-CI.md`.
