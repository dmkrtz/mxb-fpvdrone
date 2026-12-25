# Credits and third-party notices

**MXB FPV Drone** is made by **dmkrtz**. Most of its code and documentation was written together with **Claude** (Anthropic),
used as an AI pair programmer through Claude Code. Copyright (c) 2026 dmkrtz – see [`LICENSE`](LICENSE).

MX Bikes is a game by **PiBoSo**. MXB FPV Drone is an independent plugin, not affiliated with or endorsed by PiBoSo.
The game's graphics, fonts and sounds are not part of this repository or of the download.

## Third-party parts

| Part | Where | Author | Licence |
|---|---|---|---|
| "Input Prompts" controller and keyboard icons (gamepad glyphs of the pilot OSD) | `assets/prompts/` (shipped as `mxb_fpvdrone/prompts/`) | Kenney (www.kenney.nl) | CC0 (`assets/prompts/License.txt`) |

Nothing else is bundled: the plugin uses the Windows API and the MX Bikes plugin interface only, and its sound is synthesised at run time (no sound files).
Development tools (the Studio render check under `tools/studio-render/`, the Studio tests) import three.js (MIT, mrdoob and contributors) from a local `vendor/` folder
that is not part of this repository.

MXB-UI (separate project, `dmkrtz/mxb-ui`) is not included; the plugin only talks to it through its plugin interface.
