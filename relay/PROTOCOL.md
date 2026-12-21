# FPV relay protocol v1

Server: `relay/relay.js` (Node, no dependencies), live at `https://fpv.mxb-mods.com/relay/` (systemd `mxb-fpv-relay`, port 8793 behind nginx). Self-test: `node relay/test.js`.

One format, two transports: a drone is an `mxbfpv1` JSON file (Studio -> "Drone .json"). The same file is what you import into the game and what the relay hands to other players.

## Model store (HTTPS)

Every request needs a room token (`Authorization: Bearer <token>`, same token and check as the WebSocket; without it `401`).

| Request | Result |
|---|---|
| `PUT /relay/model` body = mxbfpv1 JSON (max 64 KB) | `201 {"hash":"<32 hex>"}` (`200 ... known` if already stored), `400` invalid, `413` too large, `429` more than 20 uploads / hour / IP. The uploader may fetch his own model for 10 minutes (so he can report it in `hello` / `model`). |
| `GET /relay/model/<hash>` | the stored, validated JSON, but only if a connected player **in the same room** (room from the token) currently reports this hash, or you uploaded it in the last 10 minutes; otherwise `404`. |
| `GET /relay/health` | `{ok, rooms, peers}` (no token) |

So a drone can only be fetched by players who are in the same room as its owner; hash IDs cannot be probed from outside. A model is deleted when nobody reported or fetched it for 7 days (daily cleanup, "last used" = file time). Downloaded drones are for showing only: the plugin keeps them in its own cache and never offers them as "my drone".

The server re-validates and re-serialises every model (known shapes `box cyl arm barrel`, known materials, numbers bounded, max 700 parts); the hash is the SHA-256 (first 32 hex) of that canonical JSON. Equal drones share one file. Models contain only geometry and colours, no code.

## Live channel (WebSocket `wss://fpv.mxb-mods.com/relay/ws`)

Access needs a room token from servers.mxb-mods.com (`POST /api/voice/join` with `"scope":"fpv"` -> `{room, token}`), like TrackTalk. Token = `base64url(json{room:"fpv:<addr>",guid,num,exp}) + "." + base64url(HMAC-SHA256(KEY, "room|guid|num|exp"))`, `KEY = HMAC-SHA256(VOICE_TOKEN_SECRET, "mxb-fpv-relay-v1")` (the relay gets it as `FPV_RELAY_KEY`, hex, from `/etc/mxb-fpv-relay.env`). The relay checks signature (constant time), expiry and the `fpv:` room prefix; room, number and Steam ID come from the token, never from the client. A voice token is signed with another key and fails. One connection per Steam ID (a newer one replaces the older one, the old one gets `replaced`). The connection ends 60 s after the token expired unless the client sent `refresh`.

`FPV_REQUIRE_TOKEN=0` (default while the new server list is not live): hellos without `token` are still accepted into separate `open:<room>` rooms (`{"t":"hello","v":1,"room":"...","name":"..."}`); `=1` makes the token mandatory (no `token` -> `{"t":"error","error":"token"}` and the connection is closed).

Text frames (JSON, max 10 / s):

- client -> `{"t":"hello","v":1,"token":"<room token>","name":"<pilot, max 24>","model":"<hash or empty>"}`
- client -> `{"t":"refresh","token":"<newer token, same room and rider>"}`
- server -> `{"t":"welcome","id":N,"peers":[{"id","name","model"}]}`; to the others `{"t":"join","id","name","model"}`, `{"t":"leave","id"}`
- client -> `{"t":"model","model":"<hash>"}` when the drone changes; others get `{"t":"model","id","model"}`
- `{"t":"error","error":"..."}`: `token`, `expired`, `replaced`, `json`, `hello`, `state`, `full` (32 per room), `rate`

Binary pose (max 40 / s, send about 20 / s), little endian:

- client -> server, 28 bytes: `0x01`, `x y z` (f32, world), `heading pitch bank` (f32, rad; the plugin sends body yaw, bank, nose-down tilt), bytes 25-26, `flags` (u8, bit0 = armed, bit1 = camera)
- bytes 25-26: up to plugin 1.3.2 `followed` (i16, always -1, read by nobody). From 1.4 (alpha.3, decision O14) the FPV camera part relative to the body when flag bit1 is set: `pan` (i8, whole degrees, + = right), `tilt` (i8, whole degrees, + = up). Without bit1 the receiver draws the camera as before. The relay forwards the bytes unchanged.
- server -> others, 30 bytes: `0x01`, `id` (u16), then the same 27 bytes. The sender's address is never forwarded.

The room is the game server address from the token. Silent connections are closed after 15 s; the server pings every 5 s. Players without the plugin are unaffected.

## Still to do (plugin side)

1. Core: WinHTTP client thread (WebSocket + model upload / download), off by default (F8 switch), clean stop in `detach()`.
2. Import: load an `mxbfpv1` file from `plugins/mxb_fpvdrone/drones/` and draw it instead of the compiled `model.h` (parts list -> the same `box/cyl/arm` calls).
3. Remote drones: keep the last poses per id, interpolate ~100 ms back, draw with the peer's model (default drone until it arrives).
