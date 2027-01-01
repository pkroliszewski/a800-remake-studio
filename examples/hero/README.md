# Proof of concept — Artwork for H.E.R.O.

**You must provide your own ROM.** No game ROM is included.

The first room poses a small rendering puzzle. The rescuer drops through a shaft, lands on a ledge and approaches a wall. A new cave painting can show the shaft and the rocks, but the wall must disappear exactly when the game destroys it. The rescuer must also pass in front of the wall without leaving a rectangular patch behind.

A800 Remake Studio lets the original 6502 program decide what happens. The host observes the result and rebuilds the visible scene at four times the original resolution on each axis.

## The same frame in two views

| Original 8-bit graphics | Enhanced with ANTIC-II |
| --- | --- |
| [![Original game at the first mine entrance](media/original.png)](media/original.png) | [![Enhanced mine with the rescuer entering from above](media/enhanced.png)](media/enhanced.png) |

*Original screenshots from H.E.R.O. (© Activision) are shown solely for demonstration and technical comparison.*

Both images come from the same emulated frame. The original uses nearest-neighbor enlargement for a fair comparison. Follow either image to inspect the rotor, the breakable wall and the unchanged status panel.

## Level 1 in motion

![Animated gameplay from the first level of H.E.R.O.](media/level-1.gif)

This silent clip was recorded from the cartridge’s built-in demonstration with the replacement package active.

## Run the example

1. Follow the [macOS installation instructions](../../README.md#installation) through the build step.
2. Run `mkdir -p local` at the repository root. Place your own **16 KiB cartridge image** at **`local/hero.rom`**. The ROM stays outside the package and is ignored by Git.
3. Run the launcher from the repository root.

```bash
./examples/hero/run.sh
```

The launcher selects the included package, PAL timing and Altirra system replacements. Press **F4** to start, move with the **arrow keys** and fire with **Space**. [Remap the controls](../../README.md#keyboard-controls) from the **F1** menu. Try **Ctrl+F5** for the original view and **Ctrl+F6** for bump mapping. On some Mac keyboards you may need Fn as well.

### Cartridge identity

The example uses a standard 16 KiB cartridge (type 2). The launcher checks the full file against the SHA-256 digest in [manifest.json](manifest.json).

```text
43688ed4196d2995e1d4807b3eebb0abcd590639b1c7ae9b3f12a63f14d66798
```

Run `shasum -a 256 local/hero.rom` to check your file. A different revision may use different addresses for the same animation. The launcher stops on a mismatch. To validate just the package without a cartridge, run `python3 -B studio/run.py --package examples/hero --check`.

## How the remake works

### Choosing the mine background

The [profile](profile.json) samples the room byte at `$0022`. A value of zero selects the [entrance gallery](art/gallery.png). Later rooms use the [deeper gallery](art/gallery-deep.png). This lets the light return when a new level begins. Missing observations fall back to the original image.

### Keeping the wall separate

The [environment](environment.json) describes three bands of terrain, their palettes and lighting. The compositor draws the gallery, rock surfaces, destructible barriers and foreground objects in order. A transparent part of the rescuer’s artwork reveals the barrier behind it. The status panel retains the original game graphics.

### Recognizing the rescuer

A visible Player/Missile mask can be incomplete when a character crosses a boundary. This package also observes the descending copy loop at `$9BF0`. The adapter checks the sequence of 28 writes, the source pointer and the frame to identify a pose. The profile maps those observations to walking, flight and other states. The renderer uses the matching replacement artwork without writing to game RAM or changing collision masks.

### What the package contains

| File | Role |
| --- | --- |
| [manifest.json](manifest.json) | Cartridge identity, artwork names, copy observation and tracking parameters |
| [profile.json](profile.json) | Room selection and pose mappings |
| [environment.json](environment.json) | Terrain, lighting and flash settings |
| [art/](art/) | Replacement galleries, stone texture, barrier, six pose sheets and fallback artwork |
| `art/hero.a2p` | Data-only A2P2 pack with 24 matching records and their replacement PNGs |
| [run.sh](run.sh) | Local entry point for the shared Studio launcher |

The replacement artwork was supplied by **pkroliszewski**. The original game program is not distributed with this example.

## What this proves

The same game logic drives both views. The prototype still depends on one cartridge revision and the specialized `bands4` terrain layout. For new character-based projects, start with the [scene4 reference](../../docs/scene4.md) and the [generated probe](../probe/README.md).
