# MXB FPV Drone

Free-flight, lock-on and follower drone camera for **MX Bikes**, as a standalone plugin (`mxb_fpvdrone.dlo`).

The game itself renders from the drone: a code hook on the game's view setup replaces the main camera, so terrain tiles, riders, LOD and culling all follow the drone. No graphics plugin needed.

## Controls

| Pad | Keyboard | Action |
|---|---|---|
| F6 / Options | F6 | Drone on/off (Options exits) (Esc also exits); in replays it also hides the replay overlay |
| | H | Hide / show the drone HUD |
| LS / RS | W A S D / arrows | Move / look |
| LT / RT | Q / E | Down / up |
| LB / RB | | Roll |
| L3 | Shift | Boost |
| A | L | Lock the rider under the crosshair / release |
| Y | F | Follower cam (FPV chase) / aim only |
| D-pad ← → | , . | Previous / next rider (race order) |
| X | C | Follower: centerline guidance on/off |
| B | R | Follower: reset offset |
| LS, LT/RT (follower) | | Side and distance / lower and higher |

While the drone flies, the controller is routed away from the bike. Without window focus the follower keeps tracking and input is ignored.

## Shadow

A soft disc shadow is drawn under the drone. It is skipped while a graphics plugin with its own shadows is active (MXB Graphics ray-traced shadows, Graphics Overhaul, Dirtworks).

## Build

Visual Studio 2022 with C++ tools. `./build.ps1` builds; `./build.ps1 -Install` copies `mxb_fpvdrone.dlo` to the plugins folder (game closed). Log: `plugins/mxb_fpvdrone/fpvdrone.log`.

## Notes

- Game addresses (camera hook at `exe+0x249790`, camera mode at `exe+0x3df798`) are verified at startup; the hook is not installed if the code does not match.
- Rider positions and names come from the official plugin interface (`RaceTrackPosition`, `RaceAddEntry`, `TrackCenterline`).
