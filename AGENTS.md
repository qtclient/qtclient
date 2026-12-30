# AGENTS.md — qtclient
qtclient is a **CipSoft client port** (Qt/QML). CipSoft / CIP is the only client
upstream. Do not treat other open clients as upstream or as a behavioral source.

## Naming (mandatory)

- Use the words of [`GLOSSARY.md`](GLOSSARY.md) in code, comments, messages and docs.
- This project is **qtclient** (a build without Mods is a bare build). Never call it
  Soft, Soft Soft, CIP Soft, or any Soft-* product nickname.
- Name the company **CipSoft** (full) or **CIP** (short). Never abbreviate CipSoft
  as Soft.
- Prefer **CIP** / **CipSoft** / **qtclient** in docs, comments, CI, and tickets —
  not Soft.

## CIP as upstream (mandatory)

- `client/tibia/` — C++/QML rewrite of the official client (desktop + WASM).
- **CipSoft's files are not in this repository** (QML, texts, images, contract, message
  list). The build reads them from `QTCLIENT_CIPSOFT_DIR` or the gitignored `cipsoft/`
  (`cmake/CipSoftDir.cmake`). Never commit them, or anything generated from them that
  repeats their content, and never publish a built client from this repository's CI.
- Mod UI belongs in **Client Mods** (`client/mods/<id>/`), not in `client/tibia/`.
- Mods build apart from qtclient against the Mod SDK (`sdk/`, `find_package(QtClientSdk)`,
  `include/qtclient/abi/` only) and define one entry with `QTCLIENT_MOD_DEFINE_REGISTER`:
  desktop runtime MODULE `native/mod.*` (`qtclient_mod_register`), WASM static-ABI archive
  qtclient links (`qtclient_mod_<c_id>_register_abi`). qtclient takes installed Mods via
  `-DQTCLIENT_MOD_PREFIXES`; it never builds or absorbs Mod C++.
  See [`include/qtclient/README.md`](include/qtclient/README.md).
- **No Lua gameplay** — QML + C++ only.

## Porting CipSoft code (mandatory)

- Every function is accounted for: client (CipSoft 15.40.caad4a) and launcher at 100% port
  coverage. Keep it there: absorb new CipSoft releases and fix stale locks. The
  checker and the decompiled units are maintainer tooling, not in this repository.
- Coverage is not behaviour parity: it compares functions one at a time. When you
  touch a flow, also check that every signal CipSoft connects is connected here,
  and that no qtclient code acts beside the ported state machine or controller.
- Every class with a CipSoft counterpart is written from its port unit (the
  decompiled class), never from memory, OTClient or invention.
- The port locks (which CipSoft functions are ported, tested or skipped, each pointing
  at the qtclient symbol) are maintainer tooling too. Only the port checker edits them;
  never lock a function you did not compare with its unit.
- No addresses, `sub_…`/`FUN_…` ids or build shas in comments or names.
- Ported code stays platform-neutral, like CipSoft's: no `#if __EMSCRIPTEN__`
  workarounds for the web (thread pools, `waitForDone`, file I/O on the GUI
  thread). Browser and Safari compatibility belongs below it: the Qt fork
  (`qtclient/Qt5`) or the browser runtime (`client/tibia/browser/`,
  `browser/qtclient-fs.js`; e.g. `main_thread_wait.cpp` keeps main-thread
  waits Safari-safe). Reproduce browser claims first with `tools/safari-poc`.
- The browser is a platform like Windows, macOS and Linux. Every behaviour
  that differs per platform goes behind `client/tibia/platform/platform.h`
  (compile-time capabilities in `platform/capabilities.h`), implemented once per
  platform in `platform_{browser,desktop,mac,windows,linux}.cpp`. Shared code
  calls those functions instead of adding `Q_OS_*` / `__EMSCRIPTEN__` / `_WIN32`
  `#if`s. Remaining exceptions: the game-server transport classes in
  `network/` (TCP vs WebSocket), `framework/pch.h`, the
  WebGL shader preamble (`renderer/wasnglsl.h`) and the browser runtime glue
  in `browser/`.

## Smoke runs (qtclient options, no CipSoft counterpart)

Never drive the desktop with synthetic mouse or keyboard input. Script the run
instead; every step starts once the world is entered (`--character` login or
`--replay`):

- `--say <text>` (repeatable), `--walk <dirs>`, `--play-for <s>`,
  `--screenshot <file>` with `--screenshot-delay <ms>`.
- `--smoke-action <EGameAction name>[:<ms>]` (repeatable, run in order): publishes
  the game action through the client's action router, `<ms>` (default 1000)
  after the previous step. The action carries only its type, so use actions
  without a payload (e.g. `TOGGLE_FULLSCREEN`). `CONFIRM_TUTORIAL_HINT` confirms
  the tutorial hint shown last.
- `--smoke-confirm-hint`: confirms every tutorial hint 500 ms after it shows
  (not hint 2, the vocation selection).

Example (tutorial replay):
`tibia --renderer software --replay t.cam --smoke-confirm-hint --smoke-action CONFIRM_TUTORIAL_HINT:3000 --screenshot shot.png --screenshot-delay 8000`.

## Do not

- Commit CipSoft's files or asset blobs.
- Hand-edit CipSoft's files.
- Add a second client upstream or copy behavior from other open clients.
