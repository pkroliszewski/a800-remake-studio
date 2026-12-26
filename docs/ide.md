# A800 Remake Studio IDE · design and roadmap

**Planned after the Developer Preview.** The current distribution includes the CLI, package compiler, emulator and replay tools. The web interface and [diagnostics API](diagnostics-api.md) are proposals.

## First workflow

Open a local cartridge, record a short session and pause on an interesting frame. Click a sprite to see its coordinates, rendering source, pattern and other occurrences. Group the poses, export a sheet, import replacement art and review the changes across the recording. The finished [ARS1 package](scene4.md) should run through the existing launcher with the IDE closed.

| Panel | Purpose |
| --- | --- |
| Project | Cartridge revision, sessions, character sets, maps, sprites, palettes and assets |
| Preview | Native raster, enhanced output and difference view. Convert clicks to source coordinates after removing margins and scaling |
| Inspector | Frame, scanline, overlapping layers, hidden objects, evidence and matching rules |
| Atlas | Masks, poses, direction, anchor, sheet export and replacement |
| Timeline | Pause, step, find occurrences and compare revisions |

## Deterministic analysis

1. **Static analysis.** Record the cartridge digest, type and banks. View byte ranges as candidate bitmaps and character sets. A byte match in ROM can also be program code.
2. **Runtime capture.** Record ANTIC fetches, Display List instructions, map and character addresses, GTIA palette changes, scroll state and P/M positions and masks. Mid-scanline changes require timestamped events. End-of-frame RAM alone cannot reconstruct them.
3. **Provenance.** Link a raster sample to a fetch and the last observed write in the active bank. Keep CPU addresses distinct from file offsets. Stop at the last confirmed step when decompression, generated graphics or trace gaps break the chain. Retain multiple possible sources.
4. **Catalog.** Give patterns and occurrences separate identities. Hash a versioned encoding of kind, mode, dimensions and normalized bits. Store palette, channel, bank, coordinates and time with each occurrence. One mask may serve several roles. Let the author confirm names and pose order.
5. **Rules.** Edit RAM predicates, character codes, neighborhood rules, palette mappings, mask removal and P/M atlases. Show every match, rule conflict and unmatched frame before saving. Preserve unknown pixels.

Re-index identical input using the same analyzer and adapter versions, PAL/NTSC settings and event order. Compare normalized catalogs and decoded pixels. Report coverage and gaps. Unvisited rooms may contain undiscovered assets.

## Local architecture

- The native Atari800 adapter supplies observations. Inspection must preserve RAM, ROM, collision behavior and CPU event order.
- A proposed `studio/analyzer/` indexes recordings offline. SQLite holds a rebuildable index. JSON and PNG files remain the author’s source of truth.
- A proposed Python/FastAPI server in `studio/server/` handles local HTTP and WebSocket traffic. A React and TypeScript client in `studio/web/` draws previews on Canvas. Evaluate WebAssembly after native replay parity.
- Keep `studio/run.py`, `studio/new.py` and the compiler in `packages/`. Stage edits, validate and replay representative frames before committing a revision atomically. Support undo.
- Optional export for artists or AI includes only selected, authorized material, context, dimensions, margins, poses, anchor and style guidance. Exclude cartridges, memory dumps, CPU traces and local paths. Never upload automatically. Every essential operation must work offline.

## Delivery milestones

| IDE version | Acceptance criterion |
| --- | --- |
| 0.1 | Start the local probe, pause, step and inspect the same completed frame |
| 0.2 | Identify a clicked character or P/M pattern and report missing evidence |
| 0.3 | Index a recording twice with identical pattern and occurrence lists |
| 0.4 | Trace a copy to a bank and offset or explicitly report unknown provenance |
| 0.5 | Preview PNGs and reject invalid dimensions without losing the previous revision |
| 0.6 | Apply a neighbor rule to precisely the expected tiles in a fixture |
| 0.7 | Verify pose order, reflection and anchors during reversal and pause |
| 0.8 | Export and reimport a local art bundle without a service account |
| 0.9 | Report replay differences and run the package with the IDE disconnected |
| 1.0 | Complete a new package from analysis through launch without emulator edits |

Start with the [6502 probe](../examples/probe/README.md). A locally supplied character-based game such as Boulder Dash could serve as the next usability test. Track missing adapter features separately from game-specific rules.
