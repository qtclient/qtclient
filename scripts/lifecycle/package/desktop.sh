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
# Prefer QTCLIENT_PLATFORM: on Windows, MSVC's Platform (case-insensitive)
# collides with env PLATFORM and Actions drops the step value.
PLATFORM="${QTCLIENT_PLATFORM:-${PLATFORM:-}}"
PLATFORM="${PLATFORM:?QTCLIENT_PLATFORM (or PLATFORM) required for desktop package}"
OUT="${PACKAGE_OUT:-${RUNNER_TEMP:-$QTCLIENT/build/package}/client-$PLATFORM}"
bin_dir="${BIN_DIR:-}"
if [[ -z "$bin_dir" ]]; then
  bin="$("$QTCLIENT/scripts/lifecycle/lib/find-client-bin.sh" "$QTCLIENT")"
  # package_desktop.py --bin wants the TOGGLE_BIN_FOLDER dir that holds
  # client.app / client / client.exe (build/<preset>/bin), not macOS
  # applicationDirPath (…/client.app/Contents/MacOS).
  case "$bin" in
    *.app/Contents/MacOS/*)
      bin_dir="$(cd "$(dirname "$bin")/../../.." && pwd)"
      ;;
    *)
      bin_dir="$(dirname "$bin")"
      ;;
  esac
fi
[[ -d "$bin_dir" ]] || { echo "[desktop] bin dir missing: $bin_dir" >&2; exit 1; }
package_desktop "$PLATFORM" "$bin_dir" "$OUT"
echo "PACKAGE_OUT=$OUT"
