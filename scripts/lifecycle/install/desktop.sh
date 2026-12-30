#!/usr/bin/env bash
# Build the desktop client, then the checkout's install hook.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
export DEV="${DEV:-}" DEBUG="${DEBUG:-}"
bash "$HERE/../build/desktop.sh"
bash "$HERE/../lib/post-install.sh" desktop
