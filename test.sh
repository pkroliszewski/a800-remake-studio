#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
python3 -B packages/compile.py examples/synthetic/example.json build/synthetic.arp
cc -std=c99 -O2 -Wall -Wextra -Werror -I. core/scene.c renderer/layers.c tests/core.c -o build/test-core
build/test-core build/synthetic.arp
python3 -B tests/profile.py
python3 -B packages/environment.py examples/synthetic/environment.json build/synthetic.env1
cc -std=c99 -Wall -Wextra -Werror -I. tests/environment.c -o build/test-environment
build/test-environment
python3 -B tests/catalog.py
cc -std=c99 -O2 -I. -Iadapters/atari800/antic2 tests/transition.c renderer/layers.c $(pkg-config --cflags --libs libpng) -o build/test-transition
build/test-transition
cc -std=c99 -O2 -I. -Iadapters/atari800/antic2 tests/repeat.c renderer/layers.c $(pkg-config --cflags --libs libpng) -o build/test-repeat
build/test-repeat
cc -std=c99 -Wall -Wextra -Werror -I. tests/presentation.c -o build/test-presentation
build/test-presentation
python3 -B tests/portable.py
cc -std=c99 -O2 -I. -Iadapters/atari800/antic2 tests/panorama.c renderer/layers.c $(pkg-config --cflags --libs libpng) -o build/test-panorama
build/test-panorama
