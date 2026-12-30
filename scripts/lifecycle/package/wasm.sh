#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
QTCLIENT="$(cd "$HERE/../../.." && pwd)"
BUILD_ID="${QTCLIENT_BUILD_ID:-${SOURCE_COMMIT:-${GITHUB_SHA:-}}}"
if [[ -z "$BUILD_ID" ]]; then
  BUILD_ID="$(git -C "$QTCLIENT" rev-parse HEAD 2>/dev/null || echo unknown)"
fi
export QTCLIENT_BUILD_ID="$BUILD_ID" SOURCE_COMMIT="$BUILD_ID"

# shellcheck source=_package.sh
source "$HERE/_package.sh"
WASM_SRC="${WASM_BUILD:-$QTCLIENT/build/qtclient-wasm}"
OUT="${PACKAGE_OUT:-${RUNNER_TEMP:-$QTCLIENT/build/package}/client-wasm}"
package_wasm "$WASM_SRC" "$OUT"
echo "PACKAGE_OUT=$OUT"
