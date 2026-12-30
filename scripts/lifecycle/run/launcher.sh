#!/usr/bin/env bash
# Start the bare launcher. Play starts this checkout's client (QTCLIENT_DEV_JSON);
# `make demo-run` rehearses CipSoft's real Update / Play instead.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
QTCLIENT="${TIBIA_CLIENT_DIR:-$(cd "$HERE/../../.." && pwd)}"
# shellcheck source=../lib/desktop-paths.sh
source "$QTCLIENT/scripts/lifecycle/lib/desktop-paths.sh"
qtclient_desktop_paths "$QTCLIENT"

if [[ ! -x "$QTCLIENT_LAUNCHER_BIN" ]]; then
  echo "[launcher] missing $QTCLIENT_LAUNCHER_BIN — make launcher build" >&2
  exit 1
fi
if [[ -z "${QTCLIENT_DEV_JSON:-}" ]]; then
  if [[ -x "$QTCLIENT_CLIENT_BIN" ]]; then
    export QTCLIENT_DEV_JSON="$QTCLIENT/build/dev.json"
    python3 -c 'import json,sys; json.dump({"desktop":{"exe":sys.argv[1],"cwd":sys.argv[2],"revision":"dev"}}, open(sys.argv[3],"w"))' \
      "$QTCLIENT_CLIENT_BIN" "$QTCLIENT" "$QTCLIENT_DEV_JSON"
  else
    echo "[launcher] no client for Play — make desktop build" >&2
  fi
fi
export QTCLIENT_CLIENT_ARGS="${QTCLIENT_CLIENT_ARGS:---no-mods}"
echo "[launcher] starting $QTCLIENT_LAUNCHER_BIN"
cd "$QTCLIENT"
# shellcheck disable=SC2086
exec "$QTCLIENT_LAUNCHER_BIN" --no-mods ${ARGS:-} "$@"
