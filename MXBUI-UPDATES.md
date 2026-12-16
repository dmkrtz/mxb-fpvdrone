# MXB-UI plugin updates for MXB FPV Drone

Goal: MXB-UI's "Plugin Updates" dialog lists **MXB FPV Drone** next to Runtime Fixes and TrackTalk, with a single **Release** channel (no Preview).

## What this repo provides

GitHub release `updates` of `dmkrtz/mxb-fpvdrone` (made by `release.ps1`):

- `fpvdrone-update.json` — same format as `fixes-update.json`:
  `{"version","file","sha256","core_sha256","size","min_loader","date","notes"}`
- `fpvdrone-update.json.sig` — Ed25519 signature (base64) of the json, made with the MXB-UI update key
- `fpvdrone-update-<version>.zip` — paths relative to `MX Bikes\plugins`:
  - `mxb_fpvdrone.dlo` (loader, needs a game restart when it changes)
  - `mxb_fpvdrone/fpvdrone_core.dll` (core, hot-reloaded by the loader within a second)

URL: `https://github.com/dmkrtz/mxb-fpvdrone/releases/download/updates/fpvdrone-update.json`

## What MXB-UI needs (MXB-UI project)

1. Add the plugin to its known plugins: name "MXB FPV Drone", files `["mxb_fpvdrone.dlo","mxb_fpvdrone"]`, update URL above, channels: Release only.
2. Signing: sign `fpvdrone-update.json` with the MXB-UI update key (or accept a second public key for this plugin).
3. Core-only updates (`core_sha256` changed, `mxb_fpvdrone.dlo` unchanged) can be applied while the game runs: write `fpvdrone_core.dll` via a temp file + rename; the loader picks it up. A changed `mxb_fpvdrone.dlo` needs the usual restart path. `min_loader` = core interface version (`CORE_ABI` in `core_api.h`).
4. Version of the installed plugin: the loader writes `MXB FPV Drone loader <version>` as the first line of `plugins/mxb_fpvdrone/fpvdrone.log`; a version export can be added if MXB-UI prefers one (tell this repo).
