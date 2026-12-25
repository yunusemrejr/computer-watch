#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN="$DIR/computer-watch"

if [[ ! -x "$BIN" ]]; then
    make -C "$DIR"
fi

exec "$BIN" "$@"
