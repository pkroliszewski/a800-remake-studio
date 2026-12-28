#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cc -fobjc-arc -fblocks -Iadapters/atari800 tests/movie.m adapters/atari800/movie.m \
   -framework Cocoa -framework AVFoundation -framework CoreMedia -framework CoreVideo \
   -framework AudioToolbox -o "$work/test-movie"
unset ARS_RECORDINGS
(cd "$work" && ./test-movie)
