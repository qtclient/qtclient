#pragma once

// qtclient: the hook for an extension's HD sprite scaler. Without one the factor is 1 and
// sprites keep CipSoft's pixel size.

#include <QImage>

class QQuickWindow;
class QSGTexture;

namespace tibia::sprites {

/// Scales an RGBA8888 sprite; returns a null image when it cannot.
using HdScaleFn = QImage (*)(const QImage& src);
/// `sprite` scaled, as a new texture of `window`'s scene graph; null when it cannot.
using HdTextureFn = QSGTexture* (*)(QQuickWindow* window, const QImage& sprite);

/// Registers the scaler; null clears it. `factor` is what both hooks scale by.
void setHdScaler(int factor, HdScaleFn fn);
/// Asked before the scaler for every sprite's texture; null clears it.
void setHdTextureHook(HdTextureFn fn);
/// The scale factor, 1 without a scaler.
int hdFactor();
/// The scaler's image; null without one or when it fails.
QImage scaleHd(const QImage& src);
/// The texture hook's texture (the caller owns it); null without one or when it fails.
QSGTexture* newHdTexture(QQuickWindow* window, const QImage& sprite);

}
