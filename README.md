<p align="center">
  <strong>qtclient</strong><br/>
  CipSoft-compatible <strong>Qt/QML</strong> Tibia client — desktop &amp; browser WASM
</p>

<p align="center">
  <a href="https://github.com/qtclient/qtclient/actions"><img alt="CI" src="https://github.com/qtclient/qtclient/actions/workflows/ci.yml/badge.svg" /></a>
  <a href="LICENSE"><img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-blue.svg" /></a>
</p>

**qtclient** is a **CipSoft client port**: CipSoft's client and launcher classes
under CipSoft's names, written from CipSoft's binaries, on the official CIP QML UI
(vendored, never hand-edited) and the CIP tip launcher protocol. Not affiliated
with CipSoft GmbH.

**Status:** every function of CipSoft's client 15.40.caad4a and launcher is
accounted for: ported, or shown not to be CipSoft logic
(`python3 tools/re/port.py coverage` in the umbrella). The check compares
functions one at a time. It does not prove that the wiring between them, or the
host's own code around them, behaves the same, so differences can remain. See [CHANGELOG.md](CHANGELOG.md).

Public repository: **[qtclient/qtclient](https://github.com/qtclient/qtclient)**.

### Highlights

- **CIP QML host** — `client/upstream/` from sync; controllers under `client/tibia/`
- **CIP launcher** — tip metadata Update / Play
- **Desktop + WASM** (Android/iOS scaffolds are experimental, not shipping)
- **Bare Dist vs Mods** — optional `mods/<id>/` at runtime ([`client/mods/README.md`](client/mods/README.md))
- **Mod SDK** — Host-pushed C ABI ([`include/qtclient/abi/`](include/qtclient/README.md)), filesystem QML, F5 hot reload in dev
- **Session tools** — `--record` / `--replay`
- **Toolchain** — CMake + Ninja + vcpkg; CipSoft-patched Qt via `make qt`

## Layout

| Concern | Client | Launcher |
|---------|--------|----------|
| C++ | `client/tibia/` | `launcher/src/` |
| CIP vendor | `client/upstream/` | `launcher/upstream/` |
| Packs | `client/mods/` | `launcher/mods/` |

| Layer | Stock (this tree) | Product pack |
|-------|-------------------|--------------|
| CipSoft client / launcher | `client/tibia`, `launcher/src` (+ `upstream/` from sync) | — |
| `upstream/*` / CIP assets | `make sync` / your own `data/assets/` from a licensed install | Same |
| Pack SDK + default pack (`portal`) | Yes | `mod.json` + native MODULE / FS QML |
| Product packs | Not required to build stock | Drop in `mods/<id>/` or umbrella `make qtclient desktop install` (`QTCLIENT_PACK`) |

No pack / `--no-mods` → real CipSoft. Login URLs otherwise come from the tip pack.

## Use a release binary

1. Run [portal](https://github.com/qtclient/portal) + your game server (Crystal, etc.).
2. Download the qtclient demo Release for your OS.
3. Start `./launcher` (sidecar `tibiametadata.json` or set `QTCLIENT_URL`). **Update**
   pulls CipSoft assets; **Play** uses portal login.

```bash
# optional explicit tip
export QTCLIENT_URL="https://github.com/qtclient/qtclient/releases/latest/download/tibiametadata.json"
./launcher
```

4. **Offline BYO:** put the `assets/` and `sounds/` folders of a licensed Tibia
   install in `data/` next to the binary, then start `./client`.

Local monorepo play starts the Dist binary (`make qtclient desktop run` from the
umbrella). Launcher tip testing is `make qtclient launcher run`.

## Build from source

```bash
git clone https://github.com/qtclient/qtclient.git
cd qtclient
git submodule update --init third_party/Qt5LegacyControls
export VCPKG_ROOT="${VCPKG_ROOT:-$HOME/vcpkg}"
make setup
make desktop build && make desktop run
# launcher tip: make launcher build && make launcher run
```

`make setup` runs `make qt`. CipSoft's files in `client/upstream/` are already in this
repository; `make sync TIBIA=/path/to/Tibia.app` (and `MSGMAP=`) updates them. Put the assets of your licensed Tibia
install in `data/assets/`; the asset extractor is not part of this repository.

| Build | CMake |
|-------|--------|
| Stock CIP only | `-DQTCLIENT_ENABLE_MODS=OFF` (or run with `--no-mods`) |
| Auto-enable packs in `client/mods/` (skips `_`-prefixed templates) | default `QTCLIENT_ENABLE_MODS=ON` |

```bash
ln -s ~/my-mod client/mods/my_mod
# or drop a built mods/<id>/ tree next to the client binary (ModLoader)
```

### Env prefixes

| Prefix | Use |
|--------|-----|
| `QTCLIENT_*` | Stock qtclient / launcher process env and WASM hooks |
| pack-defined prefix | Product pack-only knobs (lighting, raycast / weather perf) |
| `TIBIA_*` | CipSoft-shaped CMake / target names (brand.cmake keys) — not process env |

## CI artifacts

- **CIP Qt prefixes:** `ghcr.io/qtclient/qt5:<sha12>-<kit>`
- **ccache** from stock (`QTCLIENT_ENABLE_MODS=OFF`) builds
- **launcher + client** tarballs (no CIP asset blobs)

C++ deps: **vcpkg**. Qt: [qtclient/Qt5](https://github.com/qtclient/Qt5) (fork of
CipSoft-Tibia/Qt5) kits via `make qt`. LegacyControls QML: `make sync` from the
install plugin; C++: [Qt5LegacyControls](https://github.com/CipSoft-Tibia/Qt5LegacyControls).

## Docs

Product vocabulary lives in the umbrella [`GLOSSARY.md`](../../GLOSSARY.md).
Here: [AGENTS.md](AGENTS.md) (CIP-as-upstream), [SECURITY.md](SECURITY.md),
[include/qtclient/README.md](include/qtclient/README.md) (Mod SDK).
