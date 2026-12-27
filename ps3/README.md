# Tung Tung Scary — PS3 labyrinth

This directory is an independent PSL1GHT/SDL port. The Android and web files in
`src/` are not used by the PS3 build.

## Controls (DualShock 3, port 0)

- Left stick or D-pad: move
- Right stick: aim the flashlight
- L1 or R1: run
- L2 (hold): crouch
- Cross: interact; hold to unlock a door or install a fuse
- Triangle: toggle the flashlight
- Select: toggle the map
- Start or R3: pause/resume
- PS button: exit to the PS3 system

Find every key and restore every generator, then reach the exit. Rusty keys open
locked doors, fuses power generators, and battery cells restore the flashlight.

## Build

With the PS3DEV/PSL1GHT environment configured:

```sh
cd ps3
make pkg
```

The build produces `HBRW00001.pkg` and `HBRW00001.gnpdrm.pkg`. For HEN/CFW, use
the finalized `.gnpdrm.pkg` as appropriate for the console. A successful build
or package inspection is not a claim that the package has been installed or
tested on a console.

The portable game rules can be tested on a host without the PS3 SDK:

```sh
gcc -std=c99 -Wall -Wextra -Werror \
  ps3/source/game.c ps3/tests/game_test.c -lm -o /tmp/ps3-game-core-test
/tmp/ps3-game-core-test
```
