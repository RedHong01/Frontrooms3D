// FrontRooms run log receiver (line telemetry; Frontrooms3D/Tools/runlog/README.md).
// A Cloudflare Worker with one Workers KV namespace bound as RUNS (free plan: 1,000 writes a day, 1 GB stored,
// 25 MiB a value). It needs no payment method.
//   POST /v1/runs                       one run from the game (a TestFlight build, after the player's consent)
//   GET  /privacy                       the privacy notice the game's consent card links to
//   GET  /v1/list?cursor=               the stored runs                 (Authorization: Bearer <READ_KEY>)
//   GET  /v1/get?key=                   one stored run's bytes          (same)
//   POST /v1/delete?install=<8 hex>     every run of one install: a player's deletion request (same)
// Settings in the dashboard: READ_KEY (a secret only Red knows, 16 characters or more), DEVELOPER, CONTACT, KEEP_UNTIL.
// The sender's IP address is never stored, and nothing is logged.

const MAX_BYTES = 4 * 1024 * 1024;
const RUN = /^[0-9]{8}-[0-9]{6}-[0-9a-f]{8}$/;
const INSTALL = /^[0-9a-f]{32}$/;

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    try {
      if (url.pathname === "/v1/runs" && request.method === "POST") return await putRun(request, env);
      if (url.pathname === "/privacy" && request.method === "GET") return privacy(env);
      if (url.pathname.startsWith("/v1/")) {
        if (!authorized(request, env)) return text("unauthorized", 401);
        if (url.pathname === "/v1/list" && request.method === "GET") return await list(url, env);
        if (url.pathname === "/v1/get" && request.method === "GET") return await getRun(url, env);
        if (url.pathname === "/v1/delete" && request.method === "POST") return await deleteInstall(url, env);
      }
      return text("not found", 404);
    } catch (e) {
      return text("error", 500);
    }
  },
};

async function putRun(request, env) {
  const h = request.headers;
  if (h.get("X-FR-App") !== "frontrooms") return text("bad app", 400);
  const run = h.get("X-FR-Run") || "";
  const install = (h.get("X-FR-Install") || "").toLowerCase();
  if (!RUN.test(run) || !INSTALL.test(install)) return text("bad ids", 400);
  const declared = parseInt(h.get("Content-Length") || "0", 10);
  if (declared > MAX_BYTES) return text("too large", 413);
  const body = await request.arrayBuffer();
  if (body.byteLength === 0 || body.byteLength > MAX_BYTES) return text("bad size", 413);
  const key = "run/" + run.slice(0, 8) + "/" + install.slice(0, 8) + "/" + run;
  const metadata = {
    build: (h.get("X-FR-Build") || "").slice(0, 40),
    platform: (h.get("X-FR-Platform") || "").slice(0, 24),
    enc: h.get("X-FR-Enc") === "gzip" ? "gzip" : "identity",
    schema: (h.get("X-FR-Schema") || "").slice(0, 4),
    bytes: body.byteLength,
    received: new Date().toISOString(),
  };
  await env.RUNS.put(key, body, { metadata });
  return new Response(null, { status: 204 });
}

function authorized(request, env) {
  const want = env.READ_KEY || "";
  if (want.length < 16) return false;
  const got = request.headers.get("Authorization") || "";
  const expected = "Bearer " + want;
  if (got.length !== expected.length) return false;
  let diff = 0;
  for (let i = 0; i < got.length; i++) diff |= got.charCodeAt(i) ^ expected.charCodeAt(i);
  return diff === 0;
}

async function list(url, env) {
  const cursor = url.searchParams.get("cursor") || undefined;
  const page = await env.RUNS.list({ prefix: "run/", cursor: cursor, limit: 1000 });
  return json({
    keys: page.keys.map((k) => ({ name: k.name, metadata: k.metadata || {} })),
    cursor: page.list_complete ? null : page.cursor,
  });
}

async function getRun(url, env) {
  const key = url.searchParams.get("key") || "";
  if (!key.startsWith("run/")) return text("bad key", 400);
  const v = await env.RUNS.getWithMetadata(key, "arrayBuffer");
  if (v.value === null) return text("not found", 404);
  const enc = v.metadata && v.metadata.enc === "gzip" ? "gzip" : "identity";
  return new Response(v.value, { headers: { "Content-Type": "application/octet-stream", "X-FR-Enc": enc } });
}

async function deleteInstall(url, env) {
  const id = (url.searchParams.get("install") || "").toLowerCase();
  if (!/^[0-9a-f]{8}$/.test(id)) return text("bad install", 400);
  let cursor;
  let removed = 0;
  do {
    const page = await env.RUNS.list({ prefix: "run/", cursor: cursor, limit: 1000 });
    for (const k of page.keys) {
      if (k.name.split("/")[2] === id) {
        await env.RUNS.delete(k.name);
        removed++;
      }
    }
    cursor = page.list_complete ? undefined : page.cursor;
  } while (cursor);
  return json({ removed: removed });
}

function privacy(env) {
  const dev = esc(env.DEVELOPER || "The developer");
  const contact = esc(env.CONTACT || "the address on the TestFlight invitation");
  const until = esc(env.KEEP_UNTIL || "the end of the course term");
  const html = `<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>FRONTROOMSSS playtest privacy</title>
<style>body{font:16px/1.55 -apple-system,Helvetica,Arial,sans-serif;max-width:640px;margin:2rem auto;padding:0 16px;color:#111;background:#fff}
h1{font-size:1.4rem}h2{font-size:1.05rem;margin-top:1.8rem}</style></head><body>
<h1>FRONTROOMSSS &middot; playtest recording</h1>
<p>This notice covers the TestFlight test builds of FRONTROOMSSS only. The App Store version sends none of this.</p>
<h2>What is recorded</h2>
<ul><li>Where you walk and look during a run, what you open, when the threat is near, and how you use the phone.</li>
<li>Your game settings, the device model and system version, the frame rate, the audio output (speaker or headphones), the volume and the screen brightness.</li>
<li>Your answers to the optional questions after a run.</li>
<li>A random install number, so that runs from one device can be grouped.</li></ul>
<p>It records no name, no email, no contacts, no location, no advertising identifier, and nothing from the camera or the microphone. The server does not keep your IP address.</p>
<h2>When it is sent</h2>
<p>Only if you agree on the first screen. Each run is then sent when it ends. You can stop sending at any time in the settings; your runs then stay on your device.</p>
<h2>Who reads it, and why</h2>
<p>${dev} reads it, only to improve the game, for an ArtCenter College of Design course project. It is not sold, not shared with other companies, and not used for advertising or tracking.</p>
<h2>How long it is kept</h2>
<p>Until ${until}. Then it is deleted.</p>
<h2>Deleting your runs</h2>
<p>Write to ${contact} with the 8-character install number the game shows in its settings. Every run from that install is deleted.</p>
<h2>Age</h2>
<p>The test is for players aged 18 and over.</p>
<h2 lang="zh-Hans">简体中文</h2>
<div lang="zh-Hans">
<p>本说明只适用于 FRONTROOMSSS 的 TestFlight 测试版。App Store 正式版不会发送这些数据。</p>
<p><b>记录什么：</b>每局里你走到哪里、看向哪里、打开了什么、威胁何时靠近、手机怎么用；游戏设置、设备型号和系统版本、帧率、声音输出（外放或耳机）、音量和屏幕亮度；每局结束后你自愿回答的问题；一个随机的安装编号，用来把同一台设备的对局放在一起。</p>
<p>不记录姓名、邮箱、通讯录、位置、广告标识符，也不使用摄像头和麦克风。服务器不保存你的 IP 地址。</p>
<p><b>什么时候发送：</b>只有你在第一屏同意之后，每局结束时发送一次。你可以随时在设置里停止发送，之后的对局只留在你的设备上。</p>
<p><b>谁看、为什么：</b>${dev}，只用于改进这个游戏，属于艺术中心设计学院（ArtCenter College of Design）的课程项目。不出售，不分享给其他公司，不用于广告或跟踪。</p>
<p><b>保存多久：</b>到 ${until}，之后删除。</p>
<p><b>删除：</b>把游戏设置里显示的 8 位安装编号发到 ${contact}，该安装的全部对局都会被删除。</p>
<p><b>年龄：</b>本测试只面向 18 岁及以上的玩家。</p>
</div>
</body></html>`;
  return new Response(html, { headers: { "Content-Type": "text/html; charset=utf-8" } });
}

function esc(s) {
  return String(s).replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[c]);
}

function text(s, status) {
  return new Response(s, { status: status, headers: { "Content-Type": "text/plain; charset=utf-8" } });
}

function json(o) {
  return new Response(JSON.stringify(o), { headers: { "Content-Type": "application/json" } });
}
