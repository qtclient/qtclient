#pragma once

// The inspected objects of InspectionList and of the character info's inspection page.

#include "appearances/appearancecategory.h"
#include "container/containerciptypes.h"
#include "creatures/creaturestorage.h"
#include "game/currentgamesession.h"
#include "game/inspectedobjectdata.h"
#include "gamewindow/inspectobjectdata.h"

#include <tibia/appearances/appearanceinstance.h>
#include <tibia/appearances/appearancetype.h>
#include <tibia/assets/things.h>

#include <protocol.pb.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace tibia::game {

inline TInspectionDetails inspectionDetails(
    const google::protobuf::RepeatedPtrField<::tibia::protobuf::protocol::KeyValuePair>& list)
{
    TInspectionDetails out;
    for (const auto& d : list)
        out.emplace_back(d.key(), d.value());
    return out;
}

inline void setInspectedType(TInspectedObject& object, const uint16_t typeId)
{
    object.typeId = typeId;
    const TAppearanceType* type =
        appearances::TAppearancesManager::instance().findAppearanceType(appearances::EAppearanceCategory::Object, typeId);
    if (!type)
        return;
    object.hookDirection = type->isHookSouth() ? 1 : type->isHookEast() ? 2 : 0;
    object.hasProficiency = type->getProficiencyId() != 0;
}

/// The object of a character info's inspection page (without its name and details).
inline TInspectedObject inspectedObject(const ::tibia::protobuf::protocol::AppearanceInstance& item)
{
    const auto slot = container::TInventorySlot::fromProtocolInventoryItem(item);
    TInspectedObject object;
    setInspectedType(object, slot.typeId);
    if (slot.stackable)
        object.count = std::max<uint16_t>(1, slot.count);
    object.tier = slot.tier;
    if (slot.fluidOrSplash)
        object.liquid = slot.fluid;
    return object;
}

inline TInspectionDetails inspectionDetails(const std::vector<std::pair<QString, QString>>& list)
{
    TInspectionDetails out;
    for (const auto& [label, value] : list)
        out.emplace_back(label.toStdString(), value.toStdString());
    return out;
}

/// The object of an inspection list's entry, read from its appearance instance.
inline TInspectedObject inspectedObject(const gamewindow::TInspectObjectData& entry)
{
    using namespace appearances;
    TInspectedObject object;
    object.name = entry.name.toStdString();
    object.details = inspectionDetails(entry.details);
    object.imbuementIcons.assign(entry.imbuementSlots.begin(), entry.imbuementSlots.end());
    const auto* instance = dynamic_cast<const TObjectAppearanceInstance*>(entry.appearance.get());
    if (!instance)
        return object;
    setInspectedType(object, instance->id());
    object.tier = instance->tier();
    if (dynamic_cast<const TCumulativeObjectAppearanceInstance*>(instance))
        object.count = std::max<uint16_t>(1, instance->count());
    if (const auto* liquid = dynamic_cast<const TLiquidObjectAppearanceInstance*>(instance))
        object.liquid = static_cast<uint8_t>(liquid->fluid());
    return object;
}

/// The player of an inspection list: the entries with an inventory slot are the
/// equipment, the last entry is the player. Without an outfit in the list, the
/// player's creature shows its current one.
inline TInspectedPlayer inspectedPlayer(const std::vector<gamewindow::TInspectObjectData>& list, const uint32_t playerId)
{
    TInspectedPlayer player;
    player.playerId = playerId;
    for (const auto& entry : list) {
        if (entry.inventorySlot != gamewindow::TInspectObjectData::NoInventorySlot) {
            player.objects.push_back(inspectedObject(entry));
            player.objects.back().slot = entry.inventorySlot;
            continue;
        }
        player.name = entry.name.toStdString();
        player.details = inspectionDetails(entry.details);
        if (const auto* outfit = dynamic_cast<const appearances::TOutfitAppearanceInstance*>(entry.appearance.get()))
            player.outfit = outfit->outfit();
    }
    if (player.outfit.typeId == 0) {
        if (auto* storage = currentCreatureStorage()) {
            if (const auto creature = storage->creatureAt(playerId))
                player.outfit = creature->outfit();
        }
    }
    return player;
}

}
