# Remaking Montezuma’s Revenge

The first chamber shows how a few repeated characters can become a temple. Bricks form steps, a rope disappears through a shaft and two platforms look similar but behave differently. The original 6502 program still decides where the explorer can stand and when a platform vanishes.

| Original 8-bit graphics | Enhanced with ANTIC-II |
| --- | --- |
| [![Temple entrance in the original game](media/original.png)](media/original.png) | [![The same frame with the temple artwork](media/enhanced.png)](media/enhanced.png) |

## Run the example

Follow the [installation instructions](../../README.md#installation). From the repository root, create the local directory.

```bash
mkdir -p local
```

Place your own **16 KiB** cartridge image that you are authorized to use at `local/montezuma.rom`. The ROM is excluded from Git. The launcher checks its SHA-256 digest against the [manifest](manifest.json) before starting the emulator.

```text
4e8218eb3c4be50493e6630a737956806490d1678653c4fce0e00961d7a3170d
```

```bash
./examples/montezuma/run.sh
```

Use the **arrow keys** to move and climb. Press **Space** to jump. Open the [Studio menu](../../README.md#start-and-switch-view) with **Ctrl+Shift+F1** to compare graphics or toggle fullscreen.

To check the package and artwork without a cartridge, run the following command after building Studio.

```bash
python3 -B studio/run.py --package examples/montezuma --check
```

## The silver key

Descend the rope in the center of the entrance. In the next chamber, jump to the right, climb down the long ladder and time your jump over the rolling skull. Climb the ladder on the left and jump to collect the silver key. Watch the inventory and score change together.

![The explorer jumps over the skull with the silver key visible on the left](media/silver-key.png)

## How the package draws a room

The [scene definition](scene.json) uses the [scene4 renderer](../../docs/scene4.md). The package supplies the rules and [replacement artwork](art/).

- **Masonry.** Neighboring characters determine which tile edges are exposed. Material variants reuse that geometry across differently colored rooms.
- **Moving surfaces.** Separate rules track the disappearing bridge and the conveyor. The timing and direction come from the game.
- **Characters.** Player/Missile patterns select poses for the explorer and frames for enemies. Standing still on a ladder keeps the same pose.
- **Room changes.** After Studio’s initial reveal, the package watches the room map. It fades the previous image while the next room is being drawn, then brings the new scene into view.

This developer preview targets the cartridge revision above. If you spot a mismatch, include the room, the action and a screenshot in your report. Keep ROMs and memory dumps private.
