#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/../.."
rom=local/montezuma.rom
if [[ ! -f "$rom" ]]; then
    echo "Missing cartridge. Place your 16 KiB Montezuma's Revenge ROM at $rom in the repository." >&2
    exit 1
fi
if [[ ! -x build/atari800 || ! -x build/replay ]]; then
    echo "Build Studio first with python3 -B adapters/atari800/bootstrap.py" >&2
    exit 1
fi

# Explicit package validation alone does not read the cartridge.
python3 -B - "$rom" <<'PY'
import hashlib, json, sys
from pathlib import Path
expected = json.loads(Path("examples/montezuma/manifest.json").read_text())["sha256"]
actual = hashlib.sha256(Path(sys.argv[1]).read_bytes()).hexdigest()
if actual != expected:
    sys.exit(f"Wrong Montezuma's Revenge cartridge. Expected SHA-256 {expected}, got {actual}.")
PY
exec python3 -B studio/run.py --package examples/montezuma --rom "$rom" \
    -xl-rev altirra -basic-rev altirra -pal "$@"
