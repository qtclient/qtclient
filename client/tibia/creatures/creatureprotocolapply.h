#pragma once

#include <cstdint>
#include <memory>

#include <QColor>
namespace tibia::appearances {
struct TOutfitLook;
}

namespace tibia::protobuf::protocol {
class CreatureData;
class Outfit;
class Outfit;
}

namespace tibia::appearances {
class TAppearanceInstanceFactory;
}

namespace tibia::creatures {

class TCreature;
class TCreatureStorage;

/// An outfit from the protocol: a creature look with colours and addons, an
/// item, or the invisible effect when both are 0; `mount` adds the mount.
appearances::TOutfitLook outfitFromProtocol(const protobuf::protocol::Outfit& outfit, const protobuf::protocol::Outfit* mount);
/// Apply a creature the server describes (new, known or turned on the map, or
/// one field of a known creature) to the creature storage and the local
/// player; returns its id, 0 when a known creature is not stored.
uint32_t applyProtocolCreature(const protobuf::protocol::CreatureData& creature);
/// Apply the fields the message carries to a stored creature (a mount is made
/// by `factory`); false when an unknown vocation or icon abandoned the rest of
/// the message (the fields before it stay applied).
bool applyProtocolCreatureFields(TCreatureStorage& storage, appearances::TAppearanceInstanceFactory& factory,
                                 const std::shared_ptr<TCreature>& creature, const protobuf::protocol::CreatureData& message);
/// qtclient: re-sync the creature's appearance on the field stack it stands on.
void syncFieldStackFor(uint32_t creatureId);

}
