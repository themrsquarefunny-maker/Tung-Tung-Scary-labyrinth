export interface MoveVector {
  x: number;
  y: number;
  sprint: boolean;
}

const MOVE_CODES = new Set([
  "ArrowUp",
  "ArrowDown",
  "ArrowLeft",
  "ArrowRight",
  "KeyW",
  "KeyA",
  "KeyS",
  "KeyD",
  "Space",
]);

/**
 * Unified input for keyboard and touch.
 * Move: WASD / arrows / joystick. Sprint: Shift, Space or RUN.
 * Crouch: C (toggle) or Ctrl (hold). Light: F. Interact: E (hold for doors / generators).
 * Pause: P or Esc.
 */
class InputManager {
  private keys = new Set<string>();
  private joyX = 0;
  private joyY = 0;
  private touchSprint = false;
  private touchInteract = false;
  private crouchLatch = false;
  private lightQueued = false;
  private interactQueued = false;
  private interactWasDown = false;
  onPause: (() => void) | null = null;

  private handleKeyDown = (e: KeyboardEvent) => {
    if (e.code === "Escape" || e.code === "KeyP") {
      e.preventDefault();
      if (!e.repeat) this.onPause?.();
      return;
    }
    if (MOVE_CODES.has(e.code) || e.code.startsWith("Shift") || e.code.startsWith("Control")) {
      e.preventDefault();
    }
    if (!e.repeat) {
      if (e.code === "KeyF") this.lightQueued = true;
      if (e.code === "KeyC") this.crouchLatch = !this.crouchLatch;
    }
    this.keys.add(e.code);
  };

  private handleKeyUp = (e: KeyboardEvent) => {
    this.keys.delete(e.code);
  };

  private handleBlur = () => this.reset();

  attach() {
    window.addEventListener("keydown", this.handleKeyDown);
    window.addEventListener("keyup", this.handleKeyUp);
    window.addEventListener("blur", this.handleBlur);
  }

  detach() {
    window.removeEventListener("keydown", this.handleKeyDown);
    window.removeEventListener("keyup", this.handleKeyUp);
    window.removeEventListener("blur", this.handleBlur);
  }

  reset() {
    this.keys.clear();
    this.joyX = 0;
    this.joyY = 0;
    this.touchSprint = false;
    this.touchInteract = false;
    this.crouchLatch = false;
    this.lightQueued = false;
    this.interactQueued = false;
    this.interactWasDown = false;
  }

  setJoy(x: number, y: number) {
    this.joyX = x;
    this.joyY = y;
  }

  setTouchSprint(v: boolean) {
    this.touchSprint = v;
  }

  setTouchInteract(v: boolean) {
    this.touchInteract = v;
  }

  toggleTouchLight() {
    this.lightQueued = true;
  }

  toggleTouchCrouch() {
    this.crouchLatch = !this.crouchLatch;
  }

  isCrouchLatched() {
    return this.crouchLatch;
  }

  getMove(): MoveVector {
    let x = 0;
    let y = 0;
    if (this.keys.has("ArrowLeft") || this.keys.has("KeyA")) x -= 1;
    if (this.keys.has("ArrowRight") || this.keys.has("KeyD")) x += 1;
    if (this.keys.has("ArrowUp") || this.keys.has("KeyW")) y -= 1;
    if (this.keys.has("ArrowDown") || this.keys.has("KeyS")) y += 1;
    if (x === 0 && y === 0) {
      x = this.joyX;
      y = this.joyY;
    }
    const sprint =
      this.keys.has("ShiftLeft") ||
      this.keys.has("ShiftRight") ||
      this.keys.has("Space") ||
      this.touchSprint;
    return { x, y, sprint };
  }

  isCrouching(): boolean {
    return this.crouchLatch || this.keys.has("ControlLeft") || this.keys.has("ControlRight");
  }

  /** Edge-triggered flashlight toggle. */
  consumeLight(): boolean {
    const v = this.lightQueued;
    this.lightQueued = false;
    return v;
  }

  isInteractHeld(): boolean {
    return this.keys.has("KeyE") || this.touchInteract;
  }

  /** Edge-triggered interact press (used for instant actions such as hiding). */
  consumeInteractPress(): boolean {
    const down = this.isInteractHeld();
    let pressed = false;
    if (down && !this.interactWasDown) pressed = true;
    if (this.interactQueued) {
      pressed = true;
      this.interactQueued = false;
    }
    this.interactWasDown = down;
    return pressed;
  }

  queueInteract() {
    this.interactQueued = true;
  }
}

export const input = new InputManager();
