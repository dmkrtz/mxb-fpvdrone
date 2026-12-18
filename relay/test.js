// Self-test: starts the relay, two clients, model upload, pose forwarding. node relay/test.js
"use strict";
const { spawn } = require("child_process"), http = require("http"), crypto = require("crypto"), assert = require("assert");
const PORT = 18793;
const KEY = crypto.createHmac("sha256", "test-voice-secret").update("mxb-fpv-relay-v1").digest();
function token(room, guid, num, exp, key) { const b = (x) => Buffer.from(x).toString("base64url"); exp = exp || Math.floor(Date.now() / 1000) + 600; return b(JSON.stringify({ room, guid, num, exp })) + "." + b(crypto.createHmac("sha256", key || KEY).update([room, guid, num, exp].join("|")).digest()); }
const model = { fmt: "mxbfpv1", name: "Test", type: "t", S: 1.2, props: { R: 63, y: 25.5, hubs: [[86, 73, 1], [-86, 73, -1], [86, -73, -1], [-86, -73, 1]], color: [.1, .2, .3], blades: 3, profile: [[.1, .03, -.03], [.5, .1, -.1]] }, parts: [{ s: "box", m: "carbon", c: [.04, .04, .05], a: [0, 2, 0, 16, 1.5, 55] }] };
function req(method, p, body, tok) { return new Promise((ok, no) => { const r = http.request({ host: "127.0.0.1", port: PORT, path: p, method, headers: tok ? { Authorization: "Bearer " + tok } : {} }, (res) => { let b = ""; res.on("data", (d) => b += d); res.on("end", () => ok({ code: res.statusCode, body: b })); }); r.on("error", no); if (body) r.write(body); r.end(); }); }
function ws(p) { return new Promise((ok) => {
  const key = crypto.randomBytes(16).toString("base64");
  const r = http.request({ host: "127.0.0.1", port: PORT, path: p, headers: { Connection: "Upgrade", Upgrade: "websocket", "Sec-WebSocket-Key": key, "Sec-WebSocket-Version": "13" } });
  r.on("upgrade", (res, sock) => {
    const c = { msgs: [], bins: [], sock, send(o) { this.raw(0x1, Buffer.from(JSON.stringify(o))); }, raw(op, d) { const m = crypto.randomBytes(4); const h = d.length < 126 ? Buffer.from([0x80 | op, 0x80 | d.length]) : Buffer.from([0x80 | op, 0x80 | 126, d.length >> 8, d.length & 255]); const x = Buffer.from(d); for (let i = 0; i < x.length; i++) x[i] ^= m[i & 3]; sock.write(Buffer.concat([h, m, x])); } };
    let buf = Buffer.alloc(0);
    sock.on("data", (d) => { buf = Buffer.concat([buf, d]); for (;;) { if (buf.length < 2) return; let len = buf[1] & 127, o = 2; if (len === 126) { len = buf.readUInt16BE(2); o = 4; } if (buf.length < o + len) return; const op = buf[0] & 15, pl = buf.subarray(o, o + len); buf = buf.subarray(o + len); if (op === 1) c.msgs.push(JSON.parse(pl.toString())); else if (op === 2) c.bins.push(Buffer.from(pl)); else if (op === 9) { /* ping */ } } });
    ok(c);
  }); r.end(); }); }
const wait = (ms) => new Promise((r) => setTimeout(r, ms));
(async () => {
  const srv = spawn(process.execPath, [__dirname + "/relay.js", "--port", PORT, "--host", "127.0.0.1"], { env: Object.assign({}, process.env, { FPV_RELAY_KEY: KEY.toString("hex"), FPV_REQUIRE_TOKEN: process.env.REQ || "0", FPV_STORE: require("os").tmpdir() + "/fpv-test-" + process.pid }), stdio: "inherit" });
  await wait(500);
  try {
    assert.strictEqual((await req("GET", "/relay/health")).code, 200);
    const tA = token("fpv:1.2.3.4:5", "G1", 1), tB = token("fpv:1.2.3.4:5", "G2", 2), tC = token("fpv:9.9.9.9:9", "G3", 3);
    assert.strictEqual((await req("PUT", "/relay/model", JSON.stringify(model))).code, 401);                         // no token
    assert.strictEqual((await req("PUT", "/relay/model", JSON.stringify(model), token("fpv:1.2.3.4:5", "G1", 1, 0, crypto.randomBytes(32)))).code, 401);
    let r = await req("PUT", "/relay/model", JSON.stringify(model), tA); assert.strictEqual(r.code, 201); const hash = JSON.parse(r.body).hash;
    assert.strictEqual((await req("PUT", "/relay/model", JSON.stringify(model), tA)).code, 200);
    assert.strictEqual((await req("GET", "/relay/model/" + hash)).code, 401);
    assert.strictEqual((await req("GET", "/relay/model/" + hash, null, tA)).code, 200);                                // uploader, 10 min claim
    assert.strictEqual((await req("GET", "/relay/model/" + hash, null, tB)).code, 404);                                // not reported by anybody yet
    assert.strictEqual((await req("PUT", "/relay/model", JSON.stringify(Object.assign({}, model, { parts: [{ s: "evil", m: "carbon", c: [0, 0, 0], a: [1, 2, 3, 4, 5] }] })), tA)).code, 400);
    assert.strictEqual((await req("PUT", "/relay/model", "x".repeat(70000), tA)).code, 413);
    const a = await ws("/relay/ws"), b = await ws("/relay/ws");
    a.send({ t: "hello", v: 1, token: token("fpv:1.2.3.4:5", "G1", 1), name: "Ann", model: hash }); await wait(100);
    b.send({ t: "hello", v: 1, token: token("fpv:1.2.3.4:5", "G2", 2), name: "Bob", model: "" }); await wait(100);
    assert.strictEqual(a.msgs[0].t, "welcome"); assert.strictEqual(b.msgs[0].peers[0].name, "Ann"); assert.strictEqual(a.msgs[1].t, "join");
    assert.strictEqual((await req("GET", "/relay/model/" + hash, null, tB)).code, 200);                                // Ann reports it in her room
    assert.strictEqual((await req("GET", "/relay/model/" + hash, null, tC)).code, 404);                                // another room
    const pose = Buffer.alloc(28); pose[0] = 1; pose.writeFloatLE(12.5, 1); pose.writeFloatLE(3, 5);
    a.raw(2, pose); await wait(100);
    assert.strictEqual(b.bins.length, 1); assert.strictEqual(b.bins[0].length, 30); assert.strictEqual(b.bins[0].readUInt16LE(1), a.msgs[0].id); assert.strictEqual(b.bins[0].readFloatLE(3), 12.5); assert.strictEqual(a.bins.length, 0);
    const c = await ws("/relay/ws"); c.send({ t: "hello", v: 1, token: token("fpv:9.9.9.9:9", "G3", 3), name: "Cy" }); await wait(100);
    a.raw(2, pose); await wait(100); assert.strictEqual(c.bins.length, 0);
    const bad = await ws("/relay/ws"); bad.send({ t: "hello", v: 1, token: token("fpv:1.2.3.4:5", "G9", 9, 0, crypto.randomBytes(32)), name: "X" }); await wait(100); assert.strictEqual(bad.msgs[0].error, "token");
    const old = await ws("/relay/ws"); old.send({ t: "hello", v: 1, token: token("fpv:1.2.3.4:5", "G9", 9, Math.floor(Date.now() / 1000) - 5), name: "X" }); await wait(100); assert.strictEqual(old.msgs[0].error, "expired");
    const voiceTok = await ws("/relay/ws"); voiceTok.send({ t: "hello", v: 1, token: token("1.2.3.4:5", "G9", 9, 0, Buffer.from("test-voice-secret")), name: "X" }); await wait(100); assert.strictEqual(voiceTok.msgs[0].error, "token");
    const a2 = await ws("/relay/ws"); a2.send({ t: "hello", v: 1, token: token("fpv:1.2.3.4:5", "G1", 1), name: "Ann again" }); await wait(150); assert.ok(a.msgs.some((m) => m.error === "replaced"));
    const legacy = await ws("/relay/ws"); legacy.send({ t: "hello", v: 1, room: "fpv:1.2.3.4:5", name: "Old" }); await wait(100); if (process.env.REQ === "1") assert.strictEqual(legacy.msgs[0].error, "token"); else { assert.strictEqual(legacy.msgs[0].t, "welcome"); assert.strictEqual(legacy.msgs[0].peers.length, 0); }   // legacy rooms never mix with token rooms
    a2.sock.destroy(); await wait(100);
     await wait(400); assert.ok(b.msgs.some((m) => m.t === "leave"));
    console.log("relay test OK");
  } catch (e) { console.error("FAIL", e); process.exitCode = 1; } finally { srv.kill(); }
})();
