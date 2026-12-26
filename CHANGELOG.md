# Changelog

## 0.1.0 — Developer Preview

First source release for macOS on Apple Silicon.

- Native Atari800 integration, 4× ANTIC-II output and offline frame replay.
- Cartridge-based ARS1 package selection and scene4 validation through ASC7.
- Tile maps, edge rules, materials, background restoration and animated Player/Missile atlases.
- [H.E.R.O. case study](examples/hero/README.md) with replacement artwork, original and enhanced views, and a local launcher.
- [Generated 6502 probe](examples/probe/README.md), regression tests and isolated build verification.
- [Web IDE roadmap](docs/ide.md) and [draft diagnostics API](docs/diagnostics-api.md).

Authors currently identify game-specific rules manually. Capture formats use the local ABI. The web IDE, commercial cartridges and private game packages are outside this release.
