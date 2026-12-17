#include "sprites/spritesheetmanager.h"

#include "sprites/spritesheetdecompressor.h"
#include "sprites/spritesheetdecompressorsynchronous.h"
#include "readonlymemoryblob.h"

#include <QMutexLocker>

namespace tibia::sprites {

void registerSpritesheetMetaTypes()
{
    qRegisterMetaType<TSpritesheetID>("TSpritesheetID");
    qRegisterMetaType<TSpritesheetPointer>("TSpritesheetPointer");
    qRegisterMetaType<TCompressedSpritesheetPointer>("TCompressedSpritesheetPointer");
}

TSpritesheetManager::TSpritesheetManager(std::shared_ptr<TSpritesheetDecompressor> decompressor,
                                         std::shared_ptr<TSpritesheetCache> cache)
    : m_decompressor(std::move(decompressor))
    , m_cache(std::move(cache))
{
    registerSpritesheetMetaTypes();
    connect(m_decompressor.get(), &TSpritesheetDecompressor::decompressingSpritesheetFinished, this,
            &TSpritesheetManager::onDecompressingSpritesheetFinished);
}

TSpritesheetManager::~TSpritesheetManager() = default;

void TSpritesheetManager::addCompressedSpritesheet(const TSpritesheetID& spritesheetId,
                                                   const std::shared_ptr<tibia::shared::TReadOnlyMemoryBlob>& data)
{
    const QMutexLocker lock(&m_mutex);
    m_compressedSpritesheets.insert(spritesheetId, data);
}

void TSpritesheetManager::addDecompressedSpritesheet(const TSpritesheetID& spritesheetId,
                                                     const TSpritesheetPointer& spritesheet)
{
    const QMutexLocker lock(&m_mutex);
    m_cache->insert(spritesheetId, spritesheet);
    m_compressedSpritesheets.insert(spritesheetId, m_spritesheetsBeingDecompressed.take(spritesheetId));
    ++m_decodeFinished;
}

TSpritesheetPointer TSpritesheetManager::getSpritesheet(const TSpritesheetID& spritesheetId)
{
    TSpritesheetPointer spritesheet;
    std::shared_ptr<tibia::shared::TReadOnlyMemoryBlob> data;
    {
        const QMutexLocker lock(&m_mutex);
        spritesheet = m_cache->get(spritesheetId);
        if (!spritesheet) {
            // Already decoding: do not re-emit spritesheetMissing. Container slots
            // keep calling update() while the texture is null; each miss used to
            // priority-queue another open of the same file.
            if (m_spritesheetsBeingDecompressed.contains(spritesheetId))
                return nullptr;
            ++m_requests;
            data = m_compressedSpritesheets.take(spritesheetId);
            if (!data) {
                ++m_missing;
                Q_EMIT spritesheetMissing(spritesheetId);
            }
            else
                m_spritesheetsBeingDecompressed.insert(spritesheetId, data);
        }
    }
    if (!data)
        return spritesheet;
    m_decompressor->decompress(spritesheetId, data);
    if (dynamic_cast<TSpritesheetDecompressorSynchronous*>(m_decompressor.get())) {
        const QMutexLocker lock(&m_mutex);
        spritesheet = m_cache->get(spritesheetId);
    }
    return spritesheet;
}

void TSpritesheetManager::onDecompressingSpritesheetFinished(const TSpritesheetID& spritesheetId,
                                                             const TSpritesheetPointer& spritesheet)
{
    if (spritesheet && !spritesheet->isNull()) {
        addDecompressedSpritesheet(spritesheetId, spritesheet);
        return;
    }
    auto replacement = std::make_shared<QImage>(384, 384, QImage::Format_ARGB32_Premultiplied);
    replacement->fill(Qt::magenta);
    addDecompressedSpritesheet(spritesheetId, replacement);
    Q_EMIT spritesheetUncompressFailed(spritesheetId);
}

TSpritesheetPointer TSpritesheetManager::decodeNow(const TSpritesheetID& spritesheetId)
{
    std::shared_ptr<tibia::shared::TReadOnlyMemoryBlob> data;
    {
        const QMutexLocker lock(&m_mutex);
        if (TSpritesheetPointer cached = m_cache->get(spritesheetId))
            return cached;
        // Read the bytes without taking them: the async path keeps its own bookkeeping.
        data = m_compressedSpritesheets.value(spritesheetId);
        if (!data)
            data = m_spritesheetsBeingDecompressed.value(spritesheetId);
        if (!data) {
            Q_EMIT spritesheetMissing(spritesheetId);
            return nullptr;
        }
    }
    TSpritesheetPointer spritesheet = TSpritesheetDecompressor::decode(data);
    if (!spritesheet || spritesheet->isNull())
        return nullptr;
    const QMutexLocker lock(&m_mutex);
    if (TSpritesheetPointer cached = m_cache->get(spritesheetId))
        return cached;
    m_cache->insert(spritesheetId, spritesheet);
    return spritesheet;
}

bool TSpritesheetManager::isSpritesheetCached(const TSpritesheetID& spritesheetId) const
{
    const QMutexLocker lock(&m_mutex);
    return m_cache->contains(spritesheetId);
}

TSpritesheetManager::Stats TSpritesheetManager::stats() const
{
    const QMutexLocker lock(&m_mutex);
    Stats out;
    out.compressed = static_cast<uint32_t>(m_compressedSpritesheets.size());
    out.decompressing = static_cast<uint32_t>(m_spritesheetsBeingDecompressed.size());
    out.cacheSize = static_cast<uint32_t>(m_cache->size());
    out.cacheCapacity = m_cache->capacity();
    out.decodeFinished = m_decodeFinished;
    out.requests = m_requests;
    out.missing = m_missing;
    m_cache->accumulateStats(out.cacheImageBytes, out.cacheSharedExternally);
    return out;
}

void TSpritesheetManager::clear()
{
    const QMutexLocker lock(&m_mutex);
    m_compressedSpritesheets.clear();
    m_spritesheetsBeingDecompressed.clear();
    *m_cache = TSpritesheetCache(m_cache->capacity());
    m_decodeFinished = 0;
}

}
