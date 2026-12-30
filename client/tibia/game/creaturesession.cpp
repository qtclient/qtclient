#include "creaturesession.h"
#include "appearances/outfitlook.h"
#include "game/currentgamesession.h"

#include "worldmap/coordinates.h"
#include "creatures/creaturetype.h"
#include <creatures/creaturestorage.h>

namespace tibia::game {
namespace {

CreatureOutfitInfo peelOutfit(const appearances::TOutfitLook& outfit)
{
    CreatureOutfitInfo info;
    const bool isObject = outfit.typeId == 0 && outfit.objectTypeId != 0;
    const uint16_t looktype = isObject ? outfit.objectTypeId : outfit.typeId;
    if (looktype == 0)
        return info;
    info.exists = true;
    info.isObject = isObject;
    info.looktype = looktype;
    info.head = outfit.colors.head;
    info.body = outfit.colors.body;
    info.legs = outfit.colors.legs;
    info.feet = outfit.colors.feet;
    info.addons = outfit.addons;
    return info;
}

CreatureSnapshot peelCreature(const tibia::creatures::TCreature& creature)
{
    CreatureSnapshot snap;
    snap.id = creature.creatureId();
    snap.name = creature.name().toStdString();
    const worldmap::TWorldMapCoordinate& pos = creature.position();
    snap.pos = { pos.x, pos.y, pos.z };
    snap.healthPercent = creature.healthPercent();
    snap.shield = creature.shield();
    snap.vocation = creature.vocation();
    snap.creatureType = creature.creatureType();
    snap.isPlayer = creature.isPlayer();
    snap.isNpc = creature.isNpc();
    // Every stored creature is seen (the field is kept for the Mod API).
    snap.canBeSeen = true;
    snap.isDead = creature.isDead();
    snap.isLocalPlayer = creature.isLocalPlayer();
    snap.outfit = peelOutfit(creature.outfit());
    return snap;
}

worldmap::TWorldMapCoordinate toPosition(const MapPos& p)
{
    return worldmap::TWorldMapCoordinate(p.x, p.y, static_cast<uint8_t>(p.z));
}

} // namespace

std::vector<CreatureSnapshot> spectatorsNear(const MapPos center, const bool multiFloor, const int left,
                                             const int right, const int top, const int bottom)
{
    std::vector<CreatureSnapshot> out;
    tibia::creatures::TCreatureStorage* storage = currentCreatureStorage();
    if (!storage)
        return out;
    for (const auto& creature :
         storage->spectatorsNear(toPosition(center), multiFloor, left, right, top, bottom)) {
        if (creature)
            out.push_back(peelCreature(*creature));
    }
    return out;
}

CreatureSnapshot creatureAt(const uint32_t id)
{
    if (id == 0)
        return {};
    tibia::creatures::TCreatureStorage* storage = currentCreatureStorage();
    if (!storage)
        return {};
    const auto creature = storage->creatureAt(id);
    if (!creature)
        return {};
    return peelCreature(*creature);
}

bool creatureTypeIsSummon(const uint8_t creatureType)
{
    return creatureType == creatures::OwnSummon
        || creatureType == creatures::OtherSummon;
}

} // namespace tibia::game
