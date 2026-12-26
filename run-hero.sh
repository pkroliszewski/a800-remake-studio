#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
if [[ ${1:-} == replay ]]; then
    shift
    exec python3 -B studio/run.py --package games/hero --replay "$@"
fi
exec python3 -B studio/run.py "$@"
