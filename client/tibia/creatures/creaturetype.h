#pragma once

#include <cstdint>

namespace tibia::creatures {

/// The kinds of creatures as the server's messages number them.
enum ECreatureType : uint8_t {
    PlayerCreature = 0,
    MonsterCreature = 1,
    NpcCreature = 2,
    OwnSummon = 3,
    OtherSummon = 4,
    /// A creature the server hides the kind of.
    HiddenCreature = 5,
};

}
