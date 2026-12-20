import {
  TILE,
  type Door,
  type GameEngine,
  type Generator,
  type Locker,
  type Monster,
  type NoiseObject,
  type Pickup,
} from "./engine";
import type { MazeData } from "./maze";

type Pt = [number, number];
const TAU = Math.PI * 2;
const CONE_HALF = 0.62;
const AMBIENT_RANGE = 1.45;
const LAMP_RANGE = 2.9;

const rnd = (a: number, b: number) => a + Math.random() * (b - a);
const clamp = (v: number, a: number, b: number) => Math.min(b, Math.max(a, v));

function rrect(g: CanvasRenderingContext2D, x: number, y: number, w: number, h: number, r: number) {
  g.beginPath();
  g.moveTo(x + r, y);
  g.lineTo(x + w - r, y);
  g.quadraticCurveTo(x + w, y, x + w, y + r);
  g.lineTo(x + w, y + h - r);
  g.quadraticCurveTo(x + w, y + h, x + w - r, y + h);
  g.lineTo(x + r, y + h);
  g.quadraticCurveTo(x, y + h, x, y + h - r);
  g.lineTo(x, y + r);
  g.quadraticCurveTo(x, y, x + r, y);
  g.closePath();
}

// ---------- procedural textures ----------

function tilePattern(
  ctx: CanvasRenderingContext2D,
  paint: (g: CanvasRenderingContext2D, s: number) => void,
): CanvasPattern | null {
  const c = document.createElement("canvas");
  c.width = TILE;
  c.height = TILE;
  const g = c.getContext("2d");
  if (!g) return null;
  paint(g, TILE);
  return ctx.createPattern(c, "repeat");
}

function paintFloor(g: CanvasRenderingContext2D, s: number) {
  // Albedo is deliberately mid-dark: the darkness mask does the work, so anything
  // the flashlight actually reaches has to be readable.
  g.fillStyle = "#3b322b";
  g.fillRect(0, 0, s, s);
  for (let i = 0; i < 120; i++) {
    g.fillStyle = Math.random() < 0.5 ? "rgba(0,0,0,0.35)" : "rgba(150,116,88,0.14)";
    g.fillRect(rnd(0, s), rnd(0, s), rnd(1, 3), rnd(1, 3));
  }
  g.strokeStyle = "rgba(0,0,0,0.5)";
  g.lineWidth = 1;
  for (let i = 0; i < 2; i++) {
    g.beginPath();
    let x = rnd(0, s);
    let y = rnd(0, s);
    g.moveTo(x, y);
    for (let k = 0; k < 4; k++) {
      x += rnd(-8, 8);
      y += rnd(-8, 8);
      g.lineTo(x, y);
    }
    g.stroke();
  }
  g.strokeStyle = "rgba(0,0,0,0.55)";
  g.strokeRect(0.5, 0.5, s - 1, s - 1);
  g.strokeStyle = "rgba(120,90,70,0.08)";
  g.strokeRect(1.5, 1.5, s - 3, s - 3);
}

function paintWall(g: CanvasRenderingContext2D, s: number) {
  g.fillStyle = "#241a17";
  g.fillRect(0, 0, s, s);
  const rows = 4;
  const rh = s / rows;
  const bw = s / 2;
  for (let row = 0; row < rows; row++) {
    const off = row % 2 ? bw / 2 : 0;
    for (let k = -1; k < 3; k++) {
      const x = off + k * bw;
      const v = Math.floor(rnd(66, 92));
      g.fillStyle = `rgb(${v + 16},${v - 8},${v - 6})`;
      g.fillRect(x + 1, row * rh + 1, bw - 2, rh - 2);
    }
  }
  for (let i = 0; i < 40; i++) {
    g.fillStyle = Math.random() < 0.5 ? "rgba(0,0,0,0.4)" : "rgba(160,120,110,0.08)";
    g.fillRect(rnd(0, s), rnd(0, s), rnd(1, 2.5), rnd(1, 2.5));
  }
  g.fillStyle = "rgba(90,0,0,0.25)";
  for (let i = 0; i < 3; i++) g.fillRect(rnd(0, s), rnd(0, s), rnd(3, 8), rnd(1, 2));
}

function grainPattern(ctx: CanvasRenderingContext2D): CanvasPattern | null {
  const c = document.createElement("canvas");
  c.width = 128;
  c.height = 128;
  const g = c.getContext("2d");
  if (!g) return null;
  const img = g.createImageData(128, 128);
  for (let i = 0; i < img.data.length; i += 4) {
    const v = Math.random() * 255;
    img.data[i] = v;
    img.data[i + 1] = v;
    img.data[i + 2] = v;
    img.data[i + 3] = 255;
  }
  g.putImageData(img, 0, 0);
  return ctx.createPattern(c, "repeat");
}

function scanPattern(ctx: CanvasRenderingContext2D): CanvasPattern | null {
  const c = document.createElement("canvas");
  c.width = 4;
  c.height = 4;
  const g = c.getContext("2d");
  if (!g) return null;
  g.fillStyle = "rgba(0,0,0,0.22)";
  g.fillRect(0, 2, 4, 1);
  return ctx.createPattern(c, "repeat");
}

// ---------- light ----------

function castFan(
  maze: MazeData,
  nav: Uint8Array,
  ox: number,
  oy: number,
  a0: number,
  a1: number,
  n: number,
  range: number,
): Pt[] {
  const pts: Pt[] = [[ox, oy]];
  const STEP = 0.05;
  for (let i = 0; i <= n; i++) {
    const a = a0 + ((a1 - a0) * i) / n;
    const dx = Math.cos(a);
    const dy = Math.sin(a);
    let t = 0;
    while (t < range) {
      const nt = t + STEP;
      const cx = Math.floor(ox + dx * nt);
      const cy = Math.floor(oy + dy * nt);
      if (cx < 0 || cy < 0 || cx >= maze.cols || cy >= maze.rows || nav[cy * maze.cols + cx]) break;
      t = nt;
    }
    pts.push([ox + dx * t, oy + dy * t]);
  }
  return pts;
}

function lightPoly(
  g: CanvasRenderingContext2D,
  pts: Pt[],
  camX: number,
  camY: number,
  cx: number,
  cy: number,
  radius: number,
  rgb: string,
  peak: number,
) {
  if (peak <= 0.004) return;
  g.beginPath();
  for (let i = 0; i < pts.length; i++) {
    const X = pts[i][0] * TILE - camX;
    const Y = pts[i][1] * TILE - camY;
    if (i === 0) g.moveTo(X, Y);
    else g.lineTo(X, Y);
  }
  g.closePath();
  const gr = g.createRadialGradient(cx, cy, 0, cx, cy, Math.max(1, radius));
  gr.addColorStop(0, `rgba(${rgb},${peak})`);
  gr.addColorStop(0.55, `rgba(${rgb},${peak * 0.92})`);
  gr.addColorStop(0.85, `rgba(${rgb},${peak * 0.3})`);
  gr.addColorStop(1, `rgba(${rgb},0)`);
  g.fillStyle = gr;
  g.fill();
}

function radialGlow(g: CanvasRenderingContext2D, x: number, y: number, r: number, rgb: string, a: number) {
  if (a <= 0.005) return;
  const gr = g.createRadialGradient(x, y, 0, x, y, r);
  gr.addColorStop(0, `rgba(${rgb},${a})`);
  gr.addColorStop(1, `rgba(${rgb},0)`);
  g.fillStyle = gr;
  g.beginPath();
  g.arc(x, y, r, 0, TAU);
  g.fill();
}

// ---------- props ----------

function drawExit(g: CanvasRenderingContext2D, e: GameEngine, t: number) {
  const x = e.exitX * TILE;
  const y = e.exitY * TILE;
  g.fillStyle = "#0a0202";
  g.fillRect(x - 21, y - 24, 42, 48);
  g.fillStyle = e.exitOpen ? "#1b4d2c" : "#2b0b0b";
  g.fillRect(x - 16, y - 20, 32, 42);
  g.strokeStyle = "rgba(0,0,0,0.7)";
  g.lineWidth = 1.5;
  for (let i = -1; i <= 1; i++) {
    g.beginPath();
    g.moveTo(x + i * 10 - 3, y - 20);
    g.lineTo(x + i * 10 + 3, y + 22);
    g.stroke();
  }
  if (!e.exitOpen) {
    g.strokeStyle = "#6b6b6b";
    g.lineWidth = 2;
    g.beginPath();
    g.moveTo(x - 16, y - 4);
    g.lineTo(x + 16, y + 6);
    g.moveTo(x - 16, y + 8);
    g.lineTo(x + 16, y - 2);
    g.stroke();
  }
  const pulse = 0.7 + 0.3 * Math.sin(t * 3);
  g.font = "bold 10px monospace";
  g.textAlign = "center";
  g.textBaseline = "middle";
  g.fillStyle = e.exitOpen ? `rgba(160,255,190,${pulse})` : `rgba(255,60,60,${0.6 + 0.4 * pulse})`;
  g.fillText(e.exitOpen ? "EXIT" : "SEALED", x, y - 30);
}

function drawDoor(g: CanvasRenderingContext2D, d: Door, t: number) {
  const jitter = d.rattle > 0 ? (Math.random() - 0.5) * d.rattle * 3 : 0;
  g.save();
  g.translate(d.x * TILE + jitter, d.y * TILE);
  if (!d.horizontal) g.rotate(Math.PI / 2);
  const half = TILE / 2;

  // frame posts embedded in the walls
  g.fillStyle = "#241a14";
  g.fillRect(-7, -half, 14, 6);
  g.fillRect(-7, half - 6, 14, 6);

  g.save();
  g.translate(0, -half + 5);
  g.rotate(-d.openAmt * 1.35);
  const len = TILE - 10;
  const grad = g.createLinearGradient(-6, 0, 6, 0);
  grad.addColorStop(0, "#2a1a10");
  grad.addColorStop(0.45, "#6b4526");
  grad.addColorStop(1, "#241609");
  g.fillStyle = grad;
  g.fillRect(-6, 0, 12, len);
  g.strokeStyle = "rgba(0,0,0,0.55)";
  g.lineWidth = 1;
  for (let i = 1; i < 4; i++) {
    g.beginPath();
    g.moveTo(-6 + i * 3, 0);
    g.lineTo(-6 + i * 3, len);
    g.stroke();
  }
  // iron bands
  g.fillStyle = "#4a4a4e";
  g.fillRect(-7, 6, 14, 4);
  g.fillRect(-7, len - 12, 14, 4);
  if (d.locked) {
    // rusty padlock
    g.strokeStyle = "#8a5a2a";
    g.lineWidth = 2.4;
    g.beginPath();
    g.arc(0, len / 2 - 5, 4, Math.PI, 0);
    g.stroke();
    g.fillStyle = "#a8642a";
    rrect(g, -5.5, len / 2 - 5, 11, 10, 2);
    g.fill();
    g.fillStyle = "#3a1e08";
    g.fillRect(-1, len / 2 - 2, 2, 4);
  }
  g.restore();
  g.restore();

  if (d.locked) {
    const p = 0.5 + 0.5 * Math.sin(t * 2.4);
    g.fillStyle = `rgba(255,70,40,${0.35 + p * 0.3})`;
    g.font = "bold 8px monospace";
    g.textAlign = "center";
    g.fillText("LOCKED", d.x * TILE, d.y * TILE - TILE * 0.42);
  }
}

function drawLocker(g: CanvasRenderingContext2D, l: Locker, occupied: boolean, t: number) {
  const jitter = l.rattle > 0 ? (Math.random() - 0.5) * l.rattle * 3.5 : 0;
  const vertical = l.dir === 0 || l.dir === 1;
  const ox = l.dir === 0 ? 9 : l.dir === 1 ? -9 : 0;
  const oy = l.dir === 2 ? 9 : l.dir === 3 ? -9 : 0;
  const w = vertical ? 26 : 42;
  const h = vertical ? 42 : 26;
  g.save();
  g.translate(l.x * TILE + ox + jitter, l.y * TILE + oy);
  g.fillStyle = "rgba(0,0,0,0.5)";
  g.fillRect(-w / 2 + 2, -h / 2 + 3, w, h);
  const grad = g.createLinearGradient(-w / 2, 0, w / 2, 0);
  grad.addColorStop(0, "#1d2a2c");
  grad.addColorStop(0.5, "#3d5254");
  grad.addColorStop(1, "#16211f");
  g.fillStyle = grad;
  rrect(g, -w / 2, -h / 2, w, h, 3);
  g.fill();
  g.strokeStyle = "#0d1414";
  g.lineWidth = 1.5;
  g.stroke();
  // slats
  g.strokeStyle = "rgba(0,0,0,0.6)";
  g.lineWidth = 1.4;
  for (let i = 0; i < 3; i++) {
    const yy = -h / 2 + 6 + i * 4;
    g.beginPath();
    g.moveTo(-w / 2 + 4, yy);
    g.lineTo(w / 2 - 4, yy);
    g.stroke();
  }
  g.fillStyle = "#8a938f";
  g.fillRect(w / 2 - 6, -2, 3, 7);
  if (occupied) {
    const blink = Math.sin(t * 1.6) > 0.92 ? 0 : 1;
    g.fillStyle = `rgba(240,230,210,${0.85 * blink})`;
    g.beginPath();
    g.arc(-3.5, -h / 2 + 8, 1.5, 0, TAU);
    g.arc(3.5, -h / 2 + 8, 1.5, 0, TAU);
    g.fill();
  }
  g.restore();
}

function drawGenerator(g: CanvasRenderingContext2D, gen: Generator, t: number) {
  const x = gen.x * TILE;
  const y = gen.y * TILE;
  const shake = gen.powered ? Math.sin(t * 40) * 0.6 : 0;
  g.save();
  g.translate(x + shake, y);
  g.fillStyle = "rgba(0,0,0,0.55)";
  g.beginPath();
  g.ellipse(0, 16, 22, 7, 0, 0, TAU);
  g.fill();
  // body
  const grad = g.createLinearGradient(-20, 0, 20, 0);
  grad.addColorStop(0, "#20262a");
  grad.addColorStop(0.5, "#48555c");
  grad.addColorStop(1, "#1a2023");
  g.fillStyle = grad;
  rrect(g, -20, -14, 40, 30, 4);
  g.fill();
  g.strokeStyle = "#0c1113";
  g.lineWidth = 1.5;
  g.stroke();
  // hazard stripes
  g.save();
  g.beginPath();
  g.rect(-20, 8, 40, 8);
  g.clip();
  for (let i = -3; i < 8; i++) {
    g.fillStyle = i % 2 ? "#d8a12a" : "#1a1a1a";
    g.beginPath();
    g.moveTo(-20 + i * 8, 16);
    g.lineTo(-14 + i * 8, 16);
    g.lineTo(-8 + i * 8, 8);
    g.lineTo(-14 + i * 8, 8);
    g.closePath();
    g.fill();
  }
  g.restore();
  // exhaust
  g.fillStyle = "#2b3134";
  g.fillRect(12, -24, 7, 12);
  g.fillStyle = "#151a1c";
  g.fillRect(11, -26, 9, 3);
  // fan
  g.save();
  g.translate(-7, -2);
  g.rotate(gen.spin);
  g.strokeStyle = "#8d9aa0";
  g.lineWidth = 2;
  for (let i = 0; i < 3; i++) {
    const a = (i / 3) * TAU;
    g.beginPath();
    g.moveTo(0, 0);
    g.lineTo(Math.cos(a) * 7, Math.sin(a) * 7);
    g.stroke();
  }
  g.restore();
  g.strokeStyle = "#0e1315";
  g.lineWidth = 1.2;
  g.beginPath();
  g.arc(-7, -2, 8, 0, TAU);
  g.stroke();
  // fuse slot
  g.fillStyle = gen.powered ? "#1f7a3a" : "#5a1414";
  rrect(g, 5, -9, 11, 14, 2);
  g.fill();
  g.fillStyle = gen.powered ? "#8dffb0" : "#ff6a5a";
  g.fillRect(8, -6, 5, 8);
  // status lamp
  const blink = gen.powered ? 0.6 + 0.4 * Math.sin(t * 6) : 0.3 + 0.3 * Math.sin(t * 2);
  g.fillStyle = gen.powered ? `rgba(140,255,170,${blink})` : `rgba(255,80,60,${blink})`;
  g.beginPath();
  g.arc(0, -11, 2.2, 0, TAU);
  g.fill();
  g.restore();
}

function drawNoiseObject(g: CanvasRenderingContext2D, n: NoiseObject) {
  const jx = n.shake > 0 ? (Math.random() - 0.5) * n.shake * 4 : 0;
  const x = n.x * TILE + jx;
  const y = n.y * TILE;
  g.save();
  g.translate(x, y);
  g.globalAlpha = n.sprung ? 0.65 : 1;
  if (n.kind === "cans") {
    for (let i = 0; i < 3; i++) {
      const a = (i / 3) * TAU + (n.sprung ? 0.8 : 0);
      const cx = Math.cos(a) * 7;
      const cy = Math.sin(a) * 5;
      g.fillStyle = "#6e6a5a";
      g.fillRect(cx - 3.5, cy - 5, 7, 10);
      g.fillStyle = "#a8a290";
      g.beginPath();
      g.ellipse(cx, cy - 5, 3.5, 1.6, 0, 0, TAU);
      g.fill();
      g.fillStyle = "#8c2a2a";
      g.fillRect(cx - 3.5, cy - 1.5, 7, 3);
    }
  } else if (n.kind === "glass") {
    g.fillStyle = "rgba(190,225,245,0.75)";
    for (let i = 0; i < 7; i++) {
      const a = (i / 7) * TAU + (n.sprung ? 1.2 : 0);
      const r = 4 + (i % 3) * 3.5;
      g.beginPath();
      g.moveTo(Math.cos(a) * r, Math.sin(a) * r);
      g.lineTo(Math.cos(a + 0.5) * (r + 4), Math.sin(a + 0.5) * (r + 4));
      g.lineTo(Math.cos(a + 0.9) * r, Math.sin(a + 0.9) * r);
      g.closePath();
      g.fill();
    }
  } else {
    g.fillStyle = "#6b4d2c";
    g.save();
    g.rotate(n.sprung ? 0.5 : 0.2);
    g.fillRect(-13, -3, 26, 5);
    g.restore();
    g.save();
    g.rotate(n.sprung ? -0.9 : -0.4);
    g.fillStyle = "#54391f";
    g.fillRect(-11, -2, 22, 4);
    g.restore();
  }
  g.restore();
  g.globalAlpha = 1;
}

function drawKey(g: CanvasRenderingContext2D, x: number, y: number, t: number) {
  g.save();
  g.translate(x, y + Math.sin(t * 2.5 + x * 0.05) * 2);
  g.rotate(Math.sin(t * 1.3 + y * 0.05) * 0.3);
  g.strokeStyle = "#8a6010";
  g.lineWidth = 3.4;
  g.beginPath();
  g.arc(-5, 0, 4.6, 0, TAU);
  g.stroke();
  g.strokeStyle = "#f0c24a";
  g.lineWidth = 2;
  g.beginPath();
  g.arc(-5, 0, 4.6, 0, TAU);
  g.stroke();
  g.fillStyle = "#f0c24a";
  g.fillRect(-1, -1.3, 14, 2.6);
  g.fillRect(8, 1, 2.2, 4.5);
  g.fillRect(12, 1, 2, 3.5);
  g.restore();
}

function drawRustyKey(g: CanvasRenderingContext2D, x: number, y: number, t: number) {
  g.save();
  g.translate(x, y + Math.sin(t * 2 + x * 0.07) * 2);
  g.rotate(0.5 + Math.sin(t + y * 0.05) * 0.2);
  g.strokeStyle = "#b5651d";
  g.lineWidth = 2.6;
  g.beginPath();
  g.arc(-6, 0, 5, 0, TAU);
  g.stroke();
  g.fillStyle = "#8a4a16";
  g.fillRect(-2, -1.6, 15, 3.2);
  g.fillRect(7, 1.4, 2.6, 5);
  g.fillRect(11, 1.4, 2.2, 4);
  g.fillStyle = "rgba(60,25,5,0.7)";
  g.fillRect(1, -1.6, 3, 1.4);
  g.fillRect(6, 0.4, 2, 1.2);
  g.restore();
}

function drawFuse(g: CanvasRenderingContext2D, x: number, y: number, t: number) {
  g.save();
  g.translate(x, y + Math.sin(t * 2.2 + x) * 1.6);
  g.rotate(Math.sin(t * 0.8 + y) * 0.25);
  g.fillStyle = "#d8cdb8";
  rrect(g, -8, -4.5, 16, 9, 2);
  g.fill();
  g.fillStyle = "#9aa3a8";
  g.fillRect(-10, -4.5, 3.5, 9);
  g.fillRect(6.5, -4.5, 3.5, 9);
  g.fillStyle = "rgba(40,50,55,0.8)";
  g.fillRect(-4, -2, 8, 4);
  g.strokeStyle = "#e8b23a";
  g.lineWidth = 1;
  g.beginPath();
  g.moveTo(-4, 0);
  g.lineTo(4, 0);
  g.stroke();
  g.restore();
}

function drawCell(g: CanvasRenderingContext2D, x: number, y: number, t: number) {
  g.save();
  g.translate(x, y + Math.sin(t * 2.6 + x) * 1.6);
  g.fillStyle = "#1d3a26";
  rrect(g, -5, -8, 10, 16, 2);
  g.fill();
  g.fillStyle = "#4ad07a";
  rrect(g, -4, -7, 8, 10, 1.5);
  g.fill();
  g.fillStyle = "#cfd8cf";
  g.fillRect(-2, -10, 4, 2.5);
  g.fillStyle = "#0b1a10";
  g.font = "bold 7px monospace";
  g.textAlign = "center";
  g.fillText("+", 0, 0);
  g.restore();
}

function drawShard(g: CanvasRenderingContext2D, x: number, y: number, t: number) {
  g.save();
  g.translate(x, y + Math.sin(t * 3 + x) * 1.5);
  g.rotate(t * 1.5 + x);
  g.fillStyle = "#dff1ff";
  g.strokeStyle = "#7fb8e6";
  g.lineWidth = 1;
  g.beginPath();
  g.moveTo(0, -7);
  g.lineTo(4.5, 0);
  g.lineTo(0, 7);
  g.lineTo(-4.5, 0);
  g.closePath();
  g.fill();
  g.stroke();
  g.restore();
}

function drawMonster(g: CanvasRenderingContext2D, m: Monster, e: GameEngine, t: number) {
  const x = m.x * TILE;
  const y = m.y * TILE;
  const dx = e.px - m.x;
  const dy = e.py - m.y;
  const L = Math.hypot(dx, dy) || 1;
  const lx = dx / L;
  const ly = dy / L;
  const aggressive = m.state === "chase";
  const alert = m.state === "investigate" || m.state === "search";
  const mouth = aggressive ? 0.55 + 0.45 * Math.sin(t * 12 + m.phase) : alert ? 0.3 : 0.12;
  const swing = aggressive
    ? -1.0 + Math.sin(t * 9 + m.phase) * 0.7
    : -0.35 + Math.sin(t * 2 + m.phase) * 0.12;
  const step = m.moving ? Math.sin(t * (aggressive ? 16 : 8) + m.phase) : 0;
  const v = m.variant;
  const wood1 = v ? "#3a1410" : "#4a2c16";
  const wood2 = v ? "#7a2a1c" : "#8f5c2e";
  const wood3 = v ? "#2a0c08" : "#3a2010";

  g.save();
  g.translate(x, y);
  g.scale(1.2, 1.2);

  g.fillStyle = "rgba(0,0,0,0.5)";
  g.beginPath();
  g.ellipse(0, 22, 15, 5, 0, 0, TAU);
  g.fill();
  g.fillStyle = "#1a100a";
  g.fillRect(-9, 10, 6, 12 + step * 3);
  g.fillRect(3, 10, 6, 12 - step * 3);

  const bg = g.createLinearGradient(-16, 0, 16, 0);
  bg.addColorStop(0, wood3);
  bg.addColorStop(0.35, wood1);
  bg.addColorStop(0.65, wood2);
  bg.addColorStop(1, wood3);
  g.fillStyle = bg;
  rrect(g, -16, -20, 32, 36, 9);
  g.fill();

  g.strokeStyle = "rgba(20,10,4,0.6)";
  g.lineWidth = 1;
  for (const gy of [-12, -3, 6, 14]) {
    g.beginPath();
    g.moveTo(-14, gy);
    g.bezierCurveTo(-6, gy + 2, 6, gy - 2, 14, gy);
    g.stroke();
  }

  g.fillStyle = "#d9a866";
  g.beginPath();
  g.ellipse(0, -20, 16, 6, 0, 0, TAU);
  g.fill();
  g.strokeStyle = "#8a5a2e";
  g.lineWidth = 1.2;
  g.beginPath();
  g.ellipse(0, -20, 11, 3.6, 0, 0, TAU);
  g.stroke();
  g.beginPath();
  g.ellipse(0, -20, 6, 2, 0, 0, TAU);
  g.stroke();

  g.fillStyle = "#f3ecdc";
  g.beginPath();
  g.ellipse(-6, -6, 5.2, 6, 0, 0, TAU);
  g.fill();
  g.beginPath();
  g.ellipse(6, -6, 5.2, 6, 0, 0, TAU);
  g.fill();
  g.fillStyle = aggressive ? "#d10000" : alert ? "#c06000" : "#4a0000";
  g.beginPath();
  g.arc(-6 + lx * 1.8, -6 + ly * 1.8, 2.8, 0, TAU);
  g.fill();
  g.beginPath();
  g.arc(6 + lx * 1.8, -6 + ly * 1.8, 2.8, 0, TAU);
  g.fill();
  g.fillStyle = "#000";
  g.beginPath();
  g.arc(-6 + lx * 2.2, -6 + ly * 2.2, 1.2, 0, TAU);
  g.fill();
  g.beginPath();
  g.arc(6 + lx * 2.2, -6 + ly * 2.2, 1.2, 0, TAU);
  g.fill();

  g.strokeStyle = "#120803";
  g.lineWidth = 2.4;
  g.lineCap = "round";
  g.beginPath();
  g.moveTo(-12, -14);
  g.lineTo(-2, -10);
  g.moveTo(12, -14);
  g.lineTo(2, -10);
  g.stroke();

  const mh = 3 + mouth * 7;
  g.fillStyle = "#120304";
  g.beginPath();
  g.ellipse(0, 6, 9, mh, 0, 0, TAU);
  g.fill();
  g.fillStyle = "#efe4c8";
  for (let i = -2; i <= 2; i++) {
    const tx = i * 2.8;
    g.beginPath();
    g.moveTo(tx - 1.1, 6 - mh + 0.4);
    g.lineTo(tx + 1.1, 6 - mh + 0.4);
    g.lineTo(tx, 6 - mh + 3 + mouth * 2);
    g.closePath();
    g.fill();
  }

  g.strokeStyle = wood3;
  g.lineWidth = 5;
  g.beginPath();
  g.moveTo(-14, -8);
  g.lineTo(-20, 4);
  g.stroke();
  g.beginPath();
  g.moveTo(14, -8);
  g.lineTo(16, 0);
  g.stroke();

  g.save();
  g.translate(16, 0);
  g.rotate(swing);
  g.fillStyle = "#2a1608";
  g.fillRect(-2.2, -8, 4.4, 10);
  g.fillStyle = "#d8c396";
  rrect(g, -4.5, -33, 9, 27, 4);
  g.fill();
  g.fillStyle = "#5a0000";
  g.beginPath();
  g.arc(-1.5, -23, 1.6, 0, TAU);
  g.arc(2, -28, 1.2, 0, TAU);
  g.fill();
  g.restore();

  g.fillStyle = "#5a3418";
  g.beginPath();
  g.arc(16, 0, 3.6, 0, TAU);
  g.fill();
  g.restore();
}

function drawPlayer(g: CanvasRenderingContext2D, e: GameEngine, t: number) {
  const x = e.px * TILE;
  const y = e.py * TILE;
  g.fillStyle = "rgba(0,0,0,0.45)";
  g.beginPath();
  g.ellipse(x + 2, y + 3, 10, 8, 0, 0, TAU);
  g.fill();

  const blink = e.invuln > 0 && Math.floor(t * 12) % 2 === 0;
  if (blink) g.globalAlpha = 0.3;
  g.save();
  g.translate(x, y);
  g.rotate(e.facing);
  if (e.crouching) g.scale(0.85, 0.85);
  g.fillStyle = "#2a2c33";
  rrect(g, 4, -3.5, 17, 7, 2.5);
  g.fill();
  g.fillStyle = e.lightOn && e.blackout <= 0 ? "#fff1b8" : "#555";
  g.beginPath();
  g.arc(21, 0, 3, 0, TAU);
  g.fill();
  g.fillStyle = e.crouching ? "#243040" : "#2d3b4f";
  g.beginPath();
  g.ellipse(0, 0, 8.5, 11.5, 0, 0, TAU);
  g.fill();
  g.strokeStyle = "#18202c";
  g.lineWidth = 1.5;
  g.stroke();
  g.fillStyle = "#d7b28e";
  g.beginPath();
  g.arc(-1, 0, 6.2, 0, TAU);
  g.fill();
  g.fillStyle = "#1b1210";
  g.beginPath();
  g.arc(-3.5, 0, 4.4, 0, TAU);
  g.fill();
  g.restore();
  g.globalAlpha = 1;
}

function drawEyes(g: CanvasRenderingContext2D, x: number, y: number, a: number, rgb: string) {
  for (const ox of [-7.2, 7.2]) {
    const ex = x + ox;
    const ey = y - 7.2;
    radialGlow(g, ex, ey, 15, rgb, 0.7 * a);
    g.fillStyle = `rgba(255,220,210,${a})`;
    g.beginPath();
    g.arc(ex, ey, 1.3, 0, TAU);
    g.fill();
  }
}

// ---------- renderer ----------

export class Renderer {
  private ctx: CanvasRenderingContext2D;
  private dark = document.createElement("canvas");
  private dctx: CanvasRenderingContext2D;
  /** vignette + scanlines, baked once per resize instead of repainted every frame */
  private overlay = document.createElement("canvas");
  private octx: CanvasRenderingContext2D;
  private w = 0;
  private h = 0;
  private dpr = 1;
  /** light falloff is smooth, so the mask is composited at reduced resolution */
  private maskScale = 0.4;
  private floorPat: CanvasPattern | null;
  private wallPat: CanvasPattern | null;
  private grainPat: CanvasPattern | null;
  private lightCache = new Map<string, Pt[]>();
  private cacheVersion = -1;
  private visibleLamps: GameEngine["lamps"] = [];
  /** Chunk-based static terrain cache: 8x8 tile offscreen canvases */
  private readonly chunkSize = 8;
  private chunkCache = new Map<string, HTMLCanvasElement>();
  private chunkMaze: MazeData | null = null;

  constructor(private canvas: HTMLCanvasElement) {
    const ctx = canvas.getContext("2d");
    const dctx = this.dark.getContext("2d");
    const octx = this.overlay.getContext("2d");
    if (!ctx || !dctx || !octx) throw new Error("2D canvas is not supported in this browser");
    this.ctx = ctx;
    this.dctx = dctx;
    this.octx = octx;
    this.floorPat = tilePattern(ctx, paintFloor);
    this.wallPat = tilePattern(ctx, paintWall);
    this.grainPat = grainPattern(ctx);
  }

  resize(w: number, h: number) {
    this.w = w;
    this.h = h;
    const isMobileLike = w < 900 || h < 900;
    this.dpr = Math.min(window.devicePixelRatio || 1, isMobileLike ? 1.0 : 1.25);
    this.maskScale = isMobileLike ? 0.35 : 0.45;
    this.canvas.width = Math.max(1, Math.round(w * this.dpr));
    this.canvas.height = Math.max(1, Math.round(h * this.dpr));
    this.dark.width = Math.max(1, Math.round(this.canvas.width * this.maskScale));
    this.dark.height = Math.max(1, Math.round(this.canvas.height * this.maskScale));
    this.overlay.width = this.canvas.width;
    this.overlay.height = this.canvas.height;

    const og = this.octx;
    og.setTransform(this.dpr, 0, 0, this.dpr, 0, 0);
    og.clearRect(0, 0, w, h);
    const vr = Math.hypot(w / 2, h / 2);
    if (vr > 0) {
      const vg = og.createRadialGradient(w / 2, h / 2, vr * 0.35, w / 2, h / 2, vr);
      vg.addColorStop(0, "rgba(0,0,0,0)");
      vg.addColorStop(1, "rgba(0,0,0,0.88)");
      og.fillStyle = vg;
      og.fillRect(0, 0, w, h);
    }
    const scan = scanPattern(og);
    if (scan) {
      og.fillStyle = scan;
      og.fillRect(0, 0, w, h);
    }
    if (this.grainPat) {
      og.globalAlpha = 0.045;
      og.fillStyle = this.grainPat;
      og.fillRect(0, 0, w, h);
      og.globalAlpha = 1;
    }
  }

  /** Render an 8x8 tile chunk once into an offscreen canvas. */
  private getChunk(maze: MazeData, cx: number, cy: number): HTMLCanvasElement {
    const key = `${cx},${cy}`;
    const existing = this.chunkCache.get(key);
    if (existing) return existing;

    const cs = this.chunkSize;
    const { cols, rows, walls } = maze;
    const cStart = cx * cs;
    const rStart = cy * cs;
    const cEnd = Math.min(cols, cStart + cs);
    const rEnd = Math.min(rows, rStart + cs);
    const cw = Math.max(1, (cEnd - cStart) * TILE);
    const ch = Math.max(1, (rEnd - rStart) * TILE);

    const canvas = document.createElement("canvas");
    canvas.width = cw;
    canvas.height = ch;
    const g = canvas.getContext("2d");
    if (g) {
      g.fillStyle = this.floorPat ?? "#111";
      g.fillRect(0, 0, cw, ch);
      g.fillStyle = this.wallPat ?? "#222";
      for (let r = rStart; r < rEnd; r++) {
        const rowOff = r * cols;
        const ry = (r - rStart) * TILE;
        for (let c = cStart; c < cEnd; c++) {
          if (walls[rowOff + c] === 1) {
            g.fillRect((c - cStart) * TILE, ry, TILE, TILE);
          }
        }
      }
    }
    this.chunkCache.set(key, canvas);
    return canvas;
  }

  /** Static lamp / generator light polygons, re-cast only when a door changes the grid. */
  private staticLight(e: GameEngine, key: string, x: number, y: number, range: number): Pt[] {
    const hit = this.lightCache.get(key);
    if (hit) return hit;
    const poly = castFan(e.maze, e.navWalls, x, y, 0, TAU, 40, range);
    this.lightCache.set(key, poly);
    return poly;
  }

  draw(e: GameEngine, t: number) {
    const ctx = this.ctx;
    const { w, h, dpr } = this;
    if (!w || !h) return;
    const { cols, rows } = e.maze;

    if (this.cacheVersion !== e.doorsOpened) {
      this.lightCache.clear();
      this.cacheVersion = e.doorsOpened;
    }
    if (this.chunkMaze !== e.maze) {
      this.chunkCache.clear();
      this.chunkMaze = e.maze;
    }

    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.globalCompositeOperation = "source-over";
    ctx.globalAlpha = 1;
    ctx.fillStyle = "#030202";
    ctx.fillRect(0, 0, w, h);

    const pX = e.px * TILE;
    const pY = e.py * TILE;
    const sh = e.shake;
    const camX = pX - w / 2 + (sh > 0 ? (Math.random() - 0.5) * sh * 16 : 0);
    const camY = pY - h / 2 + (sh > 0 ? (Math.random() - 0.5) * sh * 16 : 0);
    const inView = (x: number, y: number, pad: number) =>
      x * TILE > camX - pad && x * TILE < camX + w + pad && y * TILE > camY - pad && y * TILE < camY + h + pad;

    // ---- world layer ----
    ctx.save();
    ctx.translate(-camX, -camY);

    const cs = this.chunkSize;
    const maxChunkX = Math.max(0, Math.ceil(cols / cs) - 1);
    const maxChunkY = Math.max(0, Math.ceil(rows / cs) - 1);
    const chX0 = Math.max(0, Math.floor(camX / (cs * TILE)));
    const chX1 = Math.min(maxChunkX, Math.floor((camX + w) / (cs * TILE)));
    const chY0 = Math.max(0, Math.floor(camY / (cs * TILE)));
    const chY1 = Math.min(maxChunkY, Math.floor((camY + h) / (cs * TILE)));

    for (let cy = chY0; cy <= chY1; cy++) {
      for (let cx = chX0; cx <= chX1; cx++) {
        const chunk = this.getChunk(e.maze, cx, cy);
        ctx.drawImage(chunk, cx * cs * TILE, cy * cs * TILE);
      }
    }

    // Preload at most 1 adjacent off-screen chunk per frame to prevent stutter/pop-in
    let preloaded = false;
    const px0 = Math.max(0, chX0 - 1);
    const px1 = Math.min(maxChunkX, chX1 + 1);
    const py0 = Math.max(0, chY0 - 1);
    const py1 = Math.min(maxChunkY, chY1 + 1);
    for (let cy = py0; cy <= py1 && !preloaded; cy++) {
      for (let cx = px0; cx <= px1 && !preloaded; cx++) {
        if (cx >= chX0 && cx <= chX1 && cy >= chY0 && cy <= chY1) continue;
        const key = `${cx},${cy}`;
        if (!this.chunkCache.has(key)) {
          this.getChunk(e.maze, cx, cy);
          preloaded = true;
        }
      }
    }

    // Evict distant chunks to keep mobile memory bounded
    if (this.chunkCache.size > 36) {
      const keepPad = 2;
      for (const key of this.chunkCache.keys()) {
        const [sx, sy] = key.split(",");
        const kx = Number(sx);
        const ky = Number(sy);
        if (kx < chX0 - keepPad || kx > chX1 + keepPad || ky < chY0 - keepPad || ky > chY1 + keepPad) {
          this.chunkCache.delete(key);
        }
      }
    }

    for (const d of e.decals) {
      if (!inView(d.x, d.y, 60)) continue;
      ctx.fillStyle = "rgba(80,4,8,0.7)";
      ctx.beginPath();
      ctx.ellipse(d.x * TILE, d.y * TILE, d.r, d.r * 0.6, d.rot, 0, TAU);
      ctx.fill();
      ctx.fillStyle = "rgba(45,0,4,0.6)";
      ctx.beginPath();
      ctx.ellipse(d.x * TILE + 3, d.y * TILE - 2, d.r * 0.5, d.r * 0.3, d.rot, 0, TAU);
      ctx.fill();
    }

    // wall lamps (fixture only; the light itself is added to the mask)
    for (const l of e.lamps) {
      if (!inView(l.x, l.y, 40)) continue;
      const x = l.x * TILE;
      const y = l.y * TILE;
      ctx.fillStyle = "#2a2622";
      ctx.fillRect(x - 5, y - 22, 10, 8);
      ctx.fillStyle = l.intensity > 0.1 ? `rgba(255,214,150,${0.35 + l.intensity * 0.65})` : "#3a3630";
      ctx.beginPath();
      ctx.arc(x, y - 12, 4.5, 0, TAU);
      ctx.fill();
    }

    drawExit(ctx, e, t);
    for (const n of e.noiseObjects) if (inView(n.x, n.y, 40)) drawNoiseObject(ctx, n);
    for (const l of e.lockers) {
      if (!inView(l.x, l.y, 60)) continue;
      drawLocker(ctx, l, e.hidden && e.lockers[e.hideIndex] === l, t);
    }
    for (const gen of e.generators) if (inView(gen.x, gen.y, 60)) drawGenerator(ctx, gen, t);
    for (const d of e.doors) if (inView(d.x, d.y, 70)) drawDoor(ctx, d, t);

    const pick = (items: Pickup[], fn: (g: CanvasRenderingContext2D, x: number, y: number, t: number) => void) => {
      for (const p of items) {
        if (p.taken || !inView(p.x, p.y, 40)) continue;
        fn(ctx, p.x * TILE, p.y * TILE, t);
      }
    };
    pick(e.keyItems, drawKey);
    pick(e.rustyItems, drawRustyKey);
    pick(e.fuseItems, drawFuse);
    pick(e.cellItems, drawCell);
    pick(e.shardItems, drawShard);

    for (const m of e.monsters) if (inView(m.x, m.y, 80)) drawMonster(ctx, m, e, t);
    if (!e.hidden) drawPlayer(ctx, e, t);
    ctx.restore();

    // ---- darkness mask ----
    const lowBattery = e.battery < 25;
    const battMul = 0.55 + 0.45 * clamp(e.battery / 100, 0, 1);
    const flick =
      1 +
      Math.sin(t * 37) * 0.015 +
      Math.sin(t * 13) * 0.02 +
      (lowBattery && Math.random() < 0.08 ? -0.35 : 0);
    const beamOn = e.lightOn && !e.hidden;
    const coneRange = e.cfg.flashRange * battMul * (e.blackout > 0 ? 0.35 : 1) * flick;
    const ambRange = e.hidden ? 0.95 : AMBIENT_RANGE * (e.blackout > 0 ? 0.6 : 1);
    const cone = beamOn
      ? castFan(e.maze, e.navWalls, e.px, e.py, e.facing - CONE_HALF, e.facing + CONE_HALF, 56, coneRange)
      : null;
    const ambient = castFan(e.maze, e.navWalls, e.px, e.py, 0, TAU, 56, ambRange);
    const sx = pX - camX;
    const sy = pY - camY;

    const dk = this.dark;
    const dg = this.dctx;
    dg.setTransform(1, 0, 0, 1, 0, 0);
    dg.globalCompositeOperation = "source-over";
    dg.clearRect(0, 0, dk.width, dk.height);
    dg.fillStyle = e.blackout > 0 ? "rgba(0,0,0,0.99)" : "rgba(0,0,0,0.972)";
    dg.fillRect(0, 0, dk.width, dk.height);
    dg.setTransform(dpr * this.maskScale, 0, 0, dpr * this.maskScale, 0, 0);
    dg.globalCompositeOperation = "destination-out";
    if (cone) lightPoly(dg, cone, camX, camY, sx, sy, coneRange * TILE, "0,0,0", 0.8 + 0.2 * battMul);
    lightPoly(dg, ambient, camX, camY, sx, sy, ambRange * TILE, "0,0,0", 1);

    const visibleLamps = this.visibleLamps;
    visibleLamps.length = 0;
    for (let i = 0; i < e.lamps.length; i++) {
      const l = e.lamps[i];
      if (l.intensity > 0.05 && inView(l.x, l.y, LAMP_RANGE * TILE)) visibleLamps.push(l);
    }
    for (const l of visibleLamps) {
      const poly = this.staticLight(e, `l${l.x},${l.y}`, l.x, l.y, LAMP_RANGE);
      lightPoly(dg, poly, camX, camY, l.x * TILE - camX, l.y * TILE - camY, LAMP_RANGE * TILE, "0,0,0", l.intensity * 0.95);
    }
    for (const g of e.generators) {
      if (!g.powered || !inView(g.x, g.y, 3 * TILE)) continue;
      const poly = this.staticLight(e, `g${g.tile}`, g.x, g.y, 2.4);
      lightPoly(dg, poly, camX, camY, g.x * TILE - camX, g.y * TILE - camY, 2.4 * TILE, "0,0,0", 0.8);
    }

    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.globalCompositeOperation = "source-over";
    ctx.drawImage(dk, 0, 0, this.canvas.width, this.canvas.height);

    // coloured light tints
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.globalCompositeOperation = "screen";
    if (cone) lightPoly(ctx, cone, camX, camY, sx, sy, coneRange * TILE, "255,170,90", 0.16);
    for (const l of visibleLamps) {
      const poly = this.staticLight(e, `l${l.x},${l.y}`, l.x, l.y, LAMP_RANGE);
      lightPoly(ctx, poly, camX, camY, l.x * TILE - camX, l.y * TILE - camY, LAMP_RANGE * TILE, "255,190,120", l.intensity * 0.13);
    }
    ctx.globalCompositeOperation = "source-over";

    // ---- glows that pierce the dark ----
    ctx.save();
    ctx.translate(-camX, -camY);
    ctx.globalCompositeOperation = "lighter";

    for (const m of e.monsters) {
      const d = Math.hypot(m.x - e.px, m.y - e.py);
      if (d < 10) {
        let a = (1 - d / 10) * (0.6 + 0.4 * Math.sin(t * 5 + m.phase));
        if (m.stunned > 0) a *= 0.4;
        if (m.state === "chase") a = Math.min(1, a * 1.5);
        const rgb = m.state === "chase" ? "255,20,20" : m.state === "patrol" ? "200,30,20" : "255,140,20";
        drawEyes(ctx, m.x * TILE, m.y * TILE, Math.max(0, a), rgb);
      }
      if (m.alertFlash > 0) {
        const p = 1 - m.alertFlash;
        ctx.strokeStyle = `rgba(255,40,40,${m.alertFlash * 0.8})`;
        ctx.lineWidth = 3;
        ctx.beginPath();
        ctx.arc(m.x * TILE, m.y * TILE, 20 + p * 60, 0, TAU);
        ctx.stroke();
        ctx.fillStyle = `rgba(255,70,50,${m.alertFlash})`;
        ctx.font = "bold 26px monospace";
        ctx.textAlign = "center";
        ctx.fillText("!", m.x * TILE, m.y * TILE - 44 - p * 10);
      }
    }

    const glimmer = (items: Pickup[], range: number, rgb: string, peak: number, r: number) => {
      for (const p of items) {
        if (p.taken) continue;
        const d = Math.hypot(p.x - e.px, p.y - e.py);
        if (d < range) radialGlow(ctx, p.x * TILE, p.y * TILE, r, rgb, (1 - d / range) * peak);
      }
    };
    glimmer(e.keyItems, 5, "255,200,90", 0.45, 22);
    glimmer(e.rustyItems, 5, "255,130,40", 0.45, 22);
    glimmer(e.fuseItems, 4.5, "230,220,160", 0.4, 20);
    glimmer(e.cellItems, 4.5, "90,255,150", 0.4, 20);
    glimmer(e.shardItems, 4, "160,220,255", 0.35, 16);

    for (const g of e.generators) {
      const d = Math.hypot(g.x - e.px, g.y - e.py);
      if (d > 8) continue;
      const a = (1 - d / 8) * (g.powered ? 0.5 + 0.2 * Math.sin(t * 6) : 0.22 + 0.12 * Math.sin(t * 2));
      radialGlow(ctx, g.x * TILE, g.y * TILE, 46, g.powered ? "120,255,170" : "255,90,60", a);
      if (g.sparkT > 0 || g.startFlash > 0) {
        radialGlow(ctx, g.x * TILE, g.y * TILE - 8, 60, "255,220,150", Math.max(g.sparkT, g.startFlash) * 0.8);
      }
    }
    for (const d of e.doors) {
      if (!d.locked) continue;
      const dist = Math.hypot(d.x - e.px, d.y - e.py);
      if (dist < 6) radialGlow(ctx, d.x * TILE, d.y * TILE, 30, "255,60,30", (1 - dist / 6) * 0.4);
    }
    for (const l of e.lockers) {
      const dist = Math.hypot(l.x - e.px, l.y - e.py);
      if (dist < 4) radialGlow(ctx, l.x * TILE, l.y * TILE, 26, "90,200,220", (1 - dist / 4) * 0.22);
    }

    // noise rings: sound made visible
    for (const r of e.rings) {
      const a = r.life * r.strength * 0.5;
      if (a <= 0.01) continue;
      ctx.strokeStyle = `rgba(255,${Math.round(200 - r.strength * 140)},80,${a})`;
      ctx.lineWidth = 2 + r.strength * 2;
      ctx.beginPath();
      ctx.arc(r.x * TILE, r.y * TILE, r.r * TILE, 0, TAU);
      ctx.stroke();
    }

    for (const p of e.particles) {
      const a = clamp(p.life / p.maxLife, 0, 1);
      ctx.globalAlpha = a;
      ctx.fillStyle = p.color;
      ctx.beginPath();
      ctx.arc(p.x * TILE, p.y * TILE, p.size, 0, TAU);
      ctx.fill();
    }
    ctx.globalAlpha = 1;

    const ed = Math.hypot(e.exitX - e.px, e.exitY - e.py);
    if (e.exitOpen) {
      const a = Math.max(0, 1 - ed / 10) * (0.6 + 0.4 * Math.sin(t * 4));
      radialGlow(ctx, e.exitX * TILE, e.exitY * TILE, 70, "120,255,160", a * 0.7);
    } else if (ed < 4) {
      radialGlow(ctx, e.exitX * TILE, e.exitY * TILE, 40, "255,40,40", (1 - ed / 4) * 0.3);
    }
    ctx.restore();

    // ---- locker slats when hidden ----
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.globalCompositeOperation = "source-over";
    if (e.hidden) {
      const sway = Math.sin(t * 1.1) * 3;
      ctx.fillStyle = "rgba(0,0,0,0.9)";
      for (let y = -30; y < h + 30; y += 30) {
        ctx.fillRect(0, y + sway, w, 19);
      }
      const grd = ctx.createLinearGradient(0, 0, 0, h);
      grd.addColorStop(0, "rgba(0,0,0,0.85)");
      grd.addColorStop(0.5, "rgba(0,0,0,0.15)");
      grd.addColorStop(1, "rgba(0,0,0,0.85)");
      ctx.fillStyle = grd;
      ctx.fillRect(0, 0, w, h);
    }

    // ---- post effects ----
    ctx.globalAlpha = 1;
    const cx = w / 2;
    const cy = h / 2;
    const vr = Math.hypot(cx, cy);

    if (e.danger > 0.02) {
      const pulse = 0.65 + 0.35 * Math.sin(t * (2.5 + e.danger * 7));
      const rg = ctx.createRadialGradient(cx, cy, vr * 0.2, cx, cy, vr);
      rg.addColorStop(0, "rgba(120,0,0,0)");
      rg.addColorStop(1, "rgba(150,0,0,0.9)");
      ctx.globalAlpha = Math.min(1, e.danger * pulse * 0.9);
      ctx.fillStyle = rg;
      ctx.fillRect(0, 0, w, h);
      ctx.globalAlpha = 1;
    }

    if (e.surge > 0) {
      ctx.fillStyle = `rgba(180,220,255,${Math.min(0.22, e.surge * 0.16)})`;
      ctx.fillRect(0, 0, w, h);
    }
    if (e.blackout > 0) {
      ctx.fillStyle = "rgba(0,0,0,0.3)";
      ctx.fillRect(0, 0, w, h);
    }

    // baked vignette + scanlines + subtle grain in a single composite
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.globalAlpha = 1;
    ctx.drawImage(this.overlay, 0, 0);
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);

    // exit compass once the way out is open
    if (e.exitOpen && ed > 2.5) {
      const ang = Math.atan2(e.exitY - e.py, e.exitX - e.px);
      const rad = Math.min(w, h) * 0.34;
      const ax = cx + Math.cos(ang) * rad;
      const ay = cy + Math.sin(ang) * rad;
      const pulse = 0.55 + 0.45 * Math.sin(t * 4);
      ctx.save();
      ctx.translate(ax, ay);
      ctx.rotate(ang);
      ctx.fillStyle = `rgba(130,255,175,${0.35 + pulse * 0.45})`;
      ctx.beginPath();
      ctx.moveTo(13, 0);
      ctx.lineTo(-7, -8);
      ctx.lineTo(-3, 0);
      ctx.lineTo(-7, 8);
      ctx.closePath();
      ctx.fill();
      ctx.restore();
      ctx.fillStyle = `rgba(150,255,190,${0.4 + pulse * 0.3})`;
      ctx.font = "10px monospace";
      ctx.textAlign = "center";
      ctx.fillText(`${Math.round(ed)}m`, ax, ay + 22);
    }

  }
}
