# Menu order (F8 and Quick Menu)

F8 (MXB-UI) and Settings in the drone's Quick Menu have the same eight pages. Every setting sits on one of them.

| Page | id (F8) | Holds |
|---|---|---|
| Follow & Watch | follow | preset, follow style, distance, height, corners, jumps, look response, moving the camera drone by hand |
| Camera | cam | camera control, Action camera gimbal, Target Lock, limits, return behaviour, horizon, **Image: motion blur** |
| Flight | acro | free flight speed, body heading, pilot level, flight mode, pad layout, rates |
| Controller | ctl | control scheme, response, dead zones, buttons, Single Stick, controller preview |
| HUD & Sound | hud | Drone HUD, telemetry, rider information, control hints, sound |
| Drone & Menu | design | colours, Studio drone, drone in the main menu, LED glow |
| Online | online | share my drone / see others |
| Share settings | share | export / import codes (sections keep the old names follow, jumps, look, free, acro, design, sound, so existing codes still load) |

Page id `design` and `ctl` are used by MXB-UI events (live previews). Quick Menu ids: follow, camera, flight, adv_ctl, osd, adv_look, online, adv_share.
Texts: every new label is an English key in `lang/*.json` (de, es, fi, fr, it, pt, ru). The Quick Menu is translated only in part (see I18N.md).
