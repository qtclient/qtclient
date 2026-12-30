#include "assets/assetasyncloader.h"

#include "assets/assetasyncloaderworker.h"
#include "assets/assetfilesystemhelper.h"

#include <QDebug>
#include <QMutexLocker>
#include <QThread>

#include <algorithm>

namespace tibia::assets {

bool TAssetAsyncLoaderWorkQueue::add(const TAsset& asset, const bool prioritized)
{
    const QMutexLocker lock(&m_assetsMutex);
    bool added = true;
    if (!prioritized) {
        if (m_assets.contains(asset.file())) {
            qDebug() << "Duplicate Asset File detected: " << asset.file();
            added = false;
        } else {
            m_assets[asset.file()] = asset;
        }
    } else {
        // Priority path used to allow duplicates: spritesheetMissing could fire
        // every paint while a sheet was still decompressing, and each miss
        // enqueued another OPFS open of the same file.
        const auto sameFile = [&asset](const TAsset& queued) { return queued.file() == asset.file(); };
        if (std::any_of(m_prioritizedAssets.begin(), m_prioritizedAssets.end(), sameFile)) {
            added = false;
        } else if (m_assets.contains(asset.file())) {
            // Already bulk-queued: promote instead of dropping the priority ask.
            m_prioritizedAssets.push_back(m_assets[asset.file()]);
            m_assets.erase(asset.file());
        } else {
            m_prioritizedAssets.push_back(asset);
        }
    }
    if (added)
        m_assetsAvailable.wakeAll();
    return added;
}

bool TAssetAsyncLoaderWorkQueue::takeNext(TAsset& asset, bool& prioritized, const bool wait)
{
    QMutexLocker lock(&m_assetsMutex);
    // qtclient: sleep only when neither queue holds work. CIP waits on the bulk
    // queue alone, which on the desktop is never empty while sheets are
    // requested (every sheet is preloaded); a priority request that arrives
    // while the workers are busy would otherwise wait for an unrelated add.
    if (m_assets.empty() && m_prioritizedAssets.empty() && wait && !m_cleared)
        m_assetsAvailable.wait(&m_assetsMutex);
    if (m_prioritizedAssets.empty()) {
        if (m_assets.empty())
            return false;
        const auto first = m_assets.begin();
        asset = first->second;
        m_assets.erase(first);
        prioritized = false;
        return true;
    }
    asset = m_prioritizedAssets.front();
    m_prioritizedAssets.pop_front();
    prioritized = true;
    return true;
}

bool TAssetAsyncLoaderWorkQueue::prioritize(const sprites::TSpritesheetID& spritesheetId)
{
    const QMutexLocker lock(&m_assetsMutex);
    const auto it = m_assets.find(spritesheetId);
    if (it == m_assets.end())
        return false;
    m_prioritizedAssets.push_back(it->second);
    m_assets.erase(it);
    return true;
}

void TAssetAsyncLoaderWorkQueue::clear()
{
    const QMutexLocker lock(&m_assetsMutex);
    m_assets.clear();
    m_cleared = true;
    m_assetsAvailable.wakeAll();
}

void TAssetAsyncLoaderWorkQueue::addResult(TAssetLoadResult result)
{
    const QMutexLocker lock(&m_resultsMutex);
    m_results.push_back(std::move(result));
}

bool TAssetAsyncLoaderWorkQueue::takeResult(TAssetLoadResult& result)
{
    const QMutexLocker lock(&m_resultsMutex);
    if (m_results.empty())
        return false;
    result = std::move(m_results.front());
    m_results.pop_front();
    return true;
}

void TAssetAsyncLoaderWorkQueue::sizes(size_t& bulk, size_t& prioritized, size_t& results)
{
    {
        const QMutexLocker lock(&m_assetsMutex);
        bulk = m_assets.size();
        prioritized = m_prioritizedAssets.size();
    }
    const QMutexLocker lock(&m_resultsMutex);
    results = m_results.size();
}

namespace {

size_t workerThreadCount()
{
    static const size_t idealThreadCount = static_cast<size_t>(std::max(0, QThread::idealThreadCount()));
    static const size_t count = idealThreadCount == 0 ? 1 : std::min<size_t>(4, idealThreadCount);
    return count;
}

}

TAssetAsyncLoader::TAssetAsyncLoader(std::shared_ptr<TAssetFileSystemHelper> fileSystemHelper)
    : m_fileSystemHelper(std::move(fileSystemHelper))
    , m_queue(std::make_shared<TAssetAsyncLoaderWorkQueue>())
    , m_stopped(std::make_shared<std::atomic<bool>>(false))
{
    for (size_t i = 0; i < workerThreadCount(); ++i)
        startWorkerThread();
}

TAssetAsyncLoader::~TAssetAsyncLoader()
{
    stop();
    for (QThread* thread : m_threads) {
        thread->quit();
        thread->wait();
        thread->deleteLater();
    }
}

void TAssetAsyncLoader::startWorkerThread()
{
    auto* thread = new QThread;
    auto* worker = new TAssetAsyncLoaderWorker(m_queue, m_fileSystemHelper, m_stopped);
    worker->moveToThread(thread);
    connect(thread, &QThread::finished, worker, &QObject::deleteLater);
    connect(thread, &QThread::started, worker, &TAssetAsyncLoaderWorker::startLoading);
    connect(worker, &TAssetAsyncLoaderWorker::assetLoaded, this, &TAssetAsyncLoader::onWorkerThreadAssetLoaded);
    m_threads.push_back(thread);
    thread->start(QThread::NormalPriority);
}

bool TAssetAsyncLoader::load(const TAsset& asset, const bool prioritized)
{
    return m_queue->add(asset, prioritized);
}

void TAssetAsyncLoader::stop()
{
    *m_stopped = true;
    m_queue->clear();
}

void TAssetAsyncLoader::onWorkerThreadAssetLoaded()
{
    TAssetLoadResult result;
    while (m_queue->takeResult(result)) {
        if (result.error.empty())
            Q_EMIT assetLoaded(result.asset, result.data);
        else if (result.asset.isLoadErrorReported())
            Q_EMIT assetLoadError(result.asset, result.error);
    }
}

void TAssetAsyncLoader::priorityLoadOfSpritesheet(const sprites::TSpritesheetID& spritesheetId)
{
    // Promote a waiting bulk-queued sheet, or enqueue it when the browser
    // skipped catalog preload (kPreloadAllCatalogSprites).
    ++m_priorityAsks;
    if (!m_queue->prioritize(spritesheetId))
        m_queue->add(TAsset(TAsset::Sprite, spritesheetId), true);
}

}
