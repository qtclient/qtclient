#pragma once

#include "appearances/outfitlook.h"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace tibia::game {

/// The lines of an inspection: label and value.
using TInspectionDetails = std::vector<std::pair<std::string, std::string>>;

/// An inspected object as the dialogs show it.
struct TInspectedObject
{
    /// The inventory slot of a player's object, 0 for any other.
    int slot = 0;
    std::string name;
    uint16_t typeId = 0;
    uint16_t count = 1;
    uint8_t tier = 0;
    /// The liquid of a fluid container or a splash.
    std::optional<uint8_t> liquid;
    /// 0 none, 1 south, 2 east.
    int hookDirection = 0;
    bool hasProficiency = false;
    std::vector<uint32_t> imbuementIcons;
    TInspectionDetails details;
};

/// An inspected player: its look, its details and its equipment.
struct TInspectedPlayer
{
    uint32_t playerId = 0;
    std::string name;
    appearances::TOutfitLook outfit;
    TInspectionDetails details;
    std::vector<TInspectedObject> objects;
};

}
