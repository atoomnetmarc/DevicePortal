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
    setText("sys-version", s.version);
    setText("sys-uptime", formatUptime(s.uptime));
    setText("sys-heap", formatBytes(s.freeHeap));
    setText("sys-apip", s.apIP);
    setText("sys-mac", s.mac);
    setText("sys-stations", s.stations);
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

  function firstGeneric(selector) {
    var nodes = document.querySelectorAll(selector);
    for (var i = 0; i < nodes.length; i++) {
      if (nodes[i].dataset.app !== "true") return nodes[i];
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
    if (byId("tabs").firstElementChild === button) {
      selectTab(tab.id, false);
    }
    if (tab.init) tab.init();
    if (tab.state && lastState) tab.state(lastState);
  }

  function registerTab(tab) {
    tabs.push(tab);
    if (domReady) addTab(tab);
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
          toast("Locked", true);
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

  function setupWifi() {
    var slots = byId("wifi-slots");
    for (var i = 0; i < 10; i++) {
      var row = document.createElement("div");
      row.className = "wifi-slot";
      row.innerHTML =
        '<input type="text" id="ssid-' + i + '" placeholder="SSID ' + (i + 1) + '" />' +
        '<input type="password" id="pass-' + i + '" placeholder="Password" />';
      slots.appendChild(row);
    }
    byId("show-pass").addEventListener("change", function (e) {
      document.querySelectorAll(".wifi-slot input").forEach(function (el) {
        if (el.id.indexOf("pass-") === 0) el.type = e.target.checked ? "text" : "password";
      });
    });
    fetch(API.wifi)
      .then(function (r) {
        return r.json();
      })
      .then(function (data) {
        (data.networks || []).forEach(function (net, i) {
          var el = byId("ssid-" + i);
          if (el) el.value = net.ssid || "";
        });
      });
    byId("wifi-form").addEventListener("submit", function (e) {
      e.preventDefault();
      var networks = [];
      for (var i = 0; i < 10; i++) {
        var ssid = byId("ssid-" + i).value.trim();
        if (ssid) networks.push({ ssid: ssid, pass: byId("pass-" + i).value });
      }
      postJson(API.wifi, { networks: networks }).then(function (r) {
        toast(r.ok ? "WiFi saved" : "Save failed", !r.ok);
      });
    });
  }

  function setupTime() {
    fetch(API.time)
      .then(function (r) {
        return r.json();
      })
      .then(function (t) {
        byId("timezone").value = t.timezone || "";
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
        connectStream();
      })
      .catch(connectStream);
  });
})();
