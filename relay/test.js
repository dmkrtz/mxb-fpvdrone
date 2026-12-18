// Self-test: starts the relay, two clients, model upload, pose forwarding. node relay/test.js
"use strict";
const { spawn } = require("child_process"), http = require("http"), crypto = require("crypto"), assert = require("assert");
const PORT = 18793;
const model = { fmt: "mxbfpv1", name: "Test", type: "t", S: 1.2, props: { R: 63, y: 25.5, hubs: [[86, 73, 1], [-86, 73, -1], [86, -73, -1], [-86, -73, 1]], color: [.1, .2, .3], blades: 3, profile: [[.1, .03, -.03], [.5, .1, -.1]] }, parts: [{ s: "box", m: "carbon", c: [.04, .04, .05], a: [0, 2, 0, 16, 1.5, 55] }] };
function req(method, p, body) { return new Promise((ok, no) => { const r = http.request({ host: "127.0.0.1", port: PORT, path: p, method }, (res) => { let b = ""; res.on("data", (d) => b += d); res.on("end", () => ok({ code: res.statusCode, body: b })); }); r.on("error", no); if (body) r.write(body); r.end(); }); }
function ws(p) { return new Promise((ok) => {
  const key = crypto.randomBytes(16).toString("base64");
  const r = http.request({ host: "127.0.0.1", port: PORT, path: p, headers: { Connection: "Upgrade", Upgrade: "websocket", "Sec-WebSocket-Key": key, "Sec-WebSocket-Version": "13" } });
  r.on("upgrade", (res, sock) => {
    const c = { msgs: [], bins: [], sock, send(o) { this.raw(0x1, Buffer.from(JSON.stringify(o))); }, raw(op, d) { const m = crypto.randomBytes(4); const h = Buffer.from([0x80 | op, 0x80 | d.length]); const x = Buffer.from(d); for (let i = 0; i < x.length; i++) x[i] ^= m[i & 3]; sock.write(Buffer.concat([h, m, x])); } };
    let buf = Buffer.alloc(0);
    sock.on("data", (d) => { buf = Buffer.concat([buf, d]); for (;;) { if (buf.length < 2) return; let len = buf[1] & 127, o = 2; if (len === 126) { len = buf.readUInt16BE(2); o = 4; } if (buf.length < o + len) return; const op = buf[0] & 15, pl = buf.subarray(o, o + len); buf = buf.subarray(o + len); if (op === 1) c.msgs.push(JSON.parse(pl.toString())); else if (op === 2) c.bins.push(Buffer.from(pl)); else if (op === 9) { /* ping */ } } });
    ok(c);
  }); r.end(); }); }
const wait = (ms) => new Promise((r) => setTimeout(r, ms));
(async () => {
  const srv = spawn(process.execPath, [__dirname + "/relay.js", "--port", PORT, "--host", "127.0.0.1"], { env: Object.assign({}, process.env, { FPV_STORE: require("os").tmpdir() + "/fpv-test-" + process.pid }), stdio: "inherit" });
  await wait(500);
  try {
    assert.strictEqual((await req("GET", "/relay/health")).code, 200);
    let r = await req("PUT", "/relay/model", JSON.stringify(model)); assert.strictEqual(r.code, 201); const hash = JSON.parse(r.body).hash;
    assert.strictEqual((await req("PUT", "/relay/model", JSON.stringify(model))).code, 200);
    assert.strictEqual((await req("GET", "/relay/model/" + hash)).code, 200);
    assert.strictEqual((await req("PUT", "/relay/model", JSON.stringify(Object.assign({}, model, { parts: [{ s: "evil", m: "carbon", c: [0, 0, 0], a: [1, 2, 3, 4, 5] }] })))).code, 400);
    assert.strictEqual((await req("PUT", "/relay/model", "x".repeat(70000))).code, 413);
    const a = await ws("/relay/ws"), b = await ws("/relay/ws");
    a.send({ t: "hello", v: 1, room: "track|srv", name: "Ann", model: hash }); await wait(100);
    b.send({ t: "hello", v: 1, room: "track|srv", name: "Bob", model: "" }); await wait(100);
    assert.strictEqual(a.msgs[0].t, "welcome"); assert.strictEqual(b.msgs[0].peers[0].name, "Ann"); assert.strictEqual(a.msgs[1].t, "join");
    const pose = Buffer.alloc(28); pose[0] = 1; pose.writeFloatLE(12.5, 1); pose.writeFloatLE(3, 5);
    a.raw(2, pose); await wait(100);
    assert.strictEqual(b.bins.length, 1); assert.strictEqual(b.bins[0].length, 30); assert.strictEqual(b.bins[0].readUInt16LE(1), a.msgs[0].id); assert.strictEqual(b.bins[0].readFloatLE(3), 12.5); assert.strictEqual(a.bins.length, 0);
    const c = await ws("/relay/ws"); c.send({ t: "hello", v: 1, room: "other", name: "Cy" }); await wait(100);
    a.raw(2, pose); await wait(100); assert.strictEqual(c.bins.length, 0);
    a.sock.destroy(); await wait(400); assert.strictEqual(b.msgs.at(-1).t, "leave");
    console.log("relay test OK");
  } catch (e) { console.error("FAIL", e); process.exitCode = 1; } finally { srv.kill(); }
})();
