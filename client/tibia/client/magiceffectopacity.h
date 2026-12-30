#pragma once

#include <cstdint>

namespace tibia {
namespace client {

/// Who caused an effect or a missile, as the server's messages number it.
/// Default is always drawn opaque; the options hold an opacity for the others.
enum class EEffectSource : uint8_t { Default = 0, Own = 1, OtherPlayer = 2, Monster = 3, Boss = 4 };

/// qtclient's own spell/missile effect opacities (CIP option map).
/// Written from TGameClient when client options load/change; read when an
/// effect arrives (TEffectInstance::setSource). Defaults to 1.0.
float magicEffectOpacity(EEffectSource source);
void setMagicEffectOpacities(float own, float otherPlayer, float monster, float boss);

} // namespace client
} // namespace tibia
