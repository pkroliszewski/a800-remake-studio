# Atari800 adapter

[bootstrap.py](bootstrap.py) builds the selected Atari800 sources and ANTIC-II integration. SDL2 presentation calls scene_present for scene4 and ars_present_frame for bands4. An incompatible raster or P/M buffer overflow can trigger native fallback. See [package rules](../../docs/scene4.md).
