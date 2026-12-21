// MXB FPV Drone relay: forwards drone poses between players in the same room and
// hosts the drone models (mxbfpv1) so other players can see your drone.
// No dependencies (own minimal WebSocket, RFC 6455). Protocol: relay/PROTOCOL.md
"use strict";
const http = require("http");
const crypto = require("crypto");
const fs = require("fs");
const path = require("path");

const arg = (n, d) => { const i = process.argv.indexOf("--" + n); return i > 0 ? process.argv[i + 1] : d; };
const PORT = +arg("port", process.env.FPV_PORT || 8793), HOST = arg("host", "127.0.0.1");
const STORE = process.env.FPV_STORE || path.join(__dirname, "models");
const BASE = process.env.FPV_BASE || "/relay";            // path prefix as seen from the proxy
const MAX_CONNS = 400, MAX_PER_IP = 6, MAX_ROOM = 32, MAX_MSG = 4096;
const POSE_RATE = 40, CTRL_RATE = 10;                      // messages per second and sender
const MAX_MODEL_BYTES = 65536, MAX_PARTS = 700, MAX_STORE_FILES = 5000, UPLOADS_PER_HOUR = 20;
const CLAIM_MS = 600000, KEEP_MS = 7 * 86400e3;   // uploader keeps access to his own upload for 10 min; models nobody reported or fetched for 7 days are deleted
const IDLE_MS = 15000, TOKEN_GRACE_MS = 60000;
// Room tokens come from servers.mxb-mods.com (POST /api/voice/join with "scope":"fpv"): base64url(json{room:"fpv:<addr>",guid,num,exp}) + "." +
// base64url(HMAC-SHA256(KEY, "room|guid|num|exp")), KEY = HMAC-SHA256(VOICE_TOKEN_SECRET, "mxb-fpv-relay-v1") (FPV_RELAY_KEY, hex, from the env file).
// A voice token is signed with another key and has no "fpv:" room, so it never passes. FPV_REQUIRE_TOKEN=0 (default) still lets old
// token-less clients in (rooms "open:<name>", never mixed with token rooms); =1 makes the token mandatory.
const KEY = /^[0-9a-f]{64}$/i.test(process.env.FPV_RELAY_KEY || "") ? Buffer.from(process.env.FPV_RELAY_KEY, "hex") : Buffer.alloc(0);
const REQUIRE_TOKEN = process.env.FPV_REQUIRE_TOKEN === "1";
function verifyToken(token, now) {
  try {
    if (!KEY.length) return { error: "token" };
    if (typeof token !== "string" || token.length > 600) return { error: "token" };
    const [body, sig] = token.split(".");
    const d = JSON.parse(Buffer.from(body, "base64url").toString("utf8"));
    const want = crypto.createHmac("sha256", KEY).update([d.room, d.guid, d.num, d.exp].join("|")).digest();
    const got = Buffer.from(sig || "", "base64url");
    if (got.length !== want.length || !crypto.timingSafeEqual(got, want)) return { error: "token" };
    if (typeof d.room !== "string" || !d.room.startsWith("fpv:") || d.room.length > 90 || typeof d.guid !== "string") return { error: "token" };
    if (!(Number(d.exp) * 1000 > now)) return { error: "expired" };
    return { room: d.room, guid: d.guid, exp: Number(d.exp) * 1000 };
  } catch (e) { return { error: "token" }; }
}

fs.mkdirSync(STORE, { recursive: true });

// ---------------------------------------------------------------- model validation (mxbfpv1)
const SHAPES = new Set(["box", "cyl", "arm", "barrel"]);
const MATS = new Set(["carbon", "anod", "prop", "tpu", "glass", "light", "pcb", "metal", "plastic", "rubber", "silver"]);
const num = (v, lim) => typeof v === "number" && Number.isFinite(v) && Math.abs(v) <= lim;
const str = (v, n) => typeof v === "string" && v.length <= n && !/[\u0000-\u001f<>]/.test(v);
function cleanModel(o) {
  if (o && o.fmt === "mxbfpv2-parametric") return require("./parametric").cleanParametric(o);
  if (!o || typeof o !== "object" || o.fmt !== "mxbfpv1") throw new Error("fmt");
  if (!str(o.name, 40) || !str(o.type || "", 60)) throw new Error("name");
  if (!num(o.S, 10) || o.S <= 0) throw new Error("S");
  const p = o.props;
  if (!p || !num(p.R, 300) || !num(p.y, 500) || !Array.isArray(p.hubs) || p.hubs.length < 1 || p.hubs.length > 8) throw new Error("props");
  const hubs = p.hubs.map((h) => { if (!Array.isArray(h) || h.length !== 3 || !h.every((v) => num(v, 1000))) throw new Error("hubs"); return h.map((v) => +v); });
  if (!Array.isArray(p.color) || p.color.length !== 3 || !p.color.every((v) => num(v, 4))) throw new Error("color");
  if (!Number.isInteger(p.blades) || p.blades < 1 || p.blades > 8) throw new Error("blades");
  if (!Array.isArray(p.profile) || p.profile.length < 2 || p.profile.length > 16 || !p.profile.every((r) => Array.isArray(r) && r.length === 3 && r.every((v) => num(v, 4)))) throw new Error("profile");
  if (!Array.isArray(o.parts) || o.parts.length < 1 || o.parts.length > MAX_PARTS) throw new Error("parts");
  const parts = o.parts.map((q) => {
    if (!q || !SHAPES.has(q.s) || !MATS.has(q.m)) throw new Error("part");
    if (!Array.isArray(q.c) || q.c.length !== 3 || !q.c.every((v) => num(v, 4))) throw new Error("part.c");
    if (!Array.isArray(q.a) || q.a.length < 5 || q.a.length > 8 || !q.a.every((v) => num(v, 5000))) throw new Error("part.a");
    if (q.r != null && (!Array.isArray(q.r) || q.r.length !== 3 || !q.r.every((v) => num(v, 5000)))) throw new Error("part.r");
    const out = { s: q.s, m: q.m, c: q.c.map(Number), a: q.a.map(Number) };
    if (q.r) out.r = q.r.map(Number);
    return out;
  });
  return { fmt: "mxbfpv1", name: o.name, type: o.type || "", S: +o.S, props: { R: +p.R, y: +p.y, hubs, color: p.color.map(Number), blades: p.blades, profile: p.profile.map((r) => r.map(Number)) }, parts };
}
const hashOf = (m) => crypto.createHash("sha256").update(JSON.stringify(m)).digest("hex").slice(0, 32);
const HASH = /^[0-9a-f]{32}$/;
const modelFile = (h) => path.join(STORE, h + ".json");
const touch = (h) => { const t = new Date(); fs.utimes(modelFile(h), t, t, () => {}); };   // "last used" = file time
const claims = new Map();   // room|hash|guid -> until: the uploader may fetch his own model right after the upload, before he reported it
function inUse(room, hash, guid) {
  const r = rooms.get(room); if (r) for (const c of r.values()) if (c.model === hash) return true;
  const k = room + "|" + hash + "|" + guid, u = claims.get(k);
  return !!u && u > Date.now();
}
function cleanup() {
  const now = Date.now();
  for (const [k, u] of claims) if (u <= now) claims.delete(k);
  let n = 0;
  for (const f of fs.readdirSync(STORE)) {
    if (!/^[0-9a-f]{32}\.json$/.test(f)) continue;
    try { if (now - fs.statSync(path.join(STORE, f)).mtimeMs > KEEP_MS) { fs.unlinkSync(path.join(STORE, f)); n++; } } catch (e) {}
  }
  return n;
}

// ---------------------------------------------------------------- minimal WebSocket
function frame(op, d) {
  let h;
  if (d.length < 126) { h = Buffer.alloc(2); h[1] = d.length; }
  else if (d.length < 65536) { h = Buffer.alloc(4); h[1] = 126; h.writeUInt16BE(d.length, 2); }
  else { h = Buffer.alloc(10); h[1] = 127; h.writeBigUInt64BE(BigInt(d.length), 2); }
  h[0] = 0x80 | op; return Buffer.concat([h, d]);
}
const textFrame = (o) => frame(0x1, Buffer.from(JSON.stringify(o), "utf8"));

const rooms = new Map();   // room -> Map(id -> conn)
const conns = new Set(), perIp = new Map();
let nextId = 1;

function roomSend(room, exceptId, f) { const r = rooms.get(room); if (!r) return; for (const [i, c] of r) if (i !== exceptId) c.raw(f); }
function leave(c) {
  if (!c.room) return;
  const r = rooms.get(c.room);
  if (r && r.get(c.id) === c) { r.delete(c.id); roomSend(c.room, c.id, textFrame({ t: "leave", id: c.id })); if (!r.size) rooms.delete(c.room); }
  c.room = null;
}
function onText(c, s) {
  let m; try { m = JSON.parse(s); } catch (e) { return c.err("json"); }
  if (!m || typeof m !== "object") return c.err("json");
  if (m.t === "hello") {
    if (c.room) return c.err("state");
    let tk;
    if (m.token !== undefined || REQUIRE_TOKEN) { tk = verifyToken(m.token, Date.now()); if (tk.error) { c.err(tk.error); c.close(); return; } }
    else tk = { room: "open:" + String(m.room || "").slice(0, 80), guid: "", exp: Infinity };   // legacy, only while FPV_REQUIRE_TOKEN=0
    const room = tk.room, name = String(m.name || "").replace(/[\u0000-\u001f<>]/g, "").slice(0, 24);
    if (m.v !== 1 || room === "open:") return c.err("hello");
    if (tk.guid) for (const o of conns) if (o !== c && o.guid === tk.guid && o.room) { o.err("replaced"); o.close(); }   // one connection per Steam ID
    const model = HASH.test(m.model || "") ? m.model : "";
    if (model) touch(model);
    let r = rooms.get(room); if (!r) rooms.set(room, r = new Map());
    if (r.size >= MAX_ROOM) return c.err("full");
    c.guid = tk.guid; c.exp = tk.exp;
    c.room = room; c.name = name || "Pilot"; c.model = model; r.set(c.id, c);
    const peers = []; for (const [i, p] of r) if (i !== c.id) peers.push({ id: i, name: p.name, model: p.model });
    c.send({ t: "welcome", id: c.id, peers });
    roomSend(room, c.id, textFrame({ t: "join", id: c.id, name: c.name, model }));
  } else if (m.t === "model") {
    if (!c.room) return c.err("state");
    c.model = HASH.test(m.model || "") ? m.model : "";
    if (c.model) touch(c.model);
    roomSend(c.room, c.id, textFrame({ t: "model", id: c.id, model: c.model }));
  } else if (m.t === "refresh") {   // a newer token of the same room and rider keeps the connection valid
    const tk = verifyToken(m.token, Date.now());
    if (tk.error || !c.room || tk.room !== c.room || tk.guid !== c.guid) return c.err(tk.error || "token");
    c.exp = Math.max(c.exp, tk.exp);
  } else if (m.t === "ping") c.send({ t: "pong" });
}
// binary pose: [0x01][x y z f32][heading pitch bank f32][camera pan i8, tilt i8 (flag bit1; was followed i16)][flags u8] = 28 bytes -> forwarded as [0x01][id u16][27 bytes] = 30
const POSE_LEN = 28;
function onBinary(c, d) {
  if (!c.room || d.length !== POSE_LEN || d[0] !== 0x01) return;
  for (let i = 0; i < 6; i++) { const v = d.readFloatLE(1 + i * 4); if (!Number.isFinite(v) || Math.abs(v) > 1e6) return; }
  const out = Buffer.alloc(POSE_LEN + 2); out[0] = 0x01; out.writeUInt16LE(c.id & 0xffff, 1); d.copy(out, 3, 1);
  roomSend(c.room, c.id, frame(0x2, out));
}

// ---------------------------------------------------------------- HTTP: model store + health
const uploads = new Map();   // ip -> [timestamps]
const clientIp = (req) => { const ra = String(req.socket.remoteAddress || ""); return (ra === "127.0.0.1" || ra === "::1" || ra === "::ffff:127.0.0.1") ? String(req.headers["x-real-ip"] || req.headers["cf-connecting-ip"] || ra).slice(0, 64) : ra; };
const json = (res, code, o, extra) => { const b = JSON.stringify(o); res.writeHead(code, Object.assign({ "Content-Type": "application/json", "Cache-Control": "no-store" }, extra)); res.end(b); };
const server = http.createServer((req, res) => {
  const u = (req.url || "").split("?")[0];
  const p = u.startsWith(BASE) ? u.slice(BASE.length) : null;
  if (p === null) { res.writeHead(404); return res.end(); }
  if (p === "/health" || p === "/") return json(res, 200, { ok: true, rooms: rooms.size, peers: conns.size });
  const mm = /^\/model\/([0-9a-f]{32})$/.exec(p);
  if (mm || p === "/model") {   // the model store needs a room token (Authorization: Bearer <token>), like the WebSocket
    const b = /^Bearer (\S+)$/.exec(String(req.headers.authorization || ""));
    var tk = b ? verifyToken(b[1], Date.now()) : { error: "token" };
    if (tk.error) return json(res, 401, { error: tk.error }, { "WWW-Authenticate": "Bearer" });
  }
  if (mm && req.method === "GET") {
    if (!inUse(tk.room, mm[1], tk.guid)) return json(res, 404, { error: "unknown model" });   // only models somebody in your room is using
    fs.readFile(modelFile(mm[1]), (e, b) => {
      if (e) return json(res, 404, { error: "unknown model" });
      touch(mm[1]);
      res.writeHead(200, { "Content-Type": "application/json", "Cache-Control": "private, max-age=86400" }); res.end(b);
    });
    return;
  }
  if (p === "/model" && req.method === "PUT") {
    const ip = clientIp(req), now = Date.now(), list = (uploads.get(ip) || []).filter((t) => now - t < 3600e3);
    if (list.length >= UPLOADS_PER_HOUR) return json(res, 429, { error: "too many uploads" });
    const chunks = []; let size = 0, dead = false;
    req.on("data", (d) => { size += d.length; if (size > MAX_MODEL_BYTES) { dead = true; json(res, 413, { error: "too large" }); req.destroy(); } else chunks.push(d); });
    req.on("end", () => {
      if (dead) return;
      let m; try { m = cleanModel(JSON.parse(Buffer.concat(chunks).toString("utf8"))); } catch (e) { return json(res, 400, { error: "invalid model", detail: e.message }); }
      const h = hashOf(m);
      list.push(now); uploads.set(ip, list);
      claims.set(tk.room + "|" + h + "|" + tk.guid, now + CLAIM_MS);
      if (fs.existsSync(modelFile(h))) { touch(h); return json(res, 200, { hash: h, known: true }); }
      if (fs.readdirSync(STORE).length >= MAX_STORE_FILES) return json(res, 507, { error: "store full" });
      fs.writeFileSync(modelFile(h) + ".tmp", JSON.stringify(m)); fs.renameSync(modelFile(h) + ".tmp", modelFile(h));
      json(res, 201, { hash: h });
    });
    return;
  }
  json(res, 404, { error: "not found" });
});
server.on("upgrade", (req, sock) => {
  const key = req.headers["sec-websocket-key"];
  if (!req.url.startsWith(BASE + "/ws") || !key || (req.headers.upgrade || "").toLowerCase() !== "websocket") { sock.destroy(); return; }
  const accept = crypto.createHash("sha1").update(key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").digest("base64");
  const ip = clientIp(req);
  if (conns.size >= MAX_CONNS || (perIp.get(ip) || 0) >= MAX_PER_IP) { sock.destroy(); return; }
  perIp.set(ip, (perIp.get(ip) || 0) + 1);
  sock.write("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " + accept + "\r\n\r\n");
  sock.setNoDelay(true);
  const c = { id: nextId++, room: null, guid: "", exp: 0, name: "", model: "", last: Date.now(), buf: Buffer.alloc(0), poses: 0, ctrls: 0, second: 0,
    raw: (f) => { if (sock.destroyed) return; if (sock.writableLength > 262144) { sock.destroy(); return; } sock.write(f); },
    send: (o) => c.raw(textFrame(o)), err: (e) => c.send({ t: "error", error: e }),
    close: () => { try { sock.end(frame(0x8, Buffer.alloc(0))); } catch (e) {} setTimeout(() => sock.destroy(), 1000); } };
  sock.on("data", (d) => {
    c.buf = Buffer.concat([c.buf, d]);
    if (c.buf.length > MAX_MSG * 2) { c.close(); return; }
    for (;;) {
      if (c.buf.length < 2) return;
      const op = c.buf[0] & 0x0f, masked = (c.buf[1] & 0x80) !== 0; let len = c.buf[1] & 0x7f, o = 2;
      if (len === 126) { if (c.buf.length < 4) return; len = c.buf.readUInt16BE(2); o = 4; } else if (len === 127) { c.close(); return; }
      if (!masked || len > MAX_MSG || !(c.buf[0] & 0x80)) { c.close(); return; }   // clients mask; no fragments
      if (c.buf.length < o + 4 + len) return;
      const mask = c.buf.subarray(o, o + 4), data = Buffer.from(c.buf.subarray(o + 4, o + 4 + len));
      for (let i = 0; i < data.length; i++) data[i] ^= mask[i & 3];
      c.buf = c.buf.subarray(o + 4 + len); c.last = Date.now();
      if (op === 0x8) { c.close(); return; }
      if (op === 0x9) { c.raw(frame(0xA, data.subarray(0, 125))); continue; }
      if (op === 0xA) continue;
      const s = Math.floor(c.last / 1000); if (s !== c.second) { c.second = s; c.poses = 0; c.ctrls = 0; }
      if (op === 0x2) { if (++c.poses <= POSE_RATE) onBinary(c, data); }
      else if (op === 0x1) { if (++c.ctrls <= CTRL_RATE) onText(c, data.toString("utf8")); else c.err("rate"); }
    }
  });
  let counted = true;
  const done = () => { leave(c); conns.delete(c); if (counted) { counted = false; const n = (perIp.get(ip) || 1) - 1; if (n > 0) perIp.set(ip, n); else perIp.delete(ip); } };
  sock.on("end", () => sock.destroy()); sock.on("close", done); sock.on("error", done);
  conns.add(c);
});
setInterval(cleanup, 86400e3).unref();
setInterval(() => { const now = Date.now(); for (const c of conns) { if (now - c.last > IDLE_MS || (c.room && now > c.exp + TOKEN_GRACE_MS)) c.close(); else c.raw(frame(0x9, Buffer.alloc(0))); } for (const [ip, l] of uploads) if (!l.some((t) => now - t < 3600e3)) uploads.delete(ip); }, 5000).unref();
if (require.main === module) server.listen(PORT, HOST, () => console.log("fpv relay on " + HOST + ":" + PORT + BASE));
module.exports = { cleanModel, hashOf, cleanup };
