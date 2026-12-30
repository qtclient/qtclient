#include "sprites/hdscale.h"

#include <algorithm>

namespace tibia::sprites {

namespace {

int g_factor = 1;
HdScaleFn g_scale = nullptr;
HdTextureFn g_texture = nullptr;

}

void setHdScaler(const int factor, const HdScaleFn fn)
{
    // One scaler only: the first stays until it is cleared.
    if (fn && g_scale && g_scale != fn)
        return;
    g_scale = fn;
    g_factor = fn ? std::max(1, factor) : 1;
}

void setHdTextureHook(const HdTextureFn fn)
{
    g_texture = fn;
}

int hdFactor()
{
    return g_factor;
}

QImage scaleHd(const QImage& src)
{
    if (src.isNull() || g_factor <= 1)
        return {};
    return g_scale(src.convertToFormat(QImage::Format_RGBA8888));
}

QSGTexture* newHdTexture(QQuickWindow* window, const QImage& sprite)
{
    if (!g_texture || !window || sprite.isNull() || g_factor <= 1)
        return nullptr;
    return g_texture(window, sprite.convertToFormat(QImage::Format_RGBA8888));
}

}
