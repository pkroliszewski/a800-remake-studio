# Working on A800 Remake Studio

Work from the repository root. Check `uname -a`, `pwd` and the working tree. Keep existing gameplay sessions and prototype backups intact. Write public documentation, UI strings and code comments in English. For package authoring, start with [USER.AGENTS.md](USER.AGENTS.md) and the [scene4 reference](docs/scene4.md).

## Boundaries

- Preserve 6502 timing, ANTIC and GTIA priorities, and collision behavior. Observe the game without writing its RAM, ROM or Player/Missile patterns. Keep game names, addresses and cartridge digests out of engine branches.
- `vendor/atari800` contains selected Atari800 sources and a macOS arm64 configuration. The CPU adapter observes STA abs,X. The frame counter advances before presentation. Accept CPU events only when `event_frame + 1 == current.frame`.
- `studio/run.py` selects packages. `packages/game.py` and `packages/scene.py` validate them and produce plans in `build/`. Reject ambiguity and paths outside the package. Never run scripts from packages.
- scene4 uses `scene_live.h` and `scene.h`. bands4 uses `live.h`, `frame.h` and the compositor in `antic2/`. Keep live and replay rendering consistent. Version ABI changes and preserve existing ARF1 captures.
- Protect the HUD, in-field scores, darkness, flashes and flicker. Test occlusion on respawn. Render bump effects after artwork and keep the original raster sharp.

## Checks

1. Run `bash test.sh`, then `python3 -B adapters/atari800/bootstrap.py`.
2. Run `python3 -B tests/acceptance.py` for a clean build with the generated cartridge. Optional private fixtures support `--hero` and `--long`. Direct runs of `tests/live.py` update captures. Use a disposable copy and preserve reference frames.
3. Reproduce adapter changes with the public probe. Keep the [IDE plan](docs/ide.md) separate from implemented CLI features. The [diagnostics API](docs/diagnostics-api.md) is a draft.
4. Before publishing, review licenses and tracked files. Exclude local games, private assets, ROMs, captures, memory dumps, generated plans and binaries. Publish only on explicit instruction.
