# Releasing from GitHub (any machine)

`.github/workflows/release.yml` builds on a GitHub Windows runner (VS 2022), signs with the update key and
uploads to the release `updates` - exactly what `./release.ps1` does locally. Started by hand only
(Actions -> Release -> Run workflow; notes, optional "loader"). Raise `FPV_VERSION` in `version.h` and push first.

## Channel

Input `channel`: `preview` (default; own manifest `fpvdrone-update-preview.json`, ZIP `fpvdrone-preview-<v>.zip`, always with the loader, GitHub pre-release `v<v>-preview`) or `stable` (manifest `fpvdrone-update.json`; with `loader` on if the loader changed, and `full` on for the GitHub release `v<v>` ("latest") that the README install link points to). Stable needs the pre-release checks of the project first (docs, website, VirusTotal).

## One-time set-up (on the PC that has the key)

1. `powershell -ExecutionPolicy Bypass -File tools/UpdateKey.ps1 -Export` prints the private key as one line of base64.
2. GitHub -> repo mxb-fpvdrone -> Settings -> Secrets and variables -> Actions -> New repository secret:
   name `FPV_UPDATE_KEY`, value = that line. Then clear the console / clipboard.

The key stays the same, so MXB-UI's pinned public key still matches; `release.ps1` refuses to sign if it does not
match the key in `version.h`. Local release with `./release.ps1` keeps working.

## Loader must ship once (1.1.8)

1.1.6 changed the loader (it reports the core's version to MXB-UI) but was released core-only, so the new `.dlo` never reached anyone and users kept seeing "installed: old". 1.1.8 ships the loader (restart needed). Rule: whenever `loader.cpp` or its includes changed since the last loader release, run the workflow with `loader` on.
