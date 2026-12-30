#pragma once

#include <QImage>
#include <QQuickAsyncImageProvider>
#include <QQuickImageProvider>

#include <mutex>
#include <vector>

class QQmlEngine;

namespace tibia {
namespace imageproviders {

/// A horizontal strip of equally wide cells; image://<name>/<index> is cell <index>.
/// Cells are as wide as the image is high unless a cell width is given.
/// An index outside the strip yields a red cell.
class TImagestrip
{
public:
    /// qtclient: the strip of an image file, read on first use (cell width 0:
    /// square cells).
    explicit TImagestrip(QString file, int cellWidth = 0) : m_file(std::move(file)), m_cellWidth(cellWidth) {}
    /// CIP: a strip of square cells, as high as `image`.
    explicit TImagestrip(const QImage& image);
    /// CIP: a strip of cells `frameWidth` wide and as high as `image`.
    /// Throws std::invalid_argument when `frameWidth` is not positive.
    TImagestrip(const QImage& image, int frameWidth);

    QImage cell(const QString& id) const;
    /// CIP: the number of whole cells in the strip (0 without a cell width).
    /// qtclient: an animated image has one cell per frame.
    int cellCount() const;

private:
    void load() const;

    QString m_file;
    mutable int m_cellWidth;
    mutable int m_cellHeight = 0;
    mutable QImage m_image;
    mutable std::vector<QImage> m_animationFrames;
    mutable std::once_flag m_loaded;
};

class TImagestripImageProvider final : public QQuickImageProvider
{
public:
    explicit TImagestripImageProvider(QString file, int cellWidth = 0)
        : QQuickImageProvider(Image), m_strip(std::move(file), cellWidth) {}

    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;
    const TImagestrip& strip() const { return m_strip; }

private:
    TImagestrip m_strip;
};

/// Same strip, answered asynchronously; rich text (<img src="image://…">) needs it.
class TImagestripRichTextImageProvider final : public QQuickAsyncImageProvider
{
public:
    explicit TImagestripRichTextImageProvider(QString file) : m_strip(std::move(file)) {}

    QQuickImageResponse* requestImageResponse(const QString& id, const QSize& requestedSize) override;

private:
    TImagestrip m_strip;
};

/// Registers every CIP image provider on the engine (CIP).
void registerImageProviders(QQmlEngine* engine);

/// Number of cells in spell-icons-20x20 (CIP DAT_1077b0738).
int spellIconCount();

}
}
