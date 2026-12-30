#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
QTCLIENT="$(cd "$HERE/../../.." && pwd)"
export DEV="${DEV:-}" DEBUG="${DEBUG:-}"
bash "$HERE/../build/wasm.sh"
# The Mod's launcher tree (brand, art) goes in before the packages are made from the build.
mod_dir="${QTCLIENT_DEV_MOD_SOURCES:-}"
mod_dir="${mod_dir%/client}"
if [[ -n "$mod_dir" && -f "$mod_dir/launcher/brand.json" ]]; then
  bash "$HERE/../lib/merge-launcher-brand.sh" --mod "$mod_dir/launcher" --build "$QTCLIENT/build/qtclient-wasm/bin"
fi
bash "$HERE/../lib/post-install.sh" browser
