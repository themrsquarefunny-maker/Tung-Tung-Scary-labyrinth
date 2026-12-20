// Procedural Web Audio: everything is synthesized, nothing is downloaded.

let ctx: AudioContext | null = null;
let master: GainNode | null = null;
let noiseBuf: AudioBuffer | null = null;
let droneNodes: AudioNode[] = [];
let tensionGain: GainNode | null = null;
let humGain: GainNode | null = null;
let muted = false;
const VOLUME = 0.7;

export function initAudio(): void {
  if (!ctx) {
    const AC =
      window.AudioContext ??
      (window as unknown as { webkitAudioContext?: typeof AudioContext }).webkitAudioContext;
    if (!AC) return;
    ctx = new AC();
    master = ctx.createGain();
    master.gain.value = muted ? 0 : VOLUME;
    master.connect(ctx.destination);
  }
  if (ctx.state === "suspended") void ctx.resume();
}

export function isMuted(): boolean {
  return muted;
}

export function setMuted(v: boolean): void {
  muted = v;
  if (ctx && master) master.gain.setTargetAtTime(v ? 0 : VOLUME, ctx.currentTime, 0.05);
}

function out(): { c: AudioContext; m: GainNode } | null {
  return ctx && master ? { c: ctx, m: master } : null;
}

function getNoise(c: AudioContext): AudioBuffer {
  if (!noiseBuf) {
    noiseBuf = c.createBuffer(1, c.sampleRate * 2, c.sampleRate);
    const d = noiseBuf.getChannelData(0);
    for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
  }
  return noiseBuf;
}

/** Routes a node to the master bus, optionally panned (-1 left .. 1 right). */
function route(node: AudioNode, c: AudioContext, m: GainNode, pan: number) {
  if (pan !== 0 && typeof c.createStereoPanner === "function") {
    const p = c.createStereoPanner();
    p.pan.value = Math.max(-1, Math.min(1, pan));
    node.connect(p);
    p.connect(m);
  } else {
    node.connect(m);
  }
}

function tone(
  freq: number,
  dur: number,
  type: OscillatorType,
  vol: number,
  delay = 0,
  freqEnd?: number,
  pan = 0,
): void {
  const o = out();
  if (!o) return;
  const { c, m } = o;
  const t = c.currentTime + delay;
  const osc = c.createOscillator();
  const g = c.createGain();
  osc.type = type;
  osc.frequency.setValueAtTime(freq, t);
  if (freqEnd) osc.frequency.exponentialRampToValueAtTime(Math.max(1, freqEnd), t + dur);
  g.gain.setValueAtTime(0.0001, t);
  g.gain.exponentialRampToValueAtTime(Math.max(0.0002, vol), t + 0.02);
  g.gain.exponentialRampToValueAtTime(0.0001, t + dur);
  osc.connect(g);
  route(g, c, m, pan);
  osc.start(t);
  osc.stop(t + dur + 0.05);
}

function burst(
  dur: number,
  type: BiquadFilterType,
  freq: number,
  q: number,
  vol: number,
  delay = 0,
  freqEnd?: number,
  pan = 0,
): void {
  const o = out();
  if (!o) return;
  const { c, m } = o;
  const t = c.currentTime + delay;
  const src = c.createBufferSource();
  src.buffer = getNoise(c);
  const f = c.createBiquadFilter();
  f.type = type;
  f.frequency.setValueAtTime(freq, t);
  f.Q.value = q;
  if (freqEnd) f.frequency.exponentialRampToValueAtTime(Math.max(20, freqEnd), t + dur);
  const g = c.createGain();
  g.gain.setValueAtTime(Math.max(0.0002, vol), t);
  g.gain.exponentialRampToValueAtTime(0.0001, t + dur);
  src.connect(f);
  f.connect(g);
  route(g, c, m, pan);
  src.start(t, Math.random() * 1.4, dur + 0.05);
}

// ---------- one-shots ----------

/** Wooden "tung tung" knock, panned toward the monster. */
export function playKnock(v = 1, pan = 0): void {
  burst(0.09, "bandpass", 900, 7, 0.5 * v, 0, undefined, pan);
  tone(160, 0.14, "sine", 0.6 * v, 0, 70, pan);
  burst(0.09, "bandpass", 900, 7, 0.4 * v, 0.2, undefined, pan);
  tone(150, 0.14, "sine", 0.5 * v, 0.2, 65, pan);
}

export function playChime(): void {
  tone(880, 0.5, "sine", 0.18);
  tone(1320, 0.7, "sine", 0.12, 0.09);
}

export function playShard(): void {
  tone(1400, 0.18, "triangle", 0.12, 0, 2600);
}

export function playRustyKey(): void {
  tone(520, 0.3, "triangle", 0.14, 0, 700);
  burst(0.25, "bandpass", 2600, 9, 0.16, 0.05);
}

export function playFusePickup(): void {
  tone(300, 0.12, "square", 0.08);
  tone(600, 0.2, "triangle", 0.1, 0.08);
}

export function playBattery(): void {
  tone(420, 0.1, "square", 0.07);
  tone(840, 0.22, "sine", 0.11, 0.07, 1200);
}

export function playScream(pan = 0): void {
  tone(900, 0.8, "sawtooth", 0.18, 0, 160, pan);
  burst(0.8, "bandpass", 1400, 1.2, 0.35, 0, 300, pan);
}

export function playAlert(pan = 0): void {
  tone(1200, 0.16, "square", 0.1, 0, 1500, pan);
  tone(300, 0.5, "sawtooth", 0.16, 0.05, 120, pan);
  burst(0.45, "highpass", 900, 1, 0.2, 0.02, 2400, pan);
}

export function playHeartbeat(v = 1): void {
  tone(58, 0.2, "sine", 0.7 * v, 0, 40);
  tone(50, 0.18, "sine", 0.55 * v, 0.22, 36);
}

export function playOpen(): void {
  tone(180, 0.4, "square", 0.05);
  tone(360, 0.9, "triangle", 0.16, 0.25);
  tone(540, 1.2, "sine", 0.1, 0.5);
}

export function playCreak(pan = 0): void {
  tone(160 + Math.random() * 120, 1.6, "sawtooth", 0.035, 0, 70 + Math.random() * 40, pan);
}

export function playWin(): void {
  [330, 392, 494, 660].forEach((f, i) => tone(f, 0.5, "triangle", 0.18, i * 0.14));
}

export function playGameOver(): void {
  tone(220, 1.6, "sawtooth", 0.18, 0, 55);
  tone(110, 2, "sine", 0.35, 0.2, 40);
}

// ---------- new survival-horror sounds ----------

export function playFlashlightClick(on: boolean): void {
  burst(0.045, "highpass", on ? 2600 : 1800, 3, 0.22);
  tone(on ? 900 : 500, 0.05, "square", 0.05);
}

export function playBatteryDead(): void {
  burst(0.09, "bandpass", 700, 5, 0.18);
  tone(220, 0.35, "sawtooth", 0.06, 0.03, 90);
}

export function playDoorUnlock(): void {
  burst(0.12, "bandpass", 1800, 8, 0.3);
  tone(240, 0.16, "square", 0.09, 0.05, 160);
  burst(0.5, "lowpass", 700, 1, 0.22, 0.16, 220);
  tone(120, 0.9, "sawtooth", 0.05, 0.2, 70);
}

export function playDoorLocked(): void {
  burst(0.08, "bandpass", 420, 6, 0.3);
  burst(0.08, "bandpass", 380, 6, 0.24, 0.13);
}

export function playGlass(pan = 0): void {
  burst(0.5, "highpass", 3200, 1, 0.4, 0, 1600, pan);
  for (let i = 0; i < 6; i++) {
    tone(1800 + Math.random() * 2600, 0.16, "triangle", 0.07, Math.random() * 0.35, undefined, pan);
  }
}

export function playCans(pan = 0): void {
  for (let i = 0; i < 5; i++) {
    burst(0.1, "bandpass", 700 + Math.random() * 900, 9, 0.3, i * 0.09 + Math.random() * 0.05, undefined, pan);
  }
}

export function playPlanks(pan = 0): void {
  tone(190, 0.7, "sawtooth", 0.09, 0, 90, pan);
  burst(0.35, "bandpass", 500, 4, 0.24, 0, 260, pan);
}

export function playFuseInstall(): void {
  burst(0.07, "bandpass", 2200, 8, 0.24);
  tone(160, 0.12, "square", 0.08, 0.06);
  burst(0.3, "highpass", 3000, 1, 0.2, 0.14, 900);
}

export function playGeneratorStart(): void {
  // pull-cord sputter, then catching
  for (let i = 0; i < 4; i++) {
    tone(70 + i * 8, 0.18, "sawtooth", 0.12, i * 0.22, 45);
    burst(0.14, "lowpass", 500, 2, 0.18, i * 0.22);
  }
  tone(58, 1.4, "sawtooth", 0.14, 0.9, 62);
  burst(0.7, "highpass", 2400, 1, 0.22, 0.86, 700);
  tone(880, 0.5, "sine", 0.07, 1.0, 1320);
}

export function playPowerUp(): void {
  tone(120, 1.2, "sawtooth", 0.1, 0, 240);
  [523, 659, 784].forEach((f, i) => tone(f, 0.6, "sine", 0.12, 0.3 + i * 0.12));
  burst(0.6, "highpass", 2000, 1, 0.16, 0.2, 600);
}

export function playHide(entering: boolean): void {
  burst(0.28, "lowpass", entering ? 900 : 600, 1, 0.24, 0, entering ? 220 : 900);
  tone(entering ? 150 : 110, 0.3, "sine", 0.1, 0.05, entering ? 70 : 150);
}

export function playBreath(): void {
  burst(0.55, "bandpass", 620, 1.4, 0.09, 0, 380);
}

export function playWhisper(pan = 0): void {
  for (let i = 0; i < 3; i++) {
    burst(0.5 + Math.random() * 0.4, "bandpass", 900 + Math.random() * 1400, 6, 0.07, i * 0.3, 600, pan);
  }
}

export function playDistantScream(pan = 0): void {
  tone(620, 1.5, "sawtooth", 0.07, 0, 180, pan);
  burst(1.4, "bandpass", 900, 2, 0.1, 0.05, 260, pan);
}

export function playSlam(pan = 0): void {
  tone(90, 0.5, "sine", 0.4, 0, 40, pan);
  burst(0.35, "lowpass", 900, 1, 0.32, 0, 180, pan);
}

export function playRats(pan = 0): void {
  for (let i = 0; i < 8; i++) {
    burst(0.05, "highpass", 3800, 2, 0.07, i * 0.06 + Math.random() * 0.04, undefined, pan);
  }
}

export function playSurge(): void {
  tone(60, 0.9, "sawtooth", 0.14, 0, 180);
  burst(0.5, "highpass", 1800, 1, 0.2, 0, 5200);
}

// ---------- continuous layers ----------

/** Low wobbling drone plus tension and generator-hum layers, all gain-controlled live. */
export function startDrone(): void {
  if (!ctx || !master || droneNodes.length > 0) return;
  const c = ctx;

  const o1 = c.createOscillator();
  o1.type = "sawtooth";
  o1.frequency.value = 49;
  const o2 = c.createOscillator();
  o2.type = "sine";
  o2.frequency.value = 49.7;
  const o3 = c.createOscillator();
  o3.type = "triangle";
  o3.frequency.value = 73.4;
  const lp = c.createBiquadFilter();
  lp.type = "lowpass";
  lp.frequency.value = 160;
  lp.Q.value = 5;
  const lfo = c.createOscillator();
  lfo.frequency.value = 0.07;
  const lfoGain = c.createGain();
  lfoGain.gain.value = 70;
  lfo.connect(lfoGain);
  lfoGain.connect(lp.frequency);
  const g = c.createGain();
  g.gain.value = 0.09;
  o1.connect(lp);
  o2.connect(lp);
  o3.connect(lp);
  lp.connect(g);
  g.connect(master);

  // tension layer: dissonant high strings that swell when hunted
  const t1 = c.createOscillator();
  t1.type = "sawtooth";
  t1.frequency.value = 233;
  const t2 = c.createOscillator();
  t2.type = "sawtooth";
  t2.frequency.value = 246;
  const bp = c.createBiquadFilter();
  bp.type = "bandpass";
  bp.frequency.value = 900;
  bp.Q.value = 3;
  tensionGain = c.createGain();
  tensionGain.gain.value = 0;
  t1.connect(bp);
  t2.connect(bp);
  bp.connect(tensionGain);
  tensionGain.connect(master);

  // generator hum: chugging engine, volume follows proximity
  const h1 = c.createOscillator();
  h1.type = "sawtooth";
  h1.frequency.value = 57;
  const hLp = c.createBiquadFilter();
  hLp.type = "lowpass";
  hLp.frequency.value = 320;
  const chug = c.createOscillator();
  chug.type = "square";
  chug.frequency.value = 8.5;
  const chugGain = c.createGain();
  chugGain.gain.value = 0.5;
  humGain = c.createGain();
  humGain.gain.value = 0;
  chug.connect(chugGain);
  chugGain.connect(humGain.gain);
  h1.connect(hLp);
  hLp.connect(humGain);
  humGain.connect(master);

  o1.start();
  o2.start();
  o3.start();
  lfo.start();
  t1.start();
  t2.start();
  h1.start();
  chug.start();
  droneNodes = [o1, o2, o3, lfo, lfoGain, lp, g, t1, t2, bp, tensionGain, h1, hLp, chug, chugGain, humGain];
}

/** 0..1 dread level, drives the dissonant string layer. */
export function setTension(v: number): void {
  if (!ctx || !tensionGain) return;
  tensionGain.gain.setTargetAtTime(Math.max(0, Math.min(1, v)) * 0.05, ctx.currentTime, 0.4);
}

/** 0..1 proximity to a running generator. */
export function setHum(v: number): void {
  if (!ctx || !humGain) return;
  humGain.gain.setTargetAtTime(Math.max(0, Math.min(1, v)) * 0.1, ctx.currentTime, 0.25);
}

export function stopDrone(): void {
  for (const n of droneNodes) {
    try {
      if (n instanceof OscillatorNode) n.stop();
    } catch {
      /* already stopped */
    }
    n.disconnect();
  }
  droneNodes = [];
  tensionGain = null;
  humGain = null;
}
