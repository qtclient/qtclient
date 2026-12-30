#include "sprites/qttextureatlastexturecreator.h"

#include "sprites/hdscale.h"
#include "sprites/spritesheetmanager.h"

#include <QImage>
#include <QPointer>
#include <QQuickWindow>
#include <rhi/qrhi.h>
#include <QRunnable>
#include <QSGTexture>
#include <QThread>

namespace tibia::sprites {

TQtTextureAtlasTextureCreator::TQtTextureAtlasTextureCreator(QQuickWindow* window)
    : m_window(window)
{
    registerSpritesheetMetaTypes();
}

std::shared_ptr<QSGTexture> TQtTextureAtlasTextureCreator::createTextureFromImage(const QImage& image) const
{
    if (!m_window->isSceneGraphInitialized())
        return {};
    QSGTexture* texture = m_window->createTextureFromImage(image, QQuickWindow::TextureCanUseAtlas);
    return owned(texture);
}

std::shared_ptr<QSGTexture> TQtTextureAtlasTextureCreator::createNonAtlasTextureFromImage(const QImage& image) const
{
    if (!m_window->isSceneGraphInitialized())
        return {};
    QSGTexture* texture = m_window->createTextureFromImage(image);
    return owned(texture);
}

std::shared_ptr<QSGTexture> TQtTextureAtlasTextureCreator::createHdTextureFromImage(const QImage& image) const
{
    if (!m_window->isSceneGraphInitialized())
        return {};
    return owned(newHdTexture(m_window, image));
}

std::shared_ptr<QSGTexture> TQtTextureAtlasTextureCreator::owned(QSGTexture* texture) const
{
    if (!texture)
        return {};
    return std::shared_ptr<QSGTexture>(texture, [window = QPointer<QQuickWindow>(m_window), rhi = m_window->rhi()](QSGTexture* created) {
        deleteOnRenderThread(window, rhi, created);
    });
}

void TQtTextureAtlasTextureCreator::deleteOnRenderThread(const QPointer<QQuickWindow>& window, QRhi* rhi,
                                                         QSGTexture* texture)
{
    if (!texture)
        return;
    // qtclient: a texture let go while its window is being destroyed went with the
    // window's QRhi.
    if (!window)
        return;
    QQuickWindow* target = window.data();
    // CIP Qt's scheduleRenderJob holds renderJobMutex for the whole call. NoStage
    // on an unexposed window deletes the job without run(); ReleaseRenderResources
    // then frees textures here. Nested scheduleRenderJob deadlocks on that mutex.
    // Same when NoStage runs inline on the RHI thread while the mutex is held.
    const bool onRhiThread = target->rhi() && target->rhi()->thread() == QThread::currentThread();
    if (onRhiThread || !target->isExposed() || !target->isSceneGraphInitialized()) {
        if (target->rhi() == rhi)
            delete texture;
        return;
    }
    target->scheduleRenderJob(QRunnable::create([target, rhi, texture] {
                                  if (target->rhi() == rhi && texture)
                                      delete texture;
                              }),
                              QQuickWindow::BeforeSynchronizingStage);
}

} // namespace tibia::sprites
