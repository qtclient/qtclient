#pragma once

/// Registry / hook callbacks for the qtclient-provided Mod API.

#include "qtclient/abi/types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*QtClientModBootstrapFn)(const QtClientModLoadCtx* ctx);

typedef struct QtClientModEntry {
    QtClientModIdentity identity;
    QtClientModBootstrapFn bootstrap;
} QtClientModEntry;

/** A walk target CipSoft's planner refused as out of range (destination_out_of_range).
 *  Return nonzero to take it over: qtclient then shows no failure message. */
typedef int (*QtClientWalkUnreachableFn)(void* user, int x, int y, int z, int reason);

typedef void (*QtClientLoginSyncEnqueueFn)(void (*fn)(void* user), void* user);

/** HD scaler: write scaled pixels into *out (qtclient frees previous out->pixels if non-null). */
typedef int (*QtClientHdScaleFn)(const QtClientImageView* src, QtClientImageView* out, void* user);

/** HD textures (set_hd_texture_hook): `sprite` (RGBA8888, valid during the call) scaled by the
 *  factor of set_hd_scaler, as a new texture of `window`'s scene graph. qtclient owns it and
 *  deletes it on the render thread, where it also calls this, inside a frame or before one.
 *  Null: qtclient takes the scaler's image instead. */
typedef QtClientQSGTexturePtr (*QtClientHdTextureFn)(void* user, QtClientQQuickWindowPtr window,
                                                     const QtClientImageView* sprite);

/** Texture atlas hint (set_texture_atlas_hint): asked once while qtclient sets up graphics,
 *  before any window. `*default_side` (4096: the atlas side when the client settings store
 *  none; 512 at least) and `*size_limit_cap` (256: the largest texture side that goes into
 *  the atlas) come in as CipSoft's and may be raised. */
typedef void (*QtClientTextureAtlasHintFn)(int* default_side, int* size_limit_cap);

/** How a Mod changes the client's frame rate limit (set_frame_rate_policy). A zero field
 *  keeps qtclient's behaviour without a Mod. */
typedef struct QtClientFrameRatePolicyV1 {
    size_t struct_size;
    /** Nonzero: the player may check "No Frame Rate Limit" in the graphics options
     *  (canChangeFpsLimitCheckbox), except on the software renderer. */
    int can_disable_limit;
    /** Nonzero: the graphics options' slider (fpsLimit) shows and stores frameRateLimit. */
    int connect_limit_slider;
    /** The highest frameRateLimit kept when options load and used by the limiter, 201..1000.
     *  0 or less than 200: CipSoft's 200. CipSoft's QML ends the slider at 200; an Override
     *  of OptionsPageGraphics.qml sets the slider's maximumValue. */
    int max_limit;
    /** Nonzero: `update_idle_time_ms` replaces CipSoft's 4 ms that Qt waits before it
     *  delivers a window update request without V-Sync (QT_QPA_UPDATE_IDLE_TIME). A value
     *  already in the environment wins. */
    int set_update_idle_time;
    int update_idle_time_ms;
} QtClientFrameRatePolicyV1;

/** One sprite an extension draws with a creature (set_creature_decoration_hook). */
typedef struct QtClientCreatureDecoration {
    uint16_t appearance_id;
    /** QTCLIENT_THING_CATEGORY_* of appearance_id. */
    uint8_t category;
    /** Pixels from the creature's drawn field corner. */
    int16_t offset_x;
    int16_t offset_y;
    /** Animation phase; QTCLIENT_DECORATION_PHASE_ANIMATED (< 0) = the appearance's own
     *  animation, every decoration of an appearance in step. */
    int32_t phase;
    int32_t pattern_x;
    /** 0..1. */
    float opacity;
} QtClientCreatureDecoration;

/** Fill up to `cap` decorations of creature `creature_id` for `layer`
 *  (QTCLIENT_CREATURE_LAYER_*) and return how many were written. Called on the GUI thread
 *  while the map frame is built, twice per drawn creature: no allocation, no locks.
 *  qtclient passes cap = 16. */
typedef size_t (*QtClientCreatureDecorationFn)(void* user, uint32_t creature_id, int layer,
                                               QtClientCreatureDecoration* out, size_t cap);

#ifdef __cplusplus
}
#endif
