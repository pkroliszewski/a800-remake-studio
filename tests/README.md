# Test guide

Run `bash test.sh` from the repository root for core and data tests. Run `python3 -B tests/acceptance.py` for a disposable source build, the generated cartridge, live and replay comparison, and package removal. See [the probe](../examples/probe/README.md).

The optional `--hero` and `--long` workflows require private fixtures. Use a disposable copy for tests that update captures. Do not regenerate references to hide a failure.

| Scenario | Expected behavior |
| --- | --- |
| Invalid package or duplicate digest | Explicit startup error |
| Missing package | Native output |
| Missing or stale observation | Skip the affected rule |
| Transparent sprite edge | Preserve the underlying layer |
| Overlapping objects | Respect coverage and layer order |
| Room transition | Preserve HUD and clear stale history |
| Palette changes | Select a supported material or fall back |
| Frame replay | Reproduce an unchanged scene outside live fades |

For private regressions also check flashes, darkness, scroll boundaries and respawn. See [capture instructions](../docs/getting-started.md).

## Gameplay recording

Run `bash tests/movie.sh` on macOS with access to the system media encoders. It uses synthetic frames and PCM in a temporary directory. It checks both tracks, their durations, filenames and repeated recording. The encoder test is separate from headless acceptance.

For a live check, start recording with **Ctrl+R**, open the Studio menu, change display mode and stop with the menu. Start again from the menu and quit while recording. Check that the clips play with game sound, menu time is absent, and no recording badge appears in the video.
