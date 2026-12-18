# FPV relay protocol v1

Server: `relay/relay.js` (Node, no dependencies), live at `https://fpv.mxb-mods.com/relay/` (systemd `mxb-fpv-relay`, port 8793 behind nginx). Self-test: `node relay/test.js`.

One format, two transports: a drone is an `mxbfpv1` JSON file (Studio -> "Drone .json"). The same file is what you import into the game and what the relay hands to other players.

## Model store (HTTPS)

| Request | Result |
|---|---|
| `PUT /relay/model` body = mxbfpv1 JSON (max 64 KB) | `201 {"hash":"<32 hex>"}` (`200 ... known` if already stored), `400` invalid, `413` too large, `429` more than 20 uploads / hour / IP |
| `GET /relay/model/<hash>` | the stored, validated JSON (immutable, cacheable) |
| `GET /relay/health` | `{ok, rooms, peers}` |

The server re-validates and re-serialises every model (known shapes `box cyl arm barrel`, known materials, numbers bounded, max 700 parts); the hash is the SHA-256 (first 32 hex) of that canonical JSON. Equal drones share one file. Models contain only geometry and colours, no code.

## Live channel (WebSocket `wss://fpv.mxb-mods.com/relay/ws`)

Text frames (JSON, max 10 / s):

- client -> `{"t":"hello","v":1,"room":"<room key>","name":"<pilot, max 24>","model":"<hash or empty>"}`
- server -> `{"t":"welcome","id":N,"peers":[{"id","name","model"}]}`; to the others `{"t":"join","id","name","model"}`, `{"t":"leave","id"}`
- client -> `{"t":"model","model":"<hash>"}` when the drone changes; others get `{"t":"model","id","model"}`
- `{"t":"error","error":"..."}`: `json`, `hello`, `state`, `full` (32 per room), `rate`

Binary pose (max 40 / s, send about 20 / s), little endian:

- client -> server, 28 bytes: `0x01`, `x y z` (f32, world), `heading pitch bank` (f32, rad), `followed` (i16 race id or -1), `flags` (u8, bit0 = armed)
- server -> others, 30 bytes: `0x01`, `id` (u16), then the same 27 bytes. The sender's address is never forwarded.

Room key: for now `<track id>|<server name>` (see ROADMAP; the game server address is the better key once found). Silent connections are closed after 15 s; the server pings every 5 s. Players without the plugin are unaffected.

## Still to do (plugin side)

1. Core: WinHTTP client thread (WebSocket + model upload / download), off by default (F8 switch), clean stop in `detach()`.
2. Import: load an `mxbfpv1` file from `plugins/mxb_fpvdrone/drones/` and draw it instead of the compiled `model.h` (parts list -> the same `box/cyl/arm` calls).
3. Remote drones: keep the last poses per id, interpolate ~100 ms back, draw with the peer's model (default drone until it arrives).
