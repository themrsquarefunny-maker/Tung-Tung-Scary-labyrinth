import { bfsDistances, generateMaze, type MazeData } from "./maze";

export type NoiseKind = "cans" | "glass" | "planks";

export interface TileSpot {
  tile: number;
  x: number;
  y: number;
}
export interface DoorSpec extends TileSpot {
  /** true when the passage runs left-right (the door leaf stands vertically) */
  horizontal: boolean;
}
export interface LockerSpec extends TileSpot {
  /** index of the wall side the locker stands against: 0 right, 1 left, 2 down, 3 up */
  dir: number;
}
export interface NoiseSpec extends TileSpot {
  kind: NoiseKind;
}
export interface LampSpec extends TileSpot {
  gen: number;
}
export interface Decal {
  x: number;
  y: number;
  r: number;
  rot: number;
}

export interface LevelLayout {
  maze: MazeData;
  /** ordered so that rusty key i is always reachable before door i is opened */
  doors: DoorSpec[];
  rustyKeys: TileSpot[];
  keys: TileSpot[];
  shards: TileSpot[];
  fuses: TileSpot[];
  cells: TileSpot[];
  generators: TileSpot[];
  lockers: LockerSpec[];
  noises: NoiseSpec[];
  lamps: LampSpec[];
  monsterSpawns: number[];
  decals: Decal[];
  startDist: Int32Array;
  maxDist: number;
}

const DIRS: ReadonlyArray<readonly [number, number]> = [
  [1, 0],
  [-1, 0],
  [0, 1],
  [0, -1],
];

function shuffle<T>(arr: T[]): T[] {
  for (let i = arr.length - 1; i > 0; i--) {
    const j = Math.floor(Math.random() * (i + 1));
    [arr[i], arr[j]] = [arr[j], arr[i]];
  }
  return arr;
}

function center(cols: number, tile: number): TileSpot {
  return { tile, x: (tile % cols) + 0.5, y: Math.floor(tile / cols) + 0.5 };
}

function tileDistance(cols: number, a: number, b: number): number {
  return Math.hypot((a % cols) - (b % cols), Math.floor(a / cols) - Math.floor(b / cols));
}

/** Flood fill from `from`, treating `blocked` door tiles as walls. */
function flood(cols: number, walls: Uint8Array, from: number, blocked: Set<number>): Int32Array {
  if (blocked.size === 0) return bfsDistances(cols, walls, from);
  const w = walls.slice();
  for (const t of blocked) w[t] = 1;
  return bfsDistances(cols, w, from);
}

/** Picks `count` tiles from `pool`, keeping them apart and away from `used`. */
function pickSpread(
  cols: number,
  pool: number[],
  count: number,
  minSep: number,
  used: Set<number>,
): number[] {
  const out: number[] = [];
  for (const sep of [minSep, minSep * 0.55, 0]) {
    for (const t of shuffle(pool.slice())) {
      if (out.length >= count) break;
      if (used.has(t) || out.includes(t)) continue;
      if (sep > 0 && out.some((o) => tileDistance(cols, o, t) < sep)) continue;
      out.push(t);
      used.add(t);
    }
    if (out.length >= count) break;
  }
  return out.slice(0, count);
}

export interface LayoutCounts {
  doors: number;
  keys: number;
  shards: number;
  fuses: number;
  cells: number;
  generators: number;
  lockers: number;
  noises: number;
  lamps: number;
  monsters: number;
  braid: number;
}

/**
 * Builds a level whose locked doors are always solvable: doors are placed on corridor
 * chokepoints, then opened one at a time in a flood fill so each rusty key is guaranteed
 * to sit on the reachable side of the door it opens.
 */
export function buildLevel(size: number, counts: LayoutCounts): LevelLayout {
  const maze = generateMaze(size, counts.braid);
  const { cols, walls } = maze;
  const startDist = bfsDistances(cols, walls, maze.start);
  let maxDist = 1;
  for (let i = 0; i < startDist.length; i++) if (startDist[i] > maxDist) maxDist = startDist[i];

  const open: number[] = [];
  for (let i = 0; i < walls.length; i++) if (!walls[i] && startDist[i] >= 0) open.push(i);

  const openNeighbours = (t: number): number[] => {
    const c = t % cols;
    const r = (t - c) / cols;
    const out: number[] = [];
    for (let d = 0; d < 4; d++) {
      const nc = c + DIRS[d][0];
      const nr = r + DIRS[d][1];
      if (nc < 0 || nr < 0 || nc >= cols || nr >= maze.rows) continue;
      const n = nr * cols + nc;
      if (!walls[n]) out.push(d);
    }
    return out;
  };

  // ---- doors on straight corridors, away from start and exit ----
  const doorCandidates = shuffle(
    open.filter((t) => {
      if (t === maze.start || t === maze.exit) return false;
      if (startDist[t] < 5) return false;
      if (tileDistance(cols, t, maze.exit) < 3) return false;
      const n = openNeighbours(t);
      if (n.length !== 2) return false;
      return (n[0] < 2 && n[1] < 2) || (n[0] >= 2 && n[1] >= 2);
    }),
  );
  const chosen: number[] = [];
  for (const t of doorCandidates) {
    if (chosen.length >= counts.doors) break;
    if (chosen.some((o) => tileDistance(cols, o, t) < 7)) continue;
    chosen.push(t);
  }

  const used = new Set<number>([maze.start, maze.exit]);
  const blocked = new Set<number>(chosen);
  let reach = flood(cols, walls, maze.start, blocked);
  let placed = [...chosen];

  const freeReachable = () => open.filter((t) => reach[t] >= 3 && !used.has(t));

  // Rusty keys are interchangeable, so every one of them must sit in the region the
  // player can reach with ALL doors still shut. Otherwise opening doors in a different
  // order could strand a key behind a lock and dead-end the level.
  // Shrink the door set until that starting region can hold every key.
  while (placed.length > 0 && freeReachable().length < placed.length + 1) {
    let bestDoor = placed[0];
    let bestGain = -1;
    for (const t of placed) {
      const trial = new Set(blocked);
      trial.delete(t);
      const f = flood(cols, walls, maze.start, trial);
      let gain = 0;
      for (let i = 0; i < f.length; i++) if (f[i] >= 0 && reach[i] < 0) gain++;
      if (gain > bestGain) {
        bestGain = gain;
        bestDoor = t;
      }
    }
    blocked.delete(bestDoor);
    placed = placed.filter((t) => t !== bestDoor);
    reach = flood(cols, walls, maze.start, blocked);
  }

  const rustyTiles = pickSpread(cols, freeReachable(), placed.length, 4, used);
  placed = placed.slice(0, rustyTiles.length);
  const rustyKeys: TileSpot[] = rustyTiles.map((t) => center(cols, t));
  const doors: DoorSpec[] = placed.map((t) => ({
    ...center(cols, t),
    horizontal: openNeighbours(t)[0] < 2,
  }));
  // Any door we could not guarantee a key for stays plain floor.
  const doorTiles = new Set(placed);
  for (const t of doorTiles) used.add(t);

  // ---- everything else spreads over the fully reachable maze ----
  const free = open.filter((t) => !used.has(t));
  const far = free.filter((t) => startDist[t] >= maxDist * 0.22);

  const generatorTiles = pickSpread(cols, far.length > 8 ? far : free, counts.generators, 9, used);
  const keyTiles = pickSpread(cols, far.length > 8 ? far : free, counts.keys, 5, used);
  const rustySet = new Set(rustyKeys.map((k) => k.tile));
  const reach0 = flood(cols, walls, maze.start, new Set(doors.map((d) => d.tile)));
  const earlyPool = open.filter((t) => reach0[t] >= 3 && !used.has(t) && !rustySet.has(t));
  const fuseTiles: number[] = [];
  if (earlyPool.length > 0 && counts.fuses > 0) {
    const t = earlyPool[Math.floor(Math.random() * earlyPool.length)];
    fuseTiles.push(t);
    used.add(t);
  }
  fuseTiles.push(...pickSpread(cols, free, Math.max(0, counts.fuses - fuseTiles.length), 6, used));

  const cellTiles = pickSpread(cols, free, counts.cells, 5, used);
  const shardTiles = pickSpread(cols, free, counts.shards, 2, used);
  // Keep lockers clear of doors and generators so the "use" prompt is never ambiguous.
  const interactive = [...doorTiles, ...generatorTiles];
  const lockerPool = free.filter((t) => interactive.every((b) => tileDistance(cols, b, t) >= 2.2));
  const lockerTiles = pickSpread(
    cols,
    lockerPool.length >= counts.lockers ? lockerPool : free,
    counts.lockers,
    6,
    used,
  );
  const noiseTiles = pickSpread(cols, free, counts.noises, 2.5, used);

  const lockers: LockerSpec[] = lockerTiles.map((t) => {
    const c = t % cols;
    const r = (t - c) / cols;
    let dir = 3;
    for (let d = 0; d < 4; d++) {
      const nc = c + DIRS[d][0];
      const nr = r + DIRS[d][1];
      if (nc < 0 || nr < 0 || nc >= cols || nr >= maze.rows || walls[nr * cols + nc]) {
        dir = d;
        break;
      }
    }
    return { ...center(cols, t), dir };
  });

  const kinds: NoiseKind[] = ["cans", "glass", "planks"];
  const noises: NoiseSpec[] = noiseTiles.map((t, i) => ({
    ...center(cols, t),
    kind: kinds[i % kinds.length],
  }));

  const generators = generatorTiles.map((t) => center(cols, t));
  const lampTiles = pickSpread(cols, free, counts.lamps, 3, used);
  const lamps: LampSpec[] = lampTiles.map((t) => {
    let gen = 0;
    let bestD = Infinity;
    generatorTiles.forEach((g, i) => {
      const d = tileDistance(cols, g, t);
      if (d < bestD) {
        bestD = d;
        gen = i;
      }
    });
    return { ...center(cols, t), gen };
  });

  const spawnPool = open.filter((t) => !doorTiles.has(t) && startDist[t] >= maxDist * 0.5);
  const monsterSpawns = shuffle(spawnPool.length >= counts.monsters ? spawnPool : free).slice(
    0,
    counts.monsters,
  );

  const decals: Decal[] = [];
  const decalCount = 26 + counts.keys * 3;
  for (let k = 0; k < decalCount; k++) {
    const t = open[Math.floor(Math.random() * open.length)];
    decals.push({
      x: (t % cols) + Math.random(),
      y: Math.floor(t / cols) + Math.random(),
      r: 10 + Math.random() * 22,
      rot: Math.random() * Math.PI,
    });
  }

  return {
    maze,
    doors,
    rustyKeys,
    keys: keyTiles.map((t) => center(cols, t)),
    shards: shardTiles.map((t) => center(cols, t)),
    fuses: fuseTiles.map((t) => center(cols, t)),
    cells: cellTiles.map((t) => center(cols, t)),
    generators,
    lockers,
    noises,
    lamps,
    monsterSpawns,
    decals,
    startDist,
    maxDist,
  };
}
