# Settings reference

All numeric settings of the drone as `tune.h` defines them (`static P ps[]`), written to `fpvdrone_settings8.ini` as `id=value` lines (the number in the file name is raised whenever defaults change; see STATE-CONFIG.md). Extracted from that table on 2026-12-22 (104 settings); keep it in step when a setting is added or changed. Settings with page `hidden` are not sliders in F8: they are set by their own controls (menus, Quick Menu, keys) and only stored here.

Columns: `id` = key in the settings file, default = value of the table in `tune.h` (for presets: the Balanced value). A fresh profile starts with the Classic Chase shot instead (dist 1.3, height 1.8, swing 60 %, alt_ctrl 1, sw_smooth 1, vtrack 100; `shots.h`), so dist, height and swing differ from the Default column on a new install, range = minimum .. maximum, preset = the camera presets Smooth / Balanced / Aggressive set it (`-` = kept as you set it, not part of the presets).


## Page `follow`

| id | Label | Default | Range | Format | Presets (S / B / A) |
|---|---|---|---|---|---|
| `dist` | Follow distance | 1 | .5 .. 3 | `%.2fx` | 1.1 / 1. / .95 |
| `height` | Follow height | 1.25 | .5 .. 6 | `%.2f m` | 1.3 / 1.25 / 1. |
| `chase` | Catch-up strength | 3.4 | 1 .. 8 | `%.1f` | 2.9 / 3.4 / 4.2 |
| `accel` | Acceleration | 10.5 | 2 .. 20 | `%.1f` | 9 / 10.5 / 13 |
| `maxspeed` | Max speed | 75 | 20 .. 100 | `%.0f m/s` | 65 / 75 / 85 |
| `anticip` | Corner anticipation (Dynamic) | 1 | 0 .. 2 | `%.2f` | .85 / 1 / 1.2 |
| `orbit` | Orbit angle in corners (Dynamic) | 65 | 0 .. 120 | `%.0f deg` | 50 / 65 / 80 |
| `swing` | Corner swing-out (Consistent) | 0 | 0 .. 100 | `%.0f %%` | 0 / 0 / 0 |

## Page `jumps`

| id | Label | Default | Range | Format | Presets (S / B / A) |
|---|---|---|---|---|---|
| `jumpclimb` | Climb before jumps (Dynamic) | 1.2 | 0 .. 3 | `%.1f m` | 1.4 / 1.2 / 1. |
| `airh` | Airborne height (both styles) | 1.6 | .5 .. 3 | `%.1f m` | 1.8 / 1.6 / 1.4 |
| `jumpreact` | Jump reaction (Dynamic) | .45 | .1 .. 1.2 | `%.2f s` | .55 / .45 / .35 |

## Page `look`

| id | Label | Default | Range | Format | Presets (S / B / A) |
|---|---|---|---|---|---|
| `lookresp` | Look response | .06 | .01 .. .5 | `%.2f s` | .08 / .06 / .03 |
| `locksmooth` | Lock smoothing | .22 | .05 .. .8 | `%.2f s` | .32 / .22 / .14 |
| `bank` | Share of bike lean | .20 | 0 .. 1 | `%.2f` | .2 / .20 / .35 |

## Page `free`

| id | Label | Default | Range | Format | Presets (S / B / A) |
|---|---|---|---|---|---|
| `manual` | Free flight speed | 18 | 5 .. 60 | `%.0f m/s` | 12 / 18 / 25 |
| `boost` | Boost speed | 45 | 10 .. 120 | `%.0f m/s` | 35 / 45 / 60 |

## Page `acro`

| id | Label | Default | Range | Format | Presets (S / B / A) |
|---|---|---|---|---|---|
| `crate` | Centre rate (small stick) | 200 | 30 .. 500 | `%.0f deg/s` | - |
| `rate` | Max rate (full stick) | 670 | 200 .. 1500 | `%.0f deg/s` | - |
| `ycrate` | Yaw centre rate | 180 | 30 .. 500 | `%.0f deg/s` | - |
| `yawrate` | Yaw max rate | 450 | 100 .. 1000 | `%.0f deg/s` | - |
| `expo` | Expo (soft centre) | .35 | 0 .. .95 | `%.2f` | - |
| `thrmid` | Throttle mid | .35 | .1 .. .9 | `%.2f` | - |
| `threxpo` | Throttle expo | 0 | 0 .. 1 | `%.2f` | - |
| `uptilt` | Camera uptilt | 25 | -30 .. 60 | `%.0f deg` | - |
| `atilt` | Action cam tilt | 35 | -30 .. 60 | `%.0f deg` | - |
| `tdh` | Top Down height | 8 | 3 .. 40 | `%.0f m` | - |
| `twr` | Thrust / weight | 5 | 2 .. 10 | `%.1f` | - |
| `adrag` | Air drag | 1 | .3 .. 2 | `%.2fx` | - |
| `maxtilt` | Angle / Horizon: max tilt | 55 | 20 .. 80 | `%.0f deg` | - |
| `trainer` | Acro Trainer: tilt limit | 35 | 10 .. 80 | `%.0f deg` | - |
| `range` | Range beyond the track (signal lost) | 150 | 30 .. 800 | `%.0f m` | - |
| `landh` | Landing height (fine tune) | 0 | -10 .. 15 | `%+.0f cm` | - |

## Page `hidden`

| id | Label | Default | Range | Format | Presets (S / B / A) |
|---|---|---|---|---|---|
| `pan` | Camera pan (calculated, read only) | 0 | -120 .. 120 | `%+.0f deg` | - |
| `cinema` | Cinema drone mode (G / R3 + Y) | 0 | 0 .. 1 | `%.0f` | - |
| `ctrl_scheme` | Control scheme | 0 | 0 .. 1 | `%.0f` | - |
| `tl_track_manual` | Target Lock tracking, manual flight | 1 | 0 .. 1 | `%.0f` | - |
| `tl_track_auto` | Target Lock tracking, Follow / Watch | 0 | 0 .. 1 | `%.0f` | - |
| `tl_move` | Movement, manual Target Lock | 0 | 0 .. 1 | `%.0f` | - |
| `follow_style` | Follow style | 0 | 0 .. 1 | `%.0f` | - |
| `cc_manual` | Camera control, manual flight | 0 | 0 .. 2 | `%.0f` | - |
| `cc_auto` | Camera control, Watch / Follow | 2 | 0 .. 2 | `%.0f` | - |
| `body_heading` | Body heading | 0 | 0 .. 1 | `%.0f` | - |
| `return_manual` | Return behavior, manual (alpha.2, unused) | 0 | 0 .. 2 | `%.0f` | - |
| `return_auto` | Return behavior, autopilot (alpha.2, unused) | 1 | 0 .. 2 | `%.0f` | - |
| `horizon_lock` | Horizon lock (alpha.2, unused) | 1 | 0 .. 1 | `%.0f` | - |
| `key_menu` | Quick Menu key (0 = none) | 0 | 0 .. 255 | `%.0f` | - |
| `alt_ctrl` | Altitude control | 1 | 0 .. 2 | `%.0f` | - |
| `man_indep` | Independent manual repositioning | 1 | 0 .. 1 | `%.0f` | - |
| `man_toggle` | Boost: toggle instead of hold | 0 | 0 .. 1 | `%.0f` | - |
| `sw_smooth` | Rider switch: smooth physical | 1 | 0 .. 1 | `%.0f` | - |
| `shot_preset` | Follow preset | 0 | 0 .. 3 | `%.0f` | - |
| `step_zoom` | Zoom in steps (one step per press) | 0 | 0 .. 1 | `%.0f` | - |
| `swap_sticks` | Swap left and right stick (not in Acro) | 0 | 0 .. 1 | `%.0f` | - |
| `ctrl_profile` | Control profile | 0 | 0 .. 1 | `%.0f` | - |
| `menu_tap` | Select tap opens the Quick Menu | 0 | 0 .. 1 | `%.0f` | - |
| `in_diag` | Controller preview on the OSD | 0 | 0 .. 1 | `%.0f` | - |
| `ctl_preset` | Controller response | 1 | 0 .. 3 | `%.0f` | - |
| `hint_mode` | OSD control hints | 1 | 0 .. 3 | `%.0f` | - |
| `show_menu` | Show the drone in the main menu | 1 | 0 .. 1 | `%.0f` | - |
| `show_ride` | Show the drone beside my rider | 0 | 0 .. 1 | `%.0f` | - |
| `osd_telem` | HUD: telemetry | 1 | 0 .. 1 | `%.0f` | - |
| `osd_rider` | HUD: rider information | 1 | 0 .. 1 | `%.0f` | - |
| `ret_stab_free` | Return: Stabilized, Free Look | 0 | 0 .. 2 | `%.0f` | - |
| `ret_stab_lock` | Return: Stabilized, Target Lock framing | 0 | 0 .. 2 | `%.0f` | - |
| `ret_follow_free` | Return: Follow, Free Look | 2 | 0 .. 2 | `%.0f` | - |
| `ret_follow_lock` | Return: Follow, Target Lock framing | 2 | 0 .. 2 | `%.0f` | - |
| `ret_watch_free` | Return: Watch, Free Look | 0 | 0 .. 2 | `%.0f` | - |
| `ret_watch_lock` | Return: Watch, Target Lock framing | 0 | 0 .. 2 | `%.0f` | - |

## Page `cam`

| id | Label | Default | Range | Format | Presets (S / B / A) |
|---|---|---|---|---|---|
| `return_delay` | Return delay | 1 | 0 .. 5 | `%.1f s` | - |
| `return_speed` | Return speed | 60 | 10 .. 360 | `%.0f deg/s` | - |
| `pan_speed` | Pan speed | 90 | 10 .. 360 | `%.0f deg/s` | - |
| `tilt_speed` | Tilt speed (Follow / Watch and framing) | 90 | 10 .. 360 | `%.0f deg/s` | - |
| `action_gimbal` | Action camera gimbal | 0 | 0 .. 1 | `%.0f` | - |
| `pan_limit` | Free Look pan limit | 45 | 15 .. 90 | `+-%.0f deg` | - |
| `lock_limit` | Target Lock pan limit | 90 | 15 .. 120 | `+-%.0f deg` | - |
| `hz_stab` | Horizon: Stabilized FPV | 50 | 0 .. 100 | `%.0f %%` | - |
| `hz_follow` | Horizon: Follow FPV | 50 | 0 .. 100 | `%.0f %%` | - |
| `hz_watch` | Horizon: Watch FPV | 100 | 0 .. 100 | `%.0f %%` | - |
| `hz_action` | Horizon: Action camera | 0 | 0 .. 100 | `%.0f %%` | - |
| `hz_acro` | Horizon: Acro FPV | 0 | 0 .. 100 | `%.0f %%` | - |

## Page `man`

| id | Label | Default | Range | Format | Presets (S / B / A) |
|---|---|---|---|---|---|
| `vtrack` | Vertical camera tracking | 100 | 0 .. 100 | `%.0f %%` | - |
| `man_orbit` | Manual orbit speed | 90 | 10 .. 360 | `%.0f deg/s` | - |
| `man_orbit_acc` | Orbit acceleration | 270 | 30 .. 1000 | `%.0f deg/s2` | - |
| `man_dist` | Distance speed | 8 | 1 .. 30 | `%.1f m/s` | - |
| `man_up` | Height speed | 6 | 1 .. 20 | `%.1f m/s` | - |
| `man_boost` | Repositioning boost (L3) | 2 | 1 .. 4 | `x%.2f` | - |

## Page `ctl`

| id | Label | Default | Range | Format | Presets (S / B / A) |
|---|---|---|---|---|---|
| `dz_l` | Left stick dead zone (flight) | 17 | 0 .. 60 | `%.0f %%` | - |
| `dz_r` | Right stick dead zone (flight) | 17 | 0 .. 60 | `%.0f %%` | - |
| `dz_t` | Trigger dead zone (of 255) | 12 | 0 .. 100 | `%.0f` | - |
| `in_sens` | Stick sensitivity (flight) | 100 | 25 .. 250 | `%.0f %%` | - |
| `in_curve` | Stick curve: soft centre (flight) | 65 | 0 .. 95 | `%.0f %%` | - |
| `cam_sens` | Camera sensitivity (pan / tilt speed) | 100 | 20 .. 250 | `%.0f %%` | - |
| `ac_dz` | Acro stick dead zone | 5 | 0 .. 50 | `%.0f %%` | - |
| `yaw_sens` | Acro yaw sensitivity | 100 | 20 .. 250 | `%.0f %%` | - |
| `hold_k` | Hold duration (Select / R3 / F6) | 100 | 40 .. 300 | `%.0f %%` | - |

## Page `showroom`

| id | Label | Default | Range | Format | Presets (S / B / A) |
|---|---|---|---|---|---|
| `show_x` | Menu drone: left / right | 0 | -150 .. 150 | `%+.0f cm` | - |
| `show_y` | Menu drone: height | 0 | -100 .. 150 | `%+.0f cm` | - |
| `show_z` | Menu drone: forward / back | 0 | -150 .. 150 | `%+.0f cm` | - |
| `show_motion` | Menu drone: motion | 0 | 0 .. 2 | `%.0f` | - |
| `glow_size` | LED glow: size | 100 | 0 .. 300 | `%.0f %%` | - |
| `glow_str` | LED glow: strength | 100 | 0 .. 200 | `%.0f %%` | - |
| `mb_on` | Motion blur (F8 > Camera > Image) | 0 | 0 .. 1 | `%.0f` | - |
| `mb_strength` | Motion blur: strength | 1 | 0 .. 5 | `%.1fx` | - |
| `mb_shutter` | Motion blur: shutter angle | 180 | 0 .. 720 | `%.0f deg` | - |
