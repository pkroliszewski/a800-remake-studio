# Capture, compare and replay

First [build Studio](../README.md) and run the [probe](../examples/probe/README.md). For a real cartridge, follow the [package guide](../USER.AGENTS.md). Use a local copy of the game and matching assets.

## Controls

| Key | Action |
| --- | --- |
| F4 | START |
| Ctrl+F5 | Toggle replacement artwork |
| Ctrl+F6 | Toggle bump mapping where supported |
| Ctrl+Shift+F6 | Change the lighting direction where supported |
| Ctrl+F9 | Save a frame under debug/ |

Some Apple keyboards require Fn. Movement and fire bindings depend on the emulator configuration. Use the standard 4× artwork view for replay captures. Other display modes can produce a diagnostic screenshot without a replay file.

## Replay a scene4 capture

Replace the package and frame paths with your own. The frame directory number can differ from the internal emulation counter.

```bash
build/inspect-frame debug/frame_000102/frame.asr
python3 -B studio/run.py --package games/my-game --replay debug/frame_000102/frame.asr build/replayed.png
cmp debug/frame_000102/enhanced.png build/replayed.png
```

An unchanged package and matching tools should reproduce an ordinary frame. Live fades require history. A single ASR1 replay shows the instantaneous scene. Capture again if your new rules require additional data.

## Optional private bands4 workflow

The H.E.R.O. helper requires a locally prepared package, artwork, cartridge and configuration. It is separate from the public probe.

```bash
bash run-hero.sh
bash run-hero.sh replay captures/standard/frame_000102/frame.arf build/replayed.png
python3 -B studio/review.py
```

The review tool creates `captures/index.html` from local standard and lit captures. Drag the divider to compare native output and replacement artwork. Check rotor alignment, wall overlap, entrance lighting and bump effects. Keep the entire capture directory when reporting a local issue. Avoid uploading memory dumps.
