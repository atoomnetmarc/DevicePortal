// A browser window on the page: a frame with the web UI that the firmware serves.

const session = crypto.randomUUID();
const SERVICE_WORKER = new URL("sw.js", import.meta.url);

/** Links to an absolute path leave the scope of the service worker, so make them relative. */
function keepLinksInside(page) {
  for (const link of page.querySelectorAll('a[href^="/"]')) link.setAttribute("href", `.${link.getAttribute("href")}`);
}

/**
 * Fills `element` with an empty browser window.
 * @param {HTMLElement} element
 * @param {string} address text in the address bar
 * @param {string} message text on the page until openWebUi
 */
export function drawBrowserWindow(element, address, message) {
  element.classList.add("browser-window");
  element.innerHTML = `
    <div class="browser-bar"><i></i><i></i><i></i><span></span></div>
    <div class="browser-page"><p></p></div>`;
  element.querySelector("span").textContent = address;
  element.querySelector("p").textContent = message;
}

/**
 * Opens the web UI in the browser window.
 * @param {HTMLElement} element the element of drawBrowserWindow
 * @param {(request: object, port: MessagePort) => void} send gets each request and the port for the answer
 */
export async function openWebUi(element, send) {
  const page = element.querySelector(".browser-page");
  if (!navigator.serviceWorker) {
    page.firstElementChild.textContent = "This browser does not support service workers here, so the web UI is not available.";
    return;
  }
  navigator.serviceWorker.addEventListener("message", ({ data, ports }) => {
    if (data.session === session) send(data.request, ports[0]);
  });
  navigator.serviceWorker.startMessages();
  const registration = await navigator.serviceWorker.register(SERVICE_WORKER, { updateViaCache: "none" });
  const worker = registration.installing ?? registration.waiting ?? registration.active;
  if (worker.state !== "activated") {
    await new Promise((resolve) => {
      worker.addEventListener("statechange", () => worker.state === "activated" && resolve());
    });
  }

  const frame = document.createElement("iframe");
  frame.title = "Web UI of the device";
  frame.onload = () => keepLinksInside(frame.contentDocument);
  frame.src = new URL(`${session}/`, SERVICE_WORKER);
  page.replaceChildren(frame);
}
