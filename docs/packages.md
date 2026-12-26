# Package design history

This design note explains the early [synthetic example](../examples/synthetic/README.md). The [scene4 reference](scene4.md) describes the current format.

## Three responsibilities

1. A manifest identifies the cartridge revision, renderer and package. A digest identifies an exact file. A title alone can cover incompatible revisions.
2. A profile identifies observable inputs and the rules that turn them into a scene or object. Keep addresses and conditions here.
3. Assets provide images for those decisions. Artists should be able to change a texture without changing the observation that selects it.

The synthetic example uses a fictional room byte. Zero selects an entrance color and positive values select a deeper scene. An invalid observation keeps the native raster. The first prototype used a similar distinction for illuminated entrances and darker interiors.

## Current layout

A scene4 package contains `manifest.json`, `scene.json` and usually `art/`. The author edits text and PNGs. The launcher compiles a bounded local plan. Cache files and memory captures are disposable and must stay out of distributed packages.

## Trust boundary

Accept data-only packages. Check the cartridge identity, reject duplicate matches and resolve asset paths inside the package. Verify image dimensions and resource limits before rendering. Keep source graphics and memory dumps local unless explicitly authorized for distribution.
