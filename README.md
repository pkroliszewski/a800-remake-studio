<h1 align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/on-dark.svg">
    <img src="docs/assets/on-light.svg" width="520" alt="A800 Remake Studio">
  </picture>
</h1>

<p align="center"><strong>The games you remember. The way you imagined them.</strong></p>

<p align="center">
  <a href="examples/hero/README.md"><img src="examples/hero/media/level-1.gif" width="840" alt="H.E.R.O. Level 1 — the rescuer blasts through a wall and descends into the mine"></a>
</p>

| Original 8-bit graphics | Enhanced with ANTIC-II |
| --- | --- |
| [![Original H.E.R.O. mine entrance](examples/hero/media/original.png)](examples/hero/media/original.png) | [![Enhanced mine entrance at the same instant](examples/hero/media/enhanced.png)](examples/hero/media/enhanced.png) |

*Original screenshots from H.E.R.O. (© Activision) are shown solely for demonstration and technical comparison.*

Atari800 runs the original 6502 code, which controls movement, timing and collisions. A800 Remake Studio reads the game’s memory and graphics data to identify the room, terrain and sprites. ANTIC-II renders [Artwork for H.E.R.O.](examples/hero/README.md) by **Przemysław Króliszewski** at four times the original width and height.

**You must provide your own ROM.** No game ROM is included.

<p align="center">
  <strong><a href="#installation">Install</a> &nbsp;·&nbsp; <a href="#try-hero">Artwork for H.E.R.O.</a> &nbsp;·&nbsp; <a href="#documentation">Documentation</a> &nbsp;·&nbsp; <a href="#troubleshooting">Support</a> &nbsp;·&nbsp; <a href="#contribute">Contribute</a> &nbsp;·&nbsp; <a href="#sponsor">💗 Sponsor</a></strong>
</p>

<a id="sponsor"></a>

<h2 align="center">Sponsor A800 Remake Studio</h2>

<p align="center">
  Our goal is <strong>$250/month</strong> to build and test a native <strong>Windows</strong> version.<br>
  The <strong>first 25 unique sponsors</strong> earn permanent Founding Sponsor recognition.<br>
  Both one-time and monthly gifts count. We publish names only with permission.
</p>

<p align="center">
  <a href="https://github.com/sponsors/pkroliszewski/"><img src="docs/assets/github-sponsors.svg" width="172" height="32" alt="Sponsor on GitHub"></a><br>
  <a href="SPONSORS.md">Sponsors Hall of Fame</a>
</p>

<p align="center">A800 Remake Studio is free and open source. Everyone gets the same features, downloads and game packages.</p>

## Installation

The [portable player preview](docs/portable.md) adds a macOS DMG, an experimental ARM64 Android APK and a shared `.a8rs` format. Build locally, scan your ROM folder and choose an artwork package. **You must provide your own ROM.** No game ROM is included.

The **0.2.6 Developer Preview** builds from source on **macOS with Apple Silicon**. It runs from the cloned folder. The build writes executables to `build/`, so you can keep the installation in your home directory.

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

Choose [Artwork for H.E.R.O.](#try-hero) if you have the corresponding cartridge image, or [run the technical demo](#run-the-built-in-demo-without-a-game-rom) without one.

<a id="try-hero"></a>

## Proof of concept — Artwork for H.E.R.O.

[Read the full case study](examples/hero/README.md) to see how room detection, destructible walls and Player/Missile animation work together.

This artwork requires a matching **16 KiB** cartridge image that you are authorized to use. The game ROM is excluded from Git. Create a local directory first.

```bash
mkdir -p local
```

Copy the image to **`local/hero.rom`** in the repository, then check its SHA-256 digest.

```bash
shasum -a 256 local/hero.rom
```

Compare the result with the supported digest in the [package manifest](examples/hero/manifest.json).

```text
43688ed4196d2995e1d4807b3eebb0abcd590639b1c7ae9b3f12a63f14d66798
```

If the digest matches, launch the game.

```bash
./examples/hero/run.sh
```

Press **F4** to start, move with the **arrow keys** and fire with **Space**. Use **Ctrl+F5** to compare graphics during play. [Change the controls](#keyboard-controls).

## Run the built-in demo without a game ROM

This technical test generates its own cartridge. Run both commands the first time.

```bash
python3 -B examples/probe/create.py build/demo
python3 -B studio/run.py --games build/demo/games --rom build/demo/probe.rom -xl-rev altirra -basic-rev altirra -pal
```

You should see a teal square and a second square alternating between two colors. The probe demonstrates RAM and CPU observations, layer order and animation. On subsequent launches, run just the second command.

You can also validate the artwork package without a cartridge.

```bash
python3 -B studio/run.py --package examples/hero --check
```

## Try your own cartridge

Create the local directories and place a cartridge image you are authorized to use in `local/`. If you have a matching ARS1 package, place it in `games/my-game/` with `manifest.json` directly inside that folder.

```bash
mkdir -p local games
```

Replace the example filename with your own, then launch Studio.

```bash
python3 -B studio/run.py --rom "local/my-game.rom"
```

A matching package supplies its cartridge type. For a raw image without a package, specify the correct Atari800 type if prompted. For example, a standard 16 KiB cartridge uses `-cart-type 2`. See the [package authoring guide](USER.AGENTS.md) to start your own graphics pack.

## Start and Switch View

The Studio logo appears once before emulation starts. Press **Enter**, **Space** or **Esc** to skip it. The game starts in **Original 8-bit**. Use the game's normal START control. Studio never presses START for you.

With **Enhanced** selected (the default), as soon as the first complete game scene is ready, a two-second transition gradually reveals **A800RS Enhanced** from left to right while play and sound continue. If evidence is missing, the current Atari picture stays visible. In the mine example, the opening demo already shows the mine, so the transition can begin before START. After the reveal, the graphics package handles room changes and resets. Studio keeps your selected view until you switch it.

Press **Ctrl+Shift+F1** for the Studio menu. On a Mac with media keys, hold **Fn** as well. The menu pauses play and sound. Use **↑ / ↓** to select a row and **Enter** to apply it and leave the menu. **Esc** or the same shortcut resumes play without changes.

- **Display mode** toggles **8bit** and **Enhanced**. Select it again to cancel a pending switch. Without a matching package this row is disabled.
- **Fullscreen** toggles full screen on or off.
- **Record video from gameplay** starts an MP4 recording. The same row becomes **Stop recording**.
- **Settings → Recording → Record UI overlays** toggles the Studio menu, developer console and live watches in MP4 recordings.
- **Quit** saves any active recording and exits the emulator.

Studio remembers the display mode and fullscreen settings across games for your user account. On macOS, they live in `~/Library/Application Support/A800 Remake Studio/`. Fullscreen applies from the splash onward. Choosing **8bit** skips the automatic reveal until you select **Enhanced** again. The `-windowed` and `-fullscreen` flags override the saved window mode for one launch.

**F1** alone still opens the Atari800 settings.

Use `--native` for a session without the Studio presentation or graphics package. Package authors can define [readiness checks](docs/scene4.md#interactive-readiness).

## Developer console on macOS

Press the **backtick / tilde** key during play. The game and audio pause.
Type **help**, press **Enter** to run a command, use **↑ / ↓** for history and **Esc** to resume.
By default, recordings exclude the console and live watches. The backtick now opens the console
in Studio. Hold **Ctrl** with it to pass the modified key to Atari800.

| Command | Effect |
| --- | --- |
| `peek $80` | Read a RAM or ROM byte in hex and decimal. |
| `poke $80 9` | Change a writable RAM byte. Save first. Invalid edits can crash the game. |
| `watch $80 $81` / `watch off` | Show up to four live bytes or hide the overlay. |
| `save start` / `load start` | Replace a local snapshot or restore it and resume. |
| `warp` / `warp entrance` | List package destinations or apply one and resume. |
| `resume` | Close the console. |

Numbers default to decimal. Use `$` or `0x` for hexadecimal. Hardware I/O is excluded.
Slots use 1–32 ASCII letters, digits, hyphens or underscores. They live under
`~/Library/Application Support/A800 Remake Studio/states/<ROM SHA-256>/`.
Use only your own states. Each warp replaces the **prewarp** slot, so use
`load prewarp` to undo the last jump. Save a separate named slot before several jumps.

Package authors can add an optional `metadata.warps` object to the source manifest.
For example, `{"entrance":[[128,0],[129,20]]}` defines two decimal address/value pairs.
Choose addresses for your own cartridge and include the game's room initialization flags.
Use up to 16 names matching `[a-z][a-z0-9_-]{0,23}`, each with 1–16 distinct
writable addresses below 32768 and byte values. No scripts run. Only an explicit
warp command applies the edits.

## Record gameplay

Press **Ctrl+R** during play to start or stop recording. You can also use **Ctrl+Shift+F1** → **Record video from gameplay**. The red recording indicator in the upper-right corner is visible only while playing. To capture the entire transition to Enhanced, press **Ctrl+R** during the splash. Recording starts at the first game frame. Press the shortcut again during the splash to cancel.

Studio writes an H.264 MP4 with AAC audio to `recordings/` in the checkout used to launch the game. The filename uses the ROM stem and local stop time in `YYYYMMDDHHMM` format, for example `game_202612281530.mp4`. More recordings in the same minute get `_2`, `_3` and so on. Git ignores this folder.

The video follows the displayed 8bit or Enhanced game image before window scaling. **Settings → Recording → Record UI overlays** defaults to **Off**. Press **Enter** to toggle and **Esc** to go back. Studio saves this preference across games. With **On**, recordings include the Studio menu, console commands and live watches. Paused scenes retain their elapsed time with silence. With **Off**, these pauses are skipped. The recording indicator, notifications, splash and Atari800 F1 settings are always excluded. Audio comes directly from the emulated sound chip, even with playback disabled. Changing the audio sample rate, channel count or game image dimensions during capture ends the current clip. The recorder uses macOS system frameworks and requires no separate encoder installation.

## Keyboard controls

On a fresh install, **arrow keys** move the joystick on Port 1 and **Space** fires. Press **F4** for START (**Fn+F4** on some Macs).

To remap the keys, press **F1** → **Controller Configuration**. Set **Port 1** to **Keyboard 1**, then open **configure details** directly below it. Select a direction or **Trigger** (fire) and press the new key. Return to the game to save your changes. Studio saves the following Atari800 settings, including joystick ports, key bindings and sound. You can also use **Save Configuration** in the F1 menu.

On macOS, interactive Studio sessions use `~/Library/Application Support/A800 Remake Studio/atari800.cfg`. Studio imports the previous `private/atari.cfg` or `build/.atari800.cfg` on first launch if available. The old file stays intact. Automatic saving is enabled by default for the new profile. An explicit `-config` path uses a separate configuration.

Upgrading from an earlier build? Studio keeps your saved bindings. Use the same menu to switch from the numeric keypad and right Ctrl to arrows and Space.

## Troubleshooting

If these checks don’t solve the problem, [open a GitHub issue](https://github.com/pkroliszewski/a800-remake-studio/issues). Include your macOS version, the command you ran and the first error message. Keep ROMs, memory dumps and private assets out of reports.

| Symptom | What to check |
| --- | --- |
| `pkg-config` cannot find a dependency | Run `pkg-config --modversion sdl2 libpng` and check the Homebrew prefix from step 1. |
| Missing `build/atari800` or `build/replay` | Run the bootstrap command from step 2 and check the first compiler error. |
| `No matching package. Native raster.` | Verify the package directory and cartridge revision with `python3 -B studio/run.py --rom "local/my-game.rom" --check`. |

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

The public release includes the CLI, source code, synthetic examples and the artwork package. Game ROMs stay local. The [web IDE](docs/ide.md) and [diagnostics API](docs/diagnostics-api.md) are proposals. No AI service is required.

## Documentation

| Task | Start here |
| --- | --- |
| Create a graphics package | [Authoring guide](USER.AGENTS.md) and [layer reference](docs/scene4.md) |
| Build the macOS DMG or Android APK | [Portable players and the A8RS format](docs/portable.md) |
| Try an example | [Artwork for H.E.R.O.](examples/hero/README.md) and [6502 probe](examples/probe/README.md) |
| Follow development | [IDE roadmap](docs/ide.md) and [changelog](CHANGELOG.md) |
| Capture and replay a frame | [Developer guide](docs/getting-started.md) |
| Trace a rendered frame | [Architecture](docs/architecture.md) and [prototype notes](docs/prototype.md) |
| Work on the emulator | [Adapter](adapters/atari800/README.md), [core](core/README.md), [renderer](renderer/README.md) |
| Validate data or run tools | [Packages](packages/README.md), [CLI](studio/README.md), [tests](tests/README.md) |
| Understand the design history | [Package design](docs/packages.md) and [migration](docs/migration.md) |
| Contribute with an agent | [Contributor instructions](AGENTS.md) |

## Contribute

[Report installation bugs](https://github.com/pkroliszewski/a800-remake-studio/issues) or open a pull request with documentation fixes. See the [contribution guide](CONTRIBUTING.md) for clean installation tests, bug reports and graphics packages.

## License

Created by **Przemysław Króliszewski**. In the portable player, open **Studio** on macOS or **Studio menu** on Android for About, Credits and offline license texts. Use the information button next to a game to see its package credits and cartridge fingerprint.

A800 Remake Studio is distributed under [GNU GPL v3](LICENSE). See [third-party notices](THIRD_PARTY.md) for individual components. This is an independent project with no official affiliation with Atari.
