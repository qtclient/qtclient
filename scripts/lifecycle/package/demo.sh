#!/usr/bin/env bash
# Stage a bare demo Release: launcher installer + client package release +
# tibiametadata.json (CipSoft assetsurl). Login via mods/portal (not release_env).
#
# Usage:
#   demo.sh --platform linux-x64|windows-x64|macos-arm64 \
#     --bin <build-bin-dir> --out <dest-dir> [--release-base-url URL]
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
QTCLIENT="$(cd "$HERE/../../.." && pwd)"
PLATFORM=""
BIN=""
OUT=""
RELEASE_BASE="${QTCLIENT_DEMO_RELEASE_URL:-https://github.com/qtclient/qtclient/releases/latest/download}"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --platform) PLATFORM="${2:?}"; shift 2 ;;
    --bin) BIN="${2:?}"; shift 2 ;;
    --out) OUT="${2:?}"; shift 2 ;;
    --release-base-url) RELEASE_BASE="${2:?}"; shift 2 ;;
    *) echo "unknown arg: $1" >&2; exit 1 ;;
  esac
done
[[ -n "$PLATFORM" && -n "$BIN" && -n "$OUT" ]] || {
  echo "usage: $0 --platform <plat> --bin <dir> --out <dir>" >&2
  exit 1
}

BUILD_ID="${QTCLIENT_BUILD_ID:-${SOURCE_COMMIT:-${GITHUB_SHA:-$(git -C "$QTCLIENT" rev-parse HEAD 2>/dev/null || echo dev)}}}"
export QTCLIENT_BUILD_ID="$BUILD_ID"
export SOURCE_COMMIT="${SOURCE_COMMIT:-$BUILD_ID}"
export QTCLIENT_APP_NAME="${QTCLIENT_APP_NAME:-qtclient}"
export QTCLIENT_BUNDLE_ID="${QTCLIENT_BUNDLE_ID:-com.qtclient.client}"
export QTCLIENT_STORE_META="${QTCLIENT_STORE_META:-.qtclient}"
rm -rf "$OUT"
mkdir -p "$OUT/launcher" "$OUT/engine" "$OUT/release"

echo "[package-demo] staging client engine ($PLATFORM)…"
ENGINE_BUNDLE="$OUT/engine"
python3 "$QTCLIENT/tools/publish/package_desktop.py" \
  --platform "$PLATFORM" \
  --bin "$BIN" \
  --engine-bundle "$ENGINE_BUNDLE"

TREE=""
case "$PLATFORM" in
  macos-arm64)
    TREE="$ENGINE_BUNDLE/${QTCLIENT_APP_NAME}.app"
    [[ -d "$TREE" ]] || TREE="$ENGINE_BUNDLE/client.app"
    ;;
  windows-x64|linux-x64)
    TREE="$ENGINE_BUNDLE"
    ;;
esac
[[ -d "$TREE" || -f "$TREE/client" || -f "$TREE/client.exe" ]] || {
  echo "[package-demo] missing staged client tree under $ENGINE_BUNDLE" >&2
  ls -la "$ENGINE_BUNDLE" >&2 || true
  exit 1
}

# Ensure default Mods are present for staging into the client tree.
[[ -f "$QTCLIENT/client/mods/portal/mod.json" ]] || {
  echo "[package-demo] missing $QTCLIENT/client/mods/portal/mod.json" >&2
  exit 1
}

echo "[package-demo] emit demo release (default mods + CipSoft assetsurl)…"
python3 "$QTCLIENT/tools/publish/emit_demo_release.py" \
  --platform "$PLATFORM" \
  --tree "$TREE" \
  --out "$OUT/release" \
  --revision "$BUILD_ID" \
  --release-base-url "$RELEASE_BASE"

# The launcher finds the release through the sidecar its installer carries.
echo "[package-demo] staging launcher ($PLATFORM)…"
python3 "$QTCLIENT/tools/publish/package_launcher.py" \
  --platform "$PLATFORM" \
  --bin "$BIN" \
  --out "$OUT/launcher" \
  --metadata "$OUT/release/tibiametadata.json"

cat >"$OUT/demo.json" <<EOF
{
  "clientBuildId": "${BUILD_ID}",
  "platform": "${PLATFORM}",
  "loginMod": "default",
  "schema": 1,
  "builtAt": "$(date -u +%Y-%m-%dT%H:%M:%SZ)"
}
EOF

echo "[package-demo] ${PLATFORM} clientBuildId=${BUILD_ID} → ${OUT}"
echo "[package-demo] attach release/*.json + launcher installers; do NOT attach CipSoft assets"
