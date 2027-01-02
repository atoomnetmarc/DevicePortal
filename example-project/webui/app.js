// DevicePortal Web UI - Vanilla JS
(function () {
  "use strict";

  var API = {
    status: "/api/status",
    session: "/api/session",
    login: "/api/login",
    logout: "/api/logout",
    regenerate: "/api/regenerate",
    hostname: "/api/hostname",
    wifi: "/api/wifi",
    time: "/api/time",
    device: "/api/device",
    otaUpload: "/api/ota/upload",
  };

  var unlocked = false;
  var domReady = false;
  var tabs = [];
  var lastState = null;

  function byId(id) {
    return document.getElementById(id);
  }

  function toast(msg, isError) {
    var el = byId("toast");
    el.textContent = msg;
    el.className = "toast" + (isError ? " error" : "") + " show";
    clearTimeout(el._timeout);
    el._timeout = setTimeout(function () {
      el.className = "toast";
    }, 3000);
  }

  function escHtml(s) {
    return String(s)
      .replace(/&/g, "\x26amp;")
      .replace(/</g, "\x26lt;")
      .replace(/>/g, "\x26gt;")
      .replace(/"/g, "\x26quot;");
  }

  function formatBytes(bytes) {
    if (bytes < 1024) return bytes + " B";
    if (bytes < 1024 * 1024) return (bytes / 1024).toFixed(1) + " KiB";
    return (bytes / (1024 * 1024)).toFixed(1) + " MiB";
  }

  function formatUptime(seconds) {
    var d = Math.floor(seconds / 86400);
    var h = Math.floor((seconds % 86400) / 3600);
    var m = Math.floor((seconds % 3600) / 60);
    var s = seconds % 60;
    var parts = [];
    if (d > 0) parts.push(d + "d");
    if (h > 0) parts.push(h + "h");
    if (m > 0) parts.push(m + "m");
    parts.push(s + "s");
    return parts.join(" ");
  }

  function setText(id, value) {
    var el = byId(id);
    if (el) el.textContent = value || "--";
  }

  function postJson(url, body) {
    return fetch(url, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: body ? JSON.stringify(body) : "",
    }).then(function (r) {
      return r.json();
    });
  }

  function applyState(s) {
    lastState = s;
    var apMode = s.portal || s.apActive;
    var online = apMode || s.connected;
    var dot = byId("status-badge");
    dot.className = "badge " + (online ? "online" : "offline");
    dot.textContent = apMode ? "config AP" : s.connected ? "station" : "offline";
    document.querySelectorAll("[data-mode]").forEach(function (el) {
      el.classList.toggle("hidden", el.dataset.mode !== (apMode ? "ap" : "sta"));
    });
    setText("ip-display", s.ip);
    setText("sys-ip4", s.ip);
    setText("sys-ip6", s.ip6);
    setText("sys-hostname", s.hostname);
    setText("brand", s.hostname);
    document.title = s.hostname || "Device Portal";
    setText("clock", s.localTime);
    setText("sys-version", s.version);
    setText("sys-uptime", formatUptime(s.uptime));
    setText("sys-heap", formatBytes(s.freeHeap));
    setText("sys-apip", s.apIP);
    setText("sys-mac", s.mac);
    setText("sys-stations", s.stations);
    if (s.otaRunning) byId("ota-progress").value = s.otaProgress;
    tabs.forEach(function (tab) {
      if (tab.state) tab.state(s);
    });
  }

  function applyPatch(patch) {
    if (!lastState) return;
    Object.keys(patch).forEach(function (key) {
      lastState[key] = patch[key];
    });
    applyState(lastState);
  }

  function connectStream() {
    var source = new EventSource("/api/stream");
    var label = byId("stream-status");
    source.onopen = function () {
      label.textContent = "live";
      label.className = "stream-status ok";
    };
    source.onerror = function () {
      label.textContent = "reconnecting";
      label.className = "stream-status warn";
    };
    source.addEventListener("patch", function (event) {
      applyPatch(JSON.parse(event.data));
    });
  }

  function refreshSession() {
    return fetch(API.session)
      .then(function (r) {
        return r.json();
      })
      .then(function (s) {
        unlocked = s.unlocked;
        document.body.classList.toggle("unlocked", unlocked);
        byId("btn-login").classList.toggle("hidden", unlocked);
        byId("btn-logout").classList.toggle("hidden", !unlocked);
        document.querySelectorAll("[data-access='settings']").forEach(function (el) {
          el.classList.toggle("locked", !unlocked);
        });
        if (unlocked) loadWifi();
      });
  }

  function findTab(name) {
    var nodes = document.querySelectorAll("#tabs .tab");
    for (var i = 0; i < nodes.length; i++) {
      if (nodes[i].dataset.tab === name) return nodes[i];
    }
    return null;
  }

  function tabFromHash() {
    try {
      var name = decodeURIComponent(location.hash.replace(/^#/, ""));
      return name && findTab(name) ? name : null;
    } catch (e) {
      return null;
    }
  }

  function selectTab(name, updateHash) {
    document.querySelectorAll(".tab").forEach(function (t) {
      var active = t.dataset.tab === name;
      t.classList.toggle("active", active);
      t.setAttribute("aria-selected", active ? "true" : "false");
      t.tabIndex = active ? 0 : -1;
    });
    document.querySelectorAll(".tab-content").forEach(function (section) {
      section.classList.toggle("active", section.id === "tab-" + name);
    });
    byId("page-title").textContent = findTab(name).textContent;
    if (updateHash !== false && location.hash !== "#" + name) {
      location.hash = name;
    }
  }

  function activateTab(tab) {
    if (tab.classList.contains("locked")) {
      byId("login-overlay").showModal();
      return;
    }
    selectTab(tab.dataset.tab);
  }

  function onTabKeydown(e) {
    if (["ArrowDown", "ArrowUp", "ArrowRight", "ArrowLeft"].indexOf(e.key) < 0) return;
    e.preventDefault();
    var buttons = Array.prototype.slice.call(document.querySelectorAll("#tabs .tab"));
    var i = buttons.indexOf(this);
    if (i < 0) return;
    var step = e.key === "ArrowDown" || e.key === "ArrowRight" ? 1 : -1;
    var next = buttons[(i + step + buttons.length) % buttons.length];
    activateTab(next);
    next.focus();
  }

  function wireTab(button) {
    button.addEventListener("click", function () {
      activateTab(button);
    });
    button.addEventListener("keydown", onTabKeydown);
  }

  function setupTabs() {
    document.querySelectorAll(".tab").forEach(wireTab);
  }

  /* First generic tab or section after Device. App tabs go in front of it. */
  function firstGeneric(selector) {
    var nodes = document.querySelectorAll(selector);
    for (var i = 0; i < nodes.length; i++) {
      if (nodes[i].dataset.app !== "true" && nodes[i].dataset.tab !== "device" && nodes[i].id !== "tab-device") return nodes[i];
    }
    return null;
  }

  function addTab(tab) {
    if (!tab || !tab.id || !tab.label) return;
    var button = document.createElement("button");
    button.type = "button";
    button.className = "tab";
    button.setAttribute("role", "tab");
    button.setAttribute("aria-selected", "false");
    button.tabIndex = -1;
    button.dataset.tab = tab.id;
    button.dataset.access = tab.access || "public";
    button.dataset.app = "true";
    button.textContent = tab.label;
    wireTab(button);
    byId("tabs").insertBefore(button, firstGeneric("#tabs .tab"));

    var section = document.createElement("section");
    section.id = "tab-" + tab.id;
    section.className = "tab-content";
    section.dataset.access = tab.access || "public";
    section.dataset.app = "true";
    section.innerHTML = tab.html || "";
    document.querySelector("main").insertBefore(section, firstGeneric("main .tab-content"));
    if (tab.init) tab.init();
    if (tab.state && lastState) tab.state(lastState);
  }

  function registerTab(tab) {
    tabs.push(tab);
    if (domReady) addTab(tab);
  }

  /* Show an app-supplied live view at the top of the Device tab. */
  function setHero(node) {
    var hero = byId("hero");
    hero.replaceChildren(node);
    hero.classList.remove("hidden");
  }

  /* Add an app-supplied card at the end of the Device tab. */
  function addCard(node) {
    node.classList.add("card");
    byId("tab-device").appendChild(node);
  }

  function setupLogin() {
    byId("btn-login").addEventListener("click", function () {
      byId("login-overlay").showModal();
    });
    byId("login-cancel").addEventListener("click", function () {
      byId("login-overlay").close();
    });
    byId("login-form").addEventListener("submit", function (e) {
      e.preventDefault();
      var body = new URLSearchParams();
      body.append("password", byId("login-password").value);
      fetch(API.login, { method: "POST", body: body })
        .then(function (r) {
          if (!r.ok) throw new Error("wrong password");
          byId("login-overlay").close();
          byId("login-error").textContent = "";
          return refreshSession();
        })
        .catch(function () {
          byId("login-error").textContent = "Wrong password";
        });
    });
    byId("btn-logout").addEventListener("click", function () {
      fetch(API.logout, { method: "POST" }).then(refreshSession);
    });
    byId("btn-regenerate").addEventListener("click", function () {
      postJson(API.regenerate)
        .then(function (r) {
          if (!r.ok) throw new Error("locked");
          byId("regenerate-result").textContent = "New password: " + r.password;
        })
        .catch(function () {
          toast("Password not changed", true);
        });
    });
  }

  function setupHostname() {
    byId("hostname-form").addEventListener("submit", function (e) {
      e.preventDefault();
      var body = new URLSearchParams();
      body.append("hostname", byId("hostname").value);
      fetch(API.hostname, { method: "POST", body: body }).then(function (r) {
        toast(r.ok ? "Hostname saved" : "Save failed", !r.ok);
      });
    });
  }

  function addWifiSlot(net) {
    var slots = byId("wifi-slots");
    if (slots.children.length >= 10) {
      toast("Maximum is 10 networks", true);
      return null;
    }
    var row = document.createElement("div");
    row.className = "wifi-slot";
    row.innerHTML =
      '<input type="text" class="wifi-ssid" placeholder="SSID" />' +
      '<input type="password" class="wifi-pass" />' +
      '<label class="inline"><input type="checkbox" class="wifi-open" />Open</label>' +
      '<button type="button" class="btn small">Remove</button>';
    var pass = row.querySelector(".wifi-pass");
    row.querySelector(".wifi-ssid").value = (net && net.ssid) || "";
    row.dataset.hasPass = net && net.hasPass ? "true" : "";
    pass.placeholder = row.dataset.hasPass ? "Unchanged" : "Password";
    pass.type = byId("show-pass").checked ? "text" : "password";
    row.querySelector(".wifi-open").addEventListener("change", function (e) {
      pass.disabled = e.target.checked;
      if (e.target.checked) pass.value = "";
    });
    row.querySelector(".btn").addEventListener("click", function () {
      row.remove();
    });
    slots.appendChild(row);
    return row;
  }

  function loadWifi() {
    fetch(API.wifi)
      .then(function (r) {
        return r.json();
      })
      .then(function (data) {
        byId("wifi-slots").textContent = "";
        (data.networks || []).forEach(addWifiSlot);
        if (!byId("wifi-slots").children.length) addWifiSlot();
      });
  }

  function setupWifi() {
    byId("wifi-add").addEventListener("click", function () {
      var row = addWifiSlot();
      if (row) row.querySelector(".wifi-ssid").focus();
    });
    byId("show-pass").addEventListener("change", function (e) {
      document.querySelectorAll(".wifi-pass").forEach(function (el) {
        el.type = e.target.checked ? "text" : "password";
      });
    });
    byId("wifi-form").addEventListener("submit", function (e) {
      e.preventDefault();
      var networks = [];
      document.querySelectorAll(".wifi-slot").forEach(function (row) {
        var ssid = row.querySelector(".wifi-ssid").value.trim();
        var pass = row.querySelector(".wifi-pass").value;
        if (!ssid) return;
        /* No pass key keeps the stored password; "" clears it. */
        if (pass || !row.dataset.hasPass || row.querySelector(".wifi-open").checked) networks.push({ ssid: ssid, pass: pass });
        else networks.push({ ssid: ssid });
      });
      postJson(API.wifi, { networks: networks }).then(function (r) {
        toast(r.ok ? "WiFi saved" : "Save failed", !r.ok);
        if (r.ok) loadWifi();
      });
    });
  }

  var ZONES = [
    ["UTC", "UTC0"],
    ["London, Dublin, Lisbon", "GMT0BST,M3.5.0/1,M10.5.0"],
    ["Amsterdam, Berlin, Paris", "CET-1CEST,M3.5.0,M10.5.0/3"],
    ["Helsinki, Athens, Kyiv", "EET-2EEST,M3.5.0/3,M10.5.0/4"],
    ["Moscow", "MSK-3"],
    ["India", "IST-5:30"],
    ["China", "CST-8"],
    ["Japan", "JST-9"],
    ["Sydney, Melbourne", "AEST-10AEDT,M10.1.0,M4.1.0/3"],
    ["New Zealand", "NZST-12NZDT,M9.5.0,M4.1.0/3"],
    ["Sao Paulo", "<-03>3"],
    ["US Eastern", "EST5EDT,M3.2.0,M11.1.0"],
    ["US Central", "CST6CDT,M3.2.0,M11.1.0"],
    ["US Mountain", "MST7MDT,M3.2.0,M11.1.0"],
    ["US Pacific", "PST8PDT,M3.2.0,M11.1.0"],
  ];

  /* Select the zone that matches the POSIX string, or "Custom". */
  function syncZone() {
    var select = byId("tz-select");
    select.value = byId("timezone").value;
    if (select.selectedIndex < 0) select.value = "";
  }

  function setupTime() {
    var select = byId("tz-select");
    ZONES.concat([["Custom", ""]]).forEach(function (zone) {
      select.add(new Option(zone[0], zone[1]));
    });
    select.addEventListener("change", function () {
      if (select.value) byId("timezone").value = select.value;
      else byId("timezone").closest("details").open = true;
    });
    byId("timezone").addEventListener("input", syncZone);
    fetch(API.time)
      .then(function (r) {
        return r.json();
      })
      .then(function (t) {
        byId("timezone").value = t.timezone || "";
        syncZone();
        for (var i = 0; i < 3; i++) {
          byId("ntp-server-" + i).value = (t.servers || [])[i] || "";
        }
      });
    byId("time-form").addEventListener("submit", function (e) {
      e.preventDefault();
      var servers = [];
      for (var i = 0; i < 3; i++) {
        var value = byId("ntp-server-" + i).value.trim();
        if (value) servers.push(value);
      }
      postJson(API.time, { timezone: byId("timezone").value, servers: servers }).then(function (r) {
        toast(r.ok ? "Time saved" : "Save failed", !r.ok);
      });
    });
  }

  function setupFirmware() {
    byId("ota-upload").addEventListener("click", function () {
      var file = byId("ota-file").files[0];
      if (!file) {
        toast("Select a .bin file", true);
        return;
      }
      var progress = byId("ota-progress");
      var status = byId("ota-status");
      progress.value = 0;
      status.textContent = "Uploading...";
      fetch(API.otaUpload, { method: "POST", body: file })
        .then(function (r) {
          return r.json();
        })
        .then(function (r) {
          progress.value = 100;
          status.textContent = r.ok ? "Upload done. Rebooting." : "Upload failed";
        })
        .catch(function () {
          status.textContent = "Upload failed";
        });
    });
  }

  window.DevicePortal = {
    api: API,
    registerTab: registerTab,
    setHero: setHero,
    addCard: addCard,
    toast: toast,
    setText: setText,
    escHtml: escHtml,
    postJson: postJson,
    refreshSession: refreshSession,
    applyState: applyState,
  };

  document.addEventListener("DOMContentLoaded", function () {
    setupTabs();
    setupLogin();
    setupHostname();
    setupWifi();
    setupTime();
    setupFirmware();
    tabs.slice().forEach(addTab);
    domReady = true;
    var initialTab = tabFromHash();
    if (initialTab) selectTab(initialTab, false);
    window.addEventListener("hashchange", function () {
      var name = tabFromHash();
      if (name) selectTab(name, false);
    });
    refreshSession();
    fetch(API.status)
      .then(function (r) {
        return r.json();
      })
      .then(function (s) {
        applyState(s);
        byId("hostname").value = s.hostname;
        connectStream();
      })
      .catch(connectStream);
  });
})();
