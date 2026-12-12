#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN="$DIR/build/2e-hyperspeed-lite"

if [[ ! -x "$BIN" ]]; then
    echo "Збірка нативного Linux-конфігуратора 2E Gaming HyperSpeed Lite (Qt6 / C++20)..."
    mkdir -p "$DIR/build"
    (cd "$DIR" && qmake6 2e-hyperspeed-lite.pro -o Makefile && make -j"$(nproc)")
fi

exec "$BIN" "$@"
