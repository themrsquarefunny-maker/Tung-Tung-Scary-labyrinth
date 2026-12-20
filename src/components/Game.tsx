import { useEffect, useRef, useState } from "react";
import { GameEngine, type Difficulty, type Hud, type LevelResult } from "../game/engine";
import { Renderer } from "../game/render";
import { input } from "../game/input";
import { HUD } from "./HUD";
import { TouchControls } from "./TouchControls";

export interface Session {
  id: number;
  level: number;
  score: number;
  lives: number;
  difficulty: Difficulty;
}

interface GameProps {
  session: Session;
  paused: boolean;
  isTouch: boolean;
  onLevelComplete: (r: LevelResult) => void;
  onGameOver: (score: number, level: number) => void;
  onTogglePause: () => void;
}

export function Game({ session, paused, isTouch, onLevelComplete, onGameOver, onTogglePause }: GameProps) {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const pausedRef = useRef(paused);
  const callbacks = useRef({ onLevelComplete, onGameOver, onTogglePause });
  const [hud, setHud] = useState<Hud | null>(null);
  const [failed, setFailed] = useState(false);

  useEffect(() => {
    callbacks.current = { onLevelComplete, onGameOver, onTogglePause };
  });

  useEffect(() => {
    pausedRef.current = paused;
    input.reset();
  }, [paused]);

  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas) return;

    let renderer: Renderer;
    try {
      renderer = new Renderer(canvas);
    } catch {
      setFailed(true);
      return;
    }
    const resize = () => renderer.resize(window.innerWidth, window.innerHeight);
    resize();

    const engine = new GameEngine(
      {
        level: session.level,
        score: session.score,
        lives: session.lives,
        difficulty: session.difficulty,
      },
      {
        onHud: (h) => setHud(h),
        onLevelComplete: (r) => callbacks.current.onLevelComplete(r),
        onGameOver: (s, l) => callbacks.current.onGameOver(s, l),
      },
    );
    setHud(engine.snapshot());

    input.attach();
    input.onPause = () => callbacks.current.onTogglePause();
    window.addEventListener("resize", resize);
    window.addEventListener("orientationchange", resize);

    let raf = 0;
    let last = performance.now();
    let alive = true;
    const loop = (now: number) => {
      if (!alive) return;
      const dt = Math.min(0.05, (now - last) / 1000);
      last = now;
      if (!pausedRef.current) engine.update(dt);
      renderer.draw(engine, now / 1000);
      raf = requestAnimationFrame(loop);
    };
    raf = requestAnimationFrame(loop);

    return () => {
      alive = false;
      cancelAnimationFrame(raf);
      window.removeEventListener("resize", resize);
      window.removeEventListener("orientationchange", resize);
      input.detach();
      input.onPause = null;
      input.reset();
    };
  }, [session]);

  if (failed) {
    return (
      <div className="fixed inset-0 flex items-center justify-center bg-black p-8 text-center font-mono text-sm text-red-300">
        This browser cannot draw the game canvas. Try a different browser to enter the dark.
      </div>
    );
  }

  return (
    <div
      className="fixed inset-0 touch-none select-none overflow-hidden bg-black"
      onContextMenu={(e) => e.preventDefault()}
    >
      <canvas ref={canvasRef} className="absolute inset-0 block h-full w-full" />
      {hud && <HUD hud={hud} isTouch={isTouch} onPause={onTogglePause} />}
      {isTouch && hud && (
        <TouchControls
          lightOn={hud.lightOn}
          crouching={hud.crouching}
          useEnabled={hud.prompt?.enabled ?? false}
          hidden={hud.hidden}
        />
      )}
    </div>
  );
}
