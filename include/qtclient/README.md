# qtclient Mod SDK interface

**Mods** use the qtclient-provided C ABI only (Mod API **v1**, `include/qtclient/abi/`). The
qtclient passes one `QtClientModApiV1` table into the Mod's entry; nested tables cover each
domain. Mods never import client symbols and never see a client class.

| Header | Table / role | qtclient implementation |
|--------|--------------|---------------------|
| `abi/mod_api_v1.h` | `QtClientModApiV1`: root table (version, build id, Qt version, hooks, nested tables) | `client/tibia/mods/mod_api_v1.cpp` |
| `abi/mod_register.h` | the Mod entry: `QTCLIENT_MOD_DEFINE_REGISTER(c_id)` = exported `qtclient_mod_register` (desktop MODULE) or `qtclient_mod_<c_id>_register_abi` (WASM static-ABI, `QTCLIENT_MOD_STATIC_ABI`) | `mods/modloader.cpp` |
| `abi/types.h` | conventions (threading, strings, lists, subscriptions, Qt pointers), `QtClientMapPos`, `QtClientModLoadCtx` | — |
| `abi/context.h` | `QtClientGameContextV1`: QML engine, game window items, launcher urls (`ctx->game` in bootstraps) | `mods/context_abi.cpp` |
| `abi/gameclient_api.h` | `game_client`: lifecycle events, character switch, HD mode | `mods/gameclient_abi.cpp` |
| `abi/opcode_api.h` | `opcode`: extended opcodes in / out (raw and JSON) | `mods/opcode_abi.cpp` |
| `abi/dialog_api.h` | `dialog`: Mod dialogs on CipSoft's dialog stack, message boxes, qtclient dialogs | `mods/dialog_abi.cpp` |
| `abi/action_api.h` | `action`: game actions by CipSoft name + JSON, context menu extensions, target selection | `mods/action_abi.cpp` |
| `abi/chat_api.h` | `chat`: NPC channel lines, chat mode, external NPC conversations | `mods/chat_abi.cpp` |
| `abi/gamedata_api.h` | `cooldown`, `game_data`: cooldowns, spells, charms, palettes | `mods/gamedata_abi.cpp` |
| `abi/ui_api.h` | `ui`: sidebars and sidebar widgets, minimap, Cyclopedia map renderer, store images, sprites | `mods/ui_abi.cpp` |
| `abi/backends.h` | `backends`: mission / attention / instance backends as C vtables | `mods/backend_adapters.cpp` |
| `abi/cip_object_api.h` | `cip_object`: CipSoft model / controller objects for CipSoft QML (social, team finder) | `mods/cip_object_abi.cpp` |
| `abi/session_api.h` / `session.h` | `session`: the current game session's accessors | `mods/mod_api_v1.cpp` (session part) |
| `abi/notify_api.h` | `notify`: CipSoft field hooks, typed args (`arg_json`), session / container changes | `mods/mod_api_v1.cpp` (notify part) |
| `abi/gamewindow_api.h` | `game_window`: options page, chrome panels, map overlay input | `mods/gamewindow_abi.cpp` |
| `abi/options_api.h`, `sound_api.h`, `lighting.h`, `registry.h`, `const.h` | options store, sounds of a Mod's own, lighting driver / world overlays / frame hooks, hook types, constants | as named in each header |

Extending Mod access means adding fields at a table's tail (tables carry
`struct_size`; check with `QTCLIENT_ABI_HAS(table, Type, field)`) or bumping
`api_version` when breaking. Mods never import client symbols.

**Pointers.** A raw `void*` in the ABI is only ever the Mod's own `user` / `self`
context. Qt objects travel as `QtClientQObjectPtr`, `QtClientQQuickItemPtr`,
`QtClientQQmlEnginePtr`, `QtClientQQuickWindowPtr` (`types.h`): the pointer is an instance of
that Qt class and the Mod uses only Qt's API on it (properties, signals, invokables by name).
qtclient objects are reached through typed tables, opaque handles (`QtClientHandle`,
incomplete structs such as `QtClientDialog`) or ids — never cast.

**Build modes.** Desktop: the Mod is a runtime MODULE (`mods/<id>/native/mod.*`) linking the
client's shared Qt kit. WASM: the same sources, compiled against `abi/` only, are a static
library linked into `tibia.wasm` (the Qt WASM kit is static, so a Qt Mod cannot be a
`dlopen`ed SIDE_MODULE), registered through the same entry signature.

**SDK package.** This tree is all a Mod sees of qtclient. It ships as `QtClientSdk`
([`sdk/`](../../sdk/CMakeLists.txt), `scripts/lifecycle/build/sdk.sh`): `include/qtclient/abi/`,
`lib/cmake/QtClientSdk/` (`QtClientMod.cmake`; the config records the ABI version,
`clientBuildId` and qtclient's Qt kit) and `share/qtclient-sdk/sdk.json`. A Mod builds with
`find_package(QtClientSdk)` + Qt only — no qtclient build, qtclient sources or client targets — and the
qtclient takes the installed Mod (`-DQTCLIENT_MOD_PREFIXES`). See this README and
[`AGENTS.md`](../../AGENTS.md).

`include/qtclient/` holds `abi/` and this README only.

## Game session objects

Each login, replay or tutorial is a new game session with new storages (CipSoft
`TGameSessionBase`). A Mod never keeps a pointer to one, and never calls a
per-session class's `T::instance()`:

- Every `session->`, `cooldown->`, `chat->` and `ui->` read resolves the current session at
  call time (0 / empty between sessions).
- `notify->subscribe_session_changed` runs after each change of the current
  session: rebind there. `subscribe_session_end` runs when the current session disconnects,
  while it is still current. Cooldown, container and store-image subscriptions follow the
  session by themselves.

Rust Mods use the same C ABI (probes: `tools/rust-qt-spikes/`).

## Logging

qtclient owns CipSoft's process log (`shared/src/logging.cpp`): one spdlog
logger writing every Qt message as `[ yyyy-mm-dd hh:mm:ss,zzz ] message` to
`log/client.log` (1 MiB, one backup) and stdout. Qt's message handler is
process-wide, so a Mod's `qDebug` / `qInfo` / `qWarning` / `qCritical` land in
the same file with no extra API. Mods log the way CipSoft's client does:

- Plain default-category calls; no name prefixes (`[Tag]`, `mymod:`), no
  perf or frame-time lines.
- QML load failures: `qCritical() << "Component creation error for " << url.url() << "\n" << component.errors();`
- File / JSON failures: `qWarning() << "Failed to open" << path;`,
  `qWarning() << "Failed to parse JSON:" << error.errorString();`
- Chatty subsystems log with `qCDebug` on their own category, off by default
  like CipSoft's `sound.*` (`Q_LOGGING_CATEGORY(lcWeather, "weather", QtFatalMsg)`);
  `QT_LOGGING_RULES=weather.debug=true` turns one on.
- Never install a message handler or call `QLoggingCategory::setFilterRules`.
