#!/usr/bin/env bash
# Stage a Mod's launcher tree (brand.json, launcher.json, images/launcher)
# next to the qtclient build (mods/<id>/). The binary stays CipSoft; the Mod's
# identity, art and download channels load at runtime unless --no-mods.
#
# --build is applicationDirPath (desktop binary dir / Contents/MacOS, or wasm dir
# with tibia.wasm). When BUILD_DIR is an engine root that contains *.app/Contents/MacOS,
# resolve to that MacOS dir so ModLoader finds mods next to the Play binary.
#
# Usage:
#   merge-launcher-brand.sh --mod <Mod launcher/ dir> --build <applicationDirPath>
set -euo pipefail

MOD_SRC=""
BUILD_DIR=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    --mod) MOD_SRC="${2:?}"; shift 2 ;;
    --build) BUILD_DIR="${2:?}"; shift 2 ;;
    *) echo "unknown arg: $1" >&2; exit 1 ;;
  esac
done
[[ -n "$MOD_SRC" && -n "$BUILD_DIR" ]] || {
  echo "usage: $0 --mod <dir> --build <applicationDirPath>" >&2
  exit 1
}
test -f "$MOD_SRC/brand.json" || { echo "missing $MOD_SRC/brand.json" >&2; exit 1; }
test -d "$BUILD_DIR" || { echo "missing build dir $BUILD_DIR" >&2; exit 1; }

# Engine root → Contents/MacOS (macOS qtclient build).
macos="$(find "$BUILD_DIR" -maxdepth 3 -path '*/Contents/MacOS' -type d 2>/dev/null | head -1 || true)"
if [[ -n "$macos" && "$BUILD_DIR" != "$macos" ]]; then
  echo "[merge-launcher-brand] build → $macos (Contents/MacOS)"
  BUILD_DIR="$macos"
fi

id="$(python3 -c 'import json,sys; d=json.load(open(sys.argv[1])); i=d.get("id") or "";
assert i, "brand.json missing id"; print(i)' "$MOD_SRC/brand.json")"
dest="$BUILD_DIR/mods/$id"
# Merge into existing installed Mod (do not wipe native/qml from merge-mod-into-build).
mkdir -p "$dest"
cp -a "$MOD_SRC/brand.json" "$dest/"
# Never clobber a mod.json that ModLoader can load (needs non-empty id).
# Launcher chrome is brand.json + images; the client Mod owns mod.json.
if [[ -f "$MOD_SRC/mod.json" ]]; then
  if [[ -f "$dest/mod.json" ]] && python3 -c '
import json,sys
d=json.load(open(sys.argv[1]))
sys.exit(0 if (d.get("id") or "").strip() else 1)
' "$dest/mod.json"; then
    echo "[merge-launcher-brand] keep existing mod.json (has id)"
  else
    cp -a "$MOD_SRC/mod.json" "$dest/"
  fi
fi
# Launcher config: download channels + launcher settings (launcher.json).
if [[ -f "$MOD_SRC/launcher.json" ]]; then
  cp -a "$MOD_SRC/launcher.json" "$dest/"
fi
if [[ -d "$MOD_SRC/images" ]]; then
  mkdir -p "$dest/images"
  cp -a "$MOD_SRC/images/." "$dest/images/"
fi
# CDN splash for login + /play: `{assetBase}/images/launcher/…`.
# Walk up from BUILD_DIR until we find a CDN root (has launcher/ or hints.json / latest/).
cdn_images=""
cand="$BUILD_DIR"
for _ in 1 2 3 4; do
  if [[ -d "$cand/launcher" || -f "$cand/hints.json" || -d "$cand/latest" ]]; then
    cdn_images="$cand/images/launcher"
    break
  fi
  parent="$(dirname "$cand")"
  [[ "$parent" == "$cand" ]] && break
  cand="$parent"
done
if [[ -n "$cdn_images" && -d "$MOD_SRC/images/launcher" ]]; then
  mkdir -p "$cdn_images"
  cp -a "$MOD_SRC/images/launcher/." "$cdn_images/"
  echo "[merge-launcher-brand] splash → ${cdn_images}"
fi
echo "[merge-launcher-brand] ${MOD_SRC} → ${dest}"
