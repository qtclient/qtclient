#pragma once

#include "gameaction.h"

namespace tibia {
namespace input {

/// How many objects a move carries (CIP: the move's count): the split dialog's
/// amount, else the whole stack at its source; a creature moves as one.
int moveObjectCount(const TGameActionMoveObject& move);

}
}
