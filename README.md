# MXB FPV Drone

Free-flight, lock-on and follower drone camera for **MX Bikes**, as a standalone plugin (`mxb_fpvdrone.dlo`).

The game itself renders from the drone: a code hook on the game's view setup replaces the main camera, so terrain tiles, riders, LOD and culling all follow the drone. No graphics plugin needed.

## Install

1. Download `mxb_fpvdrone-<version>.zip` from the [latest release](https://github.com/dmkrtz/mxb-fpvdrone/releases/latest).
2. Unpack it into `MX Bikes\plugins` (with the game closed). You get `plugins\mxb_fpvdrone.dlo` and the folder `plugins\mxb_fpvdrone` (core, controller icons, lang folder).
Preview (opt-in, for later development builds that are newer than Stable): download `fpvdrone-preview-<version>.zip` from the [pre-release](https://github.com/dmkrtz/mxb-fpvdrone/releases) `v<version>-preview` instead; same steps.
3. Start the game, get on the track and press **F6** (or Options on the pad).

Settings (flight mode, pilot level, follower tuning, drone design, sound) are in MXB-UI's plugin settings (F8; plugin window and input capture need MXB-UI 1.2.30 or newer (1.2.20 Preview), plugin API 4); without MXB-UI the plugin has its own **Quick Menu** (hold **F6** for 0.5 s while the drone flies, hold **Select** on the pad in Modern, **R3 + Select** in Classic): operating modes (Watch, Follow, Broadcast, Free Flight, Target Lock, Acro, Angle, Horizon), rider selection, camera, OSD and every setting. MXB-UI is never required for it (details in `docs/INPUT.md`, "Alpha 6"). Updates arrive through MXB-UI's plugin updater (Stable by default, it carries the 1.4 line since 1.4.1; the opt-in Preview channel is for later development builds, see [UPDATES.md](UPDATES.md)). Online visibility is optional via the [relay](relay/PROTOCOL.md). Every settings page can be exported and imported as a text code ("Share this page", see [docs/ACRO.md](docs/ACRO.md)).

## Main menu button (with MXB-UI plugin API 5)

With a current MXB-UI (plugin API 5, MXB-UI 1.2.30 or newer), the drone adds a button to the top bar of the main menu (`SetMenuButton`). A press swings the menu camera in on the menu drone, circles it slowly and blurs the rest (`SetSceneFocus`); the drone holds still and the page *Drone design* opens beside it. The same view starts when you open the page *Drone design* in the main menu. A second press, **Esc** (it also closes the page window) or leaving the menu brings the camera back; back from another screen the menu drone shows again after 0.9 s. Without MXB-UI or with an older one (plugin API below 5) there is no button and nothing else changes. The code is in `menufocus.h` (the camera is MXB-UI's, the drone only says where to look).

## Languages, hints and settings

Keep the entire lang folder alongside the core. MXB-UI selects the language. The drone remembers it across launches. Untranslated text stays in English. See [language support](docs/I18N.md).

The flight hints switch on keyboard presses, mouse clicks, controller buttons or stick/trigger deflection above 30%. F8 has eight pages (Follow & Watch, Camera, Flight, Controller, HUD & Sound, Drone & Menu, Online, Share settings), see docs/MENUS.md. The flight tuning and default dead zones match 6.1e.

## Controls

Two control schemes (F8 > Controller > Control scheme; independent of the Game / Mode 2 stick layout). **Modern** is the default, **Classic** is the 1.3.2 set below. Changing it cancels what is held; buttons must be let go first.

### Modern (default)

| Pad | Keyboard | Action |
|---|---|---|
| Start / F6 | F6 | Exit / drone on-off (Esc also exits) |
| Select (hold) | F6 (hold) | Quick Menu (an F6 tap switches the drone off on release, a hold opens the menu) |
| LS / RS | W A S D / arrows | Move / look (Fixed: RS X turns, Free Look: RS X pans the camera, Target Lock: RS = framing) |
| LT / RT | Q / E | Down / up |
| LB / RB | PgDn / PgUp | Zoom out / in (manual Acro: after 120 ms; the second shoulder at once = emergency **Hover**, letting go of the pair does nothing) |
| L3 | Shift | Boost |
| R3 | | Recenter / reset the camera framing (no viewpoint flight). Held 0.5 s: Align Body (see below) |
| Select + R3 | Y | Reset Shot: zoom of the view back to 1.0, ends a waypoint flight, resets the follow formation |
| R3 hold (0.5 s) / Select + LB | B | Align Body (manual Target Lock, Subject Relative): the body turns to the target direction |
| A | L | Manual: start Follow. Follow: release. Watch: Follow |
| Y | F | Manual: start Watch. Follow: Watch. Watch: release |
| B | Backspace | Manual Target Lock: release the target (back to the previous camera control). Follow / Watch: release |
| X | G | Camera control: Fixed -> Free Look -> Target Lock |
| D-pad ← → | , . | Select previous / next rider (starts nothing, never takes the drone over, never falls back to the leader) |
| D-pad ↑ ↓ | Home / End | Camera tilt (Action cam: its own tilt, Top Down: height) |
| Select tap | V | View: FPV -> Action -> Third person -> Top Down |
| Select + A | T | Land Here |
| Select + X / B | C / R | Follower centerline / reset offset |
| Select + Y | 0 | Next viewpoint (keys 1-4 / Ctrl+1-4: fly to / save) |
| Select + ← → | Z / X | Flight mode - / + |
| Select + ↑ / ↓ | H / M | OSD / sound |
| Select + RB | N | Action camera gimbal on / off |
| Select hold (0.6 s) | | Open Quick Menu |
| | Ctrl+D | Debug line in the HUD and `flw` lines in the log |

The Quick Menu provides alternatives to the Select combinations.

### Classic

| Pad | Keyboard | Action |
|---|---|---|
| F6 / Options | F6 | Drone on/off (Options exits) (Esc also exits); also hides the MXB-UI interface / replay overlay |
| | H / Space | Hide / show the drone OSD |
| LS / RS | W A S D / arrows | Move / look |
| LT / RT | Q / E | Down / up |
| LB / RB | Z / X | Tap: previous / next flight mode (FREE, ACRO, ANGLE, HORIZON, TRAINER, CUSTOM = your own F8 set-up); both (acro): hover / level out |
| L3 | Shift | Boost |
| A | L | Follow the rider under the crosshair / release |
| Y | F | Watch him (aim only, the drone stays) / switch follow <-> watch |
| D-pad ← → | , . | Previous / next rider (race order); with nothing locked: right = leader, left = last rider (starts Follow; not while flying acro) |
| R3 + RB / R3 + LB | Page Up / Page Down | Zoom in / out (up to 10x, never wider than the game; every view keeps its own zoom). LB + RB (hover) always wins |
| D-pad ↑ ↓ | Home / End | Camera tilt (Action cam: its own tilt, Top Down: height) |
| R3 + Y | G | Camera control: Fixed / Free Look / Target Lock (not in acro). Free flight steps Fixed -> Free Look -> Target Lock; follow / watch the other way round. Free Look: the FPV camera pans up to 45 deg off the body (free flight: R3 + right stick X or J / K; follow / watch: right stick X). Target Lock: the camera tracks a rider (free flight: the one under the crosshair, the D-pad picks another); the right stick only moves the framing. In follow / watch the body turns only as far as the camera limit needs. Return behaviour, pan limits and horizon stabilization (0-100 %) are on the camera page of MXB-UI's plugin settings (F8); details in docs/RIG.md |
| X | C | Follower: centerline guidance on/off |
| B | R | Follower: reset offset |
| LS, LT/RT (follower) | | Side and distance / lower and higher (also while the rider stands: orbit him by hand) |
| Select | V | View: FPV -> Action -> Third person -> Top Down |
| Select hold | T | Land here: flies to the ground the camera looks at (the orange cross) and sets down (acro: lands, motors off) |
| R3 | 0 | Viewpoints: overview above the track centre, then the saved ones |
| R3 + Select | | Quick Menu (also F6 held 0.5 s, or the own key set in the Quick Menu: `key_menu`) |
| | Y | Reset Shot |
| | 1-4 / Ctrl+1-4 | Fly to / save a viewpoint (kept until the game closes) |
| | M | Drone sound on / off |
| | Ctrl+D | Debug line in the HUD and `flw` lines in the log |

Free flight and LOCKED IN have momentum: the drone settles with a slight overshoot when it stops or changes direction and leans gently with the sideways stick. Acro and Angle are real quad flight with Mode 2 sticks: flips and rolls on the sticks, LB / RB step the flight mode, LB + RB levels out - see [docs/ACRO.md](docs/ACRO.md). It cannot fly through riders (1.6 m bubble around each bike).

While the drone flies, the controller is routed away from the bike. Without window focus the follower keeps tracking and input is ignored.

One pilot OSD covers every state: the pill bottom left names it (ACRO / ANGLE / HORIZON / TRAINER, FOLLOW, WATCH, FREE), the panel shows the matching values and the control strip with gamepad glyphs ([Kenney Input Prompts](https://kenney.nl/assets/input-prompts), CC0). It shows the followed rider with race position, number, name and ping; the name is coloured green (60 ms) to red (250 ms).

Camera parameters and presets (Smooth / Balanced / Aggressive) are in MXB-UI's plugin settings (F8). Follow style (F8 > Follow & Watch): **Consistent** (default) keeps the distance, side and height you chose, whatever jumps, corners and speed do; **Dynamic** is the cinematic follower of 1.3.2 (opens up and swings out before jumps and in corners).

## Shadow

A soft silhouette shadow (one textured quad) is drawn under the drone. It is skipped while a graphics plugin with its own shadows is active (MXB Graphics ray-traced shadows, Graphics Overhaul, Dirtworks).

## Sound

The drone sounds like a 5-inch FPV quad: four motors whose pitch follows the thrust (punch-outs, throttle cuts), beating between the motors, propwash rumble when it sinks into its own air, wind with speed. Synthesised live in its own thread (XAudio2), no sound files, none of the game's OpenAL voices. On / off and volume: F8 > HUD & Sound.

## Documentation

- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) - loader / core split, files, build, rules for contributors
- [docs/FOLLOWER.md](docs/FOLLOWER.md) - how the follower camera works, all current values
- [docs/ACRO.md](docs/ACRO.md) - Acro / Angle flight: controls, physics, settings
- [docs/SOUND.md](docs/SOUND.md) - drone sound: synthesis, thrust model, fades, settings
- [docs/I18N.md](docs/I18N.md) - languages: de, es, fi, fr, it, pt, ru; how texts and `lang/*.json` work, the check tool, adding a language
- [docs/SETTINGS.md](docs/SETTINGS.md) - every numeric setting with id, default and range (extracted from `tune.h`)
- [docs/INPUT.md](docs/INPUT.md), [docs/STATE-CONFIG.md](docs/STATE-CONFIG.md), [docs/RIG.md](docs/RIG.md) - 1.4 input layer, state axes and settings file, motion reference and camera rig (German)
- [docs/PARAMETRIC-ALPHA-7.2.md](docs/PARAMETRIC-ALPHA-7.2.md), [docs/LED.md](docs/LED.md) - parametric drone models and LED (written during the 7.2 test builds, shipped in 1.4.1)
- [docs/CONCEPT-1.4.md](docs/CONCEPT-1.4.md) - design of the 1.4 line (German, historical planning document; the alpha docs above describe what was built, where they differ the code wins)
- [relay/PROTOCOL.md](relay/PROTOCOL.md) - the relay protocol for seeing other players' drones
- [docs/FINDINGS.md](docs/FINDINGS.md) - what we learned about the game (addresses, render order, audio, pitfalls)
- [docs/ROADMAP.md](docs/ROADMAP.md) - open work, known weaknesses, design for drones visible to other players (relay)
- [UPDATES.md](UPDATES.md) - update channel, what MXB-UI checks, installing by hand
- [MXBUI-UPDATES.md](MXBUI-UPDATES.md) - releasing through MXB-UI's updater
- [docs/RELEASE-CI.md](docs/RELEASE-CI.md) - releasing from GitHub Actions (signing key as a repository secret)

## Updates

MXB FPV Drone updates through its own channel, independent of MXB-UI and of every other plugin: the release [`updates`](https://github.com/dmkrtz/mxb-fpvdrone/releases/tag/updates) of this repository.

- Stable: <https://github.com/dmkrtz/mxb-fpvdrone/releases/download/updates/fpvdrone-update.json>
- Preview (opt-in, later development builds): <https://github.com/dmkrtz/mxb-fpvdrone/releases/download/updates/fpvdrone-update-preview.json>

The description is signed (`.sig`) with the plugin's own key; the public key and the address are compiled in (`FPV_UPDATE_INFO`, `version.h`). MXB-UI's update window reads it. The current version is the `version` in the file. Publishing: `release.ps1` / the GitHub workflow *Release*, see [MXBUI-UPDATES.md](MXBUI-UPDATES.md).

## Build

Releases: the GitHub workflow *Release* (Actions -> Release -> Run workflow) builds, signs and publishes an update to the `updates` channel; `./release.ps1` does the same locally.


Visual Studio 2022 with C++ tools. `./build.ps1` builds; `./build.ps1 -Publish` publishes the core (`mxb_fpvdrone/fpvdrone_core.dll`, the running game reloads it within a second); `./build.ps1 -Install` also copies the loader `mxb_fpvdrone.dlo` to the plugins folder (game closed). Log: `plugins/mxb_fpvdrone/fpvdrone.log`.

## For other plugins and MXB-UI

- **MXB-UI plugin API** (`mxbui_plugin_api.h`, a read-only vendor copy of MXB-UI's header, API 5): the drone uses settings pages (`Poll`), the interface switch (API 3), the plugin window and input capture (API 4, MXB-UI 1.2.30 or newer (1.2.20 Preview), only when `api->version >= 4`), and the main-menu button and scene focus (API 5, only when `api->version >= 5`). Updates use `MXBUI_UpdateInfo` (loader and core, see [MXBUI-UPDATES.md](MXBUI-UPDATES.md)).
- **MXB TrackTalk** (1.0.30 or newer): with plugin order MXB-UI > TrackTalk > FPV Drone the drone reads the game server's address from `TrackTalk_State` (field `server`) for its online room and then never watches the packets itself; with an older TrackTalk or none it falls back to the room by server name / its own packet watch (`online.h`, `netwatch.h`).
- Other plugins need nothing from the drone; the drone only changes the local camera.

## Notes

- Game addresses (camera hook at `exe+0x249790`, camera mode at `exe+0x3df798`) are verified at startup; the hook is not installed if the code does not match.
- Rider positions and names come from the official plugin interface (`RaceTrackPosition`, `RaceAddEntry`, `TrackCenterline`).

## Parametric drone models

Native `mxbfpv2-parametric` rendering (with LEDs) is part of 1.4.1, alongside the unchanged mxbfpv1 path. See [validation and relay requirements](docs/PARAMETRIC-ALPHA-7.2.md) (written for the 7.2 test builds). The *Build only* workflow artifact includes 18 Studio examples and runs controller, parser/geometry, mock-renderer and Studio-parity tests.

## Credits

MXB FPV Drone is made by **dmkrtz**, developed together with **Claude** (Anthropic) as an AI pair programmer.
Third-party parts, their authors and licences: [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md).

## Licence

Source-available, not open source: you may read, analyse, review and build this code to verify the releases – see
[`LICENSE`](LICENSE). No rebuilds or re-uploads for others. Copyright (c) 2026 dmkrtz.
