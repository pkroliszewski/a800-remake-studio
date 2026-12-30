#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 -B studio/pack.py build examples/hero dist/packages/hero.a8rs --title H.E.R.O.
python3 -B studio/run.py --package dist/packages/hero.a8rs --check
