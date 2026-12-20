import { useRef, useState, type PointerEvent as ReactPointerEvent } from "react";
import { input } from "../game/input";

const STICK_MAX = 56;
const STICK_DEAD = 8;

interface StickView {
  ox: number;
  oy: number;
  x: number;
  y: number;
}

interface Props {
  lightOn: boolean;
  crouching: boolean;
  useEnabled: boolean;
  hidden: boolean;
}

/** Floating joystick anywhere on screen, plus RUN / USE / LIGHT / CROUCH buttons. */
export function TouchControls({ lightOn, crouching, useEnabled, hidden }: Props) {
  const [view, setView] = useState<StickView | null>(null);
  const [running, setRunning] = useState(false);
  const origin = useRef({ ox: 0, oy: 0 });
  const activeId = useRef<number | null>(null);

  const handleDown = (e: ReactPointerEvent<HTMLDivElement>) => {
    if (activeId.current !== null) return;
    activeId.current = e.pointerId;
    e.currentTarget.setPointerCapture(e.pointerId);
    origin.current = { ox: e.clientX, oy: e.clientY };
    setView({ ox: e.clientX, oy: e.clientY, x: e.clientX, y: e.clientY });
    input.setJoy(0, 0);
  };

  const handleMove = (e: ReactPointerEvent<HTMLDivElement>) => {
    if (activeId.current !== e.pointerId) return;
    const { ox, oy } = origin.current;
    const dx = e.clientX - ox;
    const dy = e.clientY - oy;
    const d = Math.hypot(dx, dy);
    let vx = 0;
    let vy = 0;
    if (d > STICK_DEAD) {
      const m = Math.min(1, (d - STICK_DEAD) / (STICK_MAX - STICK_DEAD));
      vx = (dx / d) * m;
      vy = (dy / d) * m;
    }
    input.setJoy(vx, vy);
    const k = Math.min(d, STICK_MAX);
    setView({ ox, oy, x: ox + (d > 0 ? (dx / d) * k : 0), y: oy + (d > 0 ? (dy / d) * k : 0) });
  };

  const handleUp = (e: ReactPointerEvent<HTMLDivElement>) => {
    if (activeId.current !== e.pointerId) return;
    activeId.current = null;
    input.setJoy(0, 0);
    setView(null);
  };

  const base =
    "absolute z-30 flex touch-none select-none items-center justify-center rounded-full border-2 font-mono tracking-[0.15em] shadow-[0_0_20px_rgba(0,0,0,0.6)] transition-colors active:scale-95";

  return (
    <>
      <div
        className="absolute inset-0 z-10 touch-none"
        onPointerDown={handleDown}
        onPointerMove={handleMove}
        onPointerUp={handleUp}
        onPointerCancel={handleUp}
      >
        {!view && (
          <div className="pointer-events-none absolute bottom-10 left-5 font-mono text-[10px] tracking-[0.25em] text-red-300/50">
            DRAG TO MOVE
          </div>
        )}
        {view && (
          <>
            <div
              className="pointer-events-none absolute h-28 w-28 -translate-x-1/2 -translate-y-1/2 rounded-full border-2 border-red-500/50 bg-red-950/20"
              style={{ left: view.ox, top: view.oy }}
            />
            <div
              className="pointer-events-none absolute h-12 w-12 -translate-x-1/2 -translate-y-1/2 rounded-full border border-red-300/70 bg-red-500/40"
              style={{ left: view.x, top: view.y }}
            />
          </>
        )}
      </div>

      {/* USE / hide */}
      <button
        type="button"
        className={`${base} bottom-32 right-5 h-20 w-20 text-[11px] ${
          useEnabled
            ? "border-amber-500 bg-amber-800/80 text-amber-50"
            : "border-zinc-600 bg-zinc-900/70 text-zinc-400"
        }`}
        onPointerDown={(e) => {
          e.preventDefault();
          e.currentTarget.setPointerCapture(e.pointerId);
          input.setTouchInteract(true);
          input.queueInteract();
        }}
        onPointerUp={() => input.setTouchInteract(false)}
        onPointerCancel={() => input.setTouchInteract(false)}
        onLostPointerCapture={() => input.setTouchInteract(false)}
        onContextMenu={(e) => e.preventDefault()}
      >
        {hidden ? "OUT" : "USE"}
      </button>

      {/* RUN */}
      <button
        type="button"
        className={`${base} bottom-8 right-5 h-20 w-20 text-xs ${
          running ? "border-red-400 bg-red-700/90 text-white" : "border-red-700/80 bg-red-950/70 text-red-100"
        }`}
        onPointerDown={(e) => {
          e.preventDefault();
          e.currentTarget.setPointerCapture(e.pointerId);
          input.setTouchSprint(true);
          setRunning(true);
        }}
        onPointerUp={() => {
          input.setTouchSprint(false);
          setRunning(false);
        }}
        onPointerCancel={() => {
          input.setTouchSprint(false);
          setRunning(false);
        }}
        onLostPointerCapture={() => {
          input.setTouchSprint(false);
          setRunning(false);
        }}
        onContextMenu={(e) => e.preventDefault()}
      >
        RUN
      </button>

      {/* LIGHT */}
      <button
        type="button"
        className={`${base} bottom-24 right-28 h-16 w-16 text-[10px] ${
          lightOn ? "border-amber-400 bg-amber-600/80 text-black" : "border-zinc-600 bg-zinc-900/80 text-zinc-300"
        }`}
        onPointerDown={(e) => {
          e.preventDefault();
          input.toggleTouchLight();
        }}
        onContextMenu={(e) => e.preventDefault()}
      >
        LIGHT
      </button>

      {/* CROUCH */}
      <button
        type="button"
        className={`${base} bottom-44 right-28 h-14 w-14 text-[9px] ${
          crouching ? "border-cyan-400 bg-cyan-700/80 text-white" : "border-zinc-600 bg-zinc-900/80 text-zinc-300"
        }`}
        onPointerDown={(e) => {
          e.preventDefault();
          input.toggleTouchCrouch();
        }}
        onContextMenu={(e) => e.preventDefault()}
      >
        CROUCH
      </button>
    </>
  );
}
