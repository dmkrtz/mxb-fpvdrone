# MXB FPV Drone - updates

MXB FPV Drone updates through its **own channel**, independent of every other plugin: the release [`updates`](https://github.com/dmkrtz/mxb-fpvdrone/releases/tag/updates) of this repository. MXB-UI's update window (Settings > Interface > Updates, or the question at game start) reads it; nothing is installed without your OK.

| Channel | Description (signed) |
|---|---|
| Stable | <https://github.com/dmkrtz/mxb-fpvdrone/releases/download/updates/fpvdrone-update.json> |
| Preview | <https://github.com/dmkrtz/mxb-fpvdrone/releases/download/updates/fpvdrone-update-preview.json> |

The current version is the `version` in that file; the ZIP lies next to it in the same release.

## Choosing the channel

Settings > Interface > Updates: one channel for all plugins, or per plugin under **Plugin Updates** (MXB-UI 1.1.3+). Stable is the default and carries the 1.4 line since **1.4.1** (everything since 1.3.2; the game must be restarted once because the loader changed; the menu button and the preview beside the F8 window need MXB-UI 1.2.30 or newer). Preview is an opt-in channel for later development builds: Stable users never receive a Preview, and a Preview always includes the loader (restart). Right after 1.4.1 the Preview channel holds nothing newer than Stable: its last build is the old 1.4.0 Preview, which is older than Stable 1.4.1. Whoever has the 1.4.0 Preview installed gets 1.4.1 through the Stable channel.

## What MXB-UI checks

- The description carries an ECDSA P-256 signature (`.sig` file); the public key is compiled into the plugin (version.h) and pinned by MXB-UI per plugin id.
- SHA-256 and size of the ZIP must match; only the plugin's own files (`files` in `MXBUI_UPDATE_INFO`) are written.
- MXB FPV Drone uses exactly the same interface as any third-party plugin (`MXBUI_UpdateInfo`); see [Plugin updates for authors](https://github.com/dmkrtz/mxb-ui/blob/main/documentation/PLUGIN-UPDATES-FOR-AUTHORS.md).

## Installing by hand

Stable update ZIPs are named `fpvdrone-update-<version>.zip` (the full package for a fresh install is `mxb_fpvdrone-<version>.zip`). Preview ZIPs are named `fpvdrone-preview-<version>.zip` (release `updates` and the pre-release `v<version>-preview`). Download the ZIP of the channel's `version` from the release `updates`, close the game, unpack it into the game's `plugins` folder (the entries of the ZIP are the plugin's files). Check the SHA-256 from the description if you like.

## Publishing

The GitHub workflow *Release* (or `./release.ps1`) builds, signs and uploads; see [MXBUI-UPDATES.md](MXBUI-UPDATES.md) and [docs/RELEASE-CI.md](docs/RELEASE-CI.md).
