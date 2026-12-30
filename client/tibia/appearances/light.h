#pragma once

#include <cstdint>

namespace tibia::appearances {

/// The light an object, a creature or the world gives: its brightness and its
/// colour in the 216 colour palette (white unless set).
struct TLight
{
    uint8_t intensity = 0;
    uint8_t color = 215;
};

}
