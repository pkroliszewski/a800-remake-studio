# From a game prototype to a reusable framework

## Strategy

Preserve the original rendering result while moving one decision at a time into package data. Keep the emulator responsible for hardware behavior. Compare identical captured input before and after each change.

| Prototype concern | Reusable operation | Regression case |
| --- | --- | --- |
| Entrance lighting | Conditional image layer | Return to the entrance on a later level |
| Destructible wall | Ordered background and foreground layers | Sprite crosses a wall |
| Player pose | Mask or observed copy source | First and last frame of an animation |
| Palette change | Material selection | Room change and darkness |
| Terrain edges | Neighbor rules | Inside corners and map boundaries |

The bands4 path still has specialized shading and terrain geometry. The scene4 path supports declarative maps, poses and palettes. They have separate capture formats. Keep the specialized implementation until tests demonstrate equivalent behavior for the features being moved.

## Verification

Start with the generated cartridge and compare the native raster before and after removing its package. Then check private reference scenes when available. Include scrolling, flashes, darkness, respawn, overlap and the HUD. Record unmatched cases instead of weakening a predicate to make one screenshot pass.

Before release, build from a clean checkout, review third-party notices and exclude private games, artwork, captured memory, configuration files and compiled binaries.
