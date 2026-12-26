# Acro and Angle flight

State: reviewed for 1.4.1 (the sections below are a log by version; the latest wins). File: `acro.h`. Offline check: `tools/acro_test.ps1` (hover, flips, L1+R1 levelling, roll latch, angle mode).

## Flight modes (free flight only)

| Mode | What the sticks do |
|---|---|
| Cinematic | the smooth camera flight from before (move / look, momentum, no attitude) |
| Acro | rate mode like Betaflight: a stick sets a rotation rate; let go and the quad keeps its attitude. Flips, rolls, upside down. |
| Angle | self-level: the right stick sets the tilt (up to "Angle mode: max tilt"), release = level |

Switch: **LB / RB** tap (previous / next mode; Z / X on the keyboard) or F8 -> Flight (section Acro / FPV) -> Flight mode. **Select** held 0.6 s (key **T**) is *Land here*, a short press cycles the views (FPV -> Action -> Third person -> Top Down). This is the Classic layout; Modern: flight mode = Select + D-pad left / right, Land Here = Select + A (see README). The choice is saved. Locking a rider (A) hands the camera to the lock; back in free flight Acro starts level again with the same heading.

## Pad layout (F8)

- **Game** (default since 0.6.7): left stick tilts the quad like moving in the cinematic flight (up = nose down = forward, sideways = roll), right stick left / right = yaw, RT / LT = up / down around hover (both released = hover). With Mode 2 as the only layout the user found the sticks "inverted": in the cinematic flight the right stick looks up, in Mode 2 it pitches the nose down, and the left stick suddenly was the throttle.
- **Mode 2** (FPV radio): as in the table below.
- **Invert pitch**: stick up = nose up (either layout).

## Controls (Mode 2)

| Pad | Keyboard | Action |
|---|---|---|
| LS up / down | E (hover + 40 %), Q (0), Shift (100 %) | throttle (see "Throttle" below) |
| LS left / right | Left / Right | yaw |
| RS up / down | W / S | pitch (up = nose down = forward) |
| RS left / right | A / D | roll |
| LB / RB tap | Z / X | add a steady roll of "Roll set" deg/s to the left / right (up to 3 steps): barrel rolls |
| LB / RB hold (> 0.25 s) | Z / X hold | roll at full rate while held |
| LB + RB | Z + X | clear the roll and level the quad (also turns it upright, like turtle mode) |

**Throttle** (F8): right trigger (released = 0); left stick with centre = 50 %; or left stick with **centre = hover** (default - gamepad sticks spring back to the centre, so the centre holds altitude, full down = motors idle for flips and drops). Without a pad the keyboard holds hover unless E / Q / Shift are pressed.

## Physics

- Attitude as a rotation matrix (body right / up / forward), integrated in steps of at most 4 ms and re-orthonormalised.
- Rates: `rate * (x * (1 - expo) + x^3 * expo)`; defaults 670 deg/s roll / pitch, 450 deg/s yaw, expo 0.35. Actual rates follow with 30 ms lag.
- Thrust only along the body's up axis: `thrust/weight * g * throttle^1.5` (hover at throttle `(1/TWR)^(2/3)`, 0.34 at TWR 5), spool lag 35 ms. Gravity, drag `0.026 * air drag * |v| v + 0.08 v`.
- The FPV camera is pitched up by "Camera uptilt" (25 deg): flying fast with the nose down, the view stays level.
- Third person (0.6.9): a chase camera instead of a camera bolted to the quad. It sits 2.3 m behind and 0.7 m above the quad along its direction of travel (above 4-12 m/s) or its nose, turns after it with ~0.3 s lag, follows its position with ~0.08 s lag on an arm of 1.8-3.2 m (0.6.10: lag alone left it 10-20 m behind in fast flight), keeps the horizon level and always looks at the quad. Bolted on (0.6.6-0.6.8) it showed mostly sky while hovering (uptilt), spun the whole picture in flips and looked straight down in fast flight.
- Ground and riders: the same floor collision and 1.6 m rider bubble as in free flight. On the floor the quad skids to a stop (friction).
- Crash / landing (0.6.8): touching the floor tilted more than 60 deg, upside down, or with the throttle under 85 % of hover, the quad lies still: motors idle, it turns itself upright (heading kept) and stays standing. Throttle above 105 % of hover takes off again. Before, it kept sliding and tumbling on the ground.
- The sound takes the real thrust from here.

## Settings (F8 -> Flight, section Acro / FPV)

Flight mode, Throttle, Roll / pitch rate, Yaw rate, Expo, Camera uptilt, Thrust / weight, Air drag, Roll set per L1/R1 tap, Angle mode: max tilt. These are not part of the camera presets; the page's reset button restores their defaults.

## Not verified in the game yet

Everything above was built and checked offline (`tools/acro_test.ps1`); the feel with a pad, the third-person model upside down and the shadow during flips still need a flight.

## Start on the ground, motors off, landing (0.6.11-0.6.13)

- F6 in Acro / Angle: the quad starts standing on the ground 1.6 m right of the own rider (the rider nearest to the game camera, within 12 m), facing the camera's direction, motors off (disarmed: no thrust, no sound, props standing still). Without a rider near it starts on the ground under the game camera. Cinematic mode still starts 2.5 m above the game camera.
- Arming: throttle above 105 % of hover (RT in the "Game" layout, stick up in Mode 2) while upright.
- Disarming: lying on the ground with the throttle held right down (L2 / low stick, under 30 % of hover) for 1.5 s. The props run down and stop, the sound goes quiet.
- Landing (all modes): below 1.5 m/s horizontal speed (fully at 3 m/s and faster gone) the floor clearance drops from the flying value (depth surface + 0.3 m, or the highest of the neighbouring heightmap cells + 0.48 m) to depth surface + 0.13 m plus "Landing height (fine tune)" on the F8 Acro page, -10 to +15 cm (0.6.15; + 0.08 sank it into the dirt, + 0.15 / + 0.2 left it floating) / the bilinear heightmap ground + 0.1 m, so the quad can sit on the ground. Surface + 0.08 m (0.6.12) sank the quad into the dirt: the depth surface per 1 m cell is its lowest point.
- Shadow: sized like the drawn model (motors at 0.1 m, props 0.076 m); frame, body and motors full, prop discs faint; darker and sharper in contact, always under the quad's body. It was one dark blob 1.7x the quad's size lying over the body when standing on the ground.
- Orbit view (0.6.14, third person): hold the left mouse button and drag to turn the chase camera around the quad (2.4 m arm, from just above the ground to steeply above). The view stays until the quad flies faster than 1.5 m/s, then it swings back behind it.
- Sun direction (0.6.15): the loader reads it from glLightfv as M^T * p, which is not the world direction here - the shadow and the model's lighting turned with the camera (visible in the orbit view). The core now takes the reading that stays still while the camera turns (V * w: the game gives the light in world space under the view matrix) and logs "shadow: sun is world-space". Model lighting uses the same direction.

## Flight modes, rates and modifiers (0.7.2)

Like a real flight controller (Betaflight): four modes plus modifiers, all on the F8 page "Acro / FPV". Select held / T cycles Cinematic -> Acro -> Angle -> Horizon -> Acro Trainer.

| Mode | Stick sets | Stick centred | Flips |
|---|---|---|---|
| Acro | rotation rate | holds the attitude | yes |
| Angle | tilt (up to "max tilt") | levels itself | no |
| Horizon | tilt near the centre, rate towards full stick (blend 30-90 % stick) | levels itself | yes, at full stick |
| Acro Trainer | rotation rate | holds the attitude | no: tilt held inside "Acro Trainer: tilt limit" (35 deg), never upside down |

- Rates: Actual Rates. Centre rate (small stick, 200 deg/s), max rate (full stick, 670 deg/s), expo (0.35). Yaw has its own centre / max (180 / 450). Formula: rate = centre * x + (max - centre) * |x| * (x^5 * expo + x * (1 - expo)). Checked offline: 10 % stick 23 deg/s, 50 % 179, 100 % 670.
- Throttle mid / expo (Betaflight): flattens the throttle round the mid point (0.35, near hover), expo 0 = linear.
- Air Mode (on by default): full attitude control at zero throttle. Off: under 8 % throttle the motors lose their grip and the quad keeps tumbling the way it turned.
- Altitude Hold: the throttle becomes a climb / sink rate (up to +8 / -5 m/s, deadband round hover); the thrust is tilt-compensated, so the height stays while tilting. Checked offline: vy 0.00 after a forward tilt at mid throttle.
- Turtle mode (off by default): upside down on the ground the quad does not turn upright by itself; pitch / roll stick flip it over (motors reversed). Off: it turns upright by itself (0.6.8).
- Not built: 3D mode (reversible motors). It needs a centre-zero throttle, which fights the gamepad layouts' centre = hover.

## Pilot OSD and camera tilt (0.7.3)

- OSD (osd.h) in the style of a goggle view: bold italic white numbers with a soft shadow straight on the picture, no panels. Bottom left: mode badge, H = height over the ground (vertical speed above, red under 1 m when sinking faster than 1 m/s), D = distance from where the acro flight started (ground speed in km/h above). Bottom right: T = stick throttle (thrust in g above), P = pitch (nose up +, roll above), CAM = uptilt. Centre: thin cross; first person also the horizon line with a gap in the middle. "MOTORS OFF" / "ALT HOLD" in the middle under the centre. On / off: F8 "Pilot OSD"; H hides it with the rest of the HUD.
- Text from a glyph atlas (ASCII + degree sign) rendered once with GDI, then textured quads per frame.
- Camera tilt in flight: D-pad up / down (Home / End) in the acro modes changes the uptilt (25 deg/s, 0-60 deg, saved on release). The FOV stays on PageUp / PageDown there. Why the view shows sky when hovering: a real FPV camera is tilted up for forward flight; level hovering then looks above the horizon. Less uptilt for slow flight, more for fast.

## Hover button, OSD layout, game FOV field (0.7.4)

- L1 + R1 = hover (was: level only): levels the quad, tilts against the drift to brake it to a stop and holds the height (alt-hold thrust), until pitch / roll or L1 / R1 is used. The throttle meanwhile sets a climb / sink rate (Game layout, Mode 2 with centre = hover); with trigger or 50 % stick throttle it just holds. OSD shows "HOVER". Offline: 12 m/s drift -> 0.00 m/s after 5 s, -0.05 m height.
- With the OSD on, the control help shows only while the quad stands on the ground and for 8 s after the start or a mode change; the OSD row moves above it while it shows (it also sat on the game's gear box in the bottom right).
- Home for D resets whenever the quad stands on the ground (last take-off point).
- FOV: the camera dump showed camera+0x04 = 75 at fovy 59.84 on 16:9: the horizontal FOV setting of a 4:3 screen (tan(37.5) * 3/4 = tan(29.92)). Added as match kind 9. camera+0x130..0x15C hold the frustum extents at near (0.0172) and far (1000) - derived values.

## Pilot levels, explanations, OSD-style controls (0.7.5-0.7.6)

F8 "Acro / FPV" now starts with **Pilot level**, a recommended set-up per experience; the page explains the chosen level, the chosen flight mode and the chosen pad layout (only those, not everything at once), then the buttons, assists and rates. Changing the mode, an assist or a rate by hand makes it "Custom" (camera tilt and landing height do not).

| Level | Mode | Altitude Hold | Rates centre / max (yaw) | Expo | Camera | For |
|---|---|---|---|---|---|---|
| 1 Beginner | Angle (max tilt 35) | on | 120 / 400 (100 / 250) | 0.40 | 10 deg | never flown |
| 2 Learner | Acro Trainer (35 deg limit) | off | 150 / 450 (130 / 300) | 0.40 | 15 deg | can fly Angle |
| 3 Intermediate | Horizon (max tilt 50) | off | 170 / 560 (150 / 350) | 0.35 | 20 deg | first flips |
| 4 Advanced | Acro | off | 200 / 670 (180 / 450) | 0.35 | 25 deg | real acro |
| 5 Freestyle pro | Acro | off | 220 / 900 (200 / 500) | 0.30 | 30 deg | acro pilots |

- With the OSD on, the control help stays on screen but is drawn by osd.h in the OSD style (white key badges, bold italic labels with shadow, no dark panel, no title pill - the mode badge shows the mode). The OSD row sits above it.
- A one-line tip for the flight mode shows for 8 s after the start or a mode change.
- H shows "~" with the last known ground when the ground under the quad is not known yet (was "--").

## OSD redesign and video range (0.7.7-0.7.8)

- osd.h draws the user's mock-up: plate "FPV / DRONE MODE" (width from the text), compass tape (heading 0 = +z), SIGNAL panel top right, frame corners, thin centre cross + horizon line, mode pill, a full-width control strip (outlined key tags, scales down to fit one row) and the bottom bar with icon cells ALT / SPD / V.SPD / HOME | quad | G-FORCE / THR / ROLL / PITCH / CAM. Pure OpenGL in the core: needs no MXB-UI (MXB-UI is only used for the F8 settings and for hiding the game's interface).
- Video range (drone.h): the track area is the track line's bounding square (chase::center, refreshed every second). Outside it the signal falls linearly to 0 over "Range beyond the track" (F8, default 150 m); also 250 m above the highest track point. Under 40 %: analog break-up (noise texture with a random offset each frame, torn bands, scan lines) and a blinking "SIGNAL LOW - TURN BACK". At 0 % for 1.2 s: "NO SIGNAL", the drone mode ends, the break-up fades out over 0.7 s.
- The simulated battery of 0.7.7 was dropped again.

## OSD layout and signal break-up fix (0.7.9)

- The control strip moved under the bottom bar (the bar sits 40 px higher). The centre notch shows the two pad sticks (crosshair boxes with a dot, raw pad values, layout-independent) and the throttle as a thin bar between them, instead of the quad icon.
- Mode pill: grows with its text, text centred (minus the italic lean).
- Signal break-up: 0.7.8 drew the static only after the drone was off, and the overlay did not run then. Now drawn every frame while the signal is under 40 % (under the OSD elements, like analog OSD over a breaking video), also with H (HUD hidden); after "NO SIGNAL" the overlay keeps running for 0.8 s so the break-up fades out (shadow / model / hints only while the drone is on). Seen in the user's video: signal fell 100 -> 29 %, "SIGNAL LOW - TURN BACK" blinked, the drone turned off at 0 - only the static was missing.

## Small fixes (0.7.10)

- V.SPD shows +0.0 instead of -0.0 when standing.
- Status text (HOVER, MOTORS OFF, SIGNAL LOW) above the centre in third person, so it does not cover the quad.
- Signal: 40 m grace around the track line's square before it starts to fall (pits, paddock, run-offs showed 96 % near home).

## OSD as one panel (0.7.11)

- Bottom: one rounded panel with orange corner accents: value row (icon + label centred, value + unit, a small gauge under each: ALT 0-50 m, SPD 0-150 km/h, V.SPD +-10 m/s centred, HOME = signal loss, G 0-5, THR orange, ROLL / PITCH +-90 centred, CAM 0-60), a raised centre notch with the two pad sticks as crosshairs and the throttle bar, and the control help as the panel's lower row.
- Mode selector above the panel: the active mode in the orange pill, the other modes greyed beside it.
- Text centring by ink: the glyph atlas now records each glyph's ink left / right and the capital height, so "ACRO" (and key tags, values) sit exactly centred, also italic.
- Outer frame corners removed (doubled the panels' frames); compass shows degree numbers every 15.

## Drone design, full-width OSD, Space (0.8.0-0.8.2)

- F8 page "Drone design" (tune.h `dopts`, saved as d_frame / d_accent / d_props / d_tpu / d_ant / d_cam): colours from a 10-colour palette for frame, accents (standoffs, motor caps), props and TPU parts; antenna none / one / V pair / long whips; action camera none / GoPro / naked GoPro.
- model.h: the FPV camera now tilts with the camera uptilt, with TPU side mounts; the props blur in their colour.
- The values live in tune (local ini). Showing them to others needs the relay: send the six small ints with the drone pose and draw remote drones with them. Not built yet.
- OSD bottom panel reaches the screen edges (14 px margin); the raised centre is part of the panel (same fill, one outline round the whole shape, a slightly deeper well behind the sticks) instead of a darker overlapping block.
- Space toggles the HUD/OSD like H.

## Design preview, negative uptilt (0.8.3-0.8.4)

- F8 "Drone design": while the page is shown (MXB-UI events open / page / preview with page "design", until close) a framed live preview draws the quad turning slowly, left of the settings window - also with the drone off (osd::designPreview, model::preview; model::draw split into draw + parts).
- Camera uptilt now -30..60 deg (D-pad up / down or F8): negative points the FPV camera down. The small FPV camera is what you fly with; the GoPro is the HD camera you film with - real quads carry both.

## One OSD for every state, A / Y, chosen distance (0.9.0)

- The pilot OSD now shows in every drone state; the old bottom HUD bar only shows with the OSD switched off. The pill names the state: ACRO / ANGLE / HORIZON / TRAINER (free acro flight, other flight modes greyed beside it), FOLLOW, WATCH, FREE (cinematic free flight). Beside FOLLOW / WATCH: the rider (position, number, name, ping coloured).
- Values per state: acro as before; follow / watch: ALT, SPD, V.SPD, RIDER (distance) | R.SPD, PITCH, ZOOM, VIEW; free: HOME and HDG instead of the rider cells. Sticks always live; the throttle bar only in acro.
- Buttons: in free flight A = follow the rider under the crosshair, Y = watch him (aim only). Locked: A = let go, Y = follow <-> watch. Locking switches acro off (it used to stay on behind the follower, so the OSD still said ACRO); letting go restarts acro level.
- Distance: on locking (and watch -> follow) the current distance and height become the follower's base (offFar up to 6x, offUp), also used for the jump distance, the corner orbit radius, the idle orbit and the crash camera (at least 6 m). B resets it.
- 0.9.3: the small gauges under the values are gone (they read as stray lines over the control row); the throttle bar between the sticks only in acro.
- 0.9.4: the control strip shows real gamepad glyphs (Kenney "Input Prompts" 1.5, CC0: Xbox Series set, plus F6 / M / SPACE from the keyboard set) instead of letter keycaps, so A / B / X / Y no longer read as keyboard keys. Files: source/assets/prompts (with Kenney's License.txt), installed to plugins/mxb_fpvdrone/prompts, packed by release.ps1. Loaded once with WIC; a missing file falls back to the old keycap. LB+RB / LB/RB draw both shoulder glyphs.
- 0.9.5: LB / RB tapped step the acro flight mode (ACRO -> ANGLE -> HORIZON -> TRAINER, wraps; Cinematic stays on SEL hold / F8). The pill animates the switch: width eases, the old name slides out, the new one in (direction follows LB / RB), the outline flashes; the greyed list beside it is in RB order. The "roll set" latch (L1 / R1 tap) and hold-to-roll are gone, and so is its F8 setting. D-pad glyphs show the used directions (up/down = camera tilt, left/right = rider) with a little padding.
- 0.9.7: one way to switch: LB / RB (Z / X) tapped step FREE (Cinematic) -> ACRO -> ANGLE -> HORIZON -> TRAINER -> CUSTOM and round, in free flight and acro; the pill bottom left lists them in RB order. CUSTOM is the pilot's own F8 set-up (pilot level Custom: mode, Altitude Hold, Air Mode, all acro rates and camera), saved as c_* in the ini whenever it is changed by hand (an existing own set-up becomes CUSTOM on first load); the plain modes only change the mode. Select hold (T) is no longer "next mode" but "land here": the first ground along the view ray (300 m). Free flight flies there like a viewpoint and settles 0.35 m above it; acro flies over the spot level (hover controller) at up to 60 % boost speed, then sinks on hover throttle x0.55 until it rests ("LANDING" in the OSD). Any stick or trigger cancels. In free flight LB / RB no longer lean the camera.
- 0.9.8: "land here" switches the motors off once it rests (props stop, sound off; throttle up arms again). Window mode change (fullscreen <-> borderless): the game makes a new GL context, so every texture / buffer we hold (OSD font, glyphs, noise, HUD, shadow, depth PBOs) is dropped and made again (glctx::gen; old names are forgotten, never deleted - in the new context they may be the game's). The overlay also clears texture state the game can leave behind (units 1-7, 3D / cube targets, texgen, texture matrix), which showed as striped text and white glyphs after the switch.
- 0.9.9: a small orange 3D cross (dark outline) lies on the ground where the camera looks, in free flight and acro (not while following / watching, not with the OSD hidden) - the "land here" target. While landing it stays on the spot and pulses. It grows a little with distance, is depth-tested against the game and lifted 4 cm. The view ray (drone::aimGround, shared with land here) starts 3 m out, steps 2 m to 300 m and halves 6 times; it uses the real ground (floorAt - 0.3 m).
- 0.9.10: the aim cross only shows with a landing planned: while Select is held (from 0.15 s, aiming; it lands at 0.6 s) and while a landing is under way (acro or free flight, pulsing). Not all the time any more.
- 0.9.11: the cross also stays after touching down (acro: until it lifts off again; free flight: until the sticks move) and goes with the take-off.
- 0.9.12: third person aims from the chase camera through the middle of the picture (it used the drone's own FPV camera direction, which mostly looks up in third person - no ground, no cross).
- 0.9.13: after touch-down the cross stays 1 s and fades out (0.3 s); aiming again (Select held) always shows the new aim point.

## 1.0.0

First full release: one ZIP with the loader, the core and the controller icons (unpack into MX Bikes\plugins), README install section. Same code as 0.9.13.

## Sharing a page (export / import)

Every F8 page ends with "Share this page": **Export page** copies the page as one line of text to the clipboard and saves it to `fpvdrone_export_<page>.txt` in the drone folder; **Import page (from clipboard)** loads such a line from the clipboard; **Import page (from file)** reads `fpvdrone_import.txt` in the drone folder (else the export file); **Open folder** opens that folder in Explorer. Example:

`FPVD1;acro;crate=200;rate=670;ycrate=180;yawrate=450;expo=0.35;thrmid=0.35;...;fmode=1;layout=0;air_mode=1;turtle=0`

- The code must be for the page it is imported on; unknown keys and bad numbers are skipped, values outside the allowed range are limited, and nothing changes if no value is valid. The result is shown on the page.
- Acro page: rates, expo, throttle, camera tilt, physics, flight mode, pad layout, assists. The landing-height fine tune is not shared (personal calibration). Importing sets the pilot level to Custom; the camera pages switch the preset to Custom.
- Code: `share.h`, buttons and clipboard in `tune.h`.
