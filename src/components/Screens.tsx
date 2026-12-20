import type { ReactNode } from "react";
import type { SavedProgress } from "../App";
import { DIFFICULTY_LABEL, levelName, type Difficulty, type LevelResult } from "../game/engine";
import { fmtTime, MuteButton } from "./HUD";

const btnPrimary =
  "rounded-sm border border-red-700 bg-red-900/70 px-8 py-3 font-mono text-base tracking-[0.3em] text-red-50 shadow-[0_0_25px_rgba(255,0,0,0.35)] transition hover:bg-red-800 active:scale-95";
const btnGhost =
  "rounded-sm border border-zinc-700 bg-black/60 px-6 py-2.5 font-mono text-xs tracking-[0.25em] text-zinc-300 transition hover:border-red-800 hover:text-red-200 active:scale-95";

function Overlay({ children }: { children: ReactNode }) {
  return (
    <div className="fixed inset-0 z-40 flex items-center justify-center overflow-y-auto bg-black/85 p-4 backdrop-blur-sm sm:p-6">
      <div className="my-auto flex w-full max-w-md flex-col items-center gap-4 border border-red-900/70 bg-zinc-950/95 p-6 text-center shadow-[0_0_60px_rgba(150,0,0,0.35)] sm:p-8">
        {children}
      </div>
    </div>
  );
}

function MonsterSVG({ className = "" }: { className?: string }) {
  return (
    <svg viewBox="0 0 150 180" className={className} aria-hidden="true">
      <defs>
        <linearGradient id="woodBody" x1="0" x2="1">
          <stop offset="0" stopColor="#3a2010" />
          <stop offset="0.35" stopColor="#4a2c16" />
          <stop offset="0.65" stopColor="#8f5c2e" />
          <stop offset="1" stopColor="#3a2010" />
        </linearGradient>
      </defs>
      <ellipse cx="62" cy="172" rx="36" ry="7" fill="black" opacity="0.6" />
      <rect x="42" y="132" width="13" height="38" fill="#1a100a" />
      <rect x="66" y="132" width="13" height="38" fill="#1a100a" />
      <rect x="28" y="26" width="68" height="116" rx="22" fill="url(#woodBody)" />
      <path d="M32 60 q30 -6 60 0 M32 90 q30 6 60 0 M32 120 q30 -6 60 0" stroke="rgba(20,10,4,0.55)" strokeWidth="1.5" fill="none" />
      <ellipse cx="62" cy="26" rx="34" ry="11" fill="#d9a866" />
      <ellipse cx="62" cy="26" rx="22" ry="6.5" fill="none" stroke="#8a5a2e" strokeWidth="2" />
      <ellipse cx="62" cy="26" rx="11" ry="3" fill="none" stroke="#8a5a2e" strokeWidth="1.5" />
      <ellipse cx="46" cy="66" rx="13" ry="15" fill="#f3ecdc" />
      <ellipse cx="80" cy="66" rx="13" ry="15" fill="#f3ecdc" />
      <circle cx="49" cy="69" r="7" fill="#d10000" />
      <circle cx="83" cy="69" r="7" fill="#d10000" />
      <circle cx="49" cy="69" r="3" fill="#000" />
      <circle cx="83" cy="69" r="3" fill="#000" />
      <path d="M30 48 L58 60 M94 48 L66 60" stroke="#120803" strokeWidth="6" strokeLinecap="round" />
      <ellipse cx="62" cy="108" rx="26" ry="16" fill="#120304" />
      <path d="M42 98 l5 12 l5 -12 M52 96 l5 14 l5 -14 M62 96 l5 14 l5 -14 M72 96 l5 14 l5 -14 M82 98 l-5 12" fill="#efe4c8" />
      <g transform="rotate(-22 100 128)">
        <rect x="95" y="58" width="12" height="78" rx="6" fill="#d8c396" />
        <rect x="99" y="128" width="4" height="22" fill="#2a1608" />
        <circle cx="100" cy="90" r="2.5" fill="#5a0000" />
        <circle cx="103" cy="74" r="2" fill="#5a0000" />
      </g>
      <circle cx="100" cy="128" r="6" fill="#5a3418" />
    </svg>
  );
}

const MANUAL: Array<{ title: string; body: string; accent: string; icon: ReactNode }> = [
  {
    title: "IT HEARS YOU",
    body: "Running is loud. Cans, glass and loose planks are louder. It investigates noise, then searches the area.",
    accent: "text-orange-300 border-orange-900/60",
    icon: (
      <svg viewBox="0 0 24 24" className="h-5 w-5" fill="none" stroke="currentColor" strokeWidth="1.6">
        <path d="M4 9v6h4l5 4V5L8 9H4z" />
        <path d="M17 8a5 5 0 0 1 0 8M20 5a9 9 0 0 1 0 14" />
      </svg>
    ),
  },
  {
    title: "HIDE AND HOLD STILL",
    body: "Slip into a locker to break the hunt. If it watches you climb in, it will drag you back out.",
    accent: "text-cyan-300 border-cyan-900/60",
    icon: (
      <svg viewBox="0 0 24 24" className="h-5 w-5" fill="none" stroke="currentColor" strokeWidth="1.6">
        <rect x="5" y="3" width="14" height="18" rx="1.5" />
        <path d="M8 7h8M8 10h8M15 15h1.5" />
      </svg>
    ),
  },
  {
    title: "THE LIGHT IS BORROWED",
    body: "Your beam drains its cell and makes you visible. Switch it off to recharge, or scavenge battery cells.",
    accent: "text-amber-300 border-amber-900/60",
    icon: (
      <svg viewBox="0 0 24 24" className="h-5 w-5" fill="none" stroke="currentColor" strokeWidth="1.6">
        <rect x="3" y="8" width="14" height="8" rx="2" />
        <path d="M17 10h3v4h-3M7 12h4" />
      </svg>
    ),
  },
  {
    title: "RUSTY KEYS, RUSTY DOORS",
    body: "Sealed doors block the maze. Each one eats a single rusty key, always hidden somewhere you can already reach.",
    accent: "text-orange-400 border-orange-950",
    icon: (
      <svg viewBox="0 0 24 24" className="h-5 w-5" fill="none" stroke="currentColor" strokeWidth="1.6">
        <circle cx="7" cy="12" r="3.5" />
        <path d="M10.5 12H21M17 12v4M20 12v3" />
      </svg>
    ),
  },
  {
    title: "RESTORE THE POWER",
    body: "Find fuses, hold them into every generator. The lamps wake up, and so does everything nearby.",
    accent: "text-emerald-300 border-emerald-900/60",
    icon: (
      <svg viewBox="0 0 24 24" className="h-5 w-5" fill="none" stroke="currentColor" strokeWidth="1.6">
        <path d="M13 2 4 14h6l-1 8 9-12h-6l1-8z" />
      </svg>
    ),
  },
  {
    title: "COLLECT EVERY KEY",
    body: "Golden keys plus full power unseal the exit. Finish untouched for a GHOST bonus.",
    accent: "text-yellow-200 border-yellow-900/50",
    icon: (
      <svg viewBox="0 0 24 24" className="h-5 w-5" fill="none" stroke="currentColor" strokeWidth="1.6">
        <path d="M4 21V5a2 2 0 0 1 2-2h8a2 2 0 0 1 2 2v16M4 21h14M12 12h1.5" />
      </svg>
    ),
  },
];

const DIFFS: Difficulty[] = ["calm", "standard", "nightmare"];
const DIFF_DESC: Record<Difficulty, string> = {
  calm: "Slower hunter, kinder battery. Learn the systems.",
  standard: "The intended nightmare. Balanced hunt and light.",
  nightmare: "It hears further, searches longer, and the cell dies fast.",
};

export function MenuScreen({
  highScore,
  difficulty,
  saved,
  onDifficulty,
  onStart,
  onContinue,
  onClearSave,
}: {
  highScore: number;
  difficulty: Difficulty;
  saved: SavedProgress | null;
  onDifficulty: (d: Difficulty) => void;
  onStart: () => void;
  onContinue: () => void;
  onClearSave: () => void;
}) {
  return (
    <div className="fixed inset-0 overflow-y-auto bg-black">
      <div className="fog pointer-events-none fixed inset-0" />
      <div className="pointer-events-none fixed inset-0 bg-[radial-gradient(ellipse_at_center,transparent_30%,black_100%)]" />
      <div className="relative z-10 mx-auto flex min-h-full max-w-3xl flex-col items-center gap-4 px-4 pb-10 pt-14 text-center sm:gap-5 sm:px-5 sm:py-10">
        <div className="absolute right-3 top-3 sm:right-4 sm:top-4">
          <MuteButton className="pointer-events-auto" />
        </div>
        <MonsterSVG className="sway h-28 w-auto drop-shadow-[0_0_30px_rgba(200,0,0,0.45)] sm:h-36" />
        <p className="font-mono text-[10px] tracking-[0.45em] text-red-500/80 sm:text-[11px] sm:tracking-[0.6em]">
          A WOODEN NIGHTMARE
        </p>
        <h1 className="font-horror flicker max-w-full break-words text-3xl leading-none text-red-600 sm:text-6xl">
          ESCAPE FROM
        </h1>
        <h2 className="font-horror flicker max-w-full break-words text-4xl leading-none text-red-500 sm:text-7xl">
          TUNG TUNG SAHUR
        </h2>

        <div className="w-full max-w-md">
          <div className="mb-2 font-mono text-[10px] tracking-[0.4em] text-zinc-500">CHOOSE YOUR DREAD</div>
          <div className="grid grid-cols-3 gap-2">
            {DIFFS.map((d) => (
              <button
                key={d}
                type="button"
                onClick={() => onDifficulty(d)}
                className={`rounded-sm border px-2 py-2 font-mono text-[10px] tracking-[0.15em] transition active:scale-95 sm:text-xs ${
                  difficulty === d
                    ? "border-red-600 bg-red-900/70 text-red-50 shadow-[0_0_18px_rgba(255,0,0,0.3)]"
                    : "border-zinc-800 bg-black/60 text-zinc-400 hover:border-red-900 hover:text-red-200"
                }`}
              >
                {DIFFICULTY_LABEL[d]}
              </button>
            ))}
          </div>
          <p className="mt-2 min-h-[2.5rem] text-xs leading-relaxed text-zinc-500">{DIFF_DESC[difficulty]}</p>
        </div>

        <div className="flex flex-col items-center gap-2">
          {saved ? (
            <>
              <button type="button" className={btnPrimary} onClick={onContinue}>
                CONTINUE · LEVEL {saved.level}
              </button>
              <div className="flex flex-wrap items-center justify-center gap-2 font-mono text-[10px] tracking-[0.2em] text-zinc-400">
                <span>
                  SAVED · SCORE {String(saved.score).padStart(6, "0")} · {saved.lives} LIVES ·{" "}
                  {DIFFICULTY_LABEL[saved.difficulty]}
                </span>
                <button
                  type="button"
                  onClick={onClearSave}
                  className="underline decoration-zinc-700 underline-offset-2 transition hover:text-red-400"
                >
                  CLEAR
                </button>
              </div>
              <button type="button" className={btnGhost} onClick={onStart}>
                NEW RUN
              </button>
            </>
          ) : (
            <button type="button" className={btnPrimary} onClick={onStart}>
              START RUNNING
            </button>
          )}
        </div>

        <div className="grid w-full gap-2 text-left sm:grid-cols-2">
          {MANUAL.map((m) => (
            <div key={m.title} className={`flex gap-3 border bg-black/50 p-3 ${m.accent}`}>
              <div className="mt-0.5 shrink-0">{m.icon}</div>
              <div>
                <div className="font-mono text-[11px] tracking-[0.18em]">{m.title}</div>
                <p className="mt-1 text-[11px] leading-relaxed text-zinc-400">{m.body}</p>
              </div>
            </div>
          ))}
        </div>

        <div className="grid w-full gap-4 border-y border-red-950 py-5 text-left font-mono text-xs text-zinc-300 sm:grid-cols-2">
          <div>
            <div className="mb-1 tracking-widest text-red-400">KEYBOARD</div>
            WASD / Arrows — move
            <br />
            Shift / Space — run · C or Ctrl — crouch
            <br />
            F — flashlight · E — use / hide (hold)
            <br />
            P / Esc — pause
          </div>
          <div>
            <div className="mb-1 tracking-widest text-red-400">TOUCH</div>
            Drag anywhere — move
            <br />
            RUN — sprint · CROUCH — sneak
            <br />
            LIGHT — torch · USE — doors, fuses, lockers
            <br />
            PAUSE button — pause
          </div>
        </div>

        <div className="font-mono text-xs tracking-[0.3em] text-amber-200/80">
          BEST SCORE · {String(highScore).padStart(6, "0")}
        </div>
      </div>
    </div>
  );
}

export function PauseScreen({
  difficulty,
  onResume,
  onRestart,
  onSaveAndQuit,
  onMenu,
}: {
  difficulty: Difficulty;
  onResume: () => void;
  onRestart: () => void;
  onSaveAndQuit: () => void;
  onMenu: () => void;
}) {
  return (
    <Overlay>
      <div className="font-horror flicker text-5xl text-red-500 sm:text-6xl">PAUSED</div>
      <p className="text-sm text-zinc-400">
        It is still listening. <span className="text-red-300">{DIFFICULTY_LABEL[difficulty]}</span> difficulty.
      </p>
      <div className="w-full border-y border-red-950 py-3 text-left font-mono text-[11px] leading-relaxed text-zinc-400">
        <span className="text-red-400">MOVE</span> WASD / drag · <span className="text-red-400">RUN</span> Shift
        <br />
        <span className="text-red-400">CROUCH</span> C · <span className="text-red-400">LIGHT</span> F ·{" "}
        <span className="text-red-400">USE</span> E (hold for doors and fuses)
      </div>
      <button type="button" className={btnPrimary} onClick={onResume}>
        RESUME
      </button>
      <div className="flex flex-wrap justify-center gap-2">
        <button type="button" className={btnGhost} onClick={onSaveAndQuit}>
          SAVE & QUIT
        </button>
        <button type="button" className={btnGhost} onClick={onRestart}>
          RESTART RUN
        </button>
        <button type="button" className={btnGhost} onClick={onMenu}>
          MAIN MENU
        </button>
      </div>
    </Overlay>
  );
}

export function LevelCompleteScreen({ result, onNext }: { result: LevelResult; onNext: () => void }) {
  const nextLives = Math.min(5, result.lives + 1);
  const rows: Array<[string, string, string?]> = [
    ["Time", fmtTime(result.time)],
    ["Keys", `${result.keys}/${result.keysTotal}`],
    ["Generators", `${result.generators} online`],
    ["Doors forced", `${result.doors}`],
    ["Time bonus", `+${result.timeBonus}`],
    ["Level bonus", `+${result.levelBonus}`],
    ["Lives", `${result.lives} → ${nextLives}`, "+1 life"],
  ];
  if (result.ghostBonus > 0) rows.push(["Ghost bonus", `+${result.ghostBonus}`, "never caught"]);
  return (
    <Overlay>
      <div className="font-mono text-xs tracking-[0.4em] text-emerald-400">
        LEVEL {result.level} SURVIVED · PROGRESS SAVED
      </div>
      <h2 className="font-horror flicker text-5xl text-red-500 sm:text-6xl">ESCAPED</h2>
      <p className="text-sm text-zinc-400">
        {levelName(result.level)} is behind you. Something worse is waiting below.
      </p>
      <div className="w-full divide-y divide-red-950 border-y border-red-950 font-mono text-xs sm:text-sm">
        {rows.map(([label, value, note]) => (
          <div key={label} className="flex items-center justify-between py-1.5">
            <span className="text-zinc-400">{label}</span>
            <span className="text-zinc-100">
              {value}
              {note && <span className="ml-2 text-[10px] text-emerald-400">{note}</span>}
            </span>
          </div>
        ))}
        <div className="flex items-center justify-between py-3">
          <span className="tracking-widest text-amber-200">TOTAL SCORE</span>
          <span className="text-2xl font-bold tabular-nums text-amber-100">
            {String(result.score).padStart(6, "0")}
          </span>
        </div>
      </div>
      <button type="button" className={btnPrimary} onClick={onNext}>
        DESCEND TO LEVEL {result.level + 1}
      </button>
    </Overlay>
  );
}

export function GameOverScreen({
  score,
  level,
  best,
  record,
  onRetry,
  onMenu,
}: {
  score: number;
  level: number;
  best: number;
  record: boolean;
  onRetry: () => void;
  onMenu: () => void;
}) {
  return (
    <div className="fixed inset-0 z-40 flex items-center justify-center overflow-y-auto bg-black p-6">
      <div className="fog pointer-events-none absolute inset-0 opacity-70" />
      <div className="relative my-auto flex w-full max-w-md flex-col items-center gap-5 text-center">
        <div className="font-mono text-xs tracking-[0.5em] text-red-500/80">YOU WERE TAKEN ON LEVEL {level}</div>
        <h2 className="font-horror flicker text-6xl text-red-600 sm:text-8xl">TAKEN</h2>
        <p className="max-w-sm text-sm text-zinc-400">
          The wooden thing found you in the dark. Tap, knock, repeat. Maybe next time you'll hear it sooner.
        </p>
        <div className="w-full border-y border-red-950 py-4 font-mono">
          <div className="text-xs tracking-[0.3em] text-zinc-500">FINAL SCORE</div>
          <div className="text-4xl font-bold tabular-nums text-amber-100">{String(score).padStart(6, "0")}</div>
          <div className="mt-2 text-xs tracking-[0.3em] text-amber-200/80">
            BEST · {String(best).padStart(6, "0")}
            {record && <span className="ml-3 text-emerald-400">NEW RECORD</span>}
          </div>
        </div>
        <button type="button" className={btnPrimary} onClick={onRetry}>
          TRY AGAIN
        </button>
        <button type="button" className={btnGhost} onClick={onMenu}>
          MAIN MENU
        </button>
      </div>
    </div>
  );
}
