# Open work

## Not yet tested in the game

(List from before 1.0; some items have been flown since. Re-check before relying on it.)

These were built and loaded, but only partly confirmed by recordings:

- Field of view on d-pad up / down (needs the loader with ABI 4 installed).
- Rider pick from the pit with the d-pad.
- Pitch limit that yields, faster descent, catch-up beyond 1.5x the gap.
- Audio: whether the listener write happens before the game's voice selection.
- Acro / Angle flight (0.6.6): only checked offline.
- Drone sound (0.6.5), M key, momentum and rider bubble in free flight, LOCKED IN camera spring and rider switch: level against the game's bikes, the game volume slider (listener gain), hot reload while flying.
- Overhang fix (0.6.2): flying under trees / the start gate after having been high above them.
- Ping display on servers where the game reports 0 ms.

## Known weaknesses

- Other riders ride straight through the camera when the drone sits on the racing line. It keeps 2.2 m distance but does not give way.
- The corner look-ahead window (28 m) spans whole hairpins on supercross tracks; it should shrink with speed.
- Obstacles above the drone (finish arch) and obstacles never seen by the depth buffer are not avoided.
- Framing is set by distances, not by the rider's size on screen.
- Viewpoints are lost when the game closes; they should be saved per track.
- The drone shadow still has the old X shape with four discs.
- Free-roam camera in replays, removing the Space fallback and verbose log lines.
- A ray-traced drone shadow belongs in the graphics plugin (read the drone pose from here).

## Drones visible to other players

Status: relay server and protocol exist, see [relay/PROTOCOL.md](../relay/PROTOCOL.md); the plugin client is still open.

MX Bikes gives plugins no network channel of their own. Proposed design: a small relay server.

**Protocol**

- Each plugin sends its drone pose about 20 times per second: position (3 floats), heading, pitch, bank, body tilt, followed race id, pilot name, a send time. Roughly 1 KB/s per drone. UDP fits; WebSocket is easier through firewalls.
- The relay forwards a pose to everyone else in the same **room** and to nobody else. It keeps no history.
- World coordinates are the same for everybody on the same track, so nothing needs converting.

**Room key**

- Best: address and port of the game server the client is connected to. **Not found in memory yet** - the client table (`exe+0x599044`) is nearby and a good starting point; the master-server protocol is documented in the launcher project.
- Fallback without memory work: a hash of the track id and server name.

**Client side**

- A network thread in the core (plain sockets, no hooks). It must stop cleanly in `detach()` because the core is hot-reloaded; alternatively put the socket in the loader and extend the ABI.
- Receiving: keep the last two or three poses per remote drone and interpolate about 100 ms in the past.
- Drawing: `model::draw` and `shadow::draw` take the pose from `drone::drawn`; they need a pose argument to draw several drones. Optionally a name tag above each.
- Players without the plugin see nothing and are not affected.

**Relay side**

- Limit drones per room and packets per sender, drop poses far outside the track bounds, time out silent senders after a few seconds.
- Do not forward sender addresses to other clients.
- An on / off setting in F8, off-by-default until tested.

**Testing**

- One player can test with a simulated second drone (a tool that replays a recorded pose stream into the relay). The real test needs two players with the plugin on the same server.
