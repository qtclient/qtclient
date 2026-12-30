#!/usr/bin/env bash
# EXPERIMENTAL — iOS is not a shipping platform (desktop + WASM only).
# Needs macOS and a Qt iOS kit (`make qt IOS=1`).
#
#   scripts/lifecycle/build/ios.sh
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
QTCLIENT="${TIBIA_CLIENT_DIR:-$(cd "$HERE/../../.." && pwd)}"
# shellcheck source=../lib/local-env.sh
source "$QTCLIENT/scripts/lifecycle/lib/local-env.sh"
QT_PREFIX_SH="$QTCLIENT/tools/qt/qt-prefix.sh"

command -v cmake >/dev/null || { echo "[tibia-ios] need cmake"; exit 1; }
[[ "$(uname -s)" == Darwin ]] || { echo "[tibia-ios] macOS only"; exit 1; }

QT_IOS="$(bash "$QT_PREFIX_SH" --ios 2>/dev/null || true)"
QT_HOST="$(bash "$QT_PREFIX_SH")"
if [[ -z "$QT_IOS" || -z "$QT_HOST" ]]; then
  echo "[tibia-ios] Qt iOS kit missing — install with make qt IOS=1"
  exit 1
fi

BUILD_DIR="$QTCLIENT/build/tibia-ios"

echo "[tibia-ios] EXPERIMENTAL qt=$QT_IOS"
"$QT_IOS/bin/qt-cmake" -S "$QTCLIENT" -B "$BUILD_DIR" -G Xcode \
  -DQT_HOST_PATH="$QT_HOST" \
  -DCMAKE_SYSTEM_NAME=iOS \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 \
  -DTIBIA_BUILD_APP=ON \
  -DTIBIA_BUILD_TESTS=OFF \
  -DOPTIONS_ENABLE_IPO=OFF

echo "[tibia-ios] configured → $BUILD_DIR (open in Xcode / cmake --build --target tibia)"
