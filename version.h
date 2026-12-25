#pragma once
// Raise for every release (release.ps1 reads it).
#define FPV_VERSION "1.4.0"
// Name of a development build (log, test package). Not read by MXB-UI: its version check accepts only x.y.z, no suffix like -alpha.2.
#define FPV_BUILD_LABEL "1.4.0-preview.1"
// MXB-UI plugin updates (MXBUI_UPDATE_INFO, mxbui_plugin_api.h section "Updates through MXB-UI").
// Exported by the loader and by the core: MXB-UI takes the highest version per id, so a
// core-only update (hot-reloaded) reports its new version without a restart.
#define FPV_UPDATE_INFO "{\"id\":\"fpvdrone\",\"name\":\"MXB FPV Drone\",\"version\":\"" FPV_VERSION "\"," \
    "\"stable\":\"https://github.com/dmkrtz/mxb-fpvdrone/releases/download/updates/fpvdrone-update.json\"," \
    "\"preview\":\"https://github.com/dmkrtz/mxb-fpvdrone/releases/download/updates/fpvdrone-update-preview.json\"," \
    "\"key\":\"81b38b4aa9b05ab9a51117d35035c60a54be9614e269d8e34606e03c9d7195c57fbd04947c1d6e3af77275d0c07751421eedc887e2c85fde3c45e3a4ec64a9e9\"," \
    "\"files\":[\"mxb_fpvdrone.dlo\",\"mxb_fpvdrone\"]}"
