#pragma once


#include "appearances/appearancecategory.h"
#include <tibia/appearances/appearancetype.h>
#include "cyclopedia/staticcontentinformation.h"
#include "specialappearances.h"

#include <functional>
#include <map>
#include <set>
#include <memory>
#include <unordered_map>

namespace tibia::appearances {

class TAppearanceInstanceTracker;
class TUseableAppearances;
}
namespace tibia::sprites {
class TAppearanceTypeSpritesheetMapping;
class TSpritesheetsMetadataManager;
}
namespace tibia::appearances {

/// CIP appearances::TAppearancesManager: the appearance catalog (objects,
/// outfits, effects, missiles) and the static data shipped with it, plus the
/// spritesheets of each type.
class TAppearancesManager
{
public:
    /// The game client's manager while a client exists (setInstance), else a
    /// manager of its own (tests, tools).
    static TAppearancesManager& instance();
    /// Installs the game client's manager; null goes back to the fallback.
    static void setInstance(TAppearancesManager* manager);

    TAppearancesManager();
    ~TAppearancesManager();

    /// The spritesheets of each appearance type, filled by postprocessAppearances.
    const std::shared_ptr<sprites::TAppearanceTypeSpritesheetMapping>& spritesheetMapping() const { return m_spritesheetMapping; }
    /// CIP v9: the set of useable appearances, made empty with the manager.
    std::shared_ptr<TUseableAppearances> useableAppearances() const { return m_useableAppearances; }

    void init();
    void terminate();

    /// qtclient: the assets' identifier the login sends (assets.json.sha256 next
    /// to the assets in `directory` or at the package root).
    void readAssetIdentifier(const std::string& directory);

    /// qtclient: true when `id` (not 0) is a type of `category`.
    bool isValidDatId(uint16_t id, appearances::EAppearanceCategory category) const
    {
        return id >= 1 && findType(category, id) != nullptr;
    }

    const std::string& getAssetIdentifier() const { return m_assetIdentifier; }
    uint32_t getSupplyStashId() const { return specialMeaningAppearanceIds().supplyStash; }
    uint32_t getStandardRewardChestId() const { return specialMeaningAppearanceIds().standardRewardChest; }
    uint32_t getStampedLetterId() const { return specialMeaningAppearanceIds().stampedLetter; }

    /// The monster or boss of the race id; one with the race id 0 when the static data has none.
    const cyclopedia::TStaticRace& race(uint32_t raceId) const;
    /// The monsters, then the bosses, in static data order.
    const std::vector<cyclopedia::TStaticRace>& races() const { return m_races; }
    /// Parses the staticdata asset (throws std::invalid_argument on malformed data).
    static cyclopedia::TStaticContentInformation parseStaticInformation(const std::string& bytes);
    /// Parses the staticmapdata asset.
    static std::vector<cyclopedia::TStaticHouseMapArea> parseStaticMapData(const std::string& bytes);
    /// Hands the static data to the static content tables.
    void setStaticInformation(cyclopedia::TStaticContentInformation information);

    /// Builds every appearance type from the appearances asset (throws
    /// std::logic_error on malformed data); `metadataManager` places each
    /// sprite in its spritesheet (without one the types keep only sprite ids).
    void initialize(const std::string& bytes,
                    const std::shared_ptr<sprites::TSpritesheetsMetadataManager>& metadataManager = nullptr);
    /// Adds the creature placeholder outfit and the coin market category, and
    /// registers the sprites of every type.
    void postprocessAppearances();
    /// Adds `type` as `id` of `category` unless that id exists.
    void insertAppearanceType(EAppearanceCategory category, uint16_t id, const TAppearanceType& type);

    // Appearance type lookups. A missing category throws std::out_of_range.
    TAppearanceType* findAppearanceType(appearances::EAppearanceCategory category, uint16_t id) const;
    bool hasAppearanceType(appearances::EAppearanceCategory category, uint16_t id) const;
    /// Throws std::logic_error when the type does not exist.
    void checkAppearanceType(appearances::EAppearanceCategory category, uint16_t id) const;
    /// Calls `visit` for every type of every category until it returns false.
    void forEachAppearanceType(const std::function<bool(const TAppearanceType&)>& visit) const;
    /// The types of one category in id order.
    const std::map<uint16_t, TAppearanceType>& appearanceTypes(EAppearanceCategory category) const;

    // Object lists, in id order.
    TAppearanceTypeList getMarketObjectTypes() const { return m_marketObjectTypes; }
    TAppearanceTypeList getNpcSaleObjectTypes() const;
    TAppearanceTypeList getCyclopediaObjectTypes() const;
    TAppearanceTypeList getProficiencyObjectTypes() const;
    TAppearanceTypeList getSkillWheelGemObjectTypes() const { return m_skillWheelGemObjectTypes; }
    /// The object kinds the protocol reads extra data for; empty before the appearances load.
    const TSpecialAppearancesForProtocolParsing& specialAppearancesForProtocolParsing() const;
    /// The NPCs that buy more than nine kinds of creature products (computed once).
    std::set<QString> creatureProductBuyerNames() const;

private:
    TAppearanceType* findType(appearances::EAppearanceCategory category, uint16_t id) const;
    void collectObjectLists();
    /// Pairs each changed-to-expire object with the object it expires from.
    void linkExpireCounterparts();

    std::shared_ptr<sprites::TAppearanceTypeSpritesheetMapping> m_spritesheetMapping;
    std::shared_ptr<TUseableAppearances> m_useableAppearances;

    std::map<EAppearanceCategory, std::map<uint16_t, TAppearanceType>> m_appearanceTypes;
    std::vector<cyclopedia::TStaticRace> m_races;
    TAppearanceTypeList m_marketObjectTypes;
    TAppearanceTypeList m_skillWheelGemObjectTypes;
    std::shared_ptr<TSpecialAppearancesForProtocolParsing> m_specialAppearances;
    std::string m_assetIdentifier;
};

}
