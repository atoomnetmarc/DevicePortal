// Draws a Seeed XIAO ESP32-C5 board on a canvas, with the state of the user LED (L).

const WIDTH = 480;
const HEIGHT = 420;
const PADS = 7;
const LEFT = 94;
const RIGHT = 386;
const TOP = 66;
const BOTTOM = 406;

function box(context, x, y, width, height, radius, color) {
  context.fillStyle = color;
  context.beginPath();
  context.roundRect(x, y, width, height, radius);
  context.fill();
}

function circle(context, x, y, radius, color) {
  context.fillStyle = color;
  context.beginPath();
  context.arc(x, y, radius, 0, 2 * Math.PI);
  context.fill();
}

function text(context, value, x, y, font, color) {
  context.font = font;
  context.textAlign = "center";
  context.textBaseline = "middle";
  context.fillStyle = color;
  context.fillText(value, x, y);
}

/** Metal that shines from the left to the right. */
function metal(context, x, width, dark, light) {
  const shine = context.createLinearGradient(x, 0, x + width, 0);
  shine.addColorStop(0, dark);
  shine.addColorStop(0.2, light);
  shine.addColorStop(0.7, dark);
  shine.addColorStop(1, light);
  return shine;
}

function drawPads(context) {
  for (let i = 0; i < PADS; i++) {
    const y = 112 + i * 41;
    for (const [x, hole] of [[LEFT + 14, LEFT], [RIGHT - 14, RIGHT]]) {
      circle(context, x, y, 12, "#c9cbc8");
      circle(context, x, y, 6.5, "#55585a");
      circle(context, hole, y, 6, "#0c0b0b"); // Half hole in the edge
    }
  }
}

function drawUsb(context) {
  box(context, 166, 8, 148, 112, 14, metal(context, 166, 148, "#8f9296", "#d3d6d8"));
  box(context, 174, 8, 132, 5, 2, "#4a4d50");
  for (const x of [198, 266]) box(context, x, 84, 16, 26, 4, "#2b2d2f");
}

function drawShield(context) {
  box(context, 134, 140, 212, 192, 6, metal(context, 134, 212, "#a4a7a9", "#d9dbdc"));
  box(context, 140, 146, 200, 180, 3, "#ecebe8");
  text(context, "seeed studio", 240, 170, "bold 28px system-ui, sans-serif", "#1b1b1b");
  text(context, "Model:XIAO-ESP32-C5", 240, 198, "14px system-ui, sans-serif", "#333333");
}

function drawButton(context, x, label, labelX) {
  box(context, x - 32, 358, 64, 32, 4, "#d6d3c8");
  box(context, x - 20, 356, 40, 36, 3, "#aaa79c");
  circle(context, x, 374, 11, "#26282a");
  text(context, label, labelX, 382, "bold 15px system-ui, sans-serif", "#e8e8e8");
}

function drawAntennaConnector(context) {
  box(context, 224, 356, 32, 36, 4, "#d8d5ca");
  circle(context, 240, 374, 12, "#c9a24a");
  circle(context, 240, 374, 7, "#3a2f16");
  circle(context, 240, 374, 2.5, "#e8c66e");
}

function drawLed(context, x, y, on) {
  if (on) {
    const glow = context.createRadialGradient(x, y, 2, x, y, 44);
    glow.addColorStop(0, "rgb(255 200 70 / 0.95)");
    glow.addColorStop(1, "rgb(255 170 40 / 0)");
    circle(context, x, y, 44, glow);
  }
  box(context, x - 6, y - 10, 12, 20, 2, "#bdbbb0");
  box(context, x - 6, y - 6, 12, 12, 1, on ? "#fff3c4" : "#e3dcb8");
}

/**
 * @param {HTMLCanvasElement} canvas
 * @param {boolean} ledOn
 */
export function drawXiao(canvas, ledOn) {
  if (canvas.width !== WIDTH) Object.assign(canvas, { width: WIDTH, height: HEIGHT });
  const context = canvas.getContext("2d");
  context.clearRect(0, 0, WIDTH, HEIGHT);

  box(context, LEFT, TOP, RIGHT - LEFT, BOTTOM - TOP, 30, "#1d1f22");
  context.strokeStyle = "#3a3d41"; // Light on the edge
  context.lineWidth = 1.5;
  context.stroke();
  drawPads(context);
  drawUsb(context);
  drawShield(context);
  drawButton(context, 176, "R", 134);
  drawAntennaConnector(context);
  drawButton(context, 304, "B", 346);
  text(context, "C", 124, 84, "bold 15px system-ui, sans-serif", "#e8e8e8");
  text(context, "L", 356, 84, "bold 15px system-ui, sans-serif", "#e8e8e8");
  drawLed(context, 148, 84, false); // Charge LED
  drawLed(context, 332, 84, ledOn);
}
