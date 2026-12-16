# Proposal: plugins announce their own updates to MXB-UI

Today MXB-UI knows its update sources in code (`fixes-update.json`, `tracktalk-update.json`, signed with the MXB-UI key). A new plugin cannot take part without an MXB-UI release. Proposal: every plugin describes its update source itself, through the plugin API, and MXB-UI handles any plugin that does.

## 1. Plugin side: one exported description

Next to `MXBUI_PluginInfoData`, a plugin exports (no MXB-UI needed at runtime; MXB-UI reads it from the loaded `.dlo`, also before `Register`):

```c
typedef struct MXBUI_UpdateChannel {
    const char* name;      /* "Release", "Preview", ... shown in the channel dropdown */
    const char* url;       /* https only: the channel's update.json */
} MXBUI_UpdateChannel;

typedef struct MXBUI_PluginUpdate {
    int size;                      /* sizeof(MXBUI_PluginUpdate), for later fields */
    const char* id;                /* same id as Register(): [a-z0-9_-]{1,32} */
    const char* version;           /* installed version, compared with update.json */
    const char* publicKey;         /* Ed25519 public key (base64) that signs update.json */
    const char* const* files;      /* NULL-terminated, relative to plugins\: what the zip may write */
    const char* const* hotFiles;   /* NULL-terminated subset: may be replaced while the game runs */
    const MXBUI_UpdateChannel* channels; int channelCount;   /* first = default */
} MXBUI_PluginUpdate;

#define MXBUI_PLUGIN_UPDATE extern "C" __declspec(dllexport) const MXBUI_PluginUpdate MXBUI_PluginUpdateData
```

Example for MXB FPV Drone:

```c
static const char* files[]={"mxb_fpvdrone.dlo","mxb_fpvdrone/",0};
static const char* hot[]={"mxb_fpvdrone/fpvdrone_core.dll",0};
static const MXBUI_UpdateChannel ch[]={{"Release","https://github.com/dmkrtz/mxb-fpvdrone/releases/download/updates/fpvdrone-update.json"}};
MXBUI_PLUGIN_UPDATE={sizeof(MXBUI_PluginUpdate),"fpvdrone","0.3.0","<base64 key>",files,hot,ch,1};
```

## 2. MXB-UI side

1. **Discovery:** on startup and when the Plugin Updates dialog opens, walk the loaded modules in `MX Bikes\plugins\*.dlo` and `GetProcAddress(module,"MXBUI_PluginUpdateData")`. Every hit becomes a row in the dialog (name/version from `MXBUI_PluginInfoData` or `Register`). Runtime Fixes and TrackTalk move to the same mechanism (they export the struct with the MXB-UI key), so the hard-coded list goes away.
2. **Channels:** the dropdown shows the plugin's channels plus "Standard" (= the global channel if the plugin has a channel of that name, else its first channel). The choice is stored per plugin id, as today.
3. **Trust:** each plugin signs its own `update.json` with its own key; MXB-UI verifies with the key the plugin exports. The key is pinned per id on first sight (stored in MXB-UI's settings); a different key later is refused and shown ("signing key changed - update blocked"), so a replaced or tampered `.dlo` cannot redirect updates silently. The `.dlo` itself is trusted already: it runs in the game anyway.
4. **Check:** same format as today: `{"version","file","sha256","core_sha256","size","min_loader","date","notes"}` + `.json.sig` next to it; the zip is fetched relative to the json URL. Compare `version` with the exported `version`.
5. **Install:** unpack to a temp folder, verify `sha256`, refuse any path outside the plugin's `files` list (no `..`, no foreign files).
   - Only `hotFiles` changed (`min_loader` satisfied): write them now via temp file + rename. The plugin reloads itself (MXB FPV Drone: within a second).
   - Anything else (a loaded `.dlo`): stage as `<file>.new` and swap at the next start, the same way MXB-UI already updates loaded plugins today.
6. **Removal / opt-out:** as today ("removed by the player - not installed again"), keyed by id.

## 3. What this repo already provides

`release.ps1 -Version x.y.z -Notes "..." -Signature <file>` builds, packs `fpvdrone-update-<v>.zip` (paths relative to `plugins\`), writes `fpvdrone-update.json` in the format above and uploads both (plus the signature) to the GitHub release `updates`. A key pair for this plugin (and the export) are added once MXB-UI supports the struct.
