# Acro and Angle flight

State: version 0.6.6. File: `acro.h`. Offline check: `tools/acro_test.ps1` (hover, flips, L1+R1 levelling, roll latch, angle mode).

## Flight modes (free flight only)

| Mode | What the sticks do |
|---|---|
| Cinematic | the smooth camera flight from before (move / look, momentum, no attitude) |
| Acro | rate mode like Betaflight: a stick sets a rotation rate; let go and the quad keeps its attitude. Flips, rolls, upside down. |
| Angle | self-level: the right stick sets the tilt (up to "Angle mode: max tilt"), release = level |

Switch: hold **Select** for 0.6 s (a short press still toggles first / third person), key **T**, or F8 -> MXB FPV Drone -> Acro / Angle -> Flight mode. The choice is saved. Locking a rider (A) hands the camera to the lock; back in free flight Acro starts level again with the same heading.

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
- Ground and riders: the same floor collision and 1.6 m rider bubble as in free flight.
- The sound takes the real thrust from here.

## Settings (F8 -> Acro / Angle)

Flight mode, Throttle, Roll / pitch rate, Yaw rate, Expo, Camera uptilt, Thrust / weight, Air drag, Roll set per L1/R1 tap, Angle mode: max tilt. These are not part of the camera presets; the page's reset button restores their defaults.

## Not verified in the game yet

Everything above was built and checked offline (`tools/acro_test.ps1`); the feel with a pad, the third-person model upside down and the shadow during flips still need a flight.
