# Drone sound

State: version 0.6.5 design, unchanged up to 1.1.1 (reviewed for 1.4.1). The first version (0.6.2) was far too loud and shrill (user: "blutet in den Ohren"); 0.6.3 is about 16 dB quieter by default, darker and lower. File: `buzz.h` (core). Offline check: `tools/buzz_test.ps1` renders a flight profile to `build/buzz_test/buzz_test.wav`.

## Goal

A 5-inch FPV quad as heard from on board or from just behind it: a high, sawing buzz from four motors whose pitch follows the throttle, punch-outs that spin up fast, a drop when the throttle is cut, beating between the four motors, turbulent propwash when it sinks into its own air.

## How it is built

- **No sound files, no OpenAL voices.** The game picks at most 32 OpenAL voices; the drone uses none of them. It plays through its own XAudio2 source voice (`xaudio2_9.dll`, loaded at run time, part of Windows 10/11), 48 kHz float stereo, blocks of 10 ms, 3 queued (~30 ms latency).
- **Own thread.** The thread exists only while the drone sound is wanted. It creates the engine, synthesises, and destroys everything itself; the render thread only writes a small `Ctl` struct (motor speeds, propwash, airspeed, distance, level) under an SRW lock once per frame. Measured: well under 0.01 ms per frame in the render thread (`perf: ... sound x ms/frame`), synthesis ~0.6 % of one CPU core.
- **Thrust from motion.** Velocity and acceleration come from the drone's actual path (free flight, follower and viewpoint flights alike), smoothed (60 / 90 ms). Thrust in g = |acceleration + gravity + drag| / g with drag 0.026 v^2 (a 5-inch quad tops out near 45 m/s). Rotation = 210 Hz * sqrt(thrust) (hover ~12 600 rpm, idle ~4 800, max ~25 200 rpm; blade tone 630 Hz at hover, 1.26 kHz at full throttle). Falling faster than 0.7 g = throttle cut (airmode idle).
- **Four motors.** Fixed detune 1.000 / 1.004 / 0.997 / 1.002 (slow beating). Since 0.6.4 every motor also hunts on its own by about 1 % a few times a second (flight-controller corrections), so a hover never holds one steady, organ-like tone; at throttle cut the motors drop to 12 % level instead of 30 %. Yaw rate speeds up one diagonal and slows the other, roll rate one side. Motors spool up with 28 ms and down with 50 ms in the audio thread.
- **Timbre.** Per motor a wavetable of 24 harmonics of the rotation frequency: blade passing (every 3rd harmonic, tri-blade) dominant and falling steeply, shaft harmonics 1 and 2, a weak electrical harmonic 7, weak in-between harmonics for the buzz. Two tables (soft / hard) crossfaded with load. No commutation whine (a high sine was the shrillest part of 0.6.2). The output goes through a 2-pole low-pass at 5.5 kHz (on board), lower with distance. Broadband prop noise (band-pass around 2.5x blade frequency, chopped by the blade passing).
- **Propwash.** Sinking faster than 1.5 m/s while slow (< 12 m/s horizontal), or horizontal acceleration above 14 m/s^2: low turbulent rumble plus random rpm wobble of up to 7 %.
- **Air.** Band-passed wind noise rising with airspeed squared.
- **Listener.** The camera: on board (first person) distance 0, full width (front / rear motors panned left / right); third person 2.3 m behind: quieter (1 / (1 + d/4)), a little duller, narrower. No Doppler (the camera moves with the drone).

## Fades, pauses, reload

- Drone on (F6): engine starts, motors spool up from standstill, level fades in over ~0.12 s.
- Drone off (F6 / Escape / session change): level fades out over ~0.15 s while the motors run down; the thread ends after 2 s of silence.
- No frames for 150 ms (loading, hang): the thread fades out on its own and comes back when frames return.
- Core hot reload / game exit: `buzz::stop()` fades out within ~40 ms and joins the thread before the module goes away; the new core starts its own thread. A short dip, no click. If the thread ever did not end within 1.5 s, the core module is pinned instead of unloaded (logged).
- Audio device lost (headset unplugged): the engine is rebuilt on the new default device.

## Settings

Key **M** (while flying, not Ctrl+M): sound on / off, saved at once. The HUD bar shows `M Sound 35 %` or `M Sound OFF`.


MXB-UI (F8) -> MXB FPV Drone -> page **Sound**: on / off, volume 0-100 % (default 35 %). Stored as `sound_on` / `sound_vol` in `fpvdrone_settings8.ini`, not part of the presets. The level also follows the game's OpenAL listener gain.

## Log

Every 3 s while flying: `sound: rot <Hz> (<rpm>) thrust <g> wash .. air .. dist .. | audio thread ok cpu .. % peak ..`. `NO DEVICE` = XAudio2 could not open an output.

## Levels (offline, volume 50 %)

hover -33 dBFS RMS, full throttle -30, cruise -31, throttle cut -37, propwash ~-30, third person -36; under 2 % of the energy above 4 kHz. In game 0.6.2 peaked at 0.6 full scale at 50 %; 0.6.3 is ~16 dB lower at its default.

## Not verified

- How the level sits against the game's bikes on all volume settings.
- Behaviour while the game window is in the background (the sound keeps playing, like the follower keeps flying).
