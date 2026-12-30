#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
QTCLIENT="${TIBIA_CLIENT_DIR:-$(cd "$HERE/../../.." && pwd)}"
# shellcheck source=../lib/desktop-paths.sh
source "$QTCLIENT/scripts/lifecycle/lib/desktop-paths.sh"
qtclient_desktop_paths "$QTCLIENT"

echo "[qtclient] serve: python3 $QTCLIENT/tools/emscripten-web-serve.py --root $QTCLIENT/build/qtclient-wasm/bin --port 8000  (open /tibia.html)"
