// Demo page: runs the emulated ESP32-C5 and shows its web UI in a browser window.

import { clearSettings, loadSettings, saveSettings } from "./settings-store.js";
import { drawBrowserWindow, openWebUi } from "./web-ui/browser-window.js";
import { drawXiao } from "./xiao.js";

const CONSOLE_LINES = 500;

const statusElement = document.getElementById("status");
const browserElement = document.getElementById("browser");
const consoleElement = document.getElementById("console");
const commandForm = document.getElementById("command-form");
const commandInput = document.getElementById("command");
const resetButton = document.getElementById("reset");

function showError(text) {
  statusElement.textContent = `The demo stopped: ${text}`;
  statusElement.className = "error";
}

function showOutput(text) {
  consoleElement.textContent = (consoleElement.textContent + text).split("\n").slice(-CONSOLE_LINES).join("\n");
  consoleElement.scrollTop = consoleElement.scrollHeight;
}

async function start() {
  drawXiao(document.getElementById("device"), false); // The firmware does not use the LED
  drawBrowserWindow(browserElement, "http://192.168.4.2", "Waiting for the web server of the device...");
  const response = await fetch("firmware.bin");
  if (!response.ok) throw new Error(`cannot load the firmware (HTTP ${response.status})`);
  const firmware = await response.arrayBuffer();

  const worker = new Worker("emulator-worker.js", { type: "module" });
  worker.onmessage = ({ data }) => {
    if (data.error) showError(data.error);
    if (data.output) showOutput(data.output);
    if (data.nvs) saveSettings(data.nvs);
    if (data.online) {
      statusElement.textContent = "Running";
      openWebUi(browserElement, (request, port) => worker.postMessage({ request, port }, [port]))
        .catch((error) => showError(error.message));
    }
  };
  worker.onerror = (event) => showError(event.message);
  worker.postMessage({ firmware, nvs: loadSettings() }, [firmware]);

  commandForm.onsubmit = (event) => {
    event.preventDefault();
    worker.postMessage({ input: `${commandInput.value}\r` });
    commandInput.value = "";
  };
  resetButton.onclick = () => {
    worker.terminate(); // So that it does not save the settings again
    clearSettings();
    location.reload();
  };
  statusElement.textContent = "Connecting to the emulated WiFi network...";
}

start().catch((error) => showError(error.message));
