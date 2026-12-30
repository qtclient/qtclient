#pragma once

#include "worldmap/coordinates.h"

#include "appearances/outfitlook.h"

#include <QByteArray>
#include <QString>

#include <optional>
#include <string>
#include <vector>

namespace tibia {
namespace cyclopedia {

/// A monster or a boss of the static data.
struct TStaticRace
{
    quint32 raceId = 0;
    std::string name;
    appearances::TOutfitLook outfit;
    bool boss = false;
    /// Bestiary difficulty 0..5 (bosses: 6) and occurrence 0..3.
    quint8 difficulty = 0;
    quint8 occurrence = 0;
    /// Monster fields 6 and 7: the pickers offer only monsters that have them.
    bool flag6 = false;
    bool flag7 = false;
    /// Boss field 4: the team finder leaves these bosses out.
    bool notInTeamFinder = false;
};

/// A monster classification of the static data ("Amphibic", "Undead", …).
struct TStaticMonsterClassification
{
    quint8 id = 0;
    QString name;
};

/// An achievement of the static data.
struct TStaticAchievement
{
    quint16 id = 0;
    quint8 grade = 0;
    QString name;
    QString description;
};

/// A house of the static data.
struct TStaticHouse
{
    quint32 id = 0;
    QString name;
    QString description;
    quint16 size = 0;
    quint8 beds = 0;
    quint32 rent = 0;
    QString town;
    bool isGuildHall = false;
    bool isShop = false;
    worldmap::TWorldMapCoordinate position = worldmap::NoCoordinate;

    /// The stand-in for a house the static data does not name: every text is
    /// "dummy_unknown", every number zero.
    static TStaticHouse unknown(quint32 id);
};

/// A quest of the static data.
struct TStaticQuest
{
    int id = 0;
    QString name;
};

/// The static data file, as the asset handler hands it over once it is
/// loaded (CIP: cyclopedia::TStaticContentInformation).
struct TStaticContentInformation
{
    std::vector<TStaticRace> monsters;
    std::vector<TStaticMonsterClassification> monsterClassifications;
    std::vector<TStaticRace> bosses;
    std::vector<TStaticAchievement> achievements;
    std::vector<TStaticHouse> houses;
    std::vector<TStaticQuest> quests;
};

/// Replaces the static content: the tables below (sorted by id, plus the
/// classification and quest look-ups).
void setStaticContentInformation(TStaticContentInformation information);

/// The monster or boss of the race id, null when the static data has none.
const TStaticRace* staticMonster(quint16 raceId);
const TStaticRace* staticBoss(quint16 raceId);

/// Sorted by id.
const std::vector<TStaticMonsterClassification>& monsterClassifications();
std::optional<TStaticMonsterClassification> monsterClassification(quint8 id);
std::optional<QString> monsterClassificationName(quint8 id);
std::optional<TStaticMonsterClassification> monsterClassificationByName(const QString& name);
std::optional<quint8> monsterClassificationId(const QString& name);

/// Sorted by id.
const std::vector<TStaticAchievement>& staticAchievements();
/// An achievement the static data does not know is "dummy_unknown" of grade 1.
TStaticAchievement staticAchievement(quint16 id);

/// Sorted by id.
const std::vector<TStaticHouse>& staticHouses();
/// TStaticHouse::unknown(id) when the static data does not name the house.
TStaticHouse staticHouse(quint32 id);

/// A house's area of the static map data: its box and the fields of the box
/// that belong to it.
struct TStaticHouseMapArea
{
    quint32 houseId = 0;
    worldmap::TWorldMapCuboid area;
    QByteArray fields;
};

/// Replaces the house areas of the static map data (sorted by house id).
void setHouseMapAreas(std::vector<TStaticHouseMapArea> areas);
/// The house's area; an empty box without fields when the static map data has
/// none.
TStaticHouseMapArea houseMapArea(quint32 houseId);

/// The quest's name; throws std::out_of_range for a quest the static data
/// does not know.
QString questName(int id);
bool hasQuest(int id);
/// Every quest, sorted by id (the Mod API lists them).
std::vector<TStaticQuest> staticQuests();

}
}
