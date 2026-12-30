#pragma once

#include <cstdint>

namespace tibia::game {

/// The balances the server reports in its resource balance message.
enum EResourceType : uint8_t {
    BankGold = 0,
    InventoryGold = 1,
    GuildBankGold = 2,
    PreyWildcards = 10,
    DailyRewardStreak = 20,
    DailyRewardJokers = 21,
    CharmPoints = 30,
    MinorCharmEchoes = 31,
    UnlockedCharmPoints = 32,
    UnlockedMinorCharmEchoes = 33,
    HuntingTaskPoints = 50,
    Dust = 70,
    Slivers = 71,
    ExaltedCores = 72,
    UnspentSkillWheelPoints = 80,
    LesserGems = 81,
    RegularGems = 82,
    GreaterGems = 83,
    LesserFragments = 84,
    GreaterFragments = 85,
    BountyPoints = 86,
    SoulSeals = 87,
    CosmeticTokens = 89,
    EliteBountyPoints = 90,
};

}
