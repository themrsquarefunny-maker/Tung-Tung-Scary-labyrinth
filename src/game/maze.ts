export interface MazeData {
  cols: number;
  rows: number;
  /** 1 = wall, 0 = open floor */
  walls: Uint8Array;
  /** tile index where the player starts */
  start: number;
  /** tile index of the exit (farthest reachable tile from the start) */
  exit: number;
}

const DIRS: ReadonlyArray<readonly [number, number]> = [
  [1, 0],
  [-1, 0],
  [0, 1],
  [0, -1],
];

/**
 * Generates a maze with a recursive backtracker.
 * `size` must be odd. `braid` (0..1) knocks out some dead-end walls to create loops,
 * which makes the chase more dangerous because the monster can cut you off.
 */
export function generateMaze(size: number, braid: number): MazeData {
  const cols = size;
  const rows = size;
  const total = cols * rows;
  const walls = new Uint8Array(total).fill(1);
  const visited = new Uint8Array(total);
  const idx = (c: number, r: number) => r * cols + c;

  const startIdx = idx(1, 1);
  walls[startIdx] = 0;
  visited[startIdx] = 1;
  const stack: number[] = [startIdx];

  while (stack.length > 0) {
    const cur = stack[stack.length - 1];
    const c = cur % cols;
    const r = (cur - c) / cols;
    const options: Array<[number, number]> = [];
    for (const [dc, dr] of DIRS) {
      const nc = c + dc * 2;
      const nr = r + dr * 2;
      if (nc < 1 || nr < 1 || nc > cols - 2 || nr > rows - 2) continue;
      const n = idx(nc, nr);
      if (!visited[n]) options.push([n, idx(c + dc, r + dr)]);
    }
    if (options.length === 0) {
      stack.pop();
      continue;
    }
    const [n, between] = options[Math.floor(Math.random() * options.length)];
    walls[between] = 0;
    walls[n] = 0;
    visited[n] = 1;
    stack.push(n);
  }

  // Braiding: open walls that sit between two corridors to create loops.
  for (let r = 1; r < rows - 1; r++) {
    for (let c = 1; c < cols - 1; c++) {
      const i = idx(c, r);
      if (!walls[i]) continue;
      const horiz = !walls[i - 1] && !walls[i + 1];
      const vert = !walls[i - cols] && !walls[i + cols];
      if (horiz !== vert && Math.random() < braid) walls[i] = 0;
    }
  }

  const dist = bfsDistances(cols, walls, startIdx);
  let exit = startIdx;
  let best = -1;
  for (let i = 0; i < total; i++) {
    if (dist[i] > best) {
      best = dist[i];
      exit = i;
    }
  }

  return { cols, rows, walls, start: startIdx, exit };
}

/** Breadth-first distance (in tiles) from `from` to every open tile. -1 = unreachable. */
export function bfsDistances(cols: number, walls: Uint8Array, from: number): Int32Array {
  const total = walls.length;
  const dist = new Int32Array(total).fill(-1);
  const queue = new Int32Array(total);
  let head = 0;
  let tail = 0;
  dist[from] = 0;
  queue[tail++] = from;
  while (head < tail) {
    const cur = queue[head++];
    const d = dist[cur] + 1;
    // Open tiles are always interior, so these neighbour indices are always valid.
    for (let k = 0; k < 4; k++) {
      const nb = k === 0 ? cur + 1 : k === 1 ? cur - 1 : k === 2 ? cur + cols : cur - cols;
      if (walls[nb] || dist[nb] >= 0) continue;
      dist[nb] = d;
      queue[tail++] = nb;
    }
  }
  return dist;
}
