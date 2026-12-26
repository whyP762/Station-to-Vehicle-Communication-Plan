#include "app_html.h"

/* ======================== 用户状态页 / ======================== */

const char APP_HTML_INDEX[] = R"HTML(<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>公交站点控制台</title>
<style>
:root {
  --bg: #f4f7fb;
  --card: #ffffff;
  --line: #dce4ef;
  --text: #1e293b;
  --muted: #64748b;
  --accent: #0f9d74;
  --blue: #2563eb;
  --warn: #d97706;
  --danger: #dc2626;
  --shadow: 0 10px 26px rgba(15, 23, 42, 0.08);
}
* { box-sizing: border-box; }
[hidden] { display: none !important; }
html, body { margin: 0; min-height: 100%; }
body {
  color: var(--text);
  background:
    radial-gradient(900px 420px at 90% -10%, rgba(191, 219, 254, 0.55), transparent 70%),
    linear-gradient(135deg, #f8fafc, #eef4fb);
  font-family: "Segoe UI", "PingFang SC", "Microsoft YaHei", sans-serif;
  padding: 18px 14px 28px;
}
.page { width: min(960px, 100%); margin: 0 auto; display: grid; gap: 14px; }
.topbar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  flex-wrap: wrap;
}
h1 { margin: 0; font-size: 21px; letter-spacing: 0.5px; color: #0f172a; }
.sub { margin: 5px 0 0; color: var(--muted); font-size: 12px; }
.top-actions { display: flex; align-items: center; gap: 8px; flex-wrap: wrap; }
.pill {
  display: inline-flex;
  align-items: center;
  gap: 7px;
  padding: 7px 11px;
  border-radius: 999px;
  border: 1px solid var(--line);
  background: #fff;
  color: var(--muted);
  font-size: 12px;
}
.pill .dot {
  width: 8px;
  height: 8px;
  border-radius: 50%;
  background: var(--warn);
  box-shadow: 0 0 6px rgba(217, 119, 6, 0.5);
}
.pill.ok .dot { background: var(--accent); box-shadow: 0 0 6px rgba(15, 157, 116, 0.55); }
.pill.ok { color: #0f7c5c; border-color: #b7e5d5; background: #f0fbf7; }
.pill.warn { color: #a16207; border-color: #f2dfb6; background: #fffaf0; }
.role {
  display: inline-block;
  padding: 4px 11px;
  border-radius: 999px;
  font-size: 13px;
  border: 1px solid var(--line);
  background: #f8fafc;
  color: var(--muted);
}
.role[data-role="1"] { color: #0f7c5c; border-color: #b7e5d5; background: #f0fbf7; }
.role[data-role="2"] { color: #1d4ed8; border-color: #bfdbfe; background: #eff6ff; }
.role[data-role="0"] { color: #a16207; border-color: #f2dfb6; background: #fffaf0; }
.btn {
  border: 1px solid var(--line);
  border-radius: 9px;
  padding: 8px 13px;
  font-size: 13px;
  color: #334155;
  background: #fff;
  cursor: pointer;
  font-weight: 600;
  box-shadow: 0 1px 2px rgba(15, 23, 42, 0.04);
}
.btn:hover { background: #f8fafc; }
.btn.blue { border-color: #93c5fd; background: linear-gradient(180deg, #3b82f6, #2563eb); color: #fff; }
.btn.blue:hover { background: linear-gradient(180deg, #2f74e8, #1d4ed8); }
.panel {
  border: 1px solid var(--line);
  border-radius: 14px;
  background: var(--card);
  box-shadow: var(--shadow);
  overflow: hidden;
}
.panel-head {
  display: flex;
  justify-content: space-between;
  align-items: flex-start;
  gap: 10px;
  padding: 14px 15px 12px;
  border-bottom: 1px solid var(--line);
  flex-wrap: wrap;
}
h2 { margin: 0; font-size: 16px; color: #0f172a; }
.hint { margin: 5px 0 0; color: var(--muted); font-size: 12px; }
.chip {
  white-space: nowrap;
  font-size: 12px;
  color: var(--muted);
  border: 1px solid var(--line);
  border-radius: 999px;
  padding: 4px 10px;
  background: #f8fafc;
}
.route-list { display: grid; }
.route-item {
  display: flex;
  align-items: center;
  gap: 10px;
  padding: 13px 15px;
  border-top: 1px solid var(--line);
}
.route-item:first-child { border-top: none; }
.route-bullet {
  width: 9px;
  height: 9px;
  border-radius: 50%;
  background: var(--blue);
  flex: none;
}
.route-name { font-size: 15px; font-weight: 650; color: var(--text); }
.route-banner {
  display: flex;
  align-items: center;
  gap: 10px;
  padding: 13px 15px;
  background: #f8fafc;
  border-bottom: 1px solid var(--line);
  flex-wrap: wrap;
}
.route-banner .bullet {
  width: 10px;
  height: 10px;
  border-radius: 50%;
  background: var(--blue);
  flex: none;
}
.route-banner .name { font-size: 16px; font-weight: 650; color: #0f172a; }
.dir-block { padding: 13px 15px 16px; border-top: 1px solid var(--line); }
.dir-block:first-child { border-top: none; }
.dir-head {
  display: flex;
  justify-content: space-between;
  align-items: center;
  margin-bottom: 8px;
  color: #334155;
  font-size: 13px;
  font-weight: 650;
}
.dir-head .count { color: var(--muted); font-weight: 400; font-size: 12px; }
.line-scroll { overflow-x: auto; padding-bottom: 4px; }
.line-track {
  display: flex;
  align-items: flex-start;
  min-width: max-content;
  padding: 8px 4px 2px;
}
.line-stop {
  position: relative;
  flex: 0 0 96px;
  padding-top: 23px;
  text-align: center;
}
.line-stop::before {
  content: "";
  position: absolute;
  left: 0;
  right: 0;
  top: 10px;
  height: 3px;
  background: #bfdbfe;
}
.line-stop:first-child::before { left: 50%; }
.line-stop:last-child::before { right: 50%; }
.line-stop:first-child:last-child::before { display: none; }
.line-stop .dot {
  position: absolute;
  top: 3px;
  left: 50%;
  transform: translateX(-50%);
  width: 17px;
  height: 17px;
  border-radius: 50%;
  background: #fff;
  border: 4px solid var(--blue);
  z-index: 1;
}
.dir-reverse .line-stop .dot { border-color: var(--accent); }
.dir-reverse .line-stop::before { background: #a7f3d0; }
.line-stop .stop-name {
  display: block;
  padding: 0 4px;
  color: var(--text);
  font-size: 12px;
  line-height: 1.4;
  word-break: break-word;
}
.empty { padding: 30px 16px; text-align: center; }
.empty-title { font-size: 15px; margin-bottom: 6px; color: #334155; }
.empty-desc { color: var(--muted); font-size: 12px; line-height: 1.6; }
.empty-dir { padding: 16px 14px; color: var(--muted); font-size: 12px; text-align: center; }
.foot { color: var(--muted); font-size: 12px; text-align: center; padding: 2px 0; }
.sep { margin: 0 7px; opacity: 0.6; }

.modal {
  position: fixed;
  inset: 0;
  z-index: 100;
  display: flex;
  align-items: center;
  justify-content: center;
  padding: 18px;
  background: rgba(15, 23, 42, 0.36);
  backdrop-filter: blur(2px);
}
.modal-card {
  width: min(380px, 100%);
  background: #fff;
  border: 1px solid var(--line);
  border-radius: 14px;
  box-shadow: 0 20px 48px rgba(15, 23, 42, 0.22);
  padding: 17px;
}
.modal-head { display: flex; justify-content: space-between; align-items: center; gap: 10px; }
.modal-head h3 { margin: 0; font-size: 16px; color: #0f172a; }
.icon-btn {
  border: none;
  background: transparent;
  color: var(--muted);
  font-size: 20px;
  line-height: 1;
  cursor: pointer;
  padding: 2px 6px;
  border-radius: 6px;
}
.icon-btn:hover { background: #f1f5f9; }
.modal input[type="password"] {
  width: 100%;
  margin-top: 10px;
  border: 1px solid var(--line);
  border-radius: 9px;
  background: #fff;
  color: var(--text);
  padding: 10px 11px;
  font-size: 14px;
  outline: none;
}
.modal input[type="password"]:focus { border-color: #93c5fd; box-shadow: 0 0 0 3px rgba(59, 130, 246, 0.12); }
.modal-msg {
  margin-top: 10px;
  min-height: 20px;
  font-size: 12.5px;
  color: var(--muted);
}
.modal-msg.ok { color: #0f7c5c; }
.modal-msg.err { color: var(--danger); }
.modal-actions { display: flex; justify-content: flex-end; gap: 8px; margin-top: 12px; }
@media (max-width: 520px) {
  body { padding: 12px 10px 22px; }
  h1 { font-size: 18px; }
  .route-item { padding: 12px 13px; }
  .dir-block { padding: 12px 12px 14px; }
}
</style>
</head>
<body>
<main class="page">
  <header class="topbar">
    <div>
      <h1>公交站点控制台</h1>
      <p class="sub">ESP32-C3 · 本地状态页</p>
    </div>
    <div class="top-actions">
      <span class="role" id="roleText" data-role="0">未配置</span>
      <span class="pill warn" id="linkPill"><span class="dot"></span><span id="linkText">检查链路...</span></span>
      <button class="btn" id="refreshBtn" type="button">刷新</button>
      <button class="btn" id="openDebugBtn" type="button">调试</button>
    </div>
  </header>

  <section class="panel" id="stationPanel" hidden>
    <div class="panel-head">
      <div>
        <h2>经过本站的路线</h2>
        <p class="hint">只显示路线名称</p>
      </div>
      <span class="chip" id="routeCount">0 条</span>
    </div>
    <div class="route-list" id="stationRoutes"></div>
    <div class="empty" id="stationEmpty" hidden>
      <div class="empty-title">暂无经过本站的路线</div>
      <div class="empty-desc">当前站点配置的路线摘要为空。</div>
    </div>
  </section>

  <section class="panel" id="vehiclePanel" hidden>
    <div class="panel-head">
      <div>
        <h2>本车线路</h2>
        <p class="hint">按正向 / 反向站点顺序展示路线图</p>
      </div>
      <span class="chip" id="vehicleDirCount">--</span>
    </div>
    <div id="vehicleContent"></div>
  </section>

  <section class="panel" id="emptyPanel" hidden>
    <div class="empty">
      <div class="empty-title">当前尚未配置角色</div>
      <div class="empty-desc">配置完成后这里会按站点或车辆角色显示对应内容。</div>
    </div>
  </section>

  <footer class="foot">
    <span id="lastUpdate">等待首次同步</span>
    <span class="sep">·</span>
    <span>每 2 秒自动刷新</span>
  </footer>
</main>

<div class="modal" id="debugModal" hidden>
  <div class="modal-card">
    <div class="modal-head">
      <h3>进入调试</h3>
      <button class="icon-btn" id="closeDebugBtn" type="button" aria-label="关闭">×</button>
    </div>
    <p class="hint">输入调试密钥后进入设备配置页面。</p>
    <input id="debugTokenInput" type="password" autocomplete="off" placeholder="请输入调试密钥">
    <div class="modal-msg" id="debugMsg">请输入调试密钥。</div>
    <div class="modal-actions">
      <button class="btn" id="cancelDebugBtn" type="button">取消</button>
      <button class="btn blue" id="enterDebugBtn" type="button">进入调试</button>
    </div>
  </div>
</div>

<script>
(function () {
  var $ = function (id) { return document.getElementById(id); };
  var loadingFlag = false;
  var ROLE_NAMES = { 0: "未配置", 1: "站点", 2: "车辆" };

  function clearNode(node) {
    while (node.firstChild) node.removeChild(node.firstChild);
  }

  function make(tag, cls, text) {
    var node = document.createElement(tag);
    if (cls) node.className = cls;
    if (text !== undefined && text !== null) node.textContent = String(text);
    return node;
  }

  function setLink(ok) {
    var pill = $("linkPill");
    pill.classList.toggle("ok", ok);
    pill.classList.toggle("warn", !ok);
    $("linkText").textContent = ok ? "STM32 链路已连接" : "等待 STM32 握手";
  }

  function routeName(route) {
    if (typeof route === "string") return route;
    if (route && typeof route === "object" && route.name) return String(route.name);
    return "--";
  }

  function renderStation(data) {
    var routes = Array.isArray(data.routes) ? data.routes : [];
    $("routeCount").textContent = routes.length + " 条";
    var box = $("stationRoutes");
    clearNode(box);
    if (!routes.length) {
      $("stationEmpty").hidden = false;
      return;
    }
    $("stationEmpty").hidden = true;
    routes.forEach(function (route) {
      var row = make("div", "route-item");
      row.appendChild(make("span", "route-bullet"));
      row.appendChild(make("span", "route-name", routeName(route)));
      box.appendChild(row);
    });
  }

  function makeLine(names, reverse) {
    var scroll = make("div", "line-scroll");
    var track = make("div", "line-track");
    names.forEach(function (name) {
      var stop = make("div", "line-stop");
      stop.appendChild(make("span", "dot"));
      stop.appendChild(make("span", "stop-name", name || "--"));
      track.appendChild(stop);
    });
    scroll.appendChild(track);
    return scroll;
  }

  function addDirectionBlock(parent, title, names, reverse) {
    var block = make("div", "dir-block" + (reverse ? " dir-reverse" : ""));
    var head = make("div", "dir-head");
    head.appendChild(make("span", null, title));
    head.appendChild(make("span", "count", names.length + " 站"));
    block.appendChild(head);
    if (!names.length) {
      block.appendChild(make("div", "empty-dir", "未配置该方向站点"));
    } else {
      block.appendChild(makeLine(names, reverse));
    }
    parent.appendChild(block);
  }

  function renderVehicle(data) {
    var content = $("vehicleContent");
    clearNode(content);

    var route = data.route;
    if (!route || typeof route !== "object") {
      content.appendChild(make("div", "empty-dir", "当前车辆配置没有可显示的路线"));
      $("vehicleDirCount").textContent = "--";
      return;
    }

    var banner = make("div", "route-banner");
    banner.appendChild(make("span", "bullet"));
    banner.appendChild(make("span", "name", route.name || "--"));
    content.appendChild(banner);

    var fwd = Array.isArray(route.forward) ? route.forward : [];
    var rev = Array.isArray(route.reverse) ? route.reverse : [];
    $("vehicleDirCount").textContent = "正向 " + fwd.length + " 站 · 反向 " + rev.length + " 站";
    addDirectionBlock(content, "正向站点顺序", fwd, false);
    addDirectionBlock(content, "反向站点顺序", rev, true);
  }

  function renderStatus(data) {
    var role = Number(data.role || 0);
    var roleText = $("roleText");
    roleText.textContent = data.role_name || ROLE_NAMES[role] || "未知";
    roleText.dataset.role = String(role);

    $("stationPanel").hidden = (role !== 1);
    $("vehiclePanel").hidden = (role !== 2);
    $("emptyPanel").hidden = (role !== 0);

    if (role === 1) renderStation(data);
    if (role === 2) renderVehicle(data);
    setLink(!!data.link_ready);
    $("lastUpdate").textContent = "最后更新 " + new Date().toLocaleTimeString();
  }

  async function loadStatus() {
    if (loadingFlag) return;
    loadingFlag = true;
    try {
      var res = await fetch("/status", { cache: "no-store" });
      if (!res.ok) throw new Error("HTTP " + res.status);
      var data = await res.json();
      renderStatus(data);
    } catch (err) {
      setLink(false);
      $("lastUpdate").textContent = "读取失败：" + err.message;
    } finally {
      loadingFlag = false;
    }
  }

  function setDebugMsg(text, cls) {
    var el = $("debugMsg");
    el.textContent = text;
    el.classList.remove("ok", "err");
    if (cls) el.classList.add(cls);
  }

  function openDebugModal() {
    setDebugMsg("请输入调试密钥。", "");
    $("debugModal").hidden = false;
    setTimeout(function () { $("debugTokenInput").focus(); }, 0);
  }

  function closeDebugModal() {
    $("debugModal").hidden = true;
    $("debugTokenInput").value = "";
  }

  async function enterDebug() {
    var token = $("debugTokenInput").value.trim();
    if (!token) {
      setDebugMsg("请输入调试密钥。", "err");
      return;
    }
    setDebugMsg("正在校验密钥...", "");
    try {
      var res = await fetch("/debug/info", {
        headers: { Authorization: "Bearer " + token },
        cache: "no-store"
      });
      if (res.status === 401) throw new Error("密钥错误");
      if (!res.ok) throw new Error("HTTP " + res.status);
      sessionStorage.setItem("debugToken", token);
      setDebugMsg("校验通过，正在进入...", "ok");
      window.location.href = "/debug";
    } catch (err) {
      setDebugMsg("无法进入：" + err.message, "err");
    }
  }

  $("refreshBtn").addEventListener("click", loadStatus);
  $("openDebugBtn").addEventListener("click", openDebugModal);
  $("closeDebugBtn").addEventListener("click", closeDebugModal);
  $("cancelDebugBtn").addEventListener("click", closeDebugModal);
  $("enterDebugBtn").addEventListener("click", enterDebug);
  $("debugTokenInput").addEventListener("keydown", function (e) {
    if (e.key === "Enter") enterDebug();
  });
  $("debugModal").addEventListener("click", function (e) {
    if (e.target === $("debugModal")) closeDebugModal();
  });
  document.addEventListener("keydown", function (e) {
    if (e.key === "Escape" && !$("debugModal").hidden) closeDebugModal();
  });

  loadStatus();
  setInterval(loadStatus, 2000);
})();
</script>
</body>
</html>
)HTML";

/* ======================== Debug 图形化配置页 /debug ======================== */

const char APP_HTML_DEBUG[] = R"HTML(<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>站点调试配置</title>
<style>
:root {
  --bg: #f4f7fb;
  --line: #dce4ef;
  --text: #1e293b;
  --muted: #64748b;
  --accent: #0f9d74;
  --blue: #2563eb;
  --danger: #dc2626;
  --shadow: 0 10px 26px rgba(15, 23, 42, 0.08);
}
* { box-sizing: border-box; }
[hidden] { display: none !important; }
html, body { margin: 0; min-height: 100%; }
body {
  color: var(--text);
  background:
    radial-gradient(900px 420px at 90% -10%, rgba(191, 219, 254, 0.55), transparent 70%),
    linear-gradient(135deg, #f8fafc, #eef4fb);
  font-family: "Segoe UI", "PingFang SC", "Microsoft YaHei", sans-serif;
  padding: 18px 14px 30px;
}
.page { width: min(1120px, 100%); margin: 0 auto; display: grid; gap: 14px; }
.topbar { display: flex; justify-content: space-between; align-items: flex-start; gap: 12px; flex-wrap: wrap; }
h1 { margin: 0; font-size: 21px; letter-spacing: 0.5px; color: #0f172a; }
.sub { margin: 5px 0 0; color: var(--muted); font-size: 12px; }
a.home {
  color: #1d4ed8;
  font-size: 13px;
  text-decoration: none;
  border: 1px solid #bfdbfe;
  border-radius: 8px;
  padding: 7px 11px;
  background: #eff6ff;
}
a.home:hover { background: #dbeafe; }
.panel {
  border: 1px solid var(--line);
  border-radius: 13px;
  background: #fff;
  box-shadow: var(--shadow);
  padding: 14px 15px;
}
.panel-head { display: flex; justify-content: space-between; align-items: center; gap: 10px; flex-wrap: wrap; margin-bottom: 11px; }
h2 { margin: 0; font-size: 15px; color: #0f172a; }
.hint { color: var(--muted); font-size: 12px; line-height: 1.5; margin: 0; }
input, select {
  border: 1px solid var(--line);
  border-radius: 8px;
  background: #fff;
  color: var(--text);
  padding: 8px 9px;
  font-size: 13px;
  outline: none;
  min-width: 0;
}
input:focus, select:focus { border-color: #93c5fd; box-shadow: 0 0 0 3px rgba(59, 130, 246, 0.10); }
select { min-width: 120px; }
.btn {
  border: 1px solid var(--line);
  border-radius: 9px;
  padding: 8px 13px;
  font-size: 13px;
  font-weight: 600;
  color: #334155;
  background: #fff;
  cursor: pointer;
  white-space: nowrap;
  box-shadow: 0 1px 2px rgba(15, 23, 42, 0.04);
}
.btn:hover { background: #f8fafc; }
.btn.primary { border-color: #6ee7b7; background: linear-gradient(180deg, #10b981, #0f9d74); color: #fff; }
.btn.blue { border-color: #93c5fd; background: linear-gradient(180deg, #3b82f6, #2563eb); color: #fff; }
.btn.small { padding: 6px 10px; font-size: 12px; }
.btn.danger { border-color: #fecaca; background: #fef2f2; color: #b91c1c; }
.btn:disabled { opacity: 0.5; cursor: default; }
.cards { display: grid; grid-template-columns: repeat(auto-fit, minmax(170px, 1fr)); gap: 10px; }
.card { border: 1px solid var(--line); border-radius: 11px; background: #f8fafc; padding: 11px 12px; }
.card .label { color: var(--muted); font-size: 12px; margin-bottom: 6px; }
.card .value { font-size: 16px; font-weight: 650; font-family: Consolas, "Cascadia Mono", monospace; word-break: break-all; color: #0f172a; }
.card .small { color: var(--muted); font-size: 11px; margin-top: 5px; }
.bar-wrap { margin-top: 12px; }
.bar-top { display: flex; justify-content: space-between; color: var(--muted); font-size: 12px; margin-bottom: 6px; }
.bar { height: 9px; border-radius: 999px; overflow: hidden; background: #e2e8f0; border: 1px solid var(--line); }
.bar > div { height: 100%; width: 0%; background: linear-gradient(90deg, #10b981, #3b82f6); transition: width 0.25s ease; }
.limits { margin: 12px 0 0; color: var(--muted); font-size: 12px; line-height: 1.7; }
.editor-toolbar { display: flex; gap: 9px; flex-wrap: wrap; align-items: center; margin-bottom: 12px; }
.field-label { color: var(--muted); font-size: 12px; }
.editor-section { border: 1px solid var(--line); border-radius: 11px; overflow: hidden; margin-top: 11px; background: #fff; }
.editor-head {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 10px;
  padding: 10px 12px;
  border-bottom: 1px solid var(--line);
  background: #f8fafc;
  flex-wrap: wrap;
}
.editor-head h3 { margin: 0; font-size: 13px; font-weight: 650; color: #334155; }
.editor-body { padding: 10px 12px; display: grid; gap: 9px; }
.edit-row {
  display: grid;
  gap: 7px;
  align-items: center;
  padding: 8px;
  border: 1px solid var(--line);
  border-radius: 9px;
  background: #f8fafc;
}
.route-edit-row { grid-template-columns: 34px 92px minmax(130px, 1fr) auto; }
.station-edit-row { grid-template-columns: 74px minmax(100px, 1fr) minmax(110px, 1.2fr) minmax(110px, 1.2fr) 125px auto; }
.idx { color: var(--muted); font-size: 12px; text-align: center; font-family: Consolas, monospace; }
.row-actions { display: flex; gap: 5px; justify-content: flex-end; }
.mini {
  border: 1px solid var(--line);
  border-radius: 7px;
  background: #fff;
  color: #334155;
  font-size: 12px;
  padding: 5px 7px;
  cursor: pointer;
}
.mini:hover { background: #eef2f7; }
.mini.danger { background: #fef2f2; border-color: #fecaca; color: #b91c1c; }
.route-basic { display: flex; gap: 9px; flex-wrap: wrap; align-items: center; margin-bottom: 10px; }
.route-basic input.name { flex: 1; min-width: 180px; }
.ap-settings { display: flex; gap: 9px; flex-wrap: wrap; align-items: center; }
.ap-settings input { min-width: 120px; }
.ap-settings #stationApSsid, .ap-settings #vehicleApSsid { flex: 1; min-width: 150px; }
.ap-settings #stationApPassword, .ap-settings #vehicleApPassword { flex: 1; min-width: 150px; }
.dir-grid { display: grid; gap: 11px; }
.msg {
  margin-top: 11px;
  border: 1px solid var(--line);
  border-radius: 9px;
  padding: 9px 11px;
  background: #f8fafc;
  color: var(--muted);
  font-size: 12.5px;
  white-space: pre-wrap;
  word-break: break-word;
  min-height: 38px;
}
.msg.ok { color: #0f7c5c; border-color: #b7e5d5; background: #f0fbf7; }
.msg.err { color: #b91c1c; border-color: #fecaca; background: #fef2f2; }
.top-msg { margin-top: 0; }
.empty-hint { color: var(--muted); font-size: 12px; padding: 6px 2px; }
@media (max-width: 760px) {
  .station-edit-row { grid-template-columns: 74px minmax(100px, 1fr) minmax(110px, 1fr); }
  .station-edit-row .row-actions { grid-column: 1 / -1; justify-content: flex-start; }
}
@media (max-width: 560px) {
  body { padding: 12px 10px 24px; }
  .cards { grid-template-columns: repeat(2, minmax(0, 1fr)); }
  .route-edit-row { grid-template-columns: 28px 80px minmax(100px, 1fr); }
  .route-edit-row .row-actions { grid-column: 1 / -1; justify-content: flex-start; }
  .station-edit-row { grid-template-columns: 70px minmax(100px, 1fr); }
  .station-edit-row .in-ap, .station-edit-row .in-pwd, .station-edit-row .in-ip { grid-column: 1 / -1; }
}
.restart-overlay {
  position: fixed;
  inset: 0;
  z-index: 1000;
  display: flex;
  align-items: center;
  justify-content: center;
  padding: 18px;
  background: rgba(241, 245, 249, 0.86);
  backdrop-filter: blur(4px);
}
.restart-card {
  width: min(380px, 100%);
  padding: 24px 22px;
  border: 1px solid var(--line);
  border-radius: 16px;
  background: #fff;
  box-shadow: var(--shadow);
  text-align: center;
}
.restart-title { font-size: 17px; font-weight: 700; color: #0f172a; }
.restart-count {
  margin: 12px 0 2px;
  font-size: 50px;
  line-height: 1;
  font-weight: 800;
  color: var(--accent);
  font-variant-numeric: tabular-nums;
}
.restart-sub {
  color: var(--muted);
  font-size: 13px;
  line-height: 1.65;
  white-space: pre-wrap;
  word-break: break-word;
}
.restart-card .btn { margin-top: 16px; }
</style>
</head>
<body>
<main class="page">
  <header class="topbar">
    <div>
      <h1>站点调试配置</h1>
      <p class="sub">NVS 容量查看 · 图形化编辑站点 / 车辆配置</p>
    </div>
    <a class="home" href="/">返回状态页</a>
  </header>

  <div class="msg top-msg" id="connMsg">正在检查调试密钥...</div>

  <section class="panel">
    <div class="panel-head">
      <h2>当前节点信息</h2>
      <p class="hint">AP 信息 / 角色 / 节点 ID / 配置版本</p>
    </div>
    <div class="cards">
      <div class="card"><div class="label">当前角色</div><div class="value" id="dbgRole">--</div></div>
      <div class="card"><div class="label">节点 ID</div><div class="value" id="dbgNodeId">--</div></div>
      <div class="card"><div class="label">配置版本</div><div class="value" id="dbgConfigVersion">--</div></div>
      <div class="card"><div class="label">AP 名称</div><div class="value" id="dbgApSsid">--</div></div>
      <div class="card"><div class="label">AP 地址</div><div class="value" id="dbgApIp">--</div></div>
      <div class="card"><div class="label">WiFi 信道</div><div class="value" id="dbgApChannel">--</div></div>
      <div class="card"><div class="label">mDNS 地址</div><div class="value" id="dbgMdnsUrl">--</div></div>
    </div>
  </section>

  <section class="panel">
    <div class="panel-head">
      <h2>当前存储容量</h2>
      <p class="hint">Flash 分区 / NVS 条目 / 运行态堆内存</p>
    </div>
    <div class="cards">
      <div class="card"><div class="label">Flash 总容量</div><div class="value" id="flashTotal">--</div><div class="small" id="flashTotalBytes"></div></div>
      <div class="card"><div class="label">App 分区大小</div><div class="value" id="appSize">--</div><div class="small">factory app</div></div>
      <div class="card"><div class="label">NVS 分区大小</div><div class="value" id="nvsSize">--</div><div class="small">storage 命名空间</div></div>
      <div class="card"><div class="label">NVS 已用条目</div><div class="value" id="nvsUsed">--</div><div class="small" id="nvsUsedBytes"></div></div>
      <div class="card"><div class="label">NVS 可用条目</div><div class="value" id="nvsAvail">--</div><div class="small" id="nvsTotalEntries"></div></div>
      <div class="card"><div class="label">当前配置 Blob</div><div class="value" id="cfgBlob">--</div><div class="small" id="cfgBlobType">--</div></div>
      <div class="card"><div class="label">空闲堆</div><div class="value" id="heapFree">--</div><div class="small">当前可用内部堆</div></div>
      <div class="card"><div class="label">最小空闲堆</div><div class="value" id="heapMin">--</div><div class="small">启动以来历史最低</div></div>
    </div>
    <div class="bar-wrap">
      <div class="bar-top"><span>NVS 条目使用比例</span><span id="nvsPercent">--</span></div>
      <div class="bar"><div id="nvsBar"></div></div>
    </div>
    <p class="limits" id="limitsText">容量上限信息加载后显示。</p>
  </section>

  <section class="panel">
    <div class="panel-head">
      <h2>图形化配置</h2>
      <p class="hint">保存会覆盖角色配置、自动递增 config_version，并在 3 秒后自动重启</p>
    </div>

    <div class="editor-toolbar">
      <span class="field-label">角色</span>
      <select id="roleSelect">
        <option value="station">站点</option>
        <option value="vehicle">车辆</option>
      </select>
      <span class="field-label">节点 ID</span>
      <input id="nodeIdInput" inputmode="numeric" style="width:90px" placeholder="node_id">
      <button class="btn" id="loadCfgBtn" type="button">读取配置</button>
      <button class="btn primary" id="saveCfgBtn" type="button">保存到 NVS</button>
      <span class="hint">保存后设备会自动重启，STM32 重新握手后会收到新版本</span>
    </div>

    <div class="editor-section" id="stationEditor">
      <div class="editor-head">
        <h3>站点 AP 配置</h3>
        <span class="hint">保存重启后生效，车辆按此 AP 信息连接本站点</span>
      </div>
      <div class="editor-body">
        <div class="ap-settings">
          <span class="field-label">AP 名称</span>
          <input id="stationApSsid" placeholder="AP 名称">
          <span class="field-label">AP 密码</span>
          <input id="stationApPassword" placeholder="8 位以上，留空为开放网络">
          <span class="field-label">信道</span>
          <input id="stationApChannel" inputmode="numeric" style="width:72px" placeholder="1~13">
        </div>
      </div>

      <div class="editor-head">
        <h3>站点路线摘要（经过本站的路线）</h3>
        <button class="btn small blue" id="addRouteBtn" type="button">+ 添加路线</button>
      </div>
      <div class="editor-body" id="stationRoutes"></div>
    </div>

    <div class="editor-section" id="vehicleEditor" hidden>
      <div class="editor-head">
        <h3>车辆线路配置</h3>
        <span class="hint">正向 / 反向站点序列各自独立配置 AP</span>
      </div>
      <div class="editor-body">
        <div class="route-basic">
          <span class="field-label">route_id</span>
          <input id="vehicleRouteId" inputmode="numeric" style="width:90px" placeholder="route_id">
          <span class="field-label">路线名称</span>
          <input id="vehicleRouteName" class="name" placeholder="线路名称">
        </div>
        <div class="editor-section" style="margin-top:0">
          <div class="editor-head">
            <h3>车辆本地 AP 配置（APSTA）</h3>
            <span class="hint">独立网段 192.168.5.1，用于本地调试页面</span>
          </div>
          <div class="editor-body">
            <div class="ap-settings">
              <span class="field-label">AP 名称</span>
              <input id="vehicleApSsid" placeholder="AP 名称">
              <span class="field-label">AP 密码</span>
              <input id="vehicleApPassword" placeholder="8 位以上，留空为开放网络">
              <span class="field-label">信道</span>
              <input id="vehicleApChannel" inputmode="numeric" style="width:72px" placeholder="1~13">
            </div>
          </div>
        </div>
        <div class="dir-grid">
          <div class="editor-section" style="margin-top:0">
            <div class="editor-head">
              <h3>正向站点（forward）</h3>
              <button class="btn small blue" id="addForwardBtn" type="button">+ 添加正向站点</button>
            </div>
            <div class="editor-body" id="forwardList"></div>
          </div>
          <div class="editor-section" style="margin-top:0">
            <div class="editor-head">
              <h3>反向站点（reverse）</h3>
              <button class="btn small blue" id="addReverseBtn" type="button">+ 添加反向站点</button>
            </div>
            <div class="editor-body" id="reverseList"></div>
          </div>
        </div>
      </div>
    </div>

    <div class="msg" id="resultMsg">等待操作。</div>
  </section>
</main>

<div class="restart-overlay" id="restartOverlay" hidden>
  <div class="restart-card">
    <div class="restart-title" id="restartTitle">配置已保存</div>
    <div class="restart-count" id="restartCount">3</div>
    <div class="restart-sub" id="restartSub">秒后自动重启</div>
    <button class="btn primary" id="restartReloadBtn" type="button" hidden>重新加载页面</button>
  </div>
</div>

<script>
(function () {
  var $ = function (id) { return document.getElementById(id); };
  var limits = { max_routes: 8, max_stations_per_dir: 20 };
  var state = {
    role: "station",
    nodeId: "1",
    ap: { ssid: "AP-test", password: "PWD-test", channel: "1" },
    vehicleAp: { ssid: "Vehicle-AP", password: "PWD-test", channel: "1" },
    routes: [],
    route: { route_id: "1", name: "", forward: [], reverse: [] }
  };

  function setMsg(el, text, cls) {
    el.textContent = text;
    el.classList.remove("ok", "err");
    if (cls) el.classList.add(cls);
  }

  function clearNode(node) {
    while (node.firstChild) node.removeChild(node.firstChild);
  }

  function make(tag, cls, text) {
    var node = document.createElement(tag);
    if (cls) node.className = cls;
    if (text !== undefined && text !== null) node.textContent = String(text);
    return node;
  }

  function makeInput(value, placeholder, cls) {
    var input = document.createElement("input");
    if (cls) input.className = cls;
    input.value = value === undefined || value === null ? "" : String(value);
    input.placeholder = placeholder || "";
    input.autocomplete = "off";
    return input;
  }

  function getToken() {
    return sessionStorage.getItem("debugToken") || "";
  }

  function fmtBytes(value) {
    var n = Number(value || 0);
    if (n >= 1048576) return (n / 1048576).toFixed(2) + " MB";
    if (n >= 1024) return (n / 1024).toFixed(1) + " KB";
    return n + " B";
  }

  function parseU16(text, label, allowMax) {
    var raw = String(text === undefined || text === null ? "" : text).trim();
    if (!/^\d+$/.test(raw)) throw new Error(label + " 必须是非负整数");
    var n = Number(raw);
    var max = allowMax ? 65535 : 65534;
    if (n < 0 || n > max) throw new Error(label + " 超出范围 0~" + max);
    return n;
  }

  async function apiFetch(path, options) {
    var token = getToken();
    if (!token) throw new Error("未检测到调试密钥，请从首页进入");
    var opts = Object.assign({}, options || {});
    var headers = Object.assign({}, opts.headers || {});
    headers.Authorization = "Bearer " + token;
    opts.headers = headers;
    opts.cache = "no-store";

    var res = await fetch(path, opts);
    var text = await res.text();
    if (!res.ok) throw new Error("HTTP " + res.status + (text ? "：" + text : ""));
    if (!text) return {};
    try { return JSON.parse(text); } catch (e) { return { raw: text }; }
  }

  function renderInfo(d) {
    if (d.limits) limits = d.limits;
    $("dbgRole").textContent = d.role_name || "--";
    $("dbgNodeId").textContent = (d.node_id === undefined || d.node_id === null) ? "--" : String(d.node_id);
    $("dbgConfigVersion").textContent = (d.config_version === undefined || d.config_version === null) ? "--" : String(d.config_version);
    $("dbgApSsid").textContent = d.ap_ssid || "--";
    $("dbgApIp").textContent = d.ap_ip || "--";
    $("dbgApChannel").textContent = (d.ap_channel === undefined || d.ap_channel === null) ? "--" : String(d.ap_channel);
    $("dbgMdnsUrl").textContent = d.mdns_url || "--";

    $("flashTotal").textContent = fmtBytes(d.flash_total);
    $("flashTotalBytes").textContent = String(d.flash_total || 0) + " 字节";
    $("appSize").textContent = fmtBytes(d.app_partition_size);
    $("nvsSize").textContent = fmtBytes(d.nvs_partition_size);
    $("nvsUsed").textContent = String(d.nvs_used_entries || 0) + " 条";
    $("nvsUsedBytes").textContent = "约 " + fmtBytes(d.nvs_used_bytes);
    $("nvsAvail").textContent = String(d.nvs_available_entries || 0) + " 条";
    $("nvsTotalEntries").textContent = "总条目 " + String(d.nvs_total_entries || 0);
    $("cfgBlob").textContent = fmtBytes(d.active_blob_size);
    $("cfgBlobType").textContent = d.active_blob_type || "--";
    $("heapFree").textContent = fmtBytes(d.free_heap);
    $("heapMin").textContent = fmtBytes(d.min_free_heap);

    var total = Number(d.nvs_total_entries || 0);
    var used = Number(d.nvs_used_entries || 0);
    var pct = total > 0 ? (used * 100 / total) : 0;
    $("nvsBar").style.width = Math.min(100, pct).toFixed(1) + "%";
    $("nvsPercent").textContent = pct.toFixed(1) + "%";

    var sizes = d.struct_sizes || {};
    $("limitsText").textContent =
      "配置上限：最多 " + limits.max_routes + " 条路线，每方向最多 " + limits.max_stations_per_dir +
      " 个站点；route 名称 " + limits.route_name_len + " 字节，station 名称 " + limits.station_name_len +
      " 字节，AP 名称/密码 " + limits.ap_name_len + "/" + limits.ap_password_len +
      " 字节，IP " + limits.ip_len + " 字节。结构体大小：baseinfo " + sizes.baseinfo +
      " B，station " + sizes.station + " B，vehicle " + sizes.vehicle + " B。";
  }

  async function loadInfo() {
    var d = await apiFetch("/debug/info");
    renderInfo(d);
  }

  function mapStationList(list) {
    if (!Array.isArray(list)) return [];
    return list.map(function (s) {
      return {
        station_id: s.station_id === undefined || s.station_id === null ? "" : String(s.station_id),
        name: s.name || "",
        ap_name: s.ap_name || "",
        ap_password: s.ap_password || "",
        ip_address: s.ip_address || ""
      };
    });
  }

  function actionButton(text, handler, danger) {
    var btn = make("button", "mini" + (danger ? " danger" : ""), text);
    btn.type = "button";
    btn.addEventListener("click", handler);
    return btn;
  }

  function moveItem(list, index, delta) {
    var target = index + delta;
    if (target < 0 || target >= list.length) return;
    var item = list[index];
    list[index] = list[target];
    list[target] = item;
  }

  function renderStationRoutes() {
    var box = $("stationRoutes");
    clearNode(box);
    if (!state.routes.length) {
      box.appendChild(make("div", "empty-hint", "还没有路线，点击“+ 添加路线”"));
      return;
    }
    state.routes.forEach(function (route, index) {
      var row = make("div", "edit-row route-edit-row");
      row.appendChild(make("span", "idx", index + 1));

      var idInput = makeInput(route.route_id, "route_id");
      idInput.inputMode = "numeric";
      idInput.addEventListener("input", function () { state.routes[index].route_id = idInput.value; });
      row.appendChild(idInput);

      var nameInput = makeInput(route.name, "路线名称");
      nameInput.addEventListener("input", function () { state.routes[index].name = nameInput.value; });
      row.appendChild(nameInput);

      var actions = make("div", "row-actions");
      actions.appendChild(actionButton("↑", function () {
        moveItem(state.routes, index, -1);
        renderStationRoutes();
      }));
      actions.appendChild(actionButton("↓", function () {
        moveItem(state.routes, index, 1);
        renderStationRoutes();
      }));
      actions.appendChild(actionButton("删除", function () {
        state.routes.splice(index, 1);
        renderStationRoutes();
      }, true));
      row.appendChild(actions);
      box.appendChild(row);
    });
  }

  function renderVehicleStations(dir) {
    var list = state.route[dir];
    var box = $(dir === "forward" ? "forwardList" : "reverseList");
    clearNode(box);
    if (!list.length) {
      box.appendChild(make("div", "empty-hint", "还没有站点，点击上方按钮添加"));
      return;
    }
    list.forEach(function (station, index) {
      var row = make("div", "edit-row station-edit-row");
      var sidInput = makeInput(station.station_id, "station_id");
      sidInput.inputMode = "numeric";
      sidInput.addEventListener("input", function () { station.station_id = sidInput.value; });
      var nameInput = makeInput(station.name, "站点名称");
      nameInput.addEventListener("input", function () { station.name = nameInput.value; });
      var apInput = makeInput(station.ap_name, "AP 名称", "in-ap");
      apInput.addEventListener("input", function () { station.ap_name = apInput.value; });
      var pwdInput = makeInput(station.ap_password, "AP 密码", "in-pwd");
      pwdInput.addEventListener("input", function () { station.ap_password = pwdInput.value; });
      var ipInput = makeInput(station.ip_address, "IP", "in-ip");
      ipInput.addEventListener("input", function () { station.ip_address = ipInput.value; });

      row.appendChild(sidInput);
      row.appendChild(nameInput);
      row.appendChild(apInput);
      row.appendChild(pwdInput);
      row.appendChild(ipInput);

      var actions = make("div", "row-actions");
      actions.appendChild(actionButton("↑", function () {
        moveItem(list, index, -1);
        renderVehicleStations(dir);
      }));
      actions.appendChild(actionButton("↓", function () {
        moveItem(list, index, 1);
        renderVehicleStations(dir);
      }));
      actions.appendChild(actionButton("删除", function () {
        list.splice(index, 1);
        renderVehicleStations(dir);
      }, true));
      row.appendChild(actions);
      box.appendChild(row);
    });
  }

  function renderForms() {
    $("roleSelect").value = state.role;
    $("nodeIdInput").value = state.nodeId;
    $("stationEditor").hidden = (state.role !== "station");
    $("vehicleEditor").hidden = (state.role !== "vehicle");

    if (state.role === "station") {
      $("stationApSsid").value = state.ap.ssid;
      $("stationApPassword").value = state.ap.password;
      $("stationApChannel").value = state.ap.channel;
      renderStationRoutes();
    } else {
      $("vehicleApSsid").value = state.vehicleAp.ssid;
      $("vehicleApPassword").value = state.vehicleAp.password;
      $("vehicleApChannel").value = state.vehicleAp.channel;
      $("vehicleRouteId").value = state.route.route_id;
      $("vehicleRouteName").value = state.route.name;
      renderVehicleStations("forward");
      renderVehicleStations("reverse");
    }
  }

  function nextRouteId() {
    var max = 0;
    state.routes.forEach(function (r) {
      var n = Number(r.route_id);
      if (Number.isFinite(n) && n > max) max = n;
    });
    return Math.min(65534, max + 1);
  }

  function nextStationId() {
    var max = 0;
    ["forward", "reverse"].forEach(function (dir) {
      state.route[dir].forEach(function (s) {
        var n = Number(s.station_id);
        if (Number.isFinite(n) && n > max) max = n;
      });
    });
    return Math.min(65534, max + 1);
  }

  async function loadConfig() {
    var d = await apiFetch("/debug/config");
    state.nodeId = (d.node_id === undefined || d.node_id === null) ? "1" : String(d.node_id);

    if (d.role === "vehicle") {
      state.role = "vehicle";
      var r = d.route || {};
      var vehicleAp = d.ap || {};
      state.vehicleAp = {
        ssid: vehicleAp.ssid || "Vehicle-AP",
        password: vehicleAp.password || "PWD-test",
        channel: (vehicleAp.channel === undefined || vehicleAp.channel === null) ? "1" : String(vehicleAp.channel)
      };
      state.route = {
        route_id: (r.route_id === undefined || r.route_id === null) ? "1" : String(r.route_id),
        name: r.name || "",
        forward: mapStationList(r.forward),
        reverse: mapStationList(r.reverse)
      };
    } else if (d.role === "station") {
      state.role = "station";
      var ap = d.ap || {};
      state.ap = {
        ssid: ap.ssid || "",
        password: ap.password || "",
        channel: (ap.channel === undefined || ap.channel === null) ? "1" : String(ap.channel)
      };
      state.routes = Array.isArray(d.routes) ? d.routes.map(function (r) {
        return {
          route_id: r.route_id === undefined || r.route_id === null ? "" : String(r.route_id),
          name: r.name || ""
        };
      }) : [];
    } else {
      state.role = "station";
      var apDefault = d.ap || {};
      state.ap = {
        ssid: apDefault.ssid || "AP-test",
        password: apDefault.password || "PWD-test",
        channel: (apDefault.channel === undefined || apDefault.channel === null) ? "1" : String(apDefault.channel)
      };
      state.routes = [];
      state.route = { route_id: "1", name: "", forward: [], reverse: [] };
    }

    renderForms();
    setMsg($("resultMsg"), "配置已读取。", "ok");
  }

  function buildApObject(ap, label) {
    var ssid = String(ap.ssid || "");
    if (!ssid) {
      throw new Error(label + " AP 名称不能为空");
    }
    var password = String(ap.password || "");
    if (password.length > 0 && password.length < 8) {
      throw new Error(label + " AP 密码至少 8 位，或留空使用开放网络");
    }
    var channel = parseU16(ap.channel, label + " AP 信道", true);
    if (channel < 1 || channel > 13) {
      throw new Error(label + " AP 信道范围必须是 1~13");
    }
    return { ssid: ssid, password: password, channel: channel };
  }

  function buildStationPayload() {
    var nodeId = parseU16(state.nodeId, "node_id", true);
    if (state.routes.length > limits.max_routes) {
      throw new Error("路线数量不能超过 " + limits.max_routes);
    }
    var routes = state.routes.map(function (r) {
      return {
        route_id: parseU16(r.route_id, "route_id", false),
        name: String(r.name || "")
      };
    });
    return {
      role: "station",
      node_id: nodeId,
      ap: buildApObject(state.ap, "站点"),
      routes: routes
    };
  }

  function buildVehiclePayload() {
    var nodeId = parseU16(state.nodeId, "node_id", true);
    if (state.route.forward.length > limits.max_stations_per_dir ||
        state.route.reverse.length > limits.max_stations_per_dir) {
      throw new Error("每个方向的站点不能超过 " + limits.max_stations_per_dir);
    }
    function mapList(list) {
      return list.map(function (s) {
        return {
          station_id: parseU16(s.station_id, "station_id", false),
          name: String(s.name || ""),
          ap_name: String(s.ap_name || ""),
          ap_password: String(s.ap_password || ""),
          ip_address: String(s.ip_address || "")
        };
      });
    }
    return {
      role: "vehicle",
      node_id: nodeId,
      ap: buildApObject(state.vehicleAp, "车辆"),
      route: {
        route_id: parseU16(state.route.route_id, "route_id", false),
        name: String(state.route.name || ""),
        forward: mapList(state.route.forward),
        reverse: mapList(state.route.reverse)
      }
    };
  }

  async function connectAndLoad() {
    if (!getToken()) {
      setMsg($("connMsg"), "未检测到调试密钥，请返回首页输入密钥进入。", "err");
      return;
    }
    try {
      await loadInfo();
      await loadConfig();
      setMsg($("connMsg"), "调试会话已连接。", "ok");
    } catch (err) {
      setMsg($("connMsg"), "读取失败：" + err.message, "err");
      if (String(err.message).indexOf("401") >= 0) {
        sessionStorage.removeItem("debugToken");
      }
    }
  }

  async function saveConfig() {
    try {
      var payload = state.role === "station" ? buildStationPayload() : buildVehiclePayload();
      var result = await apiFetch("/debug", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(payload)
      });
      if (result.restart_in_ms !== undefined && result.restart_in_ms !== null) {
        startRestartCountdown(result.restart_in_ms, result);
        return;
      }
      await loadInfo();
      await loadConfig();
      setMsg($("resultMsg"),
        "保存成功：role=" + result.role + "，node_id=" + result.node_id +
        "，config_version=" + result.config_version, "ok");
    } catch (err) {
      setMsg($("resultMsg"), "保存失败：" + err.message, "err");
    }
  }

  var restartTimer = null;
  var reconnectTimer = null;

  function waitForDeviceReload() {
    if (reconnectTimer) clearTimeout(reconnectTimer);
    reconnectTimer = setTimeout(async function () {
      try {
        var res = await fetch("/status", { cache: "no-store" });
        if (res.ok) {
          window.location.reload();
          return;
        }
      } catch (e) {
        /* 设备重启期间连接失败，继续等待 */
      }
      waitForDeviceReload();
    }, 1200);
  }

  function startRestartCountdown(delayMs, result) {
    var totalSec = Math.max(1, Math.ceil(Number(delayMs || 3000) / 1000));
    var left = totalSec;
    if (restartTimer) clearInterval(restartTimer);
    if (reconnectTimer) clearTimeout(reconnectTimer);
    $("restartOverlay").hidden = false;
    $("restartReloadBtn").hidden = true;
    $("saveCfgBtn").disabled = true;
    $("loadCfgBtn").disabled = true;
    $("restartTitle").textContent = "配置已保存";
    $("restartCount").hidden = false;
    $("restartCount").textContent = String(left);
    $("restartSub").textContent =
      "秒后自动重启\n" +
      "role=" + result.role + "，node_id=" + result.node_id +
      "，config_version=" + result.config_version;
    setMsg($("resultMsg"),
      "保存成功，设备将在 " + left + " 秒后自动重启。", "ok");

    restartTimer = setInterval(function () {
      left--;
      if (left > 0) {
        $("restartCount").textContent = String(left);
        setMsg($("resultMsg"),
          "保存成功，设备将在 " + left + " 秒后自动重启。", "ok");
        return;
      }
      clearInterval(restartTimer);
      restartTimer = null;
      $("restartCount").hidden = true;
      $("restartTitle").textContent = "设备正在重启";
      $("restartSub").textContent =
        "请稍候，设备恢复后页面会自动重新加载。\n" +
        "如果修改了 AP 名称或密码，请重新连接新的 AP。";
      $("restartReloadBtn").hidden = false;
      setMsg($("resultMsg"), "设备正在重启，等待重新连接...", "");
      waitForDeviceReload();
    }, 1000);
  }

  $("restartReloadBtn").addEventListener("click", function () {
    window.location.reload();
  });

  $("roleSelect").addEventListener("change", function () {
    state.role = $("roleSelect").value;
    renderForms();
  });
  $("nodeIdInput").addEventListener("input", function () {
    state.nodeId = $("nodeIdInput").value;
  });
  $("stationApSsid").addEventListener("input", function () {
    state.ap.ssid = $("stationApSsid").value;
  });
  $("stationApPassword").addEventListener("input", function () {
    state.ap.password = $("stationApPassword").value;
  });
  $("stationApChannel").addEventListener("input", function () {
    state.ap.channel = $("stationApChannel").value;
  });
  $("vehicleApSsid").addEventListener("input", function () {
    state.vehicleAp.ssid = $("vehicleApSsid").value;
  });
  $("vehicleApPassword").addEventListener("input", function () {
    state.vehicleAp.password = $("vehicleApPassword").value;
  });
  $("vehicleApChannel").addEventListener("input", function () {
    state.vehicleAp.channel = $("vehicleApChannel").value;
  });
  $("vehicleRouteId").addEventListener("input", function () {
    state.route.route_id = $("vehicleRouteId").value;
  });
  $("vehicleRouteName").addEventListener("input", function () {
    state.route.name = $("vehicleRouteName").value;
  });

  $("addRouteBtn").addEventListener("click", function () {
    if (state.routes.length >= limits.max_routes) {
      setMsg($("resultMsg"), "最多只能添加 " + limits.max_routes + " 条路线。", "err");
      return;
    }
    state.routes.push({
      route_id: String(nextRouteId()),
      name: "线路 " + (state.routes.length + 1)
    });
    renderStationRoutes();
  });

  ["forward", "reverse"].forEach(function (dir) {
    var btnId = dir === "forward" ? "addForwardBtn" : "addReverseBtn";
    $(btnId).addEventListener("click", function () {
      if (state.route[dir].length >= limits.max_stations_per_dir) {
        setMsg($("resultMsg"), "每个方向最多 " + limits.max_stations_per_dir + " 个站点。", "err");
        return;
      }
      state.route[dir].push({
        station_id: String(nextStationId()),
        name: "站点 " + (state.route[dir].length + 1),
        ap_name: "",
        ap_password: "",
        ip_address: "192.168.4.1"
      });
      renderVehicleStations(dir);
    });
  });

  $("loadCfgBtn").addEventListener("click", function () {
    loadConfig().catch(function (err) { setMsg($("resultMsg"), "读取失败：" + err.message, "err"); });
  });
  $("saveCfgBtn").addEventListener("click", saveConfig);

  renderForms();
  connectAndLoad();
})();
</script>
</body>
</html>
)HTML";
