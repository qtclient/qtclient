#pragma once

#include "creatures/movementdirection.h"

#include <qtclient/abi/const.h>

/// Walking directions at the Mod API: QTCLIENT_DIRECTION_* names the four look
/// directions first, the client counts clockwise.
namespace tibia::mods {

inline constexpr creatures::EMovementDirection MovementDirections[QTCLIENT_DIRECTION_INVALID] = {
    creatures::EMovementDirection::North,     creatures::EMovementDirection::East,
    creatures::EMovementDirection::South,     creatures::EMovementDirection::West,
    creatures::EMovementDirection::NorthEast, creatures::EMovementDirection::SouthEast,
    creatures::EMovementDirection::SouthWest, creatures::EMovementDirection::NorthWest,
};

constexpr creatures::EMovementDirection movementDirectionFromAbi(const int direction)
{
    return direction >= 0 && direction < QTCLIENT_DIRECTION_INVALID ? MovementDirections[direction]
                                                                   : creatures::EMovementDirection::None;
}

constexpr int abiDirection(const creatures::EMovementDirection direction)
{
    for (int i = 0; i < QTCLIENT_DIRECTION_INVALID; ++i)
        if (MovementDirections[i] == direction)
            return i;
    return QTCLIENT_DIRECTION_INVALID;
}

}
