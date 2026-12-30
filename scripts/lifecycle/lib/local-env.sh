# shellcheck shell=bash
# Settings of this checkout: source <qtclient>/local.env.sh when it exists.
# That file is gitignored and optional; a project that embeds qtclient (or a
# developer) exports its own values there, so nothing here looks outside this
# repository. Source with QTCLIENT set to the qtclient root.
#
#   QTCLIENT_CIPSOFT_DIR   CipSoft's files (default: <qtclient>/cipsoft; layout: cmake/CipSoftDir.cmake)
#   QTCLIENT_POST_INSTALL  program run after `make desktop|browser install` with
#                          the component (desktop | browser) as its argument
#   QTCLIENT_SYMBOLS_DIR   Breakpad symbol store for local desktop builds
#   QTCLIENT_LEGACYCONTROLS_REF  `pinned` or a commit sha instead of the latest
#                          Qt5LegacyControls `main` (tools/qt/README.md)
#   CCACHE_*, VCPKG_*      build caches (default: <qtclient>/.cache)
if [[ -f "$QTCLIENT/local.env.sh" ]]; then
  # shellcheck disable=SC1091
  source "$QTCLIENT/local.env.sh"
fi
