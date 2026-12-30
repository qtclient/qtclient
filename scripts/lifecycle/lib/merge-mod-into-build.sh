#!/usr/bin/env bash
# Merge a Mod into the qtclient build so ModLoader finds mods/<id>
# next to the Play binary.
#
# --build is the applicationDirPath (desktop) or the directory that contains
# tibia.wasm (wasm). Destination: <build>/mods/<Mod-id>
# Drops portal (the Mod's urls replace it) and any other sibling Mod.
#
# Usage:
#   merge-mod-into-build.sh --mod <mods/<id> tree> --build <applicationDirPath>
set -euo pipefail

MOD_SRC=""
BUILD_DIR=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    --mod) MOD_SRC="${2:?}"; shift 2 ;;
    --build) BUILD_DIR="${2:?}"; shift 2 ;;
    --platform) shift 2 ;; # accepted for callers; dest layout is build/mods/<id>
    *) echo "unknown arg: $1" >&2; exit 1 ;;
  esac
done
[[ -n "$MOD_SRC" && -n "$BUILD_DIR" ]] || {
  echo "usage: $0 --mod <dir> --build <applicationDirPath>" >&2
  exit 1
}
test -f "$MOD_SRC/mod.json" || { echo "missing $MOD_SRC/mod.json" >&2; exit 1; }
test -d "$BUILD_DIR" || { echo "missing build dir $BUILD_DIR" >&2; exit 1; }

# Engine root → Contents/MacOS so ModLoader sees mods next to the Play binary.
# Callers often pass the qtclient build root (…/engine) that contains *.app.
macos="$(find "$BUILD_DIR" -maxdepth 3 -path '*/Contents/MacOS' -type d 2>/dev/null | head -1 || true)"
if [[ -n "$macos" && "$BUILD_DIR" != "$macos" ]]; then
  echo "[merge-mod] build → $macos (Contents/MacOS)"
  BUILD_DIR="$macos"
fi

mod_id="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1])).get("id") or "")' "$MOD_SRC/mod.json")"
[[ -n "$mod_id" ]] || mod_id="$(basename "$MOD_SRC")"

mods_root="$BUILD_DIR/mods"
# Keep only this Mod; drop portal (the Mod's urls) and unknowns.
if [[ -d "$mods_root" ]]; then
  for sibling in "$mods_root"/*; do
    [[ -e "$sibling" ]] || continue
    base="$(basename "$sibling")"
    [[ "$base" == *.files ]] && continue
    if [[ "$base" != "$mod_id" ]]; then
      rm -rf "$sibling"
    fi
  done
fi

dest="$mods_root/$mod_id"
rm -rf "$dest"
mkdir -p "$mods_root"
cp -a "$MOD_SRC" "$dest"
test -f "$dest/mod.json"
# Runtime MODULE Mods ship native/mod.* (qtclient-provided C ABI). Drop only stale lib/.
rm -rf "$dest/lib"
# A browser build (tibia.js / tibia.wasm here) links the Mod's C++ as a static-ABI archive:
# a desktop module merged from a desktop build has no place there.
if [[ -f "$BUILD_DIR/tibia.wasm" || -f "$BUILD_DIR/tibia.js" ]]; then
  rm -rf "$dest/native"
fi
# Content fingerprint so /play OPFS restages when installed Mod bytes change without a
# wasm stamp bump (brand chrome, QML overrides, …).
python3 - "$dest" <<'PY'
import hashlib, os, sys
from pathlib import Path
root = Path(sys.argv[1])
h = hashlib.sha256()
for path in sorted(root.rglob("*")):
    if not path.is_file():
        continue
    rel = path.relative_to(root).as_posix()
    if rel in {".pack.stamp", ".files.manifest"}:
        continue
    h.update(rel.encode())
    h.update(b"\0")
    h.update(path.read_bytes())
    h.update(b"\0")
(root / ".pack.stamp").write_text(h.hexdigest() + "\n")
PY
(
  cd "$dest"
  find . -type f | sed 's|^\./||' | sort
) >"${dest}.files"
# Manifest lives beside the tree as mods/<id>.files (${dest}.files).
echo "[merge-mod] ${MOD_SRC} → ${dest} ($(wc -l < "${dest}.files" | tr -d ' ') files)"
