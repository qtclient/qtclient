#!/usr/bin/env bash
# Bare demo launcher: CipSoft assets via release; login via client mods/portal.
# Unsets Mod DEV_JSON so Play uses real release install (not local bypass).
#
# Usage: make demo-run
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
QTCLIENT="${TIBIA_CLIENT_DIR:-$(cd "$HERE/../../.." && pwd)}"
RELEASE_DIR="${QTCLIENT_DEMO_RELEASE:-$QTCLIENT/dist/demo/release}"

# shellcheck source=desktop-paths.sh
source "$HERE/../lib/desktop-paths.sh"
qtclient_desktop_paths "$QTCLIENT"

if [[ ! -x "$QTCLIENT_LAUNCHER_BIN" ]]; then
  echo "[demo] missing $QTCLIENT_LAUNCHER_BIN — make launcher build" >&2
  exit 1
fi

# Demo rehearsal: never use DEV Play bypass (that skips CipSoft asset install).
unset QTCLIENT_DEV_JSON || true
unset QTCLIENT_AUTOPLAY || true
# Login comes from installed mods/portal — do not force --no-mods on Play.
unset QTCLIENT_CLIENT_ARGS || true
unset QTCLIENT_MODS_DIR || true
# Clear any leftover Mod portal login env escape hatch.
unset QTCLIENT_PORTAL_URL || true
unset QTCLIENT_LOGIN_SCHEME QTCLIENT_LOGIN_HOST QTCLIENT_LOGIN_PORT || true
unset QTCLIENT_LOGIN_PATH QTCLIENT_CLIENTSERVICES_PATH QTCLIENT_CREATE_ACCOUNT_PATH || true
unset QTCLIENT_ASSET_BASE || true

if [[ -f "$RELEASE_DIR/tibiametadata.json" ]]; then
  export QTCLIENT_URL="${QTCLIENT_URL:-file://$RELEASE_DIR/tibiametadata.json}"
  echo "[demo] release $QTCLIENT_URL"
elif [[ -n "${QTCLIENT_URL:-}" ]]; then
  echo "[demo] release $QTCLIENT_URL"
else
  echo "[demo] no release yet — generate with:" >&2
  echo "  make -C \"$QTCLIENT\" demo-package   # or set QTCLIENT_URL" >&2
  echo "[demo] launcher will still start (CDN/empty release may apply)" >&2
fi

echo "[demo] starting $QTCLIENT_LAUNCHER_BIN (Play → client + default mods)"
cd "$QTCLIENT"
# Launcher chrome stays CipSoft (--no-mods); release package still ships portal
# for installs that do not forward --no-mods to Play.
exec "$QTCLIENT_LAUNCHER_BIN" --no-mods "$@"
