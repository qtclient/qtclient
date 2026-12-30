#pragma once

/// qtclient-provided Mod API — the capability surface Mods may use.
/// Extending qtclient means adding fields here (bump api_version when breaking).
/// Mods never look up client symbols; the client passes this table into qtclient_mod_register.

#include "qtclient/abi/action_api.h"
#include "qtclient/abi/backends.h"
#include "qtclient/abi/chat_api.h"
#include "qtclient/abi/cip_object_api.h"
#include "qtclient/abi/const.h"
#include "qtclient/abi/context.h"
#include "qtclient/abi/dialog_api.h"
#include "qtclient/abi/gamedata_api.h"
#include "qtclient/abi/gameclient_api.h"
#include "qtclient/abi/lighting.h"
#include "qtclient/abi/notify_api.h"
#include "qtclient/abi/opcode_api.h"
#include "qtclient/abi/options_api.h"
#include "qtclient/abi/gamewindow_api.h"
#include "qtclient/abi/registry.h"
#include "qtclient/abi/session.h"
#include "qtclient/abi/session_api.h"
#include "qtclient/abi/sound_api.h"
#include "qtclient/abi/types.h"
#include "qtclient/abi/ui_api.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * qtclient table (one per process; static, valid until the process exits). Read
 * `api_version` first: another version has another layout. Nested tables are null when qtclient has
 * none (e.g. a client without a game window build); a client fills every table.
 */
typedef struct QtClientModApiV1 {
    int api_version;
    const char* client_build_id;
    /** sizeof(QtClientModApiV1) as qtclient built it. */
    size_t struct_size;
    /** The Qt version qtclient runs (qVersion()). A desktop MODULE compares it with its
     *  compile-time QT_VERSION_STR and refuses to register when they differ (Qt private APIs,
     *  e.g. RHI, are version-locked). */
    const char* qt_version;

    /** Registers a bootstrap qtclient runs once the game window exists (ctx->game set).
     *  Call from qtclient_mod_register only. */
    void (*register_mod)(QtClientModEntry entry);
    /** Registers a bootstrap qtclient runs before the game window (ctx->game set, without
     *  the window items). Call from qtclient_mod_register only. */
    void (*register_early_bootstrap)(QtClientModBootstrapFn fn);

    void (*set_login_sync_enqueue_hook)(QtClientLoginSyncEnqueueFn fn);

    void (*set_world_lighting_driver)(const QtClientLightingDriver* driver);
    void (*add_world_overlay_factory)(const QtClientWorldOverlayFactory* factory);
    void (*set_world_frame_hooks)(QtClientWorldFrameHooks hooks);

    void (*set_hd_scaler)(int factor, QtClientHdScaleFn fn, void* user);

    QtClientOsNameFn os_name;

    /** Nested domain tables. */
    const QtClientSessionApiV1* session;
    const QtClientNotifyApiV1* notify;
    const QtClientOptionsApiV1* options;

    /** Game window chrome: options page, panels, map overlay input (gamewindow_api.h). */
    const QtClientGameWindowApiV1* game_window;

    /** `fn` is asked about a map walk target
     *  (minimap / Cyclopedia map: no entering an unwalkable goal) the planner refuses, with the
     *  QTCLIENT_WALK_UNREACHABLE_* reason; nonzero takes it over (no failure message). A null
     *  `fn` leaves CipSoft's failure message. */
    void (*set_walk_unreachable_hook)(QtClientWalkUnreachableFn fn, void* user);

    /** `fn` adds sprites under / over every drawn creature
     *  (QtClientCreatureDecorationFn). Null draws CipSoft's creatures only. */
    void (*set_creature_decoration_hook)(QtClientCreatureDecorationFn fn, void* user);

    /** The current session's map field at (x, y, z): its stack (CipSoft order)
     *  into `out` (at most `max`), returns the stack's size; -1 when the session holds no such
     *  field. `drawable` (may be null) is set to whether the field draws anything. */
    int (*world_field_stack)(int x, int y, int z, int* drawable, QtClientFieldStackEntry* out, int max);
    /** `fn` may raise the scene graph texture atlas (QtClientTextureAtlasHintFn);
     *  set it from qtclient_mod_register (qtclient asks before any window). Null: CipSoft's. */
    void (*set_texture_atlas_hint)(QtClientTextureAtlasHintFn fn);
    /** Sounds of the extension's own (QtClientSoundApiV1). */
    const QtClientSoundApiV1* sound;

    /** A Display Shortcuts entry (Options -> Display Shortcuts and the bar
     *  grid). `id` is stored in controlButtonsOptions; `label` is the options list
     *  text and tooltip; `image_utf8` is a `/images/...` or qrc path (null/empty: the
     *  label shows as text). `default_enabled`: appended to enabledButtons when the
     *  user has never seen the id. Calling again with the same id replaces it. */
    void (*register_button_bar_shortcut)(const char* id_utf8, const char* label_utf8, const char* image_utf8,
                                         int default_enabled, void (*run)(void* user), void* user);
    /** An action a hotkey set can bind by `name_utf8` (the hotkey options
     *  page lists it with `description_utf8`, "Category: text"). `default_keys_utf8`
     *  (QKeySequence portable text, may be null/empty) runs it while it is unbound.
     *  Key repeats are ignored. Same name again replaces it. */
    void (*register_hotkey_action)(const char* name_utf8, const char* default_keys_utf8,
                                   const char* description_utf8, void (*run)(void* user), void* user);

    /** --- Domain tables --- */

    /** Game client lifecycle, character switch, HD mode (gameclient_api.h). */
    const QtClientGameClientApiV1* game_client;
    /** Extended opcodes (opcode_api.h). */
    const QtClientOpcodeApiV1* opcode;
    /** Mod dialogs, message boxes, the dialog stack, qtclient dialogs (dialog_api.h). */
    const QtClientDialogApiV1* dialog;
    /** Game actions, context menus, target selection (action_api.h). */
    const QtClientActionApiV1* action;
    /** Chat and the NPC dialog (chat_api.h). */
    const QtClientChatApiV1* chat;
    /** Cooldowns (gamedata_api.h). */
    const QtClientCooldownApiV1* cooldown;
    /** Spells, charms, palettes (gamedata_api.h). */
    const QtClientGameDataApiV1* game_data;
    /** Sidebars, minimap, Cyclopedia map renderer, store images, sprites (ui_api.h). */
    const QtClientUiApiV1* ui;
    /** Mission / attention / instance backends (backends.h). */
    const QtClientBackendApiV1* backends;
    /** CipSoft objects for CipSoft's QML: social / team finder models (cip_object_api.h). */
    const QtClientCipObjectApiV1* cip_object;

    /** An overlay on the ground of the player's floor: `update_scene` gets, as `camera`, a node
     *  drawn over that floor's ground and borders (and the floors below) and under its objects
     *  and creatures and the floors above; same coordinates, the world's light falls on it.
     *  `after_sprites` is null. Ground larger than a field is drawn with the objects, as in
     *  CipSoft's order. Call from qtclient_mod_register only. */
    void (*add_world_ground_overlay_factory)(const QtClientWorldOverlayFactory* factory);

    /** Changes the frame rate limit (QtClientFrameRatePolicyV1; copied). Call from
     *  qtclient_mod_register, before reading options: options already loaded keep the
     *  limit they were clamped to. Null restores qtclient's behaviour without a Mod. */
    void (*set_frame_rate_policy)(const QtClientFrameRatePolicyV1* policy);

    /** Zero: the light map draws no drifting cloud shadows on fields under the open sky
     *  (lightAttenuationCloudsIndoor then only darkens fields under a roof). Any time, from
     *  the GUI thread; the next frame follows. Nonzero (the start): CipSoft's. */
    void (*set_cloud_shadows)(int visible);

    /** Textures scaled by the Mod itself, e.g. with a shader (QtClientHdTextureFn). qtclient asks
     *  it before the set_hd_scaler function, which stays needed: it sets the factor and serves
     *  where the hook gives nothing (software renderer). Set both before HD mode draws. */
    void (*set_hd_texture_hook)(QtClientHdTextureFn fn, void* user);
} QtClientModApiV1;

enum {
    /** Goes up with every change that breaks the layout. Mods are matched to qtclient by
     *  client_build_id as well. */
    QTCLIENT_MOD_API_V1_VERSION = 1,
};

/**
 * The Mod entry. A desktop MODULE exports it as `qtclient_mod_register` (the client loads
 * native/mod.{dylib,so,dll} and calls it with the filled table); a static-ABI Mod (WASM)
 * defines the same signature as `qtclient_mod_<id>_register_abi` and qtclient's generated
 * table calls it. Use QTCLIENT_MOD_DEFINE_REGISTER (mod_register.h) for both.
 * Called once on the GUI thread, after QGuiApplication and before any window; `ctx->game` is
 * null. `api` stays valid until the process exits. Mods must not import client symbols — use
 * only `api`.
 */
typedef void (*QtClientModRegisterFn)(const QtClientModApiV1* api, const QtClientModLoadCtx* ctx);

#define QTCLIENT_MOD_REGISTER_SYMBOL "qtclient_mod_register"

#if defined(_WIN32)
#  ifdef __cplusplus
#    define QTCLIENT_MOD_EXPORT extern "C" __declspec(dllexport)
#  else
#    define QTCLIENT_MOD_EXPORT __declspec(dllexport)
#  endif
#else
#  ifdef __cplusplus
#    define QTCLIENT_MOD_EXPORT extern "C" __attribute__((visibility("default")))
#  else
#    define QTCLIENT_MOD_EXPORT __attribute__((visibility("default")))
#  endif
#endif

#ifdef __cplusplus
}
#endif
