#!/usr/bin/env bash
# Run the checkout's install hook, if any: post-install.sh <desktop|browser>
# (QTCLIENT_POST_INSTALL, see local-env.sh).
set -euo pipefail
QTCLIENT="$(cd "$(dirname "$0")/../../.." && pwd)"
# shellcheck source=local-env.sh
source "$QTCLIENT/scripts/lifecycle/lib/local-env.sh"
if [[ -n "${QTCLIENT_POST_INSTALL:-}" ]]; then
  "$QTCLIENT_POST_INSTALL" "$1"
fi
