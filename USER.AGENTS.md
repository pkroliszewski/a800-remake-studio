# Create a game package with A800 Remake Studio

Use a local cartridge and artwork the user is authorized to use. Keep files on the machine. Preserve game timing, input and collisions. The 6502 runs the game and Studio changes the displayed image.

## Establish a baseline

Follow the [build instructions](README.md) and run the [probe](examples/probe/README.md). Determine the correct Atari800 cartridge type. The example uses type 2 for a standard 16 KiB cartridge. A file extension alone cannot identify the type.

```bash
python3 -B studio/new.py my-game local/my-game.rom --cart-type 2
python3 -B studio/run.py --package games/my-game --check
python3 -B studio/run.py --rom local/my-game.rom
```

The generator records a SHA-256 digest without copying the cartridge. It refuses to overwrite an existing directory. An empty layer list gives you the original raster at 4×. This launcher supports cartridges.

## Gather evidence

1. Record the machine model, PAL or NTSC, palette and game revision. Use Ctrl+F9 with artwork enabled. Capture motion, rest, overlap, room changes and death. Reserve separate frames for verification.
2. Review `original.png`, `analysis.png` and `metadata.json`. Run `build/inspect-frame debug/frame_000102/frame.asr` using your actual capture directory. Coordinates refer to the 336 × 240 source raster.
3. Locate the HUD, fonts and changing scores. Determine whether each target comes from a character set, bitmap or Player/Missile graphics. Check several frames before assigning roles.
4. To investigate a character map, add a range such as `"capture": [[1536,40]]` to `scene.json`. Each pair is a start address and a byte count. Recapture and compare changes with the display. Narrow the range and keep dumps private.
5. For sprites compare channel, dimensions, bits and position across poses. Use conditions to disambiguate reused patterns. Keep both a positive example and a near miss. Leave uncertain matches untouched.

## Replace one object

Start with the [layer reference](docs/scene4.md). Put PNGs under `art/` and use package-relative paths. An 8 × 8 tile requires a 32 × 32 PNG. Later layers cover earlier ones. Transparent pixels show whatever lies beneath them, including old sprite pixels.

Use `grid.erase` to restore the background under a known glyph. Supply true alpha. Use `pm_atlas` for multiple poses, verify the bottom-left anchor, and test reversal and overlap. Never paint over a hidden part of the player without checking priorities.

```bash
python3 -B studio/run.py --package games/my-game --check
python3 -B studio/run.py --package games/my-game --replay debug/frame_000102/frame.asr build/preview.png
```

Restart to pick up changes. Recapture after adding memory ranges or changing observation order. Existing ASR1 files support offline artwork changes that need no new samples. Compare live with Ctrl+F5.

## Acceptance

Show the same frame before and after. Check HUD preservation, unmatched objects, boundaries, animation and fallback. Test with the package outside the scanned directory or use `--native -cart-type 2` for the example type. Report commands, results, limitations and unsupported cases. Keep game-specific changes inside the package. If an engine feature is missing, describe the smallest reusable operation and preserve the working version.
