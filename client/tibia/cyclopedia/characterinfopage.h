#pragma once

namespace tibia::cyclopedia {

/// The pages of the character window, as the character info messages number them.
enum class ECharacterInfoPage : int {
    BaseInformation = 0,
    GeneralStats = 1,
    RecentDeaths = 3,
    RecentPvpKills = 4,
    Achievements = 5,
    ItemSummary = 6,
    OutfitsAndMounts = 7,
    StoreSummary = 8,
    Inspection = 9,
    Badges = 10,
    Titles = 11,
    SkillWheel = 12,
    OffenceStats = 13,
    DefenceStats = 14,
    MiscStats = 15,
};

}
