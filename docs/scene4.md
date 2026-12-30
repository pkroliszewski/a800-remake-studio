# ARS1 packages and scene4 layers

The launcher scans `games/*/manifest.json` and selects one package by the SHA-256 digest of the complete cartridge file. Override the directory with `--games`. No match preserves native output. Invalid data or duplicate matches stop startup. An explicit `--package` still checks cartridge identity during live play. Explicit replay needs no cartridge. Keep captures paired with the right game.

## Generated example

```bash
python3 -B examples/probe/create.py build/demo
python3 -B studio/run.py --package build/demo/games/probe --check
python3 -B studio/run.py --games build/demo/games --rom build/demo/probe.rom -xl-rev altirra -basic-rev altirra -pal
```

The 6502 loop stores 7 at address 1536. A teal square and an animated square demonstrate layering. See the [generator](../examples/probe/create.py) and [authoring guide](../USER.AGENTS.md). Here is a sample scene for this probe.

```json
{
  "observations": {
    "cell": {"kind":"ram.u8","address":1536},
    "write": {"kind":"sta.abs_x","pc":32772}
  },
  "capture": [[1538,4]],
  "layers": [
    {"kind":"grid","address":1536,"shape":[2,1],"code":7,
     "offset":[20,20],"size":[8,8],"frames":["teal.png"],"when":{"write":7}},
    {"kind":"image","size":[8,8],"offset":[17,24],"position":["cell",null],
     "frames":["amber.png","pink.png"],"period":1,"when":{"cell":[7,8]}},
    {"kind":"pm","size":[8,8],"channel":0,"bits":"ffffffffffffffff","frames":["pink.png"]}
  ]
}
```

## Rules and composition

| Field | Behavior |
| --- | --- |
| observations | Up to 64 named samples. `ram.u8` reads MEMORY_mem at 0–49151. `sta.abs_x` records the last accumulator value for STA abs,X at the specified PC during the completed frame. A missing store yields an invalid sample |
| capture | Up to 64 optional [start, byte count] RAM ranges saved in local ASR1 in addition to the maps used by layers |
| layers | Up to 256 layers in drawing order from back to front. An empty list preserves the original |
| when | All predicates must match. A number tests equality and a pair specifies an inclusive range. Missing samples skip the layer |
| offset, position | Signed native pixel offsets plus two optional byte observations. Use null for an unchanged axis. Rendering clips at the frame boundary |
| size, frames, period | Native width and height, 1–64 PNGs at 4× and emulation frames per phase. Timing follows the global frame counter |
| key | Optional RGB integer in decimal. Ordinary layers test the native raster. Background restoration has special rules below |
| image | Fixed or computed position |
| grid | Byte map at address. Shape is columns and rows. Stride defaults to the width in bytes. Match (byte & mask) == code. Default mask is 255. Use one layer per code |
| pm | Match channel 0–7, dimensions up to 64 × 64 and exact bits from inspect-frame. Pack rows consecutively, most significant bit first, with no row padding. Coordinates start at the object origin |

The compiler selects ASC1 through ASC7 according to the features used. Limits include 64 MiB of decoded textures and four million pre-scaling samples per frame. Packages contain data only. ASR1 and ARF1 use local ABI layouts and may differ across platforms.

## Renderer boundaries

**scene4** reads known RAM maps. Authors supply coordinates and conditions. Character banks, mid-line Display List changes, priorities and scrolling are not automatically reconstructed.

**bands4** uses calibrated regions in a 336 × 240 raster, two backgrounds, A2P2 masks, a descending copy loop, lighting, shadows and bump mapping. Inputs include manifest.json, profile.json, environment.json and art/. PNG atlases hold 24 variants per size ordered by cell, phase and reflection. ARF1 records resolved copy markers. Capture again after changing the CPU observation point. The three 40-line bands and shading assumptions remain specific to the prototype.

## Autotiling

An `autotile` layer uses grid geometry and the full map with variants, corners, ledges and keys in place of frames, period and key.

```json
{"kind":"autotile","address":14336,"shape":[40,25],"size":[8,8],"offset":[8,24],
 "code":12,"ledges":[1,2,3],"keys":[8664895,5179136,9462052],
 "variants":{"core":"art/stone-core.png","NE":"art/stone-NE.png"},
 "corners":{"WN":"art/inside-WN.png"}}
```

The renderer reads eight masked neighbors. Name exposed sides in NESW order. Missing variants fall back to the required core. Map boundaries count as connected. Ledges join from the sides and below. When two adjacent sides connect but the diagonal is open, a matching NE, ES, SW or WN corner can overlay the tile. The optional keys list restricts drawing to up to 16 source colors. An empty list accepts all colors.

## Room transitions · ASC2

The optional top-level transition watches a contiguous RAM range. This example watches 40 × 21 cells below the HUD.

```json
{
  "transition": {
    "watch": [14496, 840],
    "threshold": 64,
    "quiet": 2,
    "out": 10,
    "in": 6,
    "limit": 24,
    "areas": [[8, 56, 320, 168], [104, 19, 104, 37]]
  }
}
```

Choose a stable map without counters or animated data. A change of at least `threshold` bytes between successive frames triggers the transition. Studio holds the last complete image and dims one to four disjoint [x, y, width, height] rectangles in native pixels over `out` frames. The remaining regions retain their previous brightness.

After `quiet` unchanged frames or `limit` waiting frames, Studio reveals the current image over up to `in` frames. Emulation continues. Frame-number gaps reset history. Continuous scrolling may retrigger this effect.

ASR1 omits transition history. During a fade, enhanced.png records the presented image while a single-frame replay shows the instantaneous scene. Evaluate transitions with a sequence of live frames.

## Repeated textures · ASC3

Supply repeat, replace and background on a grid and omit key.

```json
{
  "kind": "grid", "address": 4096, "shape": [40, 20],
  "size": [8, 8], "offset": [8, 64], "code": 36, "mask": 252,
  "repeat": [6, 1], "replace": [8664895, 1991279], "background": 263172,
  "frames": ["art/strip-00.png", "art/strip-01.png"], "period": 2
}
```

Each PNG covers the full repeated area, here 192 × 32 pixels. Grid-relative column and row modulo the repeat dimensions select the texture slice. Code and mask still determine cell visibility. Before drawing the background, the renderer replaces listed RGB values only in matched cells. Other colors remain protected. Draw this layer after the background and before sprites. Test contact at several phases.

## Animation probes · ASC4

The optional probe on a repeated grid reads the original raster, even if the program has already updated character memory for the next frame.

```json
"probe": {"code": 7, "row": 0, "color": 1991279, "columns": [0, 2, 4, 6]}
```

For each occurrence of the exact probe code, count matches to color at the zero-based row and columns in native pixels. No votes skip the layer and its erasure. One column gates ordinary period-based animation. Otherwise, supply one column per frame in sheet order. The highest vote count wins, with the first index breaking ties. Use a frequent central code to drive belt ends and middle segments together. Separate independent belts by grid or probe code.

## Palette materials · ASC5

Use materials on autotile, non-repeating grid and image layers.

```json
"materials": {
  "sample": [2, 0],
  "sets": [[6400582, "art/materials/moss"], [6842472, "art/materials/granite"]]
}
```

Sample the original raster at a zero-based offset inside every matching cell. A strict majority selects one folder for the entire layer. A tie, unknown color or missing samples retain the base files and filters. Grid layers also admit the selected color for replacement. Keep invisible wall colors out of the visible palette.

Each of up to 16 folders must contain matching filenames and dimensions. Neighborhood rules stay shared. All variants count toward the texture budget. An image layer also requires `source`, the zero-based index of a fixed grid or autotile layer.

## Transparent glyph replacement · ASC6

A plain grid accepts `erase` with 1–16 pairs of original ink and background RGB values. For example, `"erase": [[8664895,263172],[11567686,86307]]` handles two palettes. Omit key, repeat and materials. Each source must be unique and separate from every background.

The renderer restores matching source pixels before the background image tests its key. Replacement art may cover only colors in the pairs. Other colors remain visible. Identical sprite and glyph colors cannot be distinguished by RGB alone. Use transparent PNGs without a painted copy of the old mask. RAM and the captured raster remain intact.

## Player/Missile atlases · ASC7

A pm_atlas layer matches exact masks on selected channels. Supply one horizontal PNG strip of count frames, each four times the declared size.

```json
{"kind":"pm_atlas","channels":[0,1],"size":[8,8],"sheet":"art/object.png",
 "count":2,"limit":4,"background":263172,
 "poses":[{"size":[2,2],"bits":"e0","frame":0},
          {"size":[2,2],"bits":"d0","frame":1,"mirror":true}]}
```

- Each of up to 32 poses specifies a mask up to 32 × 32, packed most significant bit first with zero padding in the final byte.
- Without period, the mask selects the frame. With period, add the integer quotient of the global frame counter and period to the pose’s frame index (default 0), modulo count (1–64). Mirror flips the art horizontally.
- The anchor is the lower left of the mask. Offset moves the replacement only.
- Use this feature over a uniform logical background. Only matched bits restore background. Two overlapping masks require a second match before shared pixels are cleared. P/M data alone cannot recover hidden terrain or all GTIA priorities.
- Limit bounds instances per frame from 1 to 128. Unmatched and excess patterns retain native graphics. Each allowed instance costs the largest mask area plus its artwork area.

## Interactive readiness

Add an optional `readiness` object to `manifest.json`. The generated probe uses this condition because its 6502 loop writes the value 7 to its single active cell. Its CPU observation must also be present in the rendered frame.

```json
{
  "readiness": {
    "checks": [[1536, 7, 7]]
  }
}
```

Each check is an inclusive `[RAM address, minimum byte, maximum byte]` range. All 1–16 distinct addresses must match. Select a verified post-load marker or a combination of final writes that distinguishes gameplay from title and partially populated maps. Test resets and other rooms. Neither an arbitrary tile nor an unchanged map proves completion. Optional `room` names a RAM byte identifying the room. Optional `minPatterns` requires 0–128 valid P/M patterns. Use it only when their presence is a reliable condition. A watched map replacement also invalidates the current generation.

The compiler emits a separate little-endian ARV1 record for interactive use. Its header contains magic, a 16-bit room address (65535 for absent), an 8-bit minimum pattern count and an 8-bit check count. Each check contains a 16-bit address and two bytes. Both compiler and loader reject out-of-range addresses (valid 0–49151), duplicate checks and inverted ranges. No changes to ASC, ASR1 or ARF1 are needed.

Legacy scene4 packages without explicit evidence stay in Original during interactive play. Legacy bands4 can use verified terrain, viewport and slot evidence. For games that reuse playable geometry in attract mode, provide a gameplay check as well. During startup, Studio tracks the map but suppresses package fades. Once Enhanced is active, the package controls its usual fade-out, hold and fade-in. A uniform watched region with no visible Player/Missile patterns is treated as a cleared reset map. Other rooms can finish the hold after the configured quiet period even if they lack the first room’s startup markers. The package limit still bounds the hold. Missing startup markers never switch the player back to Original after handoff.

## Counter-driven panoramas · ASC8

An optional top-level `panorama` in scene.json enables a stationary backdrop
and a scrolling scene.
Players before 0.2.3 need an upgrade. Without this block the compiler continues
to emit the earliest suitable ASC revision.

- `clip` gives x, y, width and height in 1344 × 960 output pixels. `before`
  is the index of the first foreground layer. Moving scenes replace the preceding
  background layers. Keep all foreground objects after that boundary.
- `still` and `moving` are lists of required [RAM address, byte] pairs.
  The stationary plane uses the RGB key `key`. The `dark` pair selects
  brightness `dim` on a 0–255 scale. Moving mode samples the background
  ink at the upper left of the clip. Reserve that pixel for background.
  Sprite erasure runs first and retains foreground ownership.
- `timer` contains the coarse and fine remaining-time addresses, duration
  and ticks per unit. The fine byte counts from the full rate down to one.
  `finish` contains the stages-remaining address, within-stage position
  address, stage count, start and end. Keep the stage byte above the count
  during normal play. Freeze the timer during the finish.
- `timeline` gives the timed share, total units and initial fade length.
  `shade` gives the header height, gradient start and end, header strength
  and initial darkness. `loading` identifies an inactive display page.
  During continuous live playback the previous frame is retained for up to
  30 frames while switching pages. Seeking discards this presentation hold.
- `planes` lists the stationary image, one or more moving layers in draw
  order, then the finishing image. Plane dimensions and positions are in
  pixels relative to the clip. Vertical displacement equals `travel` times
  progress, with smoothstep easing on the last plane. Each PNG is decoded,
  mirrored if requested, premultiplied and resized at load time. The runtime
  interpolates fractional rows without wrapping. The 64 MiB decoded plan
  budget includes the resized planes.

The additional RAM bytes use the existing ASR1 capture mask. A legacy capture
without these signals uses the existing layers. No host clock or persistent
animation state is required.

## Screen lighting and tile highlights · ASC9

An optional `panorama.sunlight` block enables an RGB Screen pass. The
`before` index is zero-based in the original plane list. The light texture
spans the clip, using `y` and `travel` in output pixels. Black contributes
no light. The renderer preserves destination alpha and draws later planes,
foreground objects and HUD glyphs normally.

The `minimum` coarse count is inclusive. `ticksPerSecond` converts timer
ticks to animation time. The `flashRegister` byte is captured for diagnostics.
Exposure follows the continuous timer independently of the random ink phase.
`tiles` lists four 8 × 8 masked grid layers in reading order. Their shared
origin drives a diagonal band inside the sprite alpha and a small crown
sparkle. Keep both source inks in each grid's erase mapping.

The compiler emits ASC8 if the optional file is absent. Other invalid
resources still fail validation. ASC9 uses the ASC8 plane layout with an
additional representation for a shared opaque, unscaled image. A zero PNG
length is followed by the layer index. The plane list ends with eight
little-endian words (insertion index, phase address, minimum, tick rate,
four tile indices) and the light plane. Shared textures count only once
against the 64 MiB decoded budget. Earlier plans retain their original format.
