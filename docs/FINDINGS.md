# Findings about the game

Everything here was found by reading the running game (process memory, disassembly, GL call order) with the build that was current in December 2026. Addresses are relative to the start of `mxbikes.exe` and **will move with a game update** - check before relying on them. "Verified" means read live and matched against what the game shows.

## Addresses

| Address | What | State |
|---|---|---|
| `exe+0x249790` | view setup per render pass, `setupView(ctx)`; `ctx+0x30` -> camera, `camera+0x60` world matrix (row-major, rotation rows = GL view columns, column 3 = eye) | used by the loader hook, verified |
| `exe+0x3df798` | camera mode: 0 static onboard, 1 helmet, 2 external | used (saved / restored around the drone) |
| `exe+0x599044` | client table, 50 entries of `0x2E0` bytes: `+0` state (>= 1 active; 2 on track), `+4` client id, `+8` ping in ms, `+0x14` name (char) | verified live with 21 players; read only |
| `exe+0x598874` | own ping | seen, not used |
| `exe+0x2a3fa0` | getter for client table entries | seen, not used |
| `exe+0x3432e0` | string `"Ping: %d"` | how the table was found |
| `exe+0x399608` (3 floats) | audio listener position in game coordinates; setter `exe+0x288520` | written each frame by `spatial.h`; whether the write lands before the game's voice selection is **not verified** |
| `exe+0x289EF0` | audio update | seen |
| `exe+0x287E00` | voice priority, measures distance from the listener global | seen |
| `exe+0x585960 / 80 / 88 / d0` | OpenAL function pointers: SourceStop, Source3f, SourcePlay, Listenerfv | seen |
| `exe+0x395E60` | draw distance table (500 / 700 / 1000 m), setting index at `exe+0x4CA414` | seen |
| rider `+0x50C4` | render flag | **do not clear** (jitter, audio stutter) |

Names in the plugin come from `RaceAddEntry`; the client table is matched by name to get the ping.

## Rendering

- The game builds its 3D projection with `glFrustum`. Several frustums per frame: the main view first, then rider / shadow passes. The main view is the first one with the screen aspect.
- Default projection is about 69 deg vertical / 101 deg horizontal.
- The 2D UI is drawn with `glOrtho` after the 3D view.
- Scaling the frustum changes the picture, but the game still culls with its own field of view: wider than default can make objects pop in at the edges, narrower is safe.
- The framebuffer has **no alpha channel** - destination-alpha tricks do not work (it gave a black square).
- Coplanar overlays z-fight even with polygon offset when drawn in several overlapping pieces; one quad with a texture avoids it.
- `glPixelStorei` state and the texture matrix are shared with the game. Changing them without restoring is a suspected cause of a crash on the next track load (exception `0xc0000409` in `mxbikes.exe`, not proven).
- The sun is `GL_LIGHT0` with a directional position.

## Audio

- The game plays at most 32 OpenAL voices and picks them by distance to the listener global above. With the camera far from the followed rider, his engine sound was cut off in bursts. Fix in `spatial.h`: write the drone position to that global, and scale each source's gain by its distance to the drone (full within 12 m, 20 % from 60 m).

- The drone's own sound does not use OpenAL at all (XAudio2, own voice, see SOUND.md), so it takes none of the game's 32 voices. The game's listener gain (`alGetListenerf(AL_GAIN)`) is read twice a second and scales the drone sound; whether the game's volume slider acts on it is logged (`sound: game listener gain`) but **not verified**.

## Depth surface

- Each 1 m cell keeps the lowest surface seen. Seen from high above, a tree canopy (or the start gate) is the only surface of its cells - the ground below is never visible. Flying low under it later, that cell's "floor" was 15-20 m above the drone and the floor clamp put the drone on top of the trees (log: eye.y 10 -> 28 within 0.7 s). Since 0.6.2 `zbuf::overhang` corrects such a cell when the drone stands 2 m+ below it and there is ground at its height within 3 m. Side effect: a solid face taller than 2 m (building, tunnel wall) can now be flown into instead of being popped over.
- With readback only every 2nd / 4th frame fewer cells get fresh ground; each row now gives 40 samples instead of 16 (CPU side only).

## Race data

- `RaceTrackPosition` gives the lap fraction only. Race distance = laps + fraction; laps are counted in `chase.h` when a rider's progress wraps.
- Positions arrive in steps (network). The follower flies on a smoothed, extrapolated point, but the camera must aim at the **live** position the game draws - a 1-2 m mismatch at 3-5 m range put the rider at the frame edge.
- Tracks can be ridden against the centerline direction. Anything that looks ahead on the centerline must walk it in the rider's direction of travel and measure sides in his frame.
- Some tracks deliver no usable centerline (HUD shows `NO LINE`); the follower then reacts to the rider's yaw rate only.

## MXB-UI

- Plugin API 3 (MXB-UI Preview 1.1.13 or newer): `GetUiHidden`, `SetUiHidden(handle, hidden)`, `ToggleUiHidden`, `AddUiListener`. The drone hides the MXB-UI interface while it flies and shows it again on exit. Its own HUD is drawn with GL and stays visible.
- Plugin API 4 (plugin window, input capture; MXB-UI 1.2.20 or newer) and API 5 (main-menu button `SetMenuButton`, camera focus `SetSceneFocus`; MXB-UI 1.2.30 or newer for 5 and for the window rectangle): the drone calls them only when `api->version` is high enough (`menufocus.h`, `docs/INPUT.md`).
- Settings use `Poll()`, updates use `MXBUI_UpdateInfo` exported by loader and core.

## Tools that worked

- Reading the live process from Python (`ReadProcessMemory` via ctypes), a dump of the image, capstone for disassembly.
- `hwwatch.h`: put `exe+<hex>` into `plugins/mxb_fpvdrone/hwwatch.flag`; the code addresses that read / write it are logged for 3 s.
- Windows event log (Application, id 1000) for the faulting module and offset after a crash.

## Stage 0 with riders: online spectating / replay without EventInit (0.6.16)

Spectating an online session (replay UI with "Live", Race2 start sequence) and a replay opened from the main menu run with stage 0: the game never called EventInit. The menu guard refused F6 there ("no event loaded (menu)"). Now stage 0 counts as the menu only while the race feed has no riders; with riders the drone starts (and Space hides the replay UI as in stage 1). Back in the menu (no riders for 1.5 s) the drone turns off.

## Drone FOV and the game's shadows / culling (0.6.17-0.7.0)

Scaling glFrustum (loader, fovScale) only widens the picture. The game fits its sun shadow maps (the glOrtho passes before the 3D view: "OOOFFF") and culls / picks LOD with its own field of view, so a wider drone FOV showed cut-off shadows and grey, unrendered ground at the edges.
- 0.6.17 searched the whole process memory for the FOV value: 4 minutes over 10 GB of private memory, 400 candidates (cap), none moved the view. Dropped.
- 0.7.0 (loader ABI 5): the loader copies the main-pass camera object (setupView's input) into Camera::raw; the core finds the FOV field in it (deg / rad / half / tan, vertical or horizontal), confirms it with a +10 % test and has the loader write the drone FOV there in every pass that carries the game's value. Needs the new loader (`build.ps1 -Install`, game closed). With an ABI 4 loader the core keeps frustum scaling. Logged as "fov: ...", including a dump of the camera object.

## Where the game camera's FOV comes from (0.8.4, reverse engineering of the unpacked exe in memory)

The exe on disk is packed (no call to setupView found in it); a dump of the running module (ReadProcessMemory, 32 MB from the image base) disassembles fine.
- Camera source array: exe+0x57C0A0, 12 cameras of 0xE4 bytes; +0x04 = FOV (4:3 horizontal degrees, kind 9), e.g. 60.
- Setter exe+0x255FB0 (camera 1..12, xmm1 = fov) writes `array[(i-1)*0xE4+4]`; its only caller is the script VM dispatcher exe+0x120C40 (a switch over ~970 ids): camera scripts set the FOV every frame. A value written from outside is back within 100 ms.
- The renderer exe+0x252E30 picks the active view from a table at exe+0x57CC60 (stride 0x750, +0x30 = pointer to the source camera), copies the camera (0xE4 bytes) to its stack (rsp+0x150) and the view (0x750) to rsp+0x238, then runs the passes (exe+0x24F9C0, which calls setupView exe+0x249790 with ctx = view; ctx - 0xE8 = the camera copy).
- So the FOV written by camhook into the copy (0.7.x) is what all passes of the frame see. Writing the source array instead would need a hook on the setter (loader, game closed).

## FOV judder / double image (0.8.5)

setupView runs more than once per frame on the main camera copy. The core took the FOV base from the loader's raw copy; once that copy already carried the drone value, the base became the drone value and was scaled again, so the FOV flipped between frames (judder, everything doubled, shadows refitted every frame). fovmem::apply now remembers the game's own value and never scales its own result. A check logs "fov check: N jumps in M frames" every 5 s (jumps = main projection changing > 2 % between frames at a steady zoom); after the fix: 0 jumps.

## Zoom instead of a wider FOV (0.8.6)

Even with the game's own FOV field set, a FOV wider than the game's shows missing ground and shadows at the edges (the game builds some of its terrain / shadow coverage from its own view). Narrower is clean. The drone FOV is now a zoom: PgUp / PgDn (D-pad in other modes) only narrow the view, 0.35x .. 1x of the game's FOV.

## Zoom range, crash of 17 Dec 03:13 (0.8.7)

- Zoom now down to 0.1x of the game's view (about 10x, ~5 deg at the default FOV), faster on the keys.
- Game crash 03:13 (dump mxbikes.exe.40332.dmp), read with a small minidump walker (scratchpad re/md.py, exc.py, ctx.py):
  - Original exception: access violation WRITE at 0x700000 (the end of the main thread's stack) in msvcr90.dll+0x36984 (memset).
  - Call chain at that moment (from the CONTEXT next to the exception record): game engine API dispatcher (exe+0x120C40, function pointer at exe+0x566C48, case 379) -> exe+0x129130 (find object by id in the list at exe+0x565CB0, add an entry to its array at object+0xD8) -> exe+0x15BAA0 (grow that array, memset the new entry) -> memset.
  - The object's array header was already garbage (count -32100, buffer pointer into the stack), so the grow/memset ran up the stack until its end. The memset destroyed every frame above it; while the exception was dispatched the GS cookie check of a destroyed frame failed -> 0xC0000409 (that is the code Windows shows).
  - mxbmrp3.dlo is on the stack only below the exception record: its vectored exception handler (crash reporter) ran during the dispatch. It is not in the call chain that crashed.
  - Root cause: corrupted memory of a game object (use after free or an overrun by someone) before this moment. A minidump cannot show who corrupted it. Neither our loader nor our core is on the stack.

## Replay camera "Free Roam" (1.1.5)

The selected replay camera is one global int in the game: the index of the replay dialog's camera dropdown (0 Auto, 1..N bike cameras, then Orbit, Free, Free Roam = the last entry; German names: Auto, Trackside, Rear Fender, Rear Fender Forward, Front Fender, Front Fender Backward, Forks, Helmet 1, Helmet 2, Orbit, Frei, Freiflug). Writing 99 makes the game clamp it to the last entry = Free Roam, at once, also with the replay bar hidden (Space removes the dialog `idd_replay`), independent of language and MXB-UI. Address: Standalone beta21g exe+0x4CA04C, Steam exe+0x4CA2A0; `replaycam.h` finds it by the byte pattern of the code that reads it (`MOV R9D,[rip+rel32]` ... `FF 15`, exactly one match required) and puts the old value back when the drone ends. Found by the MXB-UI project (Ghidra, offline replay); online replay still to be confirmed. Log: `replaycam: ...`. (1.1.3 / 1.1.4 tried the dialog route and are replaced by this.)

## F6 starts in follow, rider picked in the game's standings (1.2.0, ABI 6)

F6 now starts in follow mode (instead of dropping to the ground): the rider the game spectates, else the rider nearest to the drone (the player's own bike); nobody within 2 s = free flight as before. While following or watching, a click on a rider in the game's own standings (spectate / replay) or in MXB-MRP3's standings switches the drone to him: the loader exports the official `SpectateVehicles(n, vehicles{int raceNum; char name[100]}, current, select)` callback and only reads `current` (returns 0 = no change requested). Both clicks end in a new `current` selection in the game, so no MXB-MRP3 code is needed. Needs the new loader (ABI 6, restart); the core alone (older loader) gets the F6 default only. Not testable while riding: the game offers no clickable list there (D-pad still works). Untested in game, build pending.
