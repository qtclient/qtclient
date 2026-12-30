#pragma once

#include <QSGNode>
#include <QSGTexture>

#include <memory>
#include <utility>
#include <vector>

namespace tibia::renderer {

/// The root of an item's sprites, keeping their textures alive as long as it shows them (CIP's
/// nodes hold a shared_ptr each). The cache the items of a window share cannot tell when the
/// last of them was painted again after it dropped its textures.
class TTextureOwnerNode final : public QSGNode
{
public:
    /// Call once the children draw with `textures` or are gone: the earlier ones are let go.
    void setTextures(std::vector<std::shared_ptr<QSGTexture>> textures) { m_textures = std::move(textures); }

private:
    std::vector<std::shared_ptr<QSGTexture>> m_textures;
};

}
