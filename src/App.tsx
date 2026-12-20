import { useCallback, useEffect, useMemo, useState } from "react";
import { Game, type Session } from "./components/Game";
import { MenuScreen, PauseScreen, LevelCompleteScreen, GameOverScreen } from "./components/Screens";
import { initAudio, startDrone, stopDrone } from "./game/audio";
import type { Difficulty, LevelResult } from "./game/engine";

type Screen = "menu" | "playing" | "paused" | "levelComplete" | "gameover";

const HIGH_SCORE_KEY = "tung-tung-high-score";
const DIFFICULTY_KEY = "tung-tung-difficulty";
const SAVED_GAME_KEY = "tung-tung-saved-game";
const MAX_LIVES = 5;

export interface SavedProgress {
  level: number;
  score: number;
  lives: number;
  difficulty: Difficulty;
  savedAt: number;
}

function loadSavedProgress(): SavedProgress | null {
  try {
    const raw = localStorage.getItem(SAVED_GAME_KEY);
    if (!raw) return null;
    const data = JSON.parse(raw) as Partial<SavedProgress>;
    if (
      typeof data.level === "number" &&
      data.level >= 1 &&
      typeof data.score === "number" &&
      typeof data.lives === "number" &&
      data.lives >= 1 &&
      (data.difficulty === "calm" || data.difficulty === "standard" || data.difficulty === "nightmare")
    ) {
      return {
        level: data.level,
        score: data.score,
        lives: Math.min(MAX_LIVES, data.lives),
        difficulty: data.difficulty,
        savedAt: typeof data.savedAt === "number" ? data.savedAt : Date.now(),
      };
    }
  } catch {
    /* storage unavailable */
  }
  return null;
}

function persistProgress(p: SavedProgress) {
  try {
    localStorage.setItem(SAVED_GAME_KEY, JSON.stringify(p));
  } catch {
    /* storage unavailable */
  }
}

function removeSavedProgress() {
  try {
    localStorage.removeItem(SAVED_GAME_KEY);
  } catch {
    /* storage unavailable */
  }
}

function loadHighScore(): number {
  try {
    return Number(localStorage.getItem(HIGH_SCORE_KEY) ?? 0) || 0;
  } catch {
    return 0;
  }
}

function loadDifficulty(): Difficulty {
  try {
    const v = localStorage.getItem(DIFFICULTY_KEY);
    if (v === "calm" || v === "standard" || v === "nightmare") return v;
  } catch {
    /* storage unavailable */
  }
  return "standard";
}

export default function App() {
  const [screen, setScreen] = useState<Screen>("menu");
  const [difficulty, setDifficulty] = useState<Difficulty>(loadDifficulty);
  const [session, setSession] = useState<Session>({
    id: 0,
    level: 1,
    score: 0,
    lives: 3,
    difficulty: "standard",
  });
  const [result, setResult] = useState<LevelResult | null>(null);
  const [over, setOver] = useState({ score: 0, level: 1, record: false });
  const [best, setBest] = useState<number>(loadHighScore);
  const [saved, setSaved] = useState<SavedProgress | null>(loadSavedProgress);

  const isTouch = useMemo(
    () =>
      typeof window !== "undefined" &&
      (window.matchMedia("(pointer: coarse)").matches || "ontouchstart" in window || navigator.maxTouchPoints > 0),
    [],
  );

  const chooseDifficulty = useCallback((d: Difficulty) => {
    setDifficulty(d);
    try {
      localStorage.setItem(DIFFICULTY_KEY, d);
    } catch {
      /* storage unavailable */
    }
  }, []);

  const startGame = useCallback(() => {
    initAudio();
    startDrone();
    setSession((s) => ({ id: s.id + 1, level: 1, score: 0, lives: 3, difficulty }));
    setScreen("playing");
  }, [difficulty]);

  const continueGame = useCallback(() => {
    if (!saved) return;
    initAudio();
    startDrone();
    setDifficulty(saved.difficulty);
    setSession((s) => ({
      id: s.id + 1,
      level: saved.level,
      score: saved.score,
      lives: saved.lives,
      difficulty: saved.difficulty,
    }));
    setScreen("playing");
  }, [saved]);

  const clearSave = useCallback(() => {
    removeSavedProgress();
    setSaved(null);
  }, []);

  const handleLevelComplete = useCallback((r: LevelResult) => {
    const nextProgress: SavedProgress = {
      level: r.level + 1,
      score: r.score,
      lives: Math.min(MAX_LIVES, r.lives + 1),
      difficulty: session.difficulty,
      savedAt: Date.now(),
    };
    persistProgress(nextProgress);
    setSaved(nextProgress);
    setResult(r);
    setScreen("levelComplete");
  }, [session.difficulty]);

  const saveAndQuit = useCallback(() => {
    const progress: SavedProgress = {
      level: session.level,
      score: session.score,
      lives: session.lives,
      difficulty: session.difficulty,
      savedAt: Date.now(),
    };
    persistProgress(progress);
    setSaved(progress);
    stopDrone();
    setScreen("menu");
  }, [session]);

  const handleGameOver = useCallback(
    (score: number, level: number) => {
      const record = score > best && score > 0;
      const nextBest = Math.max(best, score);
      setBest(nextBest);
      try {
        localStorage.setItem(HIGH_SCORE_KEY, String(nextBest));
      } catch {
        /* storage unavailable */
      }
      setOver({ score, level, record });
      stopDrone();
      setScreen("gameover");
    },
    [best],
  );

  const nextLevel = useCallback(() => {
    if (!result) return;
    const lives = Math.min(MAX_LIVES, result.lives + 1);
    setSession((s) => ({
      id: s.id + 1,
      level: result.level + 1,
      score: result.score,
      lives,
      difficulty: s.difficulty,
    }));
    setScreen("playing");
  }, [result]);

  const togglePause = useCallback(() => {
    setScreen((s) => (s === "playing" ? "paused" : s === "paused" ? "playing" : s));
  }, []);

  const toMenu = useCallback(() => {
    stopDrone();
    setScreen("menu");
  }, []);

  // Auto-pause when the tab is hidden so the monster doesn't get you while you're away.
  useEffect(() => {
    const onVis = () => {
      if (document.hidden) setScreen((s) => (s === "playing" ? "paused" : s));
    };
    document.addEventListener("visibilitychange", onVis);
    return () => document.removeEventListener("visibilitychange", onVis);
  }, []);

  const inGame = screen === "playing" || screen === "paused";

  return (
    <div className="fixed inset-0 bg-black font-mono text-zinc-200">
      {screen === "menu" && (
        <MenuScreen
          highScore={best}
          difficulty={difficulty}
          saved={saved}
          onDifficulty={chooseDifficulty}
          onStart={startGame}
          onContinue={continueGame}
          onClearSave={clearSave}
        />
      )}

      {inGame && (
        <Game
          key={session.id}
          session={session}
          paused={screen === "paused"}
          isTouch={isTouch}
          onLevelComplete={handleLevelComplete}
          onGameOver={handleGameOver}
          onTogglePause={togglePause}
        />
      )}

      {screen === "paused" && (
        <PauseScreen
          difficulty={session.difficulty}
          onResume={togglePause}
          onRestart={startGame}
          onSaveAndQuit={saveAndQuit}
          onMenu={toMenu}
        />
      )}

      {screen === "levelComplete" && result && <LevelCompleteScreen result={result} onNext={nextLevel} />}

      {screen === "gameover" && (
        <GameOverScreen
          score={over.score}
          level={over.level}
          best={best}
          record={over.record}
          onRetry={startGame}
          onMenu={toMenu}
        />
      )}
    </div>
  );
}
