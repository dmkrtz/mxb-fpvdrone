# MXB FPV Drone - updates

MXB FPV Drone updates through its **own channel**, independent of every other plugin: the release [`updates`](https://github.com/dmkrtz/mxb-fpvdrone/releases/tag/updates) of this repository. MXB-UI's update window (Settings > Interface > Updates, or the question at game start) reads it; nothing is installed without your OK.

| Channel | Description (signed) |
|---|---|
| Stable | <https://github.com/dmkrtz/mxb-fpvdrone/releases/download/updates/fpvdrone-update.json> |
| Preview | none (Stable only) |

The current version is the `version` in that file; the ZIP lies next to it in the same release.

## Choosing the channel

Settings > Interface > Updates: one channel for all plugins, or per plugin under **Plugin Updates** (MXB-UI 1.1.3+). Stable is the default.

## What MXB-UI checks

- The description carries an ECDSA P-256 signature (`.sig` file); the public key is compiled into the plugin (version.h) and pinned by MXB-UI per plugin id.
- SHA-256 and size of the ZIP must match; only the plugin's own files (`files` in `MXBUI_UPDATE_INFO`) are written.
- MXB FPV Drone uses exactly the same interface as any third-party plugin (`MXBUI_UpdateInfo`); see [Plugin updates for authors](https://github.com/dmkrtz/mxb-ui/blob/main/documentation/PLUGIN-UPDATES-FOR-AUTHORS.md).

## Installing by hand

Download the ZIP of the channel's `version` from the release `updates`, close the game, unpack it into the game's `plugins` folder (the entries of the ZIP are the plugin's files). Check the SHA-256 from the description if you like.

## Publishing

The GitHub workflow *Release* (or `./release.ps1`) builds, signs and uploads; see [MXBUI-UPDATES.md](MXBUI-UPDATES.md) and [docs/RELEASE-CI.md](docs/RELEASE-CI.md).
