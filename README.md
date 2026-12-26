# A800 Remake Studio

**0.1.0 · Developer Preview · macOS on Apple Silicon**

A800 Remake Studio lets you replace graphics in Atari 8-bit cartridge games while the original 6502 program runs in Atari800. Describe how to recognize a tile or sprite, supply a PNG, and compare the result against a captured frame. The emulator keeps running the game’s movement, scoring and collision logic.

[Run the demo](examples/probe/README.md) · [Create a package](USER.AGENTS.md) · [Layer reference](docs/scene4.md) · [IDE roadmap](docs/ide.md) · [Changelog](CHANGELOG.md)

## Build and test

Install the Xcode Command Line Tools, Python 3.9 or later and Homebrew under `/opt/homebrew`. Run these commands from the repository root in Bash.

```bash
brew install pkg-config libpng sdl2 lame readline
bash test.sh
python3 -B adapters/atari800/bootstrap.py
python3 -B tests/probe.py
```

The headless test generates a small 6502 program and a graphics package. Look for `PASS native without packages, identical original, scene replay`. Use `python3 -B tests/acceptance.py` to repeat the build and tests in an isolated directory.

## See it in a window

```bash
python3 -B examples/probe/create.py build/demo
python3 -B studio/run.py --games build/demo/games --rom build/demo/probe.rom -xl-rev altirra -basic-rev altirra -pal
```

You should see a teal square and a second square alternating between two colors. The probe demonstrates RAM and CPU observations, layer order and animation. It needs no commercial game files.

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

The public release includes the CLI, source code and synthetic examples. The H.E.R.O. and Montezuma’s Revenge packages, game ROMs and private artwork stay local. The [web IDE](docs/ide.md) and [diagnostics API](docs/diagnostics-api.md) are proposals. No AI service is required.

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
