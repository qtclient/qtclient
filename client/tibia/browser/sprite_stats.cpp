#if defined(__EMSCRIPTEN__)

// Spritesheet telemetry for the portal's /play diagnostics (tibia only; the
// launcher has no sprites). Called from JS after qtclient_heap_stats_publish,
// which resets Module.qtclientHeap; a plain synchronous wasm call.

#include "sprites/spritesheetmanager.h"
#include "sprites/spritesystem.h"
#include "assets/assetasyncloader.h"

#include <QThreadPool>

#include <emscripten.h>

extern "C" EMSCRIPTEN_KEEPALIVE void qtclient_sprite_stats_publish()
{
    const auto manager = tibia::sprites::TSpriteSystem::instance().sharedSpritesheets();
    if (!manager)
        return;
    const tibia::sprites::TSpritesheetManager::Stats s = manager->stats();
    EM_ASM({
        var h = Module.qtclientHeap = Module.qtclientHeap || {};
        h.spriteCompressed = $0;
        h.spriteDecompressing = $1;
        h.spriteCacheSize = $2;
        h.spriteCacheCapacity = $3;
        h.spriteCacheSharedExternally = $4;
        h.spriteDecodeFinished = $5;
        h.spriteCacheImageBytes = $6;
        h.poolActive = $7;
        h.poolMax = $8;
        h.spriteRequests = $9;
        h.spriteMissing = $10;
    },
        static_cast<double>(s.compressed),
        static_cast<double>(s.decompressing),
        static_cast<double>(s.cacheSize),
        static_cast<double>(s.cacheCapacity),
        static_cast<double>(s.cacheSharedExternally),
        static_cast<double>(s.decodeFinished),
        static_cast<double>(s.cacheImageBytes),
        static_cast<double>(QThreadPool::globalInstance()->activeThreadCount()),
        static_cast<double>(QThreadPool::globalInstance()->maxThreadCount()),
        static_cast<double>(s.requests),
        static_cast<double>(s.missing));
    auto& system = tibia::sprites::TSpriteSystem::instance();
    tibia::assets::TAssetAsyncLoader* loader = system.assetLoader();
    size_t bulk = 0, prioritized = 0, results = 0;
    if (loader)
        loader->queue().sizes(bulk, prioritized, results);
    EM_ASM({
        var h = Module.qtclientHeap = Module.qtclientHeap || {};
        h.spriteMetadata = $0;
        h.loader = $1;
        h.loaderStopped = $2;
        h.loaderBulk = $3;
        h.loaderPrioritized = $4;
        h.loaderResults = $5;
        h.loaderPriorityAsks = $6;
    },
        system.metadata() ? 1 : 0,
        loader ? 1 : 0,
        loader && loader->isStopped() ? 1 : 0,
        static_cast<double>(bulk),
        static_cast<double>(prioritized),
        static_cast<double>(results),
        static_cast<double>(loader ? loader->priorityAsks() : 0));
}

#endif // __EMSCRIPTEN__
