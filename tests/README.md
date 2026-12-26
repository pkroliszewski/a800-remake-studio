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
