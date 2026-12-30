#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
QTCLIENT="${TIBIA_CLIENT_DIR:-$(cd "$HERE/../../.." && pwd)}"
# shellcheck source=../lib/desktop-paths.sh
source "$QTCLIENT/scripts/lifecycle/lib/desktop-paths.sh"
qtclient_desktop_paths "$QTCLIENT"
# shellcheck source=../lib/local-env.sh
source "$QTCLIENT/scripts/lifecycle/lib/local-env.sh"
# CipSoft's tutorial recording, when the CipSoft files have it.
export QTCLIENT_TUTORIAL_SESSIONDUMP="${QTCLIENT_TUTORIAL_SESSIONDUMP:-${QTCLIENT_CIPSOFT_DIR:-$QTCLIENT/cipsoft}/testdata/sessiondumps/tutorial-sessiondump.dmp}"

if [[ ! -x "$QTCLIENT_CLIENT_BIN" ]]; then
  echo "[tibia] missing $QTCLIENT_CLIENT_BIN — make desktop build (preset=$QTCLIENT_PRESET)" >&2
  exit 1
fi
if [[ -x "$QTCLIENT_LAUNCHER_BIN" ]]; then
  export QTCLIENT_LAUNCHER_BIN
  echo "[tibia] Manage Clients → $QTCLIENT_LAUNCHER_BIN"
fi
echo "[tibia] starting $QTCLIENT_CLIENT_BIN (cwd $QTCLIENT)"
cd "$QTCLIENT"
bash "$QTCLIENT/scripts/lifecycle/lib/link-cip-resources.sh" "$QTCLIENT_CLIENT_BIN" "$QTCLIENT/data" || true
# Dev Resources are rebuild-volatile; the client persists conf/characterdata in AppData
# when it sees .qtclient-dev-resources (see platform_desktop.cpp dataDirectory).
if [[ -f "$(cd "$(dirname "$QTCLIENT_CLIENT_BIN")/.." && pwd)/Resources/.qtclient-dev-resources" ]] \
  || [[ -f "$(cd "$(dirname "$QTCLIENT_CLIENT_BIN")" && pwd)/Resources/.qtclient-dev-resources" ]]; then
  echo "[tibia] dev build: login/sidebar state → Application Support (not build Resources)"
fi
# Avoid empty-array "${arr[@]}" under bash 3.2 + set -u (macOS).
# Bare default: --no-mods.
# With a Mod (WITH_MOD=1): QTCLIENT_LOAD_INSTALLED_MODS=1 → installed mods/<id>.
# Escape hatch: QTCLIENT_MODS_DIR (exclusive; not used by WITH_MOD=1).
# shellcheck disable=SC2086
if [[ -n "${ARGS:-}" ]]; then
  exec "$QTCLIENT_CLIENT_BIN" ${ARGS} "$@"
elif [[ -n "${QTCLIENT_MODS_DIR:-}" || "${QTCLIENT_LOAD_INSTALLED_MODS:-}" == "1" ]]; then
  exec "$QTCLIENT_CLIENT_BIN" "$@"
else
  exec "$QTCLIENT_CLIENT_BIN" --no-mods "$@"
fi
