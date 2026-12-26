# Updates through MXB-UI

MXB FPV Drone uses MXB-UI's plugin updater (MXB-UI 1.0.48+, `mxbui_plugin_api.h`, section "Updates through MXB-UI"):

- `version.h`: `FPV_VERSION` and `FPV_UPDATE_INFO` (id `fpvdrone`, Stable and Preview channel, own ECDSA P-256 key, files `mxb_fpvdrone.dlo` + `mxb_fpvdrone`).
- Both the loader (`.dlo`) and the core export `MXBUI_UpdateInfo`; MXB-UI takes the highest version per id, so a hot-reloaded core reports its version at once.
- The loader exports `MXBUI_UpdateApplied` -> 0: a new core is picked up within a second. A new `.dlo` is renamed to `.old` by MXB-UI and used from the next game start (`"restart":true` in the description).

## Releasing

1. Raise `FPV_VERSION` in `version.h` (a Stable version must be higher than the last Preview; `FPV_BUILD_LABEL` is only the name in the log).
2. Stable: `./release.ps1 -Notes "Point one|Point two"` (core only, no restart) or `./release.ps1 -Loader -Notes "..."` (loader changed; 1.4.1 ships the loader). `-Full` also creates the normal GitHub release `v<v>` ("latest") with the full package `mxb_fpvdrone-<v>.zip`, which the README's install link points to.
   It builds, packs `fpvdrone-update-<v>.zip`, writes and signs `fpvdrone-update.json` and uploads all three to the release `updates`.

### Preview (opt-in channel for later development)

After the Stable 1.4.1 the Preview channel is only used for builds newer than Stable. `./release.ps1 -Channel preview -Notes "..."` (or Actions -> Release -> channel `preview`): builds loader + core, packs `fpvdrone-preview-<v>.zip`, signs and uploads `fpvdrone-update-preview.json` (+ `.sig`) and the ZIP to the release `updates`, and creates the pre-release `v<v>-preview` (not "latest") with the same ZIP for manual installation. The Stable manifest `fpvdrone-update.json` is never touched, so Stable users do not see a Preview. A preview always carries the loader (restart); the loader publishes the `preview` address in `FPV_UPDATE_INFO`.

## Key

`tools/UpdateKey.ps1` - private key DPAPI-protected in `%LOCALAPPDATA%\mxb-fpvdrone\update-key.bin` (this Windows user only; back it up, MXB-UI pins the public key per plugin). `-New` once, no argument prints the public key, `-Sign <file>` writes `<file>.sig` (base64 of r|s, SHA-256 over the exact bytes).
