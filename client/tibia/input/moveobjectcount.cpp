#include "moveobjectcount.h"

#include "worldmap/coordinates.h"
#include "appearances/appearanceinstance.h"
#include "container/containerciptypes.h"
#include "game/currentgamesession.h"
#include "game/gamesessionbase.h"
#include "worldmap/worldmapfield.h"
#include "worldmap/worldmapstorage.h"

#include <tibia/appearances/appearancetype.h>

#include <algorithm>

namespace tibia::input {

namespace {

/// CIP stack count for moves: map field appearance count, else inventory/container slot.
int storageSlotCount(const worldmap::TWorldMapCoordinate& position, const int stackPosition)
{
    if (position.x != UINT16_MAX) {
        if (worldmap::TWorldMapStorage* storage = game::currentWorldMapStorage()) {
            if (worldmap::TWorldMapField* field = storage->fieldAt(position)) {
                if (const appearances::TAppearanceInstancePtr appearance = field->appearanceAt(stackPosition)) {
                    if (const auto* object =
                            dynamic_cast<const appearances::TObjectAppearanceInstance*>(appearance.get())) {
                        if (TAppearanceType* type = object->thingType(); type && type->isStackable())
                            return std::max<int>(1, object->count());
                    }
                }
            }
        }
        return 1;
    }
    if (position.y & 0x40) {
        container::TContainerStorage* storage = game::currentContainerStorage();
        if (!storage)
            return 1;
        const container::TStoredContainer* row = storage->containerAt(position.y & 0x3F);
        if (!row)
            return 1;
        const container::TInventorySlot slot =
            storage->slotAt(row->id(), static_cast<int>(row->firstIndex()) + std::max(0, stackPosition));
        return slot.stackable ? std::max<int>(1, slot.count) : 1;
    }
    container::TInventoryContainer* inventory = game::currentInventoryContainer();
    if (!inventory)
        return 1;
    const container::TInventorySlot& slot = inventory->slotAt(position.y);
    return slot.stackable ? std::max<int>(1, slot.count) : 1;
}

}

int moveObjectCount(const TGameActionMoveObject& move)
{
    const TObjectGameActionContext& action = move.context();
    if (creatureOfObject(action))
        return 1;
    if (move.amount() > 0)
        return move.amount();
    if (action.objectClientId() && action.position() != worldmap::NoCoordinate)
        return storageSlotCount(action.position(), action.stackPosition());
    return 1;
}

}
