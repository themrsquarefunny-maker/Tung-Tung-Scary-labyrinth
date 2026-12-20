import { bfsDistances, type MazeData } from "./maze";
import { buildLevel, type Decal, type NoiseKind } from "./level";
import { input } from "./input";
import * as sfx from "./audio";

export const TILE = 56;
const PLAYER_R = 0.26;
const WALK_SPEED = 3.0;
const SPRINT_MULT = 1.65;
const CROUCH_MULT = 0.48;
const CATCH_DIST = 0.6;
const PICK_DIST = 0.62;
const EXIT_DIST = 0.7;
const TAU = Math.PI * 2;

export type { Decal } from "./level";

export const LEVEL_NAMES = [
  "The Cellar",
  "Flooded Hallways",
  "Old Schoolhouse",
  "The Log Yard",
  "Nursery of Wood",
  "Sawmill Catacombs",
  "Hollow Forest",
  "The Bat Chapel",
  "Rotting Manor",
  "Tung Tung Throne",
];

export function levelName(level: number): string {
  return LEVEL_NAMES[Math.min(Math.max(level, 1), LEVEL_NAMES.length) - 1];
}

export type Difficulty = "calm" | "standard" | "nightmare";

export const DIFFICULTY_LABEL: Record<Difficulty, string> = {
  calm: "TREMBLE",
  standard: "DREAD",
  nightmare: "NIGHTMARE",
};

const DIFFICULTY_MOD: Record<Difficulty, { speed: number; sense: number; drain: number; search: number }> = {
  calm: { speed: 0.86, sense: 0.82, drain: 0.75, search: 0.7 },
  standard: { speed: 1, sense: 1, drain: 1, search: 1 },
  nightmare: { speed: 1.12, sense: 1.22, drain: 1.35, search: 1.35 },
};

export interface LevelConfig {
  level: number;
  size: number;
  monsters: number;
  monsterSpeed: number;
  hearing: number;
  sight: number;
  flashRange: number;
  keys: number;
  shards: number;
  braid: number;
  parTime: number;
  flickerChance: number;
  doors: number;
  generators: number;
  fuses: number;
  cells: number;
  lockers: number;
  noises: number;
  lamps: number;
  eventEvery: number;
  batteryDrain: number;
}

/** Difficulty curve: bigger mazes, more monsters, less light, more systems to manage. */
export function levelConfig(level: number, difficulty: Difficulty = "standard"): LevelConfig {
  const L = level - 1;
  const mod = DIFFICULTY_MOD[difficulty];
  const generators = Math.min(1 + Math.floor(L / 3), 3);
  return {
    level,
    size: Math.min(17 + L * 4, 41),
    monsters: Math.min(1 + Math.floor(L / 2), 4),
    monsterSpeed: Math.min(1.95 + L * 0.2, 3.85) * mod.speed,
    hearing: Math.min(7 + L * 1.2, 16) * mod.sense,
    sight: Math.min(5.5 + L * 0.45, 10) * mod.sense,
    flashRange: Math.max(2.1, 3.9 - L * 0.16),
    keys: Math.min(2 + level, 9),
    shards: 8 + level * 2,
    braid: Math.min(0.06 + L * 0.03, 0.35),
    parTime: Math.max(150, 240 - L * 9),
    flickerChance: level >= 3 ? Math.min(0.08 + L * 0.03, 0.35) : 0.02,
    doors: Math.min(1 + Math.floor(L / 2), 4),
    generators,
    fuses: generators + 1,
    cells: 4 + Math.floor(level * 0.8),
    lockers: Math.min(4 + Math.floor(L / 2), 10),
    noises: Math.min(7 + level * 2, 26),
    lamps: Math.min(10 + level * 2, 30),
    eventEvery: Math.max(14, 30 - L * 1.6),
    batteryDrain: 2.5 * mod.drain,
  };
}

export type AIState = "patrol" | "investigate" | "chase" | "search";

export interface Monster {
  x: number;
  y: number;
  tx: number;
  ty: number;
  moving: boolean;
  dc: number;
  dr: number;
  speed: number;
  state: AIState;
  goal: number;
  lastKnown: number;
  alertT: number;
  searchT: number;
  pauseT: number;
  sees: boolean;
  sawHide: boolean;
  alertFlash: number;
  chasing: boolean;
  stunned: number;
  knockT: number;
  phase: number;
  variant: number;
}

export interface Pickup {
  x: number;
  y: number;
  taken: boolean;
}

export interface Door {
  x: number;
  y: number;
  c: number;
  r: number;
  tile: number;
  horizontal: boolean;
  locked: boolean;
  openAmt: number;
  rattle: number;
}

export interface Generator {
  x: number;
  y: number;
  tile: number;
  powered: boolean;
  spin: number;
  noiseT: number;
  sparkT: number;
  startFlash: number;
}

export interface Locker {
  x: number;
  y: number;
  tile: number;
  dir: number;
  rattle: number;
}

export interface NoiseObject {
  x: number;
  y: number;
  kind: NoiseKind;
  cool: number;
  shake: number;
  sprung: boolean;
}

export interface Lamp {
  x: number;
  y: number;
  gen: number;
  phase: number;
  intensity: number;
}

export interface NoiseRing {
  x: number;
  y: number;
  r: number;
  max: number;
  life: number;
  maxLife: number;
  strength: number;
}

export interface Particle {
  x: number;
  y: number;
  vx: number;
  vy: number;
  life: number;
  maxLife: number;
  size: number;
  color: string;
}

export interface InteractPrompt {
  kind: "door" | "generator" | "locker";
  label: string;
  enabled: boolean;
  hold: number;
  progress: number;
}

export interface Hud {
  level: number;
  levelName: string;
  score: number;
  lives: number;
  keys: number;
  keysNeeded: number;
  time: number;
  parTime: number;
  stamina: number;
  exhausted: boolean;
  danger: number;
  exitOpen: boolean;
  message: string;
  messageId: number;
  battery: number;
  lightOn: boolean;
  hidden: boolean;
  hideWitnessed: boolean;
  crouching: boolean;
  noise: number;
  rustyKeys: number;
  fuses: number;
  fusesNeeded: number;
  power: number;
  powerNeeded: number;
  spotted: boolean;
  prompt: InteractPrompt | null;
  event: string;
  eventId: number;
  exitDist: number;
  exitDir: number;
}

export interface LevelResult {
  level: number;
  score: number;
  timeBonus: number;
  levelBonus: number;
  ghostBonus: number;
  time: number;
  lives: number;
  keys: number;
  keysTotal: number;
  generators: number;
  doors: number;
  caught: number;
}

export interface EngineCallbacks {
  onHud: (h: Hud) => void;
  onLevelComplete: (r: LevelResult) => void;
  onGameOver: (score: number, level: number) => void;
}

const DIRS: ReadonlyArray<readonly [number, number]> = [
  [1, 0],
  [-1, 0],
  [0, 1],
  [0, -1],
];

const clamp = (v: number, a: number, b: number) => Math.min(b, Math.max(a, v));

function angleDiff(a: number, b: number): number {
  let d = (a - b) % TAU;
  if (d > Math.PI) d -= TAU;
  if (d < -Math.PI) d += TAU;
  return d;
}

export class GameEngine {
  readonly cfg: LevelConfig;
  readonly maze: MazeData;
  readonly name: string;
  readonly difficulty: Difficulty;
  readonly keyItems: Pickup[];
  readonly shardItems: Pickup[];
  readonly rustyItems: Pickup[];
  readonly fuseItems: Pickup[];
  readonly cellItems: Pickup[];
  readonly monsters: Monster[];
  readonly decals: Decal[];
  readonly doors: Door[];
  readonly generators: Generator[];
  readonly lockers: Locker[];
  readonly noiseObjects: NoiseObject[];
  readonly lamps: Lamp[];
  readonly rings: NoiseRing[] = [];
  readonly particles: Particle[] = [];
  readonly exitX: number;
  readonly exitY: number;
  readonly startX: number;
  readonly startY: number;
  /** walls plus locked doors: the navigation grid for player and monsters */
  readonly navWalls: Uint8Array;
  doorsOpened = 0;

  private readonly farTiles: number[];
  private readonly openTiles: number[];
  private readonly cb: EngineCallbacks;
  private readonly searchMod: number;
  private fields = new Map<number, Int32Array>();

  // Player
  px: number;
  py: number;
  facing = -Math.PI / 2;
  stamina = 100;
  exhausted = false;
  sprinting = false;
  crouching = false;
  invuln = 0;
  battery = 100;
  lightOn = true;
  hidden = false;
  hideIndex = -1;
  hideWitnessed = false;
  playerLit = 0;
  breathT = 0;

  // Atmosphere / state
  blackout = 0;
  surge = 0;
  shake = 0;
  score: number;
  lives: number;
  keyCount = 0;
  rustyKeys = 0;
  fuses = 0;
  powerCount = 0;
  time = 0;
  exitOpen = false;
  over = false;
  complete = false;
  danger = 0;
  spotted = false;
  noiseLevel = 0;
  caughtCount = 0;

  // Interaction
  prompt: InteractPrompt | null = null;
  private interactKey = "";
  private interactProgress = 0;

  // Messages & timers
  msg = "";
  msgT = 0;
  msgId = 0;
  event = "";
  eventT = 0;
  eventId = 0;
  private eventTimer: number;
  hudT = 0;
  heartT = 0;
  distTimer = 0;
  stepNoiseT = 0;
  private playerField: Int32Array | null = null;

  constructor(
    init: { level: number; score: number; lives: number; difficulty?: Difficulty },
    cb: EngineCallbacks,
  ) {
    this.difficulty = init.difficulty ?? "standard";
    this.cfg = levelConfig(init.level, this.difficulty);
    this.searchMod = DIFFICULTY_MOD[this.difficulty].search;
    this.cb = cb;
    this.score = init.score;
    this.lives = init.lives;
    this.name = levelName(init.level);

    const layout = buildLevel(this.cfg.size, {
      doors: this.cfg.doors,
      keys: this.cfg.keys,
      shards: this.cfg.shards,
      fuses: this.cfg.fuses,
      cells: this.cfg.cells,
      generators: this.cfg.generators,
      lockers: this.cfg.lockers,
      noises: this.cfg.noises,
      lamps: this.cfg.lamps,
      monsters: this.cfg.monsters,
      braid: this.cfg.braid,
    });

    const maze = layout.maze;
    this.maze = maze;
    const { cols, walls } = maze;
    this.decals = layout.decals;

    this.navWalls = walls.slice();
    this.doors = layout.doors.map((d) => ({
      x: d.x,
      y: d.y,
      c: d.tile % cols,
      r: Math.floor(d.tile / cols),
      tile: d.tile,
      horizontal: d.horizontal,
      locked: true,
      openAmt: 0,
      rattle: 0,
    }));
    for (const d of this.doors) this.navWalls[d.tile] = 1;

    const toPickup = (s: { x: number; y: number }): Pickup => ({ x: s.x, y: s.y, taken: false });
    this.keyItems = layout.keys.map(toPickup);
    this.shardItems = layout.shards.map(toPickup);
    this.rustyItems = layout.rustyKeys.map(toPickup);
    this.fuseItems = layout.fuses.map(toPickup);
    this.cellItems = layout.cells.map(toPickup);

    this.generators = layout.generators.map((g) => ({
      x: g.x,
      y: g.y,
      tile: g.tile,
      powered: false,
      spin: 0,
      noiseT: Math.random() * 2,
      sparkT: 0,
      startFlash: 0,
    }));
    this.lockers = layout.lockers.map((l) => ({ ...l, rattle: 0 }));
    this.noiseObjects = layout.noises.map((n) => ({
      x: n.x,
      y: n.y,
      kind: n.kind,
      cool: 0,
      shake: 0,
      sprung: false,
    }));
    this.lamps = layout.lamps.map((l) => ({
      x: l.x,
      y: l.y,
      gen: l.gen,
      phase: Math.random() * TAU,
      intensity: 0,
    }));

    this.openTiles = [];
    for (let i = 0; i < walls.length; i++) if (!walls[i]) this.openTiles.push(i);
    this.farTiles = layout.monsterSpawns.length
      ? layout.monsterSpawns
      : this.openTiles.filter((i) => layout.startDist[i] >= layout.maxDist * 0.55);

    this.exitX = (maze.exit % cols) + 0.5;
    this.exitY = Math.floor(maze.exit / cols) + 0.5;
    this.startX = (maze.start % cols) + 0.5;
    this.startY = Math.floor(maze.start / cols) + 0.5;
    this.px = this.startX;
    this.py = this.startY;
    this.facing = this.spawnFacing();

    this.monsters = [];
    for (let i = 0; i < this.cfg.monsters; i++) {
      const m: Monster = {
        x: 0,
        y: 0,
        tx: 0,
        ty: 0,
        moving: false,
        dc: 0,
        dr: 0,
        speed: this.cfg.monsterSpeed * (0.94 + Math.random() * 0.12),
        state: "patrol",
        goal: -1,
        lastKnown: -1,
        alertT: 0,
        searchT: 0,
        pauseT: 0,
        sees: false,
        sawHide: false,
        alertFlash: 0,
        chasing: false,
        stunned: 0,
        knockT: 0,
        phase: Math.random() * TAU,
        variant: i % 2,
      };
      this.placeMonster(m, false, i);
      this.monsters.push(m);
    }

    this.eventTimer = this.cfg.eventEvery * (0.6 + Math.random() * 0.5);
    this.setMessage(
      `LEVEL ${init.level}: ${this.name.toUpperCase()} - ${this.keyItems.length} KEYS, ${this.generators.length} GENERATOR${this.generators.length > 1 ? "S" : ""}`,
      4.5,
    );
  }

  // ================= main update =================

  update(dt: number) {
    if (this.over || this.complete) return;

    this.time += dt;
    this.msgT = Math.max(0, this.msgT - dt);
    this.eventT = Math.max(0, this.eventT - dt);
    this.shake = Math.max(0, this.shake - dt * 2.5);
    this.blackout = Math.max(0, this.blackout - dt);
    this.surge = Math.max(0, this.surge - dt);
    this.noiseLevel = Math.max(0, this.noiseLevel - dt * 0.85);

    if (this.blackout === 0 && Math.random() < this.cfg.flickerChance * dt) {
      this.blackout = 0.12 + Math.random() * 0.3;
    }
    if (Math.random() < 0.03 * dt) sfx.playCreak((Math.random() - 0.5) * 1.4);

    this.updateEnvironment(dt);
    this.updatePlayer(dt);

    this.distTimer -= dt;
    if (this.distTimer <= 0 || !this.playerField) {
      this.playerField = this.fieldFor(this.tileOf(this.px, this.py));
      this.distTimer = 0.2;
    }

    let minD = Infinity;
    let spotted = false;
    for (const m of this.monsters) {
      this.updateMonster(m, dt);
      const d = Math.hypot(m.x - this.px, m.y - this.py);
      if (d < minD) minD = d;
      if (m.sees && m.state === "chase") spotted = true;
    }
    this.spotted = spotted;
    const proximity = clamp(1 - (minD - 1) / 10, 0, 1);
    this.danger = Math.max(proximity, spotted ? 0.85 : this.danger * 0.985);

    this.updatePickups();
    this.updateInteraction(dt);
    this.updateEffects(dt);

    if (this.invuln <= 0) this.checkCatch();
    if (this.over || this.complete) return;

    this.updateAudio(dt, minD);

    this.hudT -= dt;
    if (this.hudT <= 0) {
      this.hudT = 0.1;
      this.cb.onHud(this.snapshot());
    }
  }

  snapshot(): Hud {
    const dx = this.exitX - this.px;
    const dy = this.exitY - this.py;
    return {
      level: this.cfg.level,
      levelName: this.name,
      score: this.score,
      lives: this.lives,
      keys: this.keyCount,
      keysNeeded: this.keyItems.length,
      time: this.time,
      parTime: this.cfg.parTime,
      stamina: this.stamina,
      exhausted: this.exhausted,
      danger: this.danger,
      exitOpen: this.exitOpen,
      message: this.msgT > 0 ? this.msg : "",
      messageId: this.msgId,
      battery: this.battery,
      lightOn: this.lightOn,
      hidden: this.hidden,
      hideWitnessed: this.hideWitnessed && this.hidden,
      crouching: this.crouching,
      noise: this.noiseLevel,
      rustyKeys: this.rustyKeys,
      fuses: this.fuses,
      fusesNeeded: this.generators.length,
      power: this.powerCount,
      powerNeeded: this.generators.length,
      spotted: this.spotted,
      prompt: this.prompt,
      event: this.eventT > 0 ? this.event : "",
      eventId: this.eventId,
      exitDist: Math.hypot(dx, dy),
      exitDir: Math.atan2(dy, dx),
    };
  }

  // ================= navigation =================

  private tileOf(x: number, y: number): number {
    return Math.floor(y) * this.maze.cols + Math.floor(x);
  }

  /** Point the beam down the longest open run so the player never wakes up facing brick. */
  private spawnFacing(): number {
    const { cols } = this.maze;
    const c = Math.floor(this.startX);
    const r = Math.floor(this.startY);
    let bestDir: readonly [number, number] = DIRS[0];
    let bestRun = -1;
    for (const d of DIRS) {
      let run = 0;
      while (run < 12 && !this.navWalls[(r + d[1] * (run + 1)) * cols + (c + d[0] * (run + 1))]) run++;
      if (run > bestRun) {
        bestRun = run;
        bestDir = d;
      }
    }
    return Math.atan2(bestDir[1], bestDir[0]);
  }

  /** Cached BFS distance field toward a tile. Invalidated whenever a door opens. */
  private fieldFor(tile: number): Int32Array {
    const hit = this.fields.get(tile);
    if (hit) return hit;
    const f = bfsDistances(this.maze.cols, this.navWalls, tile);
    if (this.fields.size > 28) {
      const first = this.fields.keys().next().value;
      if (first !== undefined) this.fields.delete(first);
    }
    this.fields.set(tile, f);
    return f;
  }

  private los(x0: number, y0: number, x1: number, y1: number): boolean {
    const dx = x1 - x0;
    const dy = y1 - y0;
    const d = Math.hypot(dx, dy);
    const steps = Math.ceil(d / 0.14);
    const { cols, rows } = this.maze;
    for (let i = 1; i < steps; i++) {
      const t = i / steps;
      const c = Math.floor(x0 + dx * t);
      const r = Math.floor(y0 + dy * t);
      if (c < 0 || r < 0 || c >= cols || r >= rows) return false;
      if (this.navWalls[r * cols + c]) return false;
    }
    return true;
  }

  // ================= player =================

  private updatePlayer(dt: number) {
    this.invuln = Math.max(0, this.invuln - dt);

    if (input.consumeLight()) {
      if (this.hidden) {
        this.setMessage("NOT WHILE YOU ARE HIDING", 1.6);
      } else if (!this.lightOn && this.battery < 8) {
        sfx.playBatteryDead();
        this.setMessage("BATTERY DEAD - LET IT RECHARGE", 2);
      } else {
        this.lightOn = !this.lightOn;
        sfx.playFlashlightClick(this.lightOn);
      }
    }

    this.crouching = input.isCrouching() && !this.hidden;

    // Rechargeable cell: recovers slowly while the lamp is off, faster while hidden.
    if (this.lightOn && !this.hidden) {
      this.battery = Math.max(0, this.battery - this.cfg.batteryDrain * dt);
      if (this.battery <= 0) {
        this.lightOn = false;
        sfx.playBatteryDead();
        this.setMessage("THE LIGHT DIED", 2.4);
        this.blackout = Math.max(this.blackout, 0.25);
      }
    } else {
      const rate = (this.hidden ? 3.4 : 1.7) * (this.crouching ? 1.25 : 1);
      this.battery = Math.min(100, this.battery + rate * dt);
    }

    const mv = input.getMove();
    const mag = Math.hypot(mv.x, mv.y);
    const moving = mag > 0.05 && !this.hidden;
    const power = Math.min(1, mag);
    const nx = mag > 1 ? mv.x / mag : mv.x;
    const ny = mag > 1 ? mv.y / mag : mv.y;

    const wantSprint = mv.sprint && moving && !this.crouching;
    this.sprinting = wantSprint && !this.exhausted && this.stamina > 0;
    if (this.sprinting) {
      this.stamina = Math.max(0, this.stamina - 30 * dt);
      if (this.stamina <= 0) this.exhausted = true;
    } else {
      const regen = (moving ? 10 : 22) * (this.hidden ? 2 : 1);
      this.stamina = Math.min(100, this.stamina + regen * dt);
      if (this.exhausted && this.stamina >= 30) this.exhausted = false;
    }

    if (this.hidden) {
      this.breathT -= dt;
      if (this.breathT <= 0) {
        this.breathT = 3.2;
        sfx.playBreath();
      }
      const l = this.lockers[this.hideIndex];
      if (l) l.rattle = Math.max(l.rattle, 0.12 + this.danger * 0.25);
      return;
    }

    if (!moving) return;

    const speed =
      WALK_SPEED * (this.crouching ? CROUCH_MULT : this.sprinting ? SPRINT_MULT : 1) * power;
    const target = Math.atan2(ny, nx);
    this.facing += angleDiff(target, this.facing) * Math.min(1, dt * 14);

    const beforeX = this.px;
    const beforeY = this.py;
    this.moveAxis(nx * speed * dt, 0);
    this.moveAxis(0, ny * speed * dt);
    const travelled = Math.hypot(this.px - beforeX, this.py - beforeY);

    // Footsteps are the monster's main clue.
    if (travelled > 0.0005) {
      this.stepNoiseT -= dt;
      if (this.stepNoiseT <= 0) {
        if (this.crouching) {
          this.stepNoiseT = 1.1;
          this.emitNoise(this.px, this.py, 1.4, 0.12, false);
        } else if (this.sprinting) {
          this.stepNoiseT = 0.42;
          this.emitNoise(this.px, this.py, 7.5, 0.8, true);
          this.noiseLevel = Math.max(this.noiseLevel, 0.8);
        } else {
          this.stepNoiseT = 0.75;
          this.emitNoise(this.px, this.py, 3.4, 0.35, false);
          this.noiseLevel = Math.max(this.noiseLevel, 0.35);
        }
      }
      this.checkNoiseObjects();
    }
  }

  private moveAxis(dx: number, dy: number) {
    const nx = this.px + dx;
    const ny = this.py + dy;
    if (!this.blocked(nx, ny)) {
      this.px = nx;
      this.py = ny;
    }
  }

  private blocked(x: number, y: number): boolean {
    const R = PLAYER_R;
    const { cols, rows } = this.maze;
    const c0 = Math.floor(x - R);
    const c1 = Math.floor(x + R - 1e-4);
    const r0 = Math.floor(y - R);
    const r1 = Math.floor(y + R - 1e-4);
    for (let r = r0; r <= r1; r++) {
      for (let c = c0; c <= c1; c++) {
        if (c < 0 || r < 0 || c >= cols || r >= rows) return true;
        if (this.navWalls[r * cols + c]) return true;
      }
    }
    return false;
  }

  private checkNoiseObjects() {
    for (const n of this.noiseObjects) {
      if (n.cool > 0) continue;
      if (Math.hypot(n.x - this.px, n.y - this.py) > 0.48) continue;
      if (this.crouching) {
        n.shake = Math.max(n.shake, 0.25);
        continue;
      }
      n.cool = 8;
      n.shake = 1;
      n.sprung = true;
      const pan = clamp((n.x - this.px) / 4, -1, 1);
      if (n.kind === "glass") {
        sfx.playGlass(pan);
        this.spawnParticles(n.x, n.y, 16, "#cfe9ff", 3.2);
      } else if (n.kind === "cans") {
        sfx.playCans(pan);
        this.spawnParticles(n.x, n.y, 10, "#b9a06a", 2.4);
      } else {
        sfx.playPlanks(pan);
        this.spawnParticles(n.x, n.y, 8, "#8a6a44", 1.8);
      }
      this.emitNoise(n.x, n.y, this.sprinting ? 13 : 10, 1, true);
      this.noiseLevel = 1;
      this.shake = Math.max(this.shake, 0.35);
      this.setMessage("THEY HEARD THAT", 1.8);
    }
  }

  // ================= noise =================

  /** A sound event: alerts monsters in radius and (optionally) draws a sonar ring. */
  emitNoise(x: number, y: number, radius: number, strength: number, visual: boolean) {
    if (visual) {
      this.rings.push({
        x,
        y,
        r: 0.2,
        max: radius,
        life: 1,
        maxLife: 1,
        strength,
      });
      if (this.rings.length > 24) this.rings.shift();
    }
    const tile = this.tileOf(x, y);
    for (const m of this.monsters) {
      if (m.stunned > 0) continue;
      const d = Math.hypot(m.x - x, m.y - y);
      if (d > radius) continue;
      if (m.state === "chase" && m.alertT > 1.5) continue;
      if (strength < 0.3 && Math.random() > strength * 2.5) continue;
      m.state = "investigate";
      m.goal = this.navWalls[tile] ? this.nearestOpenTile(x, y) : tile;
      m.searchT = 0;
      m.pauseT = 0;
      m.moving = false;
    }
  }

  private nearestOpenTile(x: number, y: number): number {
    const { cols } = this.maze;
    const c = Math.floor(x);
    const r = Math.floor(y);
    if (!this.navWalls[r * cols + c]) return r * cols + c;
    for (const d of DIRS) {
      const n = (r + d[1]) * cols + (c + d[0]);
      if (!this.navWalls[n]) return n;
    }
    return this.tileOf(this.px, this.py);
  }

  // ================= monsters =================

  private placeMonster(m: Monster, away: boolean, index = 0) {
    const cols = this.maze.cols;
    let pool = this.farTiles;
    if (away) {
      const far = this.openTiles.filter(
        (i) =>
          !this.navWalls[i] &&
          Math.hypot((i % cols) + 0.5 - this.px, Math.floor(i / cols) + 0.5 - this.py) > 9,
      );
      if (far.length > 0) pool = far;
    } else if (pool.length > index) {
      pool = [pool[index]];
    }
    const i = pool[Math.floor(Math.random() * pool.length)];
    m.x = (i % cols) + 0.5;
    m.y = Math.floor(i / cols) + 0.5;
    m.tx = m.x;
    m.ty = m.y;
    m.moving = false;
    m.state = "patrol";
    m.chasing = false;
    m.sees = false;
    m.sawHide = false;
    m.alertT = 0;
    m.searchT = 0;
    m.goal = -1;
    m.lastKnown = -1;
    m.dc = 0;
    m.dr = 0;
  }

  private canSee(m: Monster): boolean {
    if (this.hidden || this.invuln > 0) return false;
    const dx = this.px - m.x;
    const dy = this.py - m.y;
    const d = Math.hypot(dx, dy);
    let range = this.cfg.sight;
    if (this.lightOn) range *= 1.5;
    if (this.playerLit > 0.2) range *= 1.25;
    if (this.crouching) range *= 0.7;
    if (this.sprinting) range *= 1.1;
    if (d > range) return false;
    if (!this.los(m.x, m.y, this.px, this.py)) return false;
    if (d < 2) return true;
    if (this.lightOn && d < range * 0.7) return true;
    const facing = Math.atan2(m.dr, m.dc);
    if (m.dc === 0 && m.dr === 0) return d < 3;
    return Math.abs(angleDiff(Math.atan2(dy, dx), facing)) < 1.15;
  }

  private updateMonster(m: Monster, dt: number) {
    m.alertFlash = Math.max(0, m.alertFlash - dt * 1.6);
    if (m.stunned > 0) {
      m.stunned -= dt;
      m.sees = false;
      return;
    }

    const sees = this.canSee(m);
    const wasChasing = m.state === "chase";
    m.sees = sees;

    if (sees) {
      if (!wasChasing) {
        m.alertFlash = 1;
        sfx.playAlert(clamp((m.x - this.px) / 6, -1, 1));
        this.setMessage("IT SEES YOU", 1.8);
        this.shake = Math.max(this.shake, 0.3);
      }
      m.state = "chase";
      m.alertT = 5.5;
      m.lastKnown = this.tileOf(this.px, this.py);
      m.pauseT = 0;
    } else if (m.state === "chase") {
      m.alertT -= dt;
      if (m.alertT <= 0) this.beginSearch(m, 9 * this.searchMod);
    } else if (m.state === "search") {
      m.searchT -= dt;
      if (m.searchT <= 0) {
        m.state = "patrol";
        m.goal = -1;
      }
    }

    m.chasing = m.state === "chase";
    m.phase += dt * (m.chasing ? 9 : m.state === "patrol" ? 3 : 5);

    if (m.pauseT > 0) {
      m.pauseT -= dt;
      // looking around while searching
      m.dc = Math.cos(m.phase * 1.5) > 0 ? 1 : -1;
      m.dr = Math.sin(m.phase * 1.5) > 0 ? 1 : -1;
      return;
    }

    if (!m.moving) this.decideMonster(m);
    if (!m.moving) return;

    const ddx = m.tx - m.x;
    const ddy = m.ty - m.y;
    const d = Math.hypot(ddx, ddy);
    const mult = m.state === "chase" ? 1 : m.state === "investigate" ? 0.85 : m.state === "search" ? 0.72 : 0.55;
    const step = m.speed * mult * dt;
    if (d <= step) {
      m.x = m.tx;
      m.y = m.ty;
      m.moving = false;
    } else {
      m.x += (ddx / d) * step;
      m.y += (ddy / d) * step;
    }
  }

  private beginSearch(m: Monster, seconds: number) {
    m.state = "search";
    m.searchT = seconds;
    m.goal = -1;
    m.pauseT = 0.5;
    if (m.lastKnown < 0) m.lastKnown = this.tileOf(m.x, m.y);
  }

  private decideMonster(m: Monster) {
    const { cols } = this.maze;
    const here = this.tileOf(m.x, m.y);
    const c = here % cols;
    const r = (here - c) / cols;

    if (m.state === "chase") {
      const target = m.sees ? this.tileOf(this.px, this.py) : m.lastKnown;
      if (target < 0) {
        this.beginSearch(m, 6);
        return;
      }
      if (here === target) {
        if (m.sees) {
          m.tx = this.px;
          m.ty = this.py;
          m.moving = true;
          return;
        }
        this.beginSearch(m, 8 * this.searchMod);
        return;
      }
      const f = m.sees && this.playerField ? this.playerField : this.fieldFor(target);
      if (this.stepToward(m, f, here, c, r)) return;
      this.beginSearch(m, 6 * this.searchMod);
      return;
    }

    if (m.state === "investigate") {
      if (m.goal < 0) {
        m.state = "patrol";
        return;
      }
      if (here === m.goal) {
        m.lastKnown = m.goal;
        this.beginSearch(m, 5 * this.searchMod);
        return;
      }
      const f = this.fieldFor(m.goal);
      if (f[here] < 0) {
        m.state = "patrol";
        m.goal = -1;
        return;
      }
      if (this.stepToward(m, f, here, c, r)) return;
      m.state = "patrol";
      m.goal = -1;
      return;
    }

    if (m.state === "search") {
      if (m.goal < 0 || here === m.goal) {
        // pick a fresh spot around the last known position
        const anchor = m.lastKnown >= 0 ? m.lastKnown : here;
        const f = this.fieldFor(anchor);
        const options: number[] = [];
        for (const t of this.openTiles) {
          if (this.navWalls[t]) continue;
          const dd = f[t];
          if (dd >= 2 && dd <= 6) options.push(t);
        }
        if (options.length === 0) {
          m.state = "patrol";
          return;
        }
        m.goal = options[Math.floor(Math.random() * options.length)];
        if (here === m.goal) {
          m.pauseT = 0.8;
          m.goal = -1;
          return;
        }
        m.pauseT = 0.35 + Math.random() * 0.6;
      }
      const f = this.fieldFor(m.goal);
      if (f[here] < 0) {
        m.goal = -1;
        return;
      }
      if (this.stepToward(m, f, here, c, r)) return;
      m.goal = -1;
      return;
    }

    // patrol: walk the corridors, prefer straight, avoid U-turns
    const opts: Array<readonly [number, number]> = [];
    for (const d of DIRS) {
      if (m.dc === -d[0] && m.dr === -d[1] && (m.dc !== 0 || m.dr !== 0)) continue;
      if (!this.navWalls[(r + d[1]) * cols + (c + d[0])]) opts.push(d);
    }
    if (opts.length === 0) {
      const back = (r - m.dr) * cols + (c - m.dc);
      if (this.navWalls[back]) return;
      opts.push([-m.dc, -m.dr]);
    }
    let pick: readonly [number, number] | undefined = opts.find((d) => d[0] === m.dc && d[1] === m.dr);
    if (!pick || Math.random() < 0.35) pick = opts[Math.floor(Math.random() * opts.length)];
    this.stepMonster(m, pick[0], pick[1], c, r);
  }

  private stepToward(m: Monster, field: Int32Array, here: number, c: number, r: number): boolean {
    const { cols } = this.maze;
    const dHere = field[here];
    if (dHere < 0) return false;
    let best = dHere;
    let pick: readonly [number, number] | null = null;
    for (const d of DIRS) {
      const n = (r + d[1]) * cols + (c + d[0]);
      if (this.navWalls[n] || field[n] < 0) continue;
      if (field[n] < best) {
        best = field[n];
        pick = d;
      }
    }
    if (!pick) return false;
    this.stepMonster(m, pick[0], pick[1], c, r);
    return true;
  }

  private stepMonster(m: Monster, dc: number, dr: number, c: number, r: number) {
    m.dc = dc;
    m.dr = dr;
    m.tx = c + dc + 0.5;
    m.ty = r + dr + 0.5;
    m.moving = true;
  }

  private checkCatch() {
    for (const m of this.monsters) {
      if (m.stunned > 0) continue;
      const d = Math.hypot(m.x - this.px, m.y - this.py);
      if (this.hidden) {
        // Only a monster that watched you climb in can drag you out.
        if (m.sawHide && d < 0.95) {
          this.caught();
          return;
        }
        continue;
      }
      if (d < CATCH_DIST) {
        this.caught();
        return;
      }
    }
  }

  private caught() {
    if (this.hidden) this.leaveHiding(true);
    this.lives -= 1;
    this.caughtCount++;
    this.shake = 1;
    sfx.playScream();
    sfx.setTension(0);
    if (this.lives <= 0) {
      this.lives = 0;
      this.over = true;
      sfx.playGameOver();
      this.cb.onGameOver(this.score, this.cfg.level);
      return;
    }
    this.px = this.startX;
    this.py = this.startY;
    this.facing = this.spawnFacing();
    this.invuln = 2.5;
    this.blackout = 0.4;
    this.battery = Math.max(this.battery, 35);
    this.lightOn = true;
    this.fields.clear();
    this.playerField = null;
    for (const m of this.monsters) {
      this.placeMonster(m, true);
      m.stunned = 1.4;
    }
    this.setMessage(`IT GOT YOU! ${this.lives} ${this.lives === 1 ? "LIFE" : "LIVES"} LEFT`, 3);
  }

  // ================= interaction =================

  private updateInteraction(dt: number) {
    const pressed = input.consumeInteractPress();
    const held = input.isInteractHeld();

    if (this.hidden) {
      this.prompt = { kind: "locker", label: "LEAVE HIDING", enabled: true, hold: 0, progress: 0 };
      this.interactProgress = 0;
      this.interactKey = "";
      if (pressed) this.leaveHiding(false);
      return;
    }

    let best: { kind: "door" | "generator" | "locker"; index: number; d: number } | null = null;
    const consider = (
      kind: "door" | "generator" | "locker",
      index: number,
      x: number,
      y: number,
      range: number,
      bias = 0,
    ) => {
      const d = Math.hypot(x - this.px, y - this.py);
      if (d > range) return;
      // Usable objectives win close calls against a nearby locker.
      const score = d - bias;
      if (!best || score < best.d) best = { kind, index, d: score };
    };

    this.doors.forEach((d, i) => {
      if (d.locked) consider("door", i, d.x, d.y, 1.15, this.rustyKeys > 0 ? 0.4 : 0);
    });
    this.generators.forEach((g, i) => {
      if (!g.powered) consider("generator", i, g.x, g.y, 1.15, this.fuses > 0 ? 0.4 : 0);
    });
    this.lockers.forEach((l, i) => consider("locker", i, l.x, l.y, 0.85));

    if (!best) {
      this.prompt = null;
      this.interactProgress = 0;
      this.interactKey = "";
      return;
    }
    const target = best as { kind: "door" | "generator" | "locker"; index: number; d: number };

    if (target.kind === "locker") {
      this.prompt = { kind: "locker", label: "HIDE INSIDE", enabled: true, hold: 0, progress: 0 };
      this.interactProgress = 0;
      this.interactKey = "";
      if (pressed) this.enterHiding(target.index);
      return;
    }

    if (target.kind === "door") {
      const door = this.doors[target.index];
      const can = this.rustyKeys > 0;
      this.prompt = {
        kind: "door",
        label: can ? "UNLOCK WITH RUSTY KEY" : "LOCKED - FIND A RUSTY KEY",
        enabled: can,
        hold: 0.9,
        progress: 0,
      };
      const key = `door${target.index}`;
      if (this.interactKey !== key) {
        this.interactKey = key;
        this.interactProgress = 0;
      }
      if (pressed && !can) {
        door.rattle = 1;
        sfx.playDoorLocked();
        this.emitNoise(door.x, door.y, 5, 0.5, true);
        this.noiseLevel = Math.max(this.noiseLevel, 0.5);
      }
      if (can && held) {
        this.interactProgress += dt / 0.9;
        door.rattle = Math.max(door.rattle, 0.4);
        if (this.interactProgress >= 1) {
          this.openDoor(target.index);
          this.interactProgress = 0;
        }
      } else {
        this.interactProgress = Math.max(0, this.interactProgress - dt * 1.6);
      }
      this.prompt.progress = clamp(this.interactProgress, 0, 1);
      return;
    }

    const gen = this.generators[target.index];
    const can = this.fuses > 0;
    this.prompt = {
      kind: "generator",
      label: can ? "INSTALL FUSE" : "GENERATOR - NEED A FUSE",
      enabled: can,
      hold: 1.6,
      progress: 0,
    };
    const key = `gen${target.index}`;
    if (this.interactKey !== key) {
      this.interactKey = key;
      this.interactProgress = 0;
    }
    if (can && held) {
      this.interactProgress += dt / 1.6;
      gen.sparkT = 0.1;
      if (this.interactProgress >= 1) {
        this.powerGenerator(target.index);
        this.interactProgress = 0;
      }
    } else {
      this.interactProgress = Math.max(0, this.interactProgress - dt * 1.6);
    }
    this.prompt.progress = clamp(this.interactProgress, 0, 1);
  }

  private openDoor(index: number) {
    const d = this.doors[index];
    if (!d.locked) return;
    d.locked = false;
    d.rattle = 1;
    this.rustyKeys--;
    this.doorsOpened++;
    this.navWalls[d.tile] = 0;
    this.fields.clear();
    this.playerField = null;
    this.score += 120;
    sfx.playDoorUnlock();
    this.emitNoise(d.x, d.y, 6.5, 0.6, true);
    this.spawnParticles(d.x, d.y, 10, "#c88a3a", 2);
    this.setMessage("THE RUSTY LOCK GIVES WAY", 2.2);
  }

  private powerGenerator(index: number) {
    const g = this.generators[index];
    if (g.powered) return;
    g.powered = true;
    g.startFlash = 1;
    this.fuses--;
    this.powerCount++;
    this.score += 250;
    sfx.playFuseInstall();
    sfx.playGeneratorStart();
    this.spawnParticles(g.x, g.y, 22, "#ffd27a", 3.4);
    this.emitNoise(g.x, g.y, 12, 1, true);
    this.noiseLevel = 1;
    this.shake = Math.max(this.shake, 0.45);
    this.surge = 1.2;
    this.setMessage(
      `GENERATOR ONLINE - POWER ${this.powerCount}/${this.generators.length}. THAT WAS LOUD.`,
      3.2,
    );
    this.checkExitUnlock();
  }

  private enterHiding(index: number) {
    const l = this.lockers[index];
    if (!l) return;
    this.hidden = true;
    this.hideIndex = index;
    this.px = l.x;
    this.py = l.y;
    this.lightOn = false;
    this.sprinting = false;
    l.rattle = 0.6;
    sfx.playHide(true);
    this.hideWitnessed = false;
    for (const m of this.monsters) {
      if (m.stunned > 0) continue;
      const d = Math.hypot(m.x - l.x, m.y - l.y);
      if (d < this.cfg.sight * 1.2 && this.los(m.x, m.y, l.x, l.y)) {
        this.hideWitnessed = true;
        m.sawHide = true;
        m.state = "investigate";
        m.goal = l.tile;
        m.lastKnown = l.tile;
        m.moving = false;
        m.alertFlash = 1;
      }
    }
    if (this.hideWitnessed) {
      sfx.playAlert();
      this.setMessage("IT SAW YOU CLIMB IN!", 2.6);
      this.shake = Math.max(this.shake, 0.5);
    } else {
      this.setMessage("HIDDEN. HOLD STILL.", 2);
    }
  }

  private leaveHiding(forced: boolean) {
    const l = this.lockers[this.hideIndex];
    if (l) l.rattle = 0.6;
    this.hidden = false;
    this.hideIndex = -1;
    this.hideWitnessed = false;
    for (const m of this.monsters) m.sawHide = false;
    if (!forced) {
      sfx.playHide(false);
      this.invuln = Math.max(this.invuln, 0.4);
    }
  }

  // ================= pickups / objectives =================

  private updatePickups() {
    for (const k of this.keyItems) {
      if (k.taken || Math.hypot(k.x - this.px, k.y - this.py) > PICK_DIST) continue;
      k.taken = true;
      this.keyCount++;
      this.score += 150;
      sfx.playChime();
      this.setMessage(`KEY FOUND  ${this.keyCount}/${this.keyItems.length}`, 2);
      this.checkExitUnlock();
    }

    for (const k of this.rustyItems) {
      if (k.taken || Math.hypot(k.x - this.px, k.y - this.py) > PICK_DIST) continue;
      k.taken = true;
      this.rustyKeys++;
      this.score += 100;
      sfx.playRustyKey();
      this.setMessage("RUSTY KEY - IT OPENS ONE LOCKED DOOR", 2.4);
    }

    for (const f of this.fuseItems) {
      if (f.taken || Math.hypot(f.x - this.px, f.y - this.py) > PICK_DIST) continue;
      f.taken = true;
      this.fuses++;
      this.score += 60;
      sfx.playFusePickup();
      this.setMessage(`FUSE PICKED UP (${this.fuses} HELD)`, 2);
    }

    for (const c of this.cellItems) {
      if (c.taken || Math.hypot(c.x - this.px, c.y - this.py) > PICK_DIST) continue;
      c.taken = true;
      this.battery = Math.min(100, this.battery + 45);
      this.score += 40;
      sfx.playBattery();
      this.spawnParticles(c.x, c.y, 8, "#8ef0b0", 1.8);
      this.setMessage("BATTERY CELL +45%", 1.6);
    }

    for (const s of this.shardItems) {
      if (s.taken || Math.hypot(s.x - this.px, s.y - this.py) > PICK_DIST) continue;
      s.taken = true;
      this.score += 25;
      sfx.playShard();
    }

    // Re-checked every tick so the seal always reflects the true objective state.
    this.checkExitUnlock();

    const nearExit = Math.hypot(this.exitX - this.px, this.exitY - this.py) < EXIT_DIST;
    if (nearExit && this.exitOpen) {
      this.finishLevel();
    } else if (nearExit && this.msgT <= 0) {
      this.setMessage(
        `SEALED - KEYS ${this.keyCount}/${this.keyItems.length} - POWER ${this.powerCount}/${this.generators.length}`,
        2,
      );
    }
  }

  private checkExitUnlock() {
    if (this.exitOpen) return;
    if (this.keyCount >= this.keyItems.length && this.powerCount >= this.generators.length) {
      this.exitOpen = true;
      sfx.playOpen();
      sfx.playPowerUp();
      this.surge = 1.5;
      this.setMessage("THE EXIT IS UNSEALED... RUN!", 3.5);
    }
  }

  private finishLevel() {
    this.complete = true;
    const timeBonus = Math.max(0, Math.round((this.cfg.parTime - this.time) * 10));
    const levelBonus = 300 * this.cfg.level;
    const ghostBonus = this.caughtCount === 0 ? 500 : 0;
    this.score += timeBonus + levelBonus + ghostBonus;
    sfx.playWin();
    sfx.setTension(0);
    sfx.setHum(0);
    this.cb.onLevelComplete({
      level: this.cfg.level,
      score: this.score,
      timeBonus,
      levelBonus,
      ghostBonus,
      time: this.time,
      lives: this.lives,
      keys: this.keyCount,
      keysTotal: this.keyItems.length,
      generators: this.powerCount,
      doors: this.doorsOpened,
      caught: this.caughtCount,
    });
  }

  // ================= world tick =================

  private updateEnvironment(dt: number) {
    for (const d of this.doors) {
      d.rattle = Math.max(0, d.rattle - dt * 2);
      d.openAmt = d.locked ? Math.max(0, d.openAmt - dt * 2) : Math.min(1, d.openAmt + dt * 1.6);
    }
    for (const l of this.lockers) l.rattle = Math.max(0, l.rattle - dt * 1.5);
    for (const n of this.noiseObjects) {
      n.cool = Math.max(0, n.cool - dt);
      n.shake = Math.max(0, n.shake - dt * 1.8);
    }

    let lit = 0;
    for (const l of this.lamps) {
      const on = this.generators[l.gen]?.powered ?? false;
      const flick =
        0.72 + 0.28 * Math.sin(this.time * 7 + l.phase) + (Math.random() < 0.02 ? -0.6 : 0);
      const target = on && this.blackout <= 0 ? clamp(flick, 0, 1) : 0;
      l.intensity += (target - l.intensity) * Math.min(1, dt * 8);
      if (l.intensity > 0.15) {
        const d = Math.hypot(l.x - this.px, l.y - this.py);
        if (d < 2.4) lit = Math.max(lit, (1 - d / 2.4) * l.intensity);
      }
    }
    this.playerLit = lit;

    for (const g of this.generators) {
      g.startFlash = Math.max(0, g.startFlash - dt);
      g.sparkT = Math.max(0, g.sparkT - dt);
      if (!g.powered) continue;
      g.spin += dt * 9;
      g.noiseT -= dt;
      if (g.noiseT <= 0) {
        g.noiseT = 2.6;
        this.emitNoise(g.x, g.y, 5.5, 0.4, false);
        if (Math.random() < 0.5) this.spawnParticles(g.x, g.y - 0.2, 3, "#ffb347", 1.4);
      }
    }

    this.eventTimer -= dt;
    if (this.eventTimer <= 0) {
      this.eventTimer = this.cfg.eventEvery * (0.7 + Math.random() * 0.7);
      this.triggerEvent();
    }
  }

  private triggerEvent() {
    const roll = Math.random();
    const pan = (Math.random() - 0.5) * 1.6;
    if (roll < 0.2) {
      sfx.playDistantScream(pan);
      this.setEvent("A SCREAM, FAR BELOW");
      this.shake = Math.max(this.shake, 0.18);
    } else if (roll < 0.38) {
      sfx.playSurge();
      this.blackout = 0.5 + Math.random() * 0.5;
      this.surge = 1;
      this.setEvent("THE LIGHTS SURGE AND DIE");
    } else if (roll < 0.55) {
      sfx.playWhisper(pan);
      this.setEvent("WHISPERS IN THE WALLS");
    } else if (roll < 0.72) {
      sfx.playSlam(pan);
      this.shake = Math.max(this.shake, 0.4);
      this.setEvent("SOMETHING SLAMMED SHUT");
      const t = this.openTiles[Math.floor(Math.random() * this.openTiles.length)];
      const x = (t % this.maze.cols) + 0.5;
      const y = Math.floor(t / this.maze.cols) + 0.5;
      if (Math.hypot(x - this.px, y - this.py) > 6) this.emitNoise(x, y, 9, 0.9, true);
    } else if (roll < 0.86) {
      sfx.playRats(pan);
      this.setEvent("RATS SCATTER ACROSS THE FLOOR");
      const a = Math.random() * TAU;
      this.spawnParticles(this.px + Math.cos(a) * 1.5, this.py + Math.sin(a) * 1.5, 8, "#6b5a44", 2.6);
    } else {
      sfx.playCreak(pan);
      this.setEvent("THE BUILDING SETTLES");
      for (const m of this.monsters) {
        if (m.state === "patrol") m.pauseT = 0.6;
      }
    }
  }

  private spawnParticles(x: number, y: number, count: number, color: string, speed: number) {
    for (let i = 0; i < count; i++) {
      if (this.particles.length > 240) break;
      const a = Math.random() * TAU;
      const s = speed * (0.3 + Math.random() * 0.7);
      const life = 0.4 + Math.random() * 0.7;
      this.particles.push({
        x,
        y,
        vx: Math.cos(a) * s,
        vy: Math.sin(a) * s,
        life,
        maxLife: life,
        size: 1 + Math.random() * 2.4,
        color,
      });
    }
  }

  private updateEffects(dt: number) {
    for (let i = this.rings.length - 1; i >= 0; i--) {
      const r = this.rings[i];
      r.life -= dt * 0.9;
      r.r += (r.max - r.r) * Math.min(1, dt * 2.4);
      if (r.life <= 0) this.rings.splice(i, 1);
    }
    for (let i = this.particles.length - 1; i >= 0; i--) {
      const p = this.particles[i];
      p.life -= dt;
      p.x += p.vx * dt;
      p.y += p.vy * dt;
      p.vx *= 1 - dt * 2.6;
      p.vy *= 1 - dt * 2.6;
      if (p.life <= 0) this.particles.splice(i, 1);
    }
  }

  // ================= helpers =================

  private setMessage(text: string, dur = 2.4) {
    this.msg = text;
    this.msgT = dur;
    this.msgId++;
  }

  private setEvent(text: string) {
    this.event = text;
    this.eventT = 3.4;
    this.eventId++;
  }

  private updateAudio(dt: number, minD: number) {
    for (const m of this.monsters) {
      if (m.stunned > 0) continue;
      const d = Math.hypot(m.x - this.px, m.y - this.py);
      if ((m.state === "chase" || m.state === "investigate") && d < 10) {
        m.knockT -= dt;
        if (m.knockT <= 0) {
          const vol = clamp(1 - d / 10, 0.2, 1) * (m.state === "chase" ? 1 : 0.6);
          sfx.playKnock(vol, clamp((m.x - this.px) / 6, -1, 1));
          m.knockT = m.state === "chase" ? 0.5 + d * 0.1 : 1.1 + d * 0.16;
        }
      }
    }
    if (minD < 7 || this.hidden) {
      this.heartT -= dt;
      if (this.heartT <= 0) {
        const intensity = this.hidden ? clamp(this.danger + 0.35, 0, 1) : 1;
        sfx.playHeartbeat(intensity);
        this.heartT = 0.35 + Math.max(0, minD) * 0.1;
      }
    }
    let hum = 0;
    for (const g of this.generators) {
      if (!g.powered) continue;
      const d = Math.hypot(g.x - this.px, g.y - this.py);
      hum = Math.max(hum, clamp(1 - d / 9, 0, 1));
    }
    sfx.setHum(hum);
    sfx.setTension(Math.max(this.spotted ? 1 : this.danger * 0.8, this.hidden ? this.danger : 0));
  }
}
