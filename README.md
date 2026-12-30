<p align="center">
  <strong>qtclient</strong><br/>
  CipSoft-compatible <strong>Qt/QML</strong> Tibia client — desktop &amp; browser WASM
</p>

<p align="center">
  <a href="https://github.com/qtclient/qtclient/actions"><img alt="CI" src="https://github.com/qtclient/qtclient/actions/workflows/ci.yml/badge.svg" /></a>
  <a href="LICENSE"><img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-blue.svg" /></a>
</p>

**qtclient** is a **CipSoft client port**: CipSoft's client and launcher classes
under CipSoft's names, written from CipSoft's binaries, for the official CIP QML UI
and the CipSoft launcher protocol. Not affiliated with CipSoft GmbH.

**CipSoft's files are not in this repository** (QML, texts, images, sounds, and the
descriptions read from its binaries). The build needs them and stops without them:
see [Build from source](#build-from-source).

**Status:** every function of CipSoft's client 15.40.caad4a and launcher is
accounted for: ported, or shown not to be CipSoft logic. The check compares
functions one at a time. It does not prove that the wiring between them, or the
qtclient's own code around them, behaves the same, so differences can remain. See [CHANGELOG.md](CHANGELOG.md).

Public repository: **[qtclient/qtclient](https://github.com/qtclient/qtclient)**.

### Highlights

- **CipSoft's QML** — read from your own copy of CipSoft's files; controllers under `client/tibia/`
- **CIP launcher** — release metadata Update / Play
- **Desktop + WASM** (Android/iOS scaffolds are experimental, not shipping)
- **Bare build vs Mods** — optional `mods/<id>/` at runtime ([`client/mods/README.md`](client/mods/README.md))
- **Mod SDK** — C API handed over by qtclient ([`include/qtclient/abi/`](include/qtclient/README.md)), filesystem QML, F5 hot reload in dev
- **Session tools** — `--record` / `--replay`
- **Toolchain** — CMake + Ninja + vcpkg; CipSoft-patched Qt via `make qt`

## Layout

| Concern | Client | Launcher |
|---------|--------|----------|
| C++ | `client/tibia/` | `launcher/src/` |
| CipSoft files (not included) | `cipsoft/client/` | `cipsoft/launcher/` |
| Mods | `client/mods/` | `launcher/mods/` |

| Layer | Bare (this tree) | Mod |
|-------|-------------------|--------------|
| CipSoft client / launcher | `client/tibia`, `launcher/src` | — |
| CipSoft files / CIP assets | Not included: `cipsoft/` (or `QTCLIENT_CIPSOFT_DIR`) and `data/assets/` | Same |
| Mod SDK + default Mod (`portal`) | Yes | `mod.json` + native MODULE / FS QML |
| Mods | Not required to build | Drop in `mods/<id>/` or `make desktop install WITH_MOD=1 QTCLIENT_MOD=<dir>` |

No Mod / `--no-mods` → real CipSoft. Login URLs otherwise come from the installed Mod.

## Run it

This project publishes no client binaries: a built client contains CipSoft's QML.
Build it, run [portal](https://github.com/qtclient/portal) and your game server, put
the `assets/` and `sounds/` folders of a licensed Tibia install in `data/`, and start
it with `make desktop run`.

## Build from source

```bash
git clone https://github.com/qtclient/qtclient.git
cd qtclient
export VCPKG_ROOT="${VCPKG_ROOT:-$HOME/vcpkg}"
make setup
make desktop build && make desktop run
# launcher: make launcher build && make launcher run
```

`make setup` runs `make qt`. The build reads CipSoft's files from `QTCLIENT_CIPSOFT_DIR`
or the gitignored `cipsoft/`; [`cmake/CipSoftDir.cmake`](cmake/CipSoftDir.cmake) lists
the layout. Put the assets of your licensed Tibia install in `data/assets/`. The tools
that read both from an install are not part of this repository.

Settings of one checkout (dump location, build caches, an install hook) go in the
gitignored `local.env.sh`; [`scripts/lifecycle/lib/local-env.sh`](scripts/lifecycle/lib/local-env.sh)
lists them.

| Build | CMake |
|-------|--------|
| CipSoft only | `-DQTCLIENT_ENABLE_MODS=OFF` (or run with `--no-mods`) |
| Auto-enable Mods in `client/mods/` (skips `_`-prefixed templates) | default `QTCLIENT_ENABLE_MODS=ON` |

```bash
ln -s ~/my-mod client/mods/my_mod
# or drop a built mods/<id>/ tree next to the client binary (ModLoader)
```

### Env prefixes

| Prefix | Use |
|--------|-----|
| `QTCLIENT_*` | Bare qtclient / launcher process env and WASM hooks |
| Mod-defined prefix | Mod-only knobs (lighting, ray tracing / weather perf) |
| `TIBIA_*` | CipSoft-shaped CMake / target names (brand.cmake keys) — not process env |

## CI artifacts

- **CIP Qt prefixes:** `ghcr.io/qtclient/qt5:<sha12>-<kit>`
- **Mod SDK:** `ghcr.io/qtclient/client-sdk:<commit>` and `client-sdk-wasm:<commit>`

CI does not build the client: it has no copy of CipSoft's files.

C++ deps: **vcpkg**. Qt: [qtclient/Qt5](https://github.com/qtclient/Qt5) (fork of
CipSoft-Tibia/Qt5) kits via `make qt`. LegacyControls QML: CipSoft's files; C++: the latest `main` of [Qt5LegacyControls](https://github.com/CipSoft-Tibia/Qt5LegacyControls),
fetched by the build ([fallback](tools/qt/README.md#legacycontrols)).

## Docs

[GLOSSARY.md](GLOSSARY.md) (the words this project uses), [AGENTS.md](AGENTS.md) (CIP-as-upstream), [SECURITY.md](SECURITY.md),
[include/qtclient/README.md](include/qtclient/README.md) (Mod SDK).
