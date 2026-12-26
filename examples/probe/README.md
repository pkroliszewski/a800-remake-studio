# Run the 6502 probe

The generator writes a 16 KiB test cartridge, an ARS1 manifest, three PNGs and a scene description. Its loop writes 7 to $0600. Studio reads RAM, observes the CPU store and draws colored squares.

After [building Studio](../../README.md), run these commands from the repository root.

```bash
python3 -B examples/probe/create.py build/demo
python3 -B studio/run.py --package build/demo/games/probe --check
python3 -B studio/run.py --games build/demo/games --rom build/demo/probe.rom -xl-rev altirra -basic-rev altirra -pal
```

Reverse the animation frames in `build/demo/games/probe/scene.json` and rerun the last command. Append `--native -cart-type 2` to compare the original display. The automated test `python3 -B tests/probe.py` uses a temporary directory, checks replay consistency and verifies fallback after package removal.
