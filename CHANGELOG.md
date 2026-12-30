# Changelog

All notable changes to the public qtclient tree are documented here.
Format inspired by [Keep a Changelog](https://keepachangelog.com/).
Versioning follows semver for public tags (`vX.Y.Z`).

## [Unreleased]

### Removed

- CipSoft's files (QML, texts, shaders, images, QML contract, message list, function
  stamps), the port locks and the tools that read them from CipSoft's binaries. The build
  reads the files from `QTCLIENT_CIPSOFT_DIR` or `cipsoft/`. CI no longer builds or
  publishes clients. The repository's history restarts here.
- Old unused images and fonts under `data/`, the unused `Dockerfile` and `build.bat`.
- `map_renderer_set_extra_zone_masks` (use `map_renderer_set_extra_zone_bits`), with its
  image decoder and the `liblzma` dependency.
- `set_apply_image_tint_hook`, `set_effect_remap_hook` and the ambience hold of
  the Mod API, which no Mod used. The `sound` table now only plays, stops and sets the volume of single
  sounds; loops with effects over them are the Mod's work.

### Added

- `set_frame_rate_policy`: a Mod lets players turn the frame rate limit off in the
  graphics options, connects their slider to the limit, raises the highest limit
  above 200 and changes the time Qt waits before a window update.
- Mods read the user's minimap markers (`ui->minimap_markers`, with a change
  subscription), and the world frame hooks tell where and at which scale the map
  is shown, so a Mod can lay items over the game view on their fields.
- `add_world_ground_overlay_factory`: a Mod draws on the ground of the player's floor,
  under its objects and creatures.
- `set_cloud_shadows`: a Mod turns off the cloud shadows that drift over the light
  map. Without it they follow CipSoft's "Clouds & Indoor Effect" option alone, which
  still sets how dark roofs make a house.
- `set_hd_texture_hook`: a Mod makes the textures of HD sprites itself, e.g. with a
  shader. qtclient takes the `set_hd_scaler` image where the hook gives none.
- Qt kit `6b3187754fe2`: a WebGPU backend for the browser client (WebGL stays the
  default). The browser no longer smooths edges, as on the desktop, a network
  request dropped while it runs no longer ends in a page error, and the macOS kit
  can start processes on systems before macOS 27.

### Changed

- The Mod API starts again at version 1, with the repository's history.
- The last types that came from OTClient are gone: positions, directions, item and
  creature kinds, outfits, races, houses, stats and inspected objects are CipSoft's types,
  and the message builders are named after CipSoft's messages. Bestiary, charm, cooldown and
  Exaltation Forge notifications carry CipSoft's fields; the line of sight call left the Mod API.
- Every internal protocol message has the fields of CipSoft's message: its field numbers,
  nested messages, object instances and one-of groups. The bytes exchanged with the game
  server are the same. CipSoft's tutorial recording now reads completely: before, its music,
  marks, talk and message details were lost.
- Builds fetch the latest `main` of CipSoft-Tibia/Qt5LegacyControls, which is no
  longer a submodule. `third_party/Qt5LegacyControls.pin` records the last commit
  that built and is the fallback (`QTCLIENT_LEGACYCONTROLS_REF=pinned` forces it).
- **One vocabulary** ([GLOSSARY.md](GLOSSARY.md)), and with it new names in the Mod
  API and the build. Mods must be rebuilt against the new SDK and include
  `mod_api_v1.h`, `gamewindow_api.h` and `gameclient_api.h` (before:
  `host_api_v1.h`, `pack_host_api.h`, `gamehost_api.h`). `QTCLIENT_PACK` is now
  `QTCLIENT_MOD`, `QTCLIENT_PACKS` is `QTCLIENT_MOD_PREFIXES`, and
  `make demo-pack` is `make demo-package`.
- The launcher comes as an installer on every platform: a per-user setup on
  Windows, a self-extracting `.run` on Linux, the disk image on macOS.
- **CipSoft 15.40.caad4a.** Contract, QML, resources, protocol and every changed
  function of the pinned client follow the new release: the stash dialog, the
  skill wheel, the client options (migrated to version 10), the special
  conditions options and the market storage.
- Game actions run in CipSoft's own controllers; the central stand-in handler is
  gone. The target selection, the cyclopedia item page and the per-frame updates
  of the game window are CipSoft's instead of timers.

- The launcher follows CipSoft's flow and settings: plain file writes, one
  download per file content with local duplicates, its timeouts and retries, and
  the start without a network from the installed package's configuration.
- Installing in the browser is faster, in Safari about seven times: files are
  hashed and saved off the main thread and the download queue no longer rescans
  itself.
- The launcher and client no longer write a log line for every download that
  starts, which kept the log busy during a full asset install.
- CipSoft's texts name the website the Mod's portal origin gives where they said
  www.tibia.com, as they already show the application name for Tibia, and
  the Mod's company where they said CipSoft. The hints of the start screen and
  the launcher do the same.

### Fixed

- Values that were read or shown wrong, compared with CipSoft's client: the Store's
  "updating balance" state, five Market detail labels, the gem workshop's basic and
  supreme upgrades, a creature's attack mode in the bestiary, the base and equipment
  parts of the critical hit values, the equipment part of transcendence, the outfit
  in an inspected player's list and the gem list (no domain byte).
- The Bestiary's list and race pages show a race's difficulty, occurrence and
  defeated leader from the right fields: the message definitions named them in the wrong order.
- Switching HD mode in a game no longer crashes: an item keeps the textures it shows
  until it draws the new ones, as in CipSoft's client.
- The client no longer crashes now and then while it quits: a Mod's sidebar widget was told it closed
  after its record was gone, a spritesheet could still be decoding, and a quit that did not close the
  window first (`--screenshot`) kept drawing a client that was being deleted.
- A CipSoft option that a Mod's options page changes stays changed: Apply put the value of
  CipSoft's own page back.
- A lamp that hangs on walls gives no light with a Mod's lighting while it lies on the floor, as in
  CipSoft's client.
- The macOS launcher opens when it was packaged in another folder than it was built in:
  it kept the Qt path of the build machine. Packaging now fails on such a path.
- The macOS client, launcher and Mods start on macOS 13 and newer, not only on the
  version they were built on.
- Walking to a clicked field goes around a creature that walks into the way: the path
  planner now hears of creature moves, as in CipSoft's client.
- A Mod's disabled context menu entry (`QTCLIENT_MENU_ENTRY_DISABLED`) is greyed out.
- A Mod's HD scaler no longer changes the maps: minimap tiles and marker symbols keep
  their own pixels, on the minimap and in the Cyclopedia.
- An underground map that opens before its tiles are read from disk draws them when
  they arrive, instead of staying black until something else moves it.
- A creature's name, bars and icons stand over its displaced sprite, as in
  CipSoft's client, instead of 8 pixels to the right and below.
- A client update no longer replaces the user's minimap markers: the launcher
  installs a file marked `"keepexisting": true` only when it is missing.
- `minimap_replace_files` reads the markers again too, and the default marker file
  is copied into a minimap directory without one.
- "Restart" after a V-Sync, renderer or font change and "Manage Clients" open the
  launcher again instead of failing with "Update failed. Please reinstall". In the
  browser the page reloads into the launcher.
- The question whether to keep the renderer after a restart comes only after a
  renderer change, and every time.
- An invisible creature shimmers and lights the map as in CipSoft's client, and a
  creature that looks like an object is drawn. Outfits with a synchronized
  animation no longer restart it when they start or stop walking.
- An installation whose package and assets both list a file no longer fails or
  installs again on every start; the assets' version counts.
- The macOS package leaves out the options, character data, cache and minimap of
  the local build it is made from.
- The packaged launcher ships its tip's brand and configuration. Without them it
  only said that Tibia is down for maintenance.
- The Linux packages open a window: their Qt has the X11 platform plugin, and the
  libraries it and Qt need beyond a standard desktop are bundled.
- The Windows packages carry the Visual C++ runtime, and the launcher no longer
  opens a console window.
- The party hunt analyser counts the session on while the player is in a party,
  stops when they leave it, and refreshes with the session start, the loot type
  and the leader. Its export names the session's start and end and sorts the
  members by name.
- The status bar follows the monk's harmony and serene at once.
- The NPC trade follows the player's gold and quest currency.
- The waste analyser asks the server for the names of objects it does not know.
- A changed item value in the cyclopedia reaches the party when it trades by the
  leader's prices.
- The NPC dialog's caption has shorter variants for several talk partners.
- The event schedule preview changes within seconds of the server save.
- Single shot sounds no longer write to the client log.
- Entering a world whose server is offline shows CipSoft's retry dialog and then
  its failure dialog. The character list no longer flickers over them, and a
  session that ends before the world is entered always leaves the connecting
  dialog.
- The info banners show again: level and skill ups, achievements, titles, quest,
  bestiary and bosstiary progress, finished tasks, unlocked outfits, spells and
  areas, and the warnings about capacity, ammunition and soul points.
- The client no longer hangs now and then when it closes while its asset loader
  is still starting.
- The Cloudflare dialog makes its web profile with the first challenge and asks
  for CipSoft's languages.
- The macOS launcher from the disk image starts again: packaging restores the
  executable permission that the CI artifact upload drops.
- The browser client no longer cuts off slow but steady downloads: the timeout
  starts again whenever data arrives (Qt kit 88a0ab7).
- Turning a phone or resizing the browser window no longer breaks the layout or
  crashes the browser client later on (Qt kit 0ac3188).
- The browser client shows the boosted creature and boss, the event schedule and
  the players online on the start screen before the login too, like the desktop client.
- The quest log closes and starts empty with a new game session.
- The impact, loot and waste analysers show or hide their gauges and graphs as
  soon as the premium time changes.
- The NPC dialog follows the chat mode, lets go of a removed NPC channel, and
  shows several changes of the talk partners at once.
- The NPC trade counts an object currency from the objects the player carries.
- Open containers refresh when the player changes the character's configuration.

## [1.0.0] — 2026-11-24

qtclient v1: a complete port of CipSoft's client and launcher.

### Added

- **CipSoft 15.33.0aa90c parity.** Every CipSoft function of the pinned client
  (15.33.0aa90c) and launcher builds is ported from its decompiled unit or shown
  not to be CipSoft logic: 100% in `port.py coverage` for both (todo 0,
  untriaged 0), tracked function by function in `client/tibia/ports.lock` and
  `launcher/ports.lock`.
- **CipSoft-like secondary game connection.** `TGameserverDualConnection` opens a
  backup connection to the world's unprotected port from the login data
  (`externalportunprotected`; browser `websocketportunprotected`) when
  *connection stability optimisation* is on, sends each XTEA packet on both, and
  dedupes the server's copies. The server listens on the extra game port and
  accepts growing sequence numbers with gaps, as CipSoft's server does.
- CipSoft's session recorder for `--record` (writes a CipSoft `dmp` file that
  `--replay` plays through the session-dump player).
- Pack SDK: host-pushed C ABI (`include/qtclient/abi/`): runtime MODULE packs
  export only `qtclient_mod_register(api, ctx)` and import no tip symbols, the
  same way on desktop and WASM; filesystem QML modules (`qml/<uri>/qmldir`) +
  `PackQmlInterceptor`; WorldView hooks (lighting driver, overlays, frame
  hooks). See `docs/mods.md` and `docs/pack-extension-contract.md`.
- SECURITY.md and clarified NOTICE (non-affiliation, BYO CipSoft materials).

### Removed

- The OTClient-era code CipSoft parity does not need: the session facade
  (`TGameSessionState` and the `gamesession*` forwarders; the session is
  CipSoft's `TGameSessionBase`), `cip_ports/` and the `CipTyped` shells, the
  OTC `client/` remnants and `ThingType` (appearances are CipSoft's
  `TAppearanceType`), the legacy game-server connection
  (`gameserverconnection`), `runtimegameconfig`, the OTC map state, wire and
  asset enums, and every client-side workaround for server differences
  (servers must behave like CipSoft's instead).
- The `otclient` example pack and the sample SDK pack `client/mods/_sample`;
  the default tip pack is `mods/portal`.
- Tip export lists / `host_exports.json` and packs importing
  `qtclient_mod_host_api_v1()` (replaced by the `qtclient_mod_register` argument).

### Changed

- Default tip pack `mods/myaac` → `mods/portal`: login and account pages point
  at [portal](https://github.com/qtclient/portal)
  (`http://127.0.0.1:5173/clientservices/*.php`). MyAAC servers can still use
  `package_desktop.py --login-profile myaac`.
- Stock core is CIP classic lighting only; product raycast / weather live in
  packs via the WorldView API.
- Product identity and launcher brand resolve from `mod.json` at runtime.
- Process env / WASM hooks: `QTCLIENT_*` in stock, pack-defined knobs in product
  packs; `TIBIA_*` kept for CipSoft-shaped CMake / target names only.
- ModLoader: API min/max check, optional `hostBuildId`, import path is pack `qml/` only.

## [0.1.0] — 2026-03-28

### Added

- CipSoft-compatible Qt/QML client spun out as qtclient (otqt): CIP QML +
  `client/tibia/`, mods discovery, BYO assets.
- Session replay: `--record` / `--replay`; fixtures under `testdata/sessiondumps/`.
- First-run: `make setup` and release helper `qtclient-fetch-assets`.
