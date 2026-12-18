#!/usr/bin/env bash
# Give a dev client binary a CipSoft Resources tree whose content entries
# (assets/, sounds/, fonts/, …) link to apps/qtclient/data. Usage: link-cip-resources.sh <client-bin> [data-dir]
set -euo pipefail

BIN=${1:?client binary}
QTCLIENT_DATA=${2:-}
if [[ -z "$QTCLIENT_DATA" ]]; then
  HERE="$(cd "$(dirname "$0")" && pwd)"
  QTCLIENT_DATA="$(cd "$HERE/../../../data" && pwd)"
fi
QTCLIENT_DATA="$(cd "$QTCLIENT_DATA" && pwd)"

if [[ ! -f "$QTCLIENT_DATA/assets/catalog-content.json" ]]; then
  echo "[tibia] skip Resources link — no catalog at $QTCLIENT_DATA/assets (run make extract)"
  exit 0
fi

# macOS app: …/Contents/MacOS/client → …/Contents/Resources
# Linux / bare: …/client → …/Resources (sibling of binary dir's parent when nested)
if [[ "$BIN" == */Contents/MacOS/* ]]; then
  RES="$(cd "$(dirname "$BIN")/.." && pwd)/Resources"
else
  RES="$(cd "$(dirname "$BIN")" && pwd)/Resources"
fi

# Per-player runtime state. Never link these to the repo. Packaged installs
# keep them inside Resources; the DEV client (see .qtclient-dev-resources) stores
# them in AppData so rebuilds do not wipe login email / sidebars / minimap.
RUNTIME_ENTRIES=" conf characterdata cache minimap log crashdump screenshots "

if [[ -L "$RES" ]]; then
  # Older layout linked the whole Resources dir to data/ — runtime files then
  # landed in the repo. Replace with a real dir of per-entry links.
  rm -f "$RES"
elif [[ -d "$RES" && ! -f "$RES/.qtclient-dev-resources" ]]; then
  # Real directory (packaged install) — do not clobber.
  echo "[tibia] warn: $RES exists and is not a dev Resources dir; leaving in place"
  exit 0
elif [[ -e "$RES" && ! -d "$RES" ]]; then
  echo "[tibia] warn: $RES exists and is not a directory; leaving in place"
  exit 0
fi

mkdir -p "$RES"
touch "$RES/.qtclient-dev-resources"
for entry in "$QTCLIENT_DATA"/* ; do
  name="$(basename "$entry")"
  [[ "$RUNTIME_ENTRIES" == *" $name "* ]] && continue
  link="$RES/$name"
  if [[ -L "$link" && "$(readlink "$link")" == "$entry" ]]; then
    continue
  fi
  if [[ -e "$link" && ! -L "$link" ]]; then
    echo "[tibia] warn: $link is a real file/dir; leaving in place"
    continue
  fi
  rm -f "$link"
  ln -s "$entry" "$link"
done
echo "[tibia] Resources → $QTCLIENT_DATA content ($RES; runtime data stays local)"
