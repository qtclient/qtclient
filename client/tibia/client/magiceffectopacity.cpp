#include "client/magiceffectopacity.h"

#include <algorithm>
#include <array>

namespace tibia {
namespace client {

namespace {

/// One opacity per EEffectSource.
std::array<float, 5>& opacities()
{
    static std::array<float, 5> table{ 1.f, 1.f, 1.f, 1.f, 1.f };
    return table;
}

} // namespace

float magicEffectOpacity(const EEffectSource source)
{
    const auto index = static_cast<std::size_t>(source);
    return index < opacities().size() ? opacities()[index] : 1.f;
}

void setMagicEffectOpacities(const float own, const float otherPlayer, const float monster, const float boss)
{
    const auto valid = [](const float opacity) { return std::clamp(opacity, 0.f, 1.f); };
    opacities() = { 1.f, valid(own), valid(otherPlayer), valid(monster), valid(boss) };
}

} // namespace client
} // namespace tibia
