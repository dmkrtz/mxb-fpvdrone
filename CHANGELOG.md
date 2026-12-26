# MXB FPV Drone - changelog

## 1.4.1 (Stable, 2026-12-26) (everything since Stable 1.3.2)

**MASSIVE REWORK.** 1.4.1 is not a patch of 1.3.2 but a rebuild of most of the drone: a new input layer with two control schemes and a Quick Menu, a new camera rig (movement reference, camera control, Target Lock, horizon stabilization), a rewritten follower (Consistent / Dynamic styles, Broadcast altitude modes, independent manual repositioning, smooth rider switching), a new settings format and a reorganised settings menu, a new OSD layout engine, native parametric drone models with LEDs made in a completely new FPV Studio, a drone in the main menu, drones of other players through the relay, and seven languages. About 150 commits and 74,000 new lines since 1.3.2. Needs a game restart.

**Controls**
- New input layer: **Modern** (default) and **Classic** control schemes (F8 > Controller > Control scheme), tap / hold / chord detection, held buttons cancel cleanly, all controls shown as hints from the real bindings. Classic keeps the 1.3.2 controls (checked bit for bit).
- Modern scheme: no R3 modifier, A / Y / B depend on the flight state, a Select chord layer, LB / RB zoom with the Acro hover rule, D-pad rider selection independent of Follow / Watch.
- **Quick Menu** (hold F6 for 0.5 s, hold Select on the pad in Modern, R3 + Select in Classic, or your own key `key_menu`): operating modes, rider selection, camera, OSD and every setting; works without MXB-UI. F6 tap switches the drone off.
- Calibration and accessibility: dead zones for left stick, right stick and triggers, sensitivity, response curve, hold duration, boost toggle, step zoom, stick swap, Select tap menu, a rest-position measurement (display only).
- Controller presets Precise / Standard / Aggressive / Custom (acro dead zone, expo, angle limit, yaw, camera); defaults are identical to 1.3.2.
- **Single Stick Broadcasting**: fly and frame a broadcast shot with one stick.
- Controller preview in the OSD (raw / processed / rest position).
- Device-aware flight hints (keyboard, mouse, pad, stick / trigger above 30 %), F8 navigation, dead-zone checks.
- Control hints in two rows (all controls, nothing cut off) taken from the real bindings.
- Reset Shot (Select + R3, key Y): zoom back to 1.0, ends a waypoint flight, resets the follow formation and a chosen side; Reset Follow Position also clears a manual orbit.
- R3 body alignment (R3 hold / Select + LB / key B): in manual Target Lock the body turns to the target direction (90 deg/s, the gimbal compensates).
- Settings are stored in a safe, migrated format (cfg_ver 4): backup before migrating (`.bak_1_3_2`, never overwritten), unknown keys kept, atomic write, repeatable migration, safe handling of unreadable or newer files, downgrade to 1.3.2 still works.
- F8 and Quick Menu settings reorganised into the same 8 pages (Follow & Watch, Camera, Flight, Controller, HUD & Sound, Drone & Menu, Online, Share settings), "Reset this page to default" in F8 and the Quick Menu, every page can still be exported / imported as a text code.
- The Quick Menu has its own Settings with Online and all F8 settings (parity test).

**On-screen display**
- OSD layout engine: shared layout for compass, camera tag, rider plate and hint plan with priorities and a "Menu > Controls" chip for hints that do not fit; tested on 9 resolutions, 4 hint modes and 1.35x text.
- Hint modes Compact / Full / Full + list / Off (F8 > HUD & Sound), rider information in its own plate, merged LT / RT hints.
- Hide switches for the drone HUD, telemetry and rider information.
- FOV diagnostics in the log and a hold on the external camera (for the "fisheye" report with a foreign camera plugin).
- Glyph atlas cells clipped (no more stray dashes in menus); dynamic OSD glyph atlas for all languages.

**Camera**
- Camera Control: Fixed, Free Look, Target Lock (Subject Relative, Full / Horizontal Only tracking); Follow / Watch Body Assist, Return Behavior, Horizon Stabilization (0-100 %), Action gimbal, compass body / movement markers.
- New movement reference and rig: body heading, camera and stick reference are separate (refYaw / body / gimbal); camera turn bounded per frame, no snapping when leaving Follow / Watch (tested at 30 / 60 / 144 fps).
- Cinema pan (R3+Y), Action camera locked (tilts, never pans), Top Down always above the drone, view order FPV - Action - 3rd - Top Down.
- Learned ground is cleared on a new track / server.
- Camera motion blur (shutter, off by default, F8 > Camera > Image): rotation exact, translation with a ground estimate, smoothed per frame; the followed / watched rider stays sharp in a wider sharp zone.

**Follow and Broadcast**
- Follow styles **Consistent** (default: keeps the distance, side and height you chose; the lock keeps the preset, no automatic orbit) and **Dynamic** (the cinematic follower of 1.3.2); F8 shows which parameters are shared and which are Dynamic-only.
- Presets Classic Chase (new default for new profiles), Broadcast (12 m) and Hybrid FPV, with coordinated shot presets.
- **Broadcast altitude modes**: Stable, Terrain Follow, Dynamic, with vertical camera tracking.
- Independent manual repositioning: own controller for orbit / distance / height with speed and acceleration feed-forward, optional L3 boost; orbiting a standing rider by hand.
- Smooth rider switching: a vector planner flies the drone to the new rider and the camera no longer whips onto him (pan waits until the rider is in the picture, turn rate capped to 120 deg/s); the switch ends on arrival.
- Stable crash target and crash tracking (the crash camera starts a metre out), follower state reset.
- Consistent corner swing-out and jump climb; no wall rule on ramps and jumps; the follower no longer pumps in and out in halls (roof beams were taken for walls).
- Telemetry jitter buffer with limited extrapolation and catch-up limit (no protocol change).
- Follow log (`flw` lines, flwcsv) for tuning.

**Online (relay)**
- Drones of other players are visible; works for spectators joined from the server list and for casters (replay): no race number or server name needed.
- Remote poses are kept per id and interpolated about 100 ms back; remote pan / tilt interpolated.
- Spectators resume in the same live event after a session change or core reload; recovers from invalid data, keeps Free flight on empty tracks, hands off the game camera for 3 s when the race feed falls to 0 outside the track (event teardown guard).
- Own Steam ID / name for spectators; server address from TrackTalk when available (TrackTalk 1.0.30 or newer), packet watch otherwise; the Online status line updates correctly.
- Remote drones are drawn with the peer's parametric model, LEDs included.

**FPV Studio and drone models**
- New FPV Studio (web): new drone models built from reference photos (Pico, Orbit, Falcon, Apex, Vector, Titan, Scout; rounder 32-sided guards and rounded bodies, no floating parts, distinct looks).
- Studio Quality view with smooth shading and PBR materials, reflective stage, soft shadows that restart right after turning the camera, and a GPU path tracer for the still image.
- LED glow, hover / glide and a trick cycle with spinning propellers; propeller tips stay on the blade ends; navigation LEDs visible from outside.
- Phone layout.
- Native parametric export (`mxbfpv2-parametric`, with LEDs and timed LED pulses) that the game renders directly, matching the Studio lighting and geometry (parity tests with 18 Studio models); the old mxbfpv1 path stays.
- LED glow in the game: soft halo around lit LEDs, size and strength in F8 (0 = off); coloured propeller tips that turn with the blades.

**Menu drone and MXB-UI**
- Drone button in MXB-UI's main menu bar (line-art icon): the camera glides to your drone, circles it and blurs the rest (needs MXB-UI plugin API 5, MXB-UI 1.2.30 or newer); page *Drone design* opens beside it, and opening the page in the main menu focuses the drone like the button.
- The camera distance comes from the real size of the shown model and is locked on the drone; no preview box while the menu camera is on it.
- The drone preview is attached to the F8 settings window and follows it when you move or resize it (needs MXB-UI 1.2.30; with an older MXB-UI it stays at its fixed place).
- Esc leaves the drone view: the camera glides back and the page window closes. Esc no longer restarts the focus; back from another screen the menu drone shows again after 0.9 s. The drone appears only once the menu scene has settled (main menu only, not in the bike selection).
- Menu drone in the main menu and beside your own rider (Showroom): hover / still / tricks, true 1:1 size, always looks at the bike, settings reachable in the drone's own Settings without MXB-UI.

**Languages**
- Seven languages (de, es, fi, fr, it, pt, ru) besides English; language comes from MXB-UI and is remembered; check tool and tests for the language files.

**Fixes**
- Leaving Follow / Watch, event teardown guard, Free flight on empty tracks, Online status line, reset handling, rider state isolated, invalid line data recovered.
- Follower, race feed and menu fixes: stray dashes in menu glyphs, the Free flight F8 page (invalid JSON), Esc handling in the menu.

**Project, licence and tooling**
- Source-available licence and third-party notices; docs reconciled with the code (settings reference, architecture, input, rig, state / config, LED, parametric, menus, i18n).
- Automated tests (input, controller, camera rig, follower, broadcast, switch, telemetry, layout, Quick Menu, settings, i18n, parametric geometry and lighting, relay), a build-only CI workflow (MSVC build and test artifact, publishes nothing), a release script and workflow with its own signed update channel (Stable and opt-in Preview), unused code removed.

Needs a game restart (loader changed). Stable 1.3.2 users are offered this version as an update. The 1.4.0 Preview is replaced by it: Preview users get 1.4.1 as an update (through the Stable channel); the Preview channel stays an opt-in channel for later development builds.

## 1.3.2 (Stable, 2026-12-18)
No accidental Follow from the D-pad in acro, no yaw jerk when R3 is released with a deflected stick, controls note shown once.
