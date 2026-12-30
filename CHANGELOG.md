# Changelog

## 0.2.6 — Portable players and developer tools

Changes since the previous public source release include the following.

- Build a [macOS DMG or Android ARM64 APK](docs/portable.md) with the H.E.R.O. artwork package. Both players match local cartridges by SHA-256, import and remove portable `.a8rs` packages and check for updates on request.
- Use touch controls on Android. On macOS, inspect memory, edit RAM, watch values, save and restore states or use package-defined destinations in the [developer console](README.md#developer-console-on-macos).
- Choose whether [MP4 recordings](README.md#record-gameplay) include the Studio menu, console and watches. The default keeps them out of the video.
- Add counter-driven parallax, lighting and tile highlights to [scene4](docs/scene4.md) with ASC8 and ASC9 plans. Earlier plans remain supported.

## 0.2.2 — About, Credits & Licensing

- Show the author, version, build, credits and project links in the macOS and Android libraries.
- Read bundled licenses, Atari800 credits and Altirra permission notices offline.
- Display optional A8RS package metadata and continue to load earlier packages.

## 0.1.0 — Developer Preview

First source release for macOS on Apple Silicon.

- Native Atari800 integration, 4× ANTIC-II output and offline frame replay.
- Cartridge-based ARS1 package selection and scene4 validation through ASC7.
- Tile maps, edge rules, materials, background restoration and animated Player/Missile atlases.
- [H.E.R.O. case study](examples/hero/README.md) with replacement artwork, original and enhanced views, and a local launcher.
- [Generated 6502 probe](examples/probe/README.md), regression tests and isolated build verification.
- [Web IDE roadmap](docs/ide.md) and [draft diagnostics API](docs/diagnostics-api.md).

Authors currently identify game-specific rules manually. Capture formats use the local ABI. The web IDE, commercial cartridges and private game packages are outside this release.
