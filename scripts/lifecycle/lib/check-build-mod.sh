#!/usr/bin/env bash
# Fail if a build is missing the Mod tree, or (with --cdn) if CIP
# package.json packedhashes are absent from the content-addressed store.
#
# Usage:
#   check-build-mod.sh --build <dir> --id <Mod-id> [--native | --no-native] [--cdn <cdn root>]
#   --native     desktop build: the Mod's MODULE native/mod.{dylib,so,dll} must be present
#   --no-native  browser build: no native/ (the Mod's C++ is static-ABI inside tibia.wasm)
set -euo pipefail

BUILD_DIR=""
CDN=""
MOD_ID=""
NATIVE=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    --build) BUILD_DIR="${2:?}"; shift 2 ;;
    --cdn) CDN="${2:?}"; shift 2 ;;
    --id) MOD_ID="${2:?}"; shift 2 ;;
    --native) NATIVE=1; shift ;;
    --no-native) NATIVE=0; shift ;;
    --allow-urls-only) shift ;; # accepted for older callers
    *) echo "unknown arg: $1" >&2; exit 1 ;;
  esac
done

[[ -n "$BUILD_DIR" && -n "$MOD_ID" ]] || {
  echo "usage: $0 --build <dir> --id <Mod-id> [--cdn <cdn root>]" >&2
  exit 1
}

mod_dir="$BUILD_DIR/mods/$MOD_ID"
if [[ ! -f "$mod_dir/mod.json" ]]; then
  echo "::error::installed Mod missing: $mod_dir/mod.json" >&2
  echo "  Merge with merge-mod-into-build.sh, then assemble the CDN tree again." >&2
  exit 1
fi

if [[ "$NATIVE" == "1" ]]; then
  mod="$(find "$mod_dir/native" -maxdepth 1 \( -name 'mod.dylib' -o -name 'mod.so' -o -name 'mod.dll' \) 2>/dev/null | head -1)"
  [[ -n "$mod" ]] || {
    echo "::error::desktop installed Mod missing native/mod.{dylib,so,dll}: $mod_dir/native" >&2
    exit 1
  }
  echo "[build-mod] ok native=$mod"
elif [[ "$NATIVE" == "0" && -d "$mod_dir/native" ]]; then
  echo "::error::wasm installed Mod must not ship native/ (static-ABI): $mod_dir/native" >&2
  exit 1
fi

echo "[build-mod] ok mod.json=$mod_dir/mod.json"

if [[ -n "$CDN" ]]; then
  store="$CDN/content"
  [[ -d "$store" ]] || {
    echo "::error::CDN content store missing: $store" >&2
    exit 1
  }
  # Check package.json next to build (CIP web package) when present.
  pkg=""
  for cand in "$BUILD_DIR/package.json" \
              "$CDN/launcher/tibiaclient-web-current/package.json"; do
    if [[ -f "$cand" ]]; then
      pkg="$cand"
      break
    fi
  done
  if [[ -n "$pkg" ]]; then
    python3 - "$pkg" "$store" <<'PY'
import json, sys
from pathlib import Path

pkg = Path(sys.argv[1])
store = Path(sys.argv[2])
doc = json.loads(pkg.read_text())
missing = []
for ent in doc.get("files") or []:
    h = (ent.get("packedhash") or "").strip()
    if not h or len(h) < 4:
        continue
    blob = store / h[:2] / h
    if not blob.is_file():
        missing.append(f"{ent.get('localfile', '?')} → {blob}")
if missing:
    print(f"::error::{pkg} packedhashes missing from content store:", file=sys.stderr)
    for m in missing[:20]:
        print(f"  {m}", file=sys.stderr)
    if len(missing) > 20:
        print(f"  … +{len(missing) - 20} more", file=sys.stderr)
    print(
        "  Fix: write packed lzma into content/<aa>/<hash>.",
        file=sys.stderr,
    )
    sys.exit(1)
print(f"[build-mod] ok content-store blobs for {pkg.name} ({len(doc.get('files') or [])} files)")
PY
  else
    echo "[build-mod] skip content-store (no package.json near build/CDN)"
  fi
fi

echo "[build-mod] ok build=$BUILD_DIR mod=$MOD_ID"
