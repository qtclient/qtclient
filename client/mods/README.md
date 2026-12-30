# Mods

qtclient itself is **not** under `mods/` (`client/tibia/`).
A Client Mod is `mods/<name>/` + `mod.json` + `qml/<uri>/`, and customizes qtclient
only through its `overrides/` (qtclient has none).

## Default Mods (in-tree)

| Mod | Role |
|-----|------|
| `portal/` | [portal](https://github.com/qtclient/portal) login urls (`/clientservices/*.php`); staged by `make demo-package` |

Other Mods live out-of-tree (`QTCLIENT_MOD=<dir>`) and build
apart from qtclient, against the Mod SDK (`find_package(QtClientSdk)`).
`make desktop install WITH_MOD=1` installs the SDK, builds + installs the Mod, then
builds qtclient with `-DQTCLIENT_MOD_PREFIXES=<mod install prefix>`, which stages`mods/<id>` (desktop: incl. `native/mod.*`); its urls replace `portal`.
DEV builds load Mod `qml/` + `overrides/` from the Mod source tree
(`QTCLIENT_DEV_MOD_SOURCES`; F5 / file watch) — see [`include/qtclient/README.md`](../../include/qtclient/README.md).

## Inplace (gitignored)

Other experimental Mods under this directory are gitignored. An in-tree Mod is
FS-only (`mod.json`, `qml/`, `overrides/`); one with C++ builds against the SDK like any
out-of-tree Mod (a `CMakeLists.txt` here fails qtclient configure). Prefer
`make desktop install WITH_MOD=1 QTCLIENT_MOD=<dir>` for a build with a Mod.

Enable with default `QTCLIENT_ENABLE_MODS=ON` (auto-discovers non-`_*` Mods).
Bare build only: `-DQTCLIENT_ENABLE_MODS=OFF` or run with `--no-mods`.

QML must be a filesystem module: `qml/<qmlModule>/qmldir`.
Mod API: [`include/qtclient/abi/mod_api_v1.h`](../../include/qtclient/abi/mod_api_v1.h)
(SDK: [`include/qtclient/`](../../include/qtclient/README.md)).
