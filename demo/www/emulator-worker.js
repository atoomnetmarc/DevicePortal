// Runs the ESP32-C5 emulator, so that the page stays responsive.
//
// Receives { firmware: ArrayBuffer, nvs: Uint8Array | null } once,
// then { input: string } for serial input or { request, port } for a request of the web UI.
// Posts { output: string } for serial output, { nvs: Uint8Array } when the settings change,
// { online: true } when the web server answers and { error: string } when the emulator stops.

import init, { WasmEmulator } from "./emulator/pkg/esp_emu.js";
import { CosimPump } from "./emulator/cosim.js";
import { answerTimeRequest } from "./web-ui/time-server.js";
import { WebBridge } from "./web-ui/web-bridge.js";

// Same network as nvs.csv
const WIFI_SSID = "DevicePortal-demo";
const WIFI_PASSWORD = "demo-password";
const UDP_EVENT = 4;

// Same partition as in build.sh
const NVS_OFFSET = 0x9000;
const NVS_SIZE = 0x5000;
const NVS_CHECK_INTERVAL_MS = 1000;

let emulator;
let bridge;

const postError = (error) => postMessage({ error: String(error?.message ?? error) });

const readNvs = () => emulator.flash_state().slice(NVS_OFFSET, NVS_OFFSET + NVS_SIZE);

/** Returns a function that posts the settings when they differ from the last time. */
function nvsWatcher() {
  let last = readNvs();
  let nextCheck = 0;
  return () => {
    if (performance.now() < nextCheck) return;
    nextCheck = performance.now() + NVS_CHECK_INTERVAL_MS;
    const nvs = readNvs();
    if (nvs.every((byte, i) => byte === last[i])) return;
    last = nvs;
    postMessage({ nvs });
  };
}

/** Starts a chip with this flash memory. */
function boot(flash) {
  emulator = new WasmEmulator("esp32c5");
  emulator.load_default_rom();
  emulator.set_console("usb-jtag"); // The firmware uses the USB port of the board for Serial
  emulator.set_wifi_config(WIFI_SSID, WIFI_PASSWORD);
  emulator.load_firmware(flash);
  bridge = new WebBridge(emulator, (type, body) => {
    if (type === UDP_EVENT) answerTimeRequest(emulator, body);
  });

  const pump = new CosimPump(emulator);
  const saveNvs = nvsWatcher();
  pump.start((output) => postMessage({ output }), postError, {
    onBatch: () => {
      bridge.poll();
      saveNvs();
    },
    // The restart of the emulator breaks the WiFi of the ESP32-C5, so continue with a new chip
    onBeforeRestart: () => {
      pump.stop();
      bridge.disconnect();
      const memory = emulator.flash_state();
      emulator.free();
      boot(memory);
    },
  });
}

async function run({ firmware, nvs }) {
  await init();
  const flash = new Uint8Array(firmware);
  if (nvs) flash.set(nvs, NVS_OFFSET);
  boot(flash);
  bridge.waitForServer(() => postMessage({ online: true }));
}

function onRequest({ request, port }) {
  const close = bridge.request(request, (message) => port.postMessage(message));
  port.onmessage = close; // The only message is a cancel
}

onmessage = ({ data }) => {
  if (data.firmware) run(data).catch(postError);
  else if (data.request) onRequest(data);
  else emulator?.uart_input(new TextEncoder().encode(data.input));
};
