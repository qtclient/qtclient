#!/usr/bin/env bash
# Build qtclient browser build (optional QTCLIENT_MOD_PREFIXES → static-ABI Mod archives).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
exec bash "$HERE/desktop.sh" --wasm "$@"
