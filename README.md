# A800 Remake Studio

**0.1.0 · Developer Preview · macOS on Apple Silicon**

A800 Remake Studio lets you replace graphics in Atari 8-bit cartridge games while the original 6502 program runs in Atari800. Describe how to recognize a tile or sprite, supply a PNG, and compare the result against a captured frame. The emulator keeps running the game’s movement, scoring and collision logic.

[Installation](#installation) · [H.E.R.O. case study](examples/hero/README.md) · [Run the demo](examples/probe/README.md) · [Create a package](USER.AGENTS.md) · [Layer reference](docs/scene4.md) · [IDE roadmap](docs/ide.md) · [Changelog](CHANGELOG.md)

## Installation

The Developer Preview builds from source on **macOS with Apple Silicon**. It runs from the cloned folder. The build writes executables to `build/`, so you can keep the installation in your home directory.

### 1. Install the prerequisites

Open Terminal. If you have not installed the Xcode Command Line Tools, run the following command and finish the installer before continuing.

```bash
xcode-select --install
```

Install [Homebrew](https://brew.sh/) if needed and follow its shell setup instructions. The build expects the Apple Silicon prefix `/opt/homebrew`. Use Python 3.9 or later.

```bash
uname -m
brew --prefix
brew install python pkg-config libpng sdl2 lame readline
python3 --version
```

The first two commands should print `arm64` and `/opt/homebrew`. If they differ, check that Terminal is running natively and that the Apple Silicon Homebrew installation is on your PATH.

### 2. Clone and build

```bash
git clone https://github.com/pkroliszewski/a800-remake-studio.git
cd a800-remake-studio
bash test.sh
python3 -B adapters/atari800/bootstrap.py
```

Look for `Studio build OK`. You should now have `build/atari800`, `build/replay` and `build/inspect-frame`. Run the remaining commands from the repository root.

### 3. Verify the installation

```bash
python3 -B tests/probe.py
```

This headless test generates a small 6502 program and a graphics package. Look for `PASS native without packages, identical original, scene replay`. To repeat the entire build and test in a disposable directory, run `python3 -B tests/acceptance.py`.

### 4. Launch the demo

```bash
python3 -B examples/probe/create.py build/demo
python3 -B studio/run.py --games build/demo/games --rom build/demo/probe.rom -xl-rev altirra -basic-rev altirra -pal
```

You should see a teal square and a second square alternating between two colors. The probe demonstrates RAM and CPU observations, layer order and animation. It needs no commercial game files. On subsequent launches, run just the second command.

### 5. Try your own cartridge

Create the local directories and place a cartridge image you are authorized to use in `local/`. If you have a matching ARS1 package, place it in `games/my-game/` with `manifest.json` directly inside that folder.

```bash
mkdir -p local games
```

Replace the example filename with your own, then launch Studio.

```bash
python3 -B studio/run.py --rom "local/my-game.rom"
```

A matching package supplies its cartridge type. For a raw image without a package, specify the correct Atari800 type if prompted. For example, a standard 16 KiB cartridge uses `-cart-type 2`. See the [package authoring guide](USER.AGENTS.md) to start your own graphics pack.

### Troubleshooting

| Symptom | What to check |
| --- | --- |
| `pkg-config` cannot find a dependency | Run `pkg-config --modversion sdl2 libpng` and check the Homebrew prefix from step 1. |
| Missing `build/atari800` or `build/replay` | Run the bootstrap command from step 2 and check the first compiler error. |
| `No matching package. Native raster.` | Verify the package directory and cartridge revision with `python3 -B studio/run.py --rom "local/my-game.rom" --check`. |

## Proof of concept — Remaking H.E.R.O.

The original 6502 program still decides where the rescuer can fly, when dynamite explodes and which walls disappear. A800 Remake Studio observes those events and draws the mine and its inhabitants using replacement artwork by **pkroliszewski**.

| Original 8-bit graphics | Enhanced with ANTIC-II |
| --- | --- |
| [![Original H.E.R.O. mine entrance](examples/hero/media/original.png)](examples/hero/media/original.png) | [![Enhanced mine entrance at the same instant](examples/hero/media/enhanced.png)](examples/hero/media/enhanced.png) |

### Level 1 gameplay

![H.E.R.O. running with replacement artwork](examples/hero/media/level-1.gif)

[Read the full case study](examples/hero/README.md) to see how room detection, destructible walls and Player/Missile animation work together.

After [building Studio](#installation), place your 16 KiB cartridge at **`local/hero.rom`** relative to the repository root. The ROM is excluded from Git. The supported file has this SHA-256 digest.

```text
43688ed4196d2995e1d4807b3eebb0abcd590639b1c7ae9b3f12a63f14d66798
```

```bash
./examples/hero/run.sh
```

Press **F4** to start and **Ctrl+F5** to compare graphics during play.

## How it works

```mermaid
flowchart LR
    A[6502 program] --> B[ANTIC and GTIA]
    B --> C[Original raster]
    A --> D[CPU and RAM observations]
    B --> E[Player and missile masks]
    D --> F[Package rules]
    E --> F
    G[PNG artwork] --> H[ANTIC-II compositor]
    F --> H
    C --> H
    H --> I[4x display]
```

The launcher selects an ARS1 package by the SHA-256 digest of the cartridge. A package supplies data and artwork. Once the renderer supports the required operations, you can add or remove a package without recompiling. A cartridge without a matching package uses the native display path.

- **scene4** supports character maps, neighborhood rules, palette variants, animated textures and Player/Missile atlases. Package authors identify the relevant memory locations and masks.
- **bands4** contains specialized terrain and lighting logic from the first prototype. It still assumes a particular screen layout.

The public release includes the CLI, source code, synthetic examples and the H.E.R.O. graphics package. Game ROMs and the Montezuma’s Revenge package stay local. The [web IDE](docs/ide.md) and [diagnostics API](docs/diagnostics-api.md) are proposals. No AI service is required.

## Explore the project

| Task | Start here |
| --- | --- |
| Capture and replay a frame | [Developer guide](docs/getting-started.md) |
| Trace a rendered frame | [Architecture](docs/architecture.md) and [prototype notes](docs/prototype.md) |
| Work on the emulator | [Adapter](adapters/atari800/README.md), [core](core/README.md), [renderer](renderer/README.md) |
| Validate data or run tools | [Packages](packages/README.md), [CLI](studio/README.md), [tests](tests/README.md) |
| Understand the design history | [Package design](docs/packages.md) and [migration](docs/migration.md) |
| Contribute with an agent | [Contributor instructions](AGENTS.md) |

## License

A800 Remake Studio is distributed under [GNU GPL v3](LICENSE). See [third-party notices](THIRD_PARTY.md) for individual components. This is an independent project with no official affiliation with Atari.
