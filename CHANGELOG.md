# MXB FPV Drone - changelog

## 1.4.1 (Stable, 2026-12-26) (everything since Stable 1.3.2)

**Controls**
- New input layer: **Modern** (default) and **Classic** control schemes (F8 > Free flight > Control scheme), tap / hold / chord detection, held buttons cancel cleanly, all controls shown as hints from the real bindings.
- **Quick Menu** (hold F6 for 0.5 s, hold Select on the pad in Modern, R3 + Select in Classic): operating modes, rider selection, camera, OSD and every setting; works without MXB-UI. F6 tap switches the drone off.
- Settings are stored in a safe, migrated format (backup before migrating, unknown keys kept, atomic write).
- F8 and Quick Menu settings reorganised into 8 pages, "Reset this page to default", every page can still be exported / imported as a text code.

**Camera**
- Camera Control: Fixed, Free Look, Target Lock (Subject Relative, Full / Horizontal Only tracking); Follow / Watch Body Assist, Return Behavior, Horizon Stabilization, Action gimbal, compass markers.
- New movement reference and rig: body heading, camera and stick reference are separate; camera turn bounded per frame, no snapping when leaving Follow / Watch.
- Follow styles **Consistent** (default: keeps the distance, side and height you chose) and **Dynamic** (the cinematic follower of 1.3.2); Classic Chase and Broadcast presets; stable crash target; switching rider no longer whips the camera onto the new rider.
- Cinema pan (R3+Y), Action camera locked (tilts, never pans), Top Down always above the drone, view order FPV - Action - 3rd - Top Down.
- Camera motion blur (shutter, off by default, F8 > Camera > Image); the followed rider stays sharp.

**Online**
- Relay: drones of other players are visible; works for spectators joined from the server list and for casters (replay); remote pan / tilt interpolated; recovers from invalid data and keeps Free flight on empty tracks.
- Native parametric drone models (mxbfpv2-parametric) with LEDs, matching the FPV Studio.

**Menu drone and MXB-UI**
- Drone button in MXB-UI's main menu bar: the camera glides to your drone, circles it and blurs the rest (needs MXB-UI plugin API 5, MXB-UI 1.2.30 or newer); page *Drone design* opens beside it.
- The drone preview is attached to the F8 settings window and follows it when you move or resize it (needs MXB-UI 1.2.30; with an older MXB-UI it stays at its fixed place).
- Esc leaves the drone view: the camera glides back and the page window closes. Esc no longer restarts the focus; back from another screen the menu drone shows again after 0.9 s.
- Menu drone in the main menu and beside your own rider (Showroom): hover / still / tricks, true size, LED glow with size and strength, coloured propeller tips that turn with the blades.
- Hide switches for the drone HUD, telemetry and rider information.

**Languages and fixes**
- Seven languages (de, es, fi, fr, it, pt, ru) besides English; language comes from MXB-UI.
- Fixes: menu glyph dashes, leaving Follow / Watch, event teardown guard, Free flight on empty tracks, Online status line, reset handling.

Needs a game restart (loader changed). Stable 1.3.2 users are offered this version as an update. The 1.4.0 Preview is replaced by it: Preview users get 1.4.1 as an update (through the Stable channel); the Preview channel stays an opt-in channel for later development builds.

## 1.3.2 (Stable, 2026-12-18)
No accidental Follow from the D-pad in acro, no yaw jerk when R3 is released with a deflected stick, controls note shown once.
