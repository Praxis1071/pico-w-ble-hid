#!/usr/bin/env bash
set -Eeuo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
VENV="$ROOT/.venv"

command -v python3 >/dev/null 2>&1 || {
    printf 'Python 3 is required.\n' >&2
    exit 1
}

python3 -m venv "$VENV"
"$VENV/bin/python" -m pip install --disable-pip-version-check "pyserial>=3.5,<4"
chmod +x "$ROOT/tools/picoctl.py" "$ROOT/picoctl"
printf '\nUSB terminal installed. Start it with:\n  %s/picoctl\n' "$ROOT"
