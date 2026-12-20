import { useState } from "react";
import type { Hud } from "../game/engine";
import { isMuted, setMuted } from "../game/audio";

export function fmtTime(s: number): string {
  const m = Math.floor(s / 60);
  const sec = Math.floor(s % 60);
  return `${String(m).padStart(2, "0")}:${String(sec).padStart(2, "0")}`;
}

const chip =
  "rounded-sm border border-red-900/70 bg-black/70 px-2.5 py-1.5 font-mono text-[10px] tracking-wider text-red-200 transition hover:bg-red-950/80 active:scale-95 sm:px-3 sm:text-[11px] sm:tracking-widest";

export function MuteButton({ className = "" }: { className?: string }) {
  const [muted, setMutedState] = useState(isMuted());
  return (
    <button
      type="button"
      className={`${chip} ${className}`}
      onClick={() => {
        const next = !isMuted();
        setMuted(next);
        setMutedState(next);
      }}
      aria-label={muted ? "Turn sound on" : "Turn sound off"}
    >
      {muted ? "SOUND OFF" : "SOUND ON"}
    </button>
  );
}

function Bar({
  label,
  value,
  color,
  warn = false,
  suffix,
}: {
  label: string;
  value: number;
  color: string;
  warn?: boolean;
  suffix?: string;
}) {
  const pct = Math.round(Math.min(1, Math.max(0, value)) * 100);
  return (
    <div className="w-32 max-w-[44vw] sm:w-52">
      <div className="mb-0.5 flex items-center justify-between gap-1 text-[9px] tracking-[0.14em] text-zinc-400 sm:tracking-[0.2em]">
        <span className={`truncate ${warn ? "text-red-400" : ""}`}>{label}</span>
        <span className={`shrink-0 ${warn ? "text-red-400" : ""}`}>{suffix ?? `${pct}%`}</span>
      </div>
      <div className="h-1.5 w-full overflow-hidden rounded-sm border border-zinc-700/80 bg-black/70">
        <div
          className={`h-full ${color} transition-[width] duration-150 ${warn ? "animate-pulse" : ""}`}
          style={{ width: `${pct}%` }}
        />
      </div>
    </div>
  );
}

function StatusChip({ text, tone }: { text: string; tone: "danger" | "safe" | "info" }) {
  const tones = {
    danger: "border-red-600 bg-red-950/80 text-red-200 animate-pulse",
    safe: "border-cyan-600/70 bg-cyan-950/70 text-cyan-200",
    info: "border-sky-700/70 bg-sky-950/60 text-sky-200",
  } as const;
  return (
    <span className={`rounded-sm border px-2 py-0.5 text-[9px] tracking-[0.2em] ${tones[tone]}`}>
      {text}
    </span>
  );
}

function ObjectiveRow({
  label,
  value,
  done,
  color,
}: {
  label: string;
  value: string;
  done: boolean;
  color: string;
}) {
  return (
    <div className="flex items-center justify-between gap-3 text-[11px] tracking-widest">
      <span className="text-zinc-400">{label}</span>
      <span className={done ? "text-emerald-300" : color}>{value}</span>
    </div>
  );
}

function PromptRing({ progress }: { progress: number }) {
  const r = 13;
  const c = 2 * Math.PI * r;
  return (
    <svg viewBox="0 0 32 32" className="h-8 w-8 -rotate-90">
      <circle cx="16" cy="16" r={r} fill="none" stroke="rgba(255,255,255,0.18)" strokeWidth="3" />
      <circle
        cx="16"
        cy="16"
        r={r}
        fill="none"
        stroke="#f0b429"
        strokeWidth="3"
        strokeLinecap="round"
        strokeDasharray={c}
        strokeDashoffset={c * (1 - Math.min(1, Math.max(0, progress)))}
      />
    </svg>
  );
}

export function HUD({ hud, isTouch, onPause }: { hud: Hud; isTouch: boolean; onPause: () => void }) {
  const overPar = hud.time > hud.parTime;
  const lowBattery = hud.battery < 25;
  const prompt = hud.prompt;

  return (
    <div className="pointer-events-none absolute inset-0 z-20 select-none font-mono text-red-100">
      {/* top-left: score + vitals */}
      <div
        className="absolute left-2 top-2 flex max-w-[46vw] flex-col gap-1.5 sm:left-4 sm:top-4 sm:gap-2"
        style={{ paddingTop: "env(safe-area-inset-top)", paddingLeft: "env(safe-area-inset-left)" }}
      >
        <div className="rounded-md border border-red-900/60 bg-black/70 px-2.5 py-1 shadow-[0_0_20px_rgba(120,0,0,0.35)] backdrop-blur-sm sm:px-3 sm:py-1.5">
          <div className="truncate text-[9px] uppercase tracking-[0.16em] text-red-400 sm:text-[10px] sm:tracking-[0.22em]">
            Lv {hud.level} · {hud.levelName}
          </div>
          <div className="text-lg font-bold tabular-nums text-amber-100 drop-shadow-[0_0_6px_rgba(255,180,80,0.5)] sm:text-2xl">
            {String(hud.score).padStart(6, "0")}
          </div>
        </div>
        <Bar
          label={hud.lightOn ? "BATTERY · ON" : "BATTERY · CHARGING"}
          value={hud.battery / 100}
          color={lowBattery ? "bg-red-600" : "bg-amber-500"}
          warn={lowBattery}
        />
        <Bar
          label="STAMINA"
          value={hud.stamina / 100}
          color={hud.exhausted ? "bg-zinc-500" : "bg-emerald-600"}
        />
        <Bar
          label="NOISE"
          value={hud.noise}
          color={hud.noise > 0.6 ? "bg-red-500" : "bg-orange-500"}
          warn={hud.noise > 0.8}
          suffix={hud.noise > 0.6 ? "LOUD" : hud.noise > 0.2 ? "AUDIBLE" : "QUIET"}
        />
        <div className="flex flex-wrap gap-1">
          {hud.hidden && <StatusChip text={hud.hideWitnessed ? "IT SAW YOU HIDE" : "HIDDEN"} tone={hud.hideWitnessed ? "danger" : "safe"} />}
          {hud.spotted && !hud.hidden && <StatusChip text="SPOTTED" tone="danger" />}
          {hud.crouching && <StatusChip text="CROUCHED" tone="info" />}
        </div>
      </div>

      {/* top-right: controls + objectives */}
      <div
        className="absolute right-2 top-2 flex max-w-[46vw] flex-col items-end gap-1.5 sm:right-4 sm:top-4 sm:gap-2"
        style={{ paddingTop: "env(safe-area-inset-top)", paddingRight: "env(safe-area-inset-right)" }}
      >
        <div className="flex flex-wrap items-center justify-end gap-1 sm:gap-1.5">
          <MuteButton className="pointer-events-auto" />
          <button type="button" onClick={onPause} className={`${chip} pointer-events-auto`} aria-label="Pause">
            PAUSE
          </button>
        </div>
        <div className="flex w-32 max-w-[44vw] flex-col gap-1 rounded-md border border-red-900/60 bg-black/70 px-2.5 py-1.5 backdrop-blur-sm sm:w-44 sm:px-3 sm:py-2">
          <div className="text-right text-base leading-none tracking-widest text-red-500 drop-shadow-[0_0_6px_rgba(255,0,0,0.6)]">
            {"♥".repeat(Math.max(0, hud.lives))}
          </div>
          <ObjectiveRow
            label="KEYS"
            value={`${hud.keys}/${hud.keysNeeded}`}
            done={hud.keys >= hud.keysNeeded}
            color="text-amber-200"
          />
          <ObjectiveRow
            label="POWER"
            value={`${hud.power}/${hud.powerNeeded}`}
            done={hud.power >= hud.powerNeeded}
            color="text-orange-300"
          />
          <div className="mt-0.5 flex items-center justify-between border-t border-red-950 pt-1 text-[10px] tracking-widest">
            <span className="text-orange-400/90">RUSTY ×{hud.rustyKeys}</span>
            <span className="text-yellow-200/90">FUSE ×{hud.fuses}</span>
          </div>
          <div className={`text-right text-[10px] tabular-nums tracking-widest ${overPar ? "text-red-400" : "text-zinc-400"}`}>
            {fmtTime(hud.time)}
            <span className="text-zinc-600"> / {fmtTime(hud.parTime)}</span>
          </div>
        </div>
      </div>

      {/* centre messages */}
      {hud.message && (
        <div
          key={hud.messageId}
          className="msg-pop absolute left-1/2 top-[24%] w-[92%] max-w-2xl -translate-x-1/2 break-words px-2 text-center font-horror text-xl text-red-300 drop-shadow-[0_0_12px_rgba(255,0,0,0.7)] sm:top-[16%] sm:text-4xl"
        >
          {hud.message}
        </div>
      )}
      {hud.event && (
        <div
          key={`e${hud.eventId}`}
          className="msg-pop absolute left-1/2 top-[33%] w-[92%] max-w-xl -translate-x-1/2 break-words px-2 text-center text-[10px] italic tracking-[0.2em] text-amber-300/80 sm:top-[27%] sm:text-xs sm:tracking-[0.3em]"
        >
          {hud.event}
        </div>
      )}

      {/* interaction prompt */}
      {prompt && (
        <div
          className={`absolute left-1/2 flex max-w-[calc(100vw-2rem)] -translate-x-1/2 items-center gap-2 rounded-sm border border-amber-700/70 bg-black/85 px-3 py-2 backdrop-blur-sm sm:bottom-10 ${
            isTouch ? "bottom-[calc(14.5rem+env(safe-area-inset-bottom))]" : "bottom-6"
          }`}
        >
          {prompt.hold > 0 ? (
            <PromptRing progress={prompt.progress} />
          ) : (
            <span className="flex h-7 w-7 items-center justify-center rounded-sm border border-cyan-600/70 text-[10px] text-cyan-200">
              {isTouch ? "USE" : "E"}
            </span>
          )}
          <div className="leading-tight">
            <div className={`text-[11px] tracking-[0.18em] ${prompt.enabled ? "text-amber-100" : "text-red-300"}`}>
              {prompt.label}
            </div>
            {prompt.enabled && (
              <div className="text-[9px] tracking-[0.2em] text-zinc-500">
                {prompt.hold > 0 ? (isTouch ? "HOLD USE" : "HOLD E") : isTouch ? "TAP USE" : "PRESS E"}
              </div>
            )}
          </div>
        </div>
      )}
    </div>
  );
}
