#pragma once

#include "appearances/appearancecategory.h"
#include "appearances/outfitcolorset.h"

#include <cstdint>
#include <optional>

namespace tibia::appearances {

/// How a creature, a race or a podium figure looks, in the values CipSoft's
/// set-outfit actions carry (TGameActionSetPlayerOutfit: look type, colours,
/// addons, mount, mount colours, familiar), or the object it is drawn as.
struct TOutfitLook
{
    /// Outfit: `typeId` is drawn; Object: `objectTypeId`; none until a look was received.
    std::optional<EAppearanceCategory> category;
    uint16_t typeId = 0;
    uint16_t objectTypeId = 0;
    TOutfitColorSet colors;
    /// Bit 0: first addon, bit 1: second addon.
    uint8_t addons = 0;
    uint16_t mountId = 0;
    TOutfitColorSet mountColors;
    uint16_t familiarId = 0;

    bool operator==(const TOutfitLook& other) const = default;
};

}
