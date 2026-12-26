# How the ANTIC-II prototype works

The first integration used a local H.E.R.O. package. The public source tree contains the rendering mechanisms and a synthetic test cartridge. The game and art stay private.

## Display and scale

The emulated ANTIC and GTIA produce the native image. ANTIC-II is a host renderer. Its 336 × 240 input expands to 1344 × 960 at 4×. Each native pixel covers a 4 × 4 region. Replacement artwork supplies detail inside those regions. Display scaling to a window or fullscreen is a separate step.

## Observations

A hook in this project observes a hardware or CPU event. A RAM sample reports a byte at a chosen point. A store observer reports a write by a specific instruction. Missing writes must expire. These observations let a package distinguish states that can look identical in a screenshot.

## From game data to artwork

Player/Missile occupancy can identify a pose even when its color changes. In the prototype, tracking a copy loop also supplied a source marker. A package maps that evidence to artwork while the emulator keeps its original masks for collision detection. Terrain reconstruction, foreground occlusion and selective restoration determine what appears through transparent pixels.

## Where to look

| Concern | Source |
| --- | --- |
| Hardware observations | [observer.c](../adapters/atari800/antic2/observer.c) |
| Live scene capture | [scene_live.h](../adapters/atari800/scene_live.h) |
| Package compilation | [scene.py](../packages/scene.py) |
| Scene rendering | [scene.h](../adapters/atari800/scene.h) |
| Offline replay | [replay.c](../studio/replay.c) |

The specialized bands4 path retains assumptions from the prototype. Use [scene4](scene4.md) as the starting point for a new character-based game.
