#if defined(__EMSCRIPTEN__)

// Spritesheet telemetry for the portal's /play diagnostics (tibia only; the
// launcher has no sprites). Called from JS after qtclient_heap_stats_publish,
// which resets Module.qtclientHeap; a plain synchronous wasm call.

#include "sprites/spritesheetmanager.h"
#include "sprites/spritesystem.h"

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
    },
        static_cast<double>(s.compressed),
        static_cast<double>(s.decompressing),
        static_cast<double>(s.cacheSize),
        static_cast<double>(s.cacheCapacity),
        static_cast<double>(s.cacheSharedExternally),
        static_cast<double>(s.decodeFinished),
        static_cast<double>(s.cacheImageBytes),
        static_cast<double>(QThreadPool::globalInstance()->activeThreadCount()),
        static_cast<double>(QThreadPool::globalInstance()->maxThreadCount()));
}

#endif // __EMSCRIPTEN__
