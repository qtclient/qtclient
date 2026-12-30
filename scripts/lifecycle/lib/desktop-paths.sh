#!/usr/bin/env bash
# qtclient desktop layout (TOGGLE_BIN_FOLDER=ON):
#   build/<preset>/bin/client[.app]/…]
#   build/<preset>/bin/launcher[.app|/…]
#
# Usage (from another script):
#   # shellcheck source=desktop-paths.sh
#   source "$HERE/desktop-paths.sh"
#   qtclient_desktop_paths   # sets QTCLIENT_* vars; exit 2 if this system is unsupported
#
# Optional env (same meaning as make / build-tibia.sh):
#   DEV=1|0   DEBUG=1|0   TIBIA_PRESET=macos-dev
#
# Library — do not `set -e` here; callers own shell options.

qtclient_desktop_preset() {
  if [[ -n "${TIBIA_PRESET:-}" ]]; then
    printf '%s\n' "$TIBIA_PRESET"
    return 0
  fi
  local os base=release
  case "$(uname -s)" in
    Darwin) os=macos ;;
    Linux) os=linux ;;
    MINGW*|MSYS*|CYGWIN*) os=windows ;;
    *)
      echo "[desktop-paths] unsupported system: $(uname -s)" >&2
      return 2
      ;;
  esac
  # Match scripts/lifecycle/build/desktop.sh: DEV unset → release; DEV=1 → *-dev;
  # DEBUG=1 → *-debug (DEBUG wins). Windows has no *-dev preset — stay on release.
  # (Do not default DEV=1 here — CI/Release Mod builds release and then call
  # find-client-bin; a silent macos-dev/linux-dev miss fails the Mod job.)
  if [[ "$os" != windows ]]; then
    case "${DEV:-}" in 1|true|TRUE|yes|YES|on|ON) base=dev ;; esac
  fi
  case "${DEBUG:-}" in 1|true|TRUE|yes|YES|on|ON) base=debug ;; esac
  printf '%s\n' "${os}-${base}"
}

# Sets:
#   QTCLIENT_PRESET QTCLIENT_BUILD_DIR
#   QTCLIENT_CLIENT_BIN QTCLIENT_LAUNCHER_BIN
#   QTCLIENT_CLIENT_APP QTCLIENT_LAUNCHER_APP  (macOS .app bundle dirs; empty elsewhere)
qtclient_desktop_paths() {
  local otc="${1:-${TIBIA_CLIENT_DIR:-}}"
  if [[ -z "$otc" ]]; then
    echo "[desktop-paths] missing qtclient root" >&2
    return 2
  fi
  QTCLIENT_PRESET="$(qtclient_desktop_preset)" || return 2
  QTCLIENT_BUILD_DIR="$otc/build/$QTCLIENT_PRESET"
  local bin="$QTCLIENT_BUILD_DIR/bin"
  QTCLIENT_CLIENT_APP=""
  QTCLIENT_LAUNCHER_APP=""
  case "$(uname -s)" in
    Darwin)
      QTCLIENT_CLIENT_APP="$bin/client.app"
      QTCLIENT_LAUNCHER_APP="$bin/launcher.app"
      QTCLIENT_CLIENT_BIN="$QTCLIENT_CLIENT_APP/Contents/MacOS/client"
      QTCLIENT_LAUNCHER_BIN="$QTCLIENT_LAUNCHER_APP/Contents/MacOS/launcher"
      ;;
    Linux)
      QTCLIENT_CLIENT_BIN="$bin/client"
      QTCLIENT_LAUNCHER_BIN="$bin/launcher"
      ;;
    MINGW*|MSYS*|CYGWIN*)
      QTCLIENT_CLIENT_BIN="$bin/client.exe"
      QTCLIENT_LAUNCHER_BIN="$bin/launcher.exe"
      ;;
    *)
      echo "[desktop-paths] unsupported system: $(uname -s)" >&2
      return 2
      ;;
  esac
  export QTCLIENT_PRESET QTCLIENT_BUILD_DIR
  export QTCLIENT_CLIENT_BIN QTCLIENT_LAUNCHER_BIN
  export QTCLIENT_CLIENT_APP QTCLIENT_LAUNCHER_APP

  # Dev client.app is not macdeployqt'd — QPA/QML only search the .app tree
  # unless the kit paths below point at the Qt used to build. That is the kit the binary
  # links, which is not the pinned one between a kit bump and the next build.
  local qt_prefix=""
  if [[ "$(uname -s)" == Darwin && -x "$QTCLIENT_CLIENT_BIN" ]]; then
    qt_prefix="$(otool -l "$QTCLIENT_CLIENT_BIN" 2>/dev/null \
      | sed -n 's|^ *path \(/.*/cip-[^/]*/macos\)/lib (offset.*|\1|p' | head -n 1 || true)"
    [[ -d "$qt_prefix/plugins/platforms" ]] || qt_prefix=""
  fi
  if [[ -z "$qt_prefix" && -x "$otc/tools/qt/qt-prefix.sh" ]]; then
    qt_prefix="$(bash "$otc/tools/qt/qt-prefix.sh" 2>/dev/null || true)"
  fi
  if [[ -n "$qt_prefix" ]]; then
    if [[ -z "${QT_PLUGIN_PATH:-}" && -d "$qt_prefix/plugins" ]]; then
      export QT_PLUGIN_PATH="$qt_prefix/plugins"
    fi
    if [[ -d "$qt_prefix/qml" ]]; then
      if [[ -z "${QML2_IMPORT_PATH:-}" ]]; then
        export QML2_IMPORT_PATH="$qt_prefix/qml"
      fi
      if [[ -z "${QML_IMPORT_PATH:-}" ]]; then
        export QML_IMPORT_PATH="$qt_prefix/qml"
      fi
    fi
  fi
}
