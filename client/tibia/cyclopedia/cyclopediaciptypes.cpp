#include "cyclopedia/cyclopediaciptypes.h"
#include "cyclopedia/characterinfopage.h"
#include "game/resourcetype.h"
#include "protocol/clientmessages.h"
#include "appearances/outfitlook.h"
#include "cyclopedia/staticcontentinformation.h"
#include <cmath>
#include "protocol/protocolciptypes.h"
#include "analysers/analyserstorages.h"
#include "appearances/appearanceinstance.h"
#include "protocol/objectdata.h"
#include "cyclopedia/bestiarystorage.h"
#include "cyclopedia/creaturetrackerstorage.h"
#include "cyclopedia/cyclopediamapdata.h"
#include "cyclopedia/housesstorage.h"
#include "worldmap/coordinates.h"
#include "analysers/itempricestorage.h"
#include "cyclopedia/characterinfostorage.h"
#include "cyclopedia/itemtrackingstorage.h"
#include "game/inspectedobject.h"
#include "container/containerciptypes.h"
#include "creatures/creatureprotocolapply.h"
#include <tibia/appearances/appearancetype.h>
#include <tibia/assets/things.h>

#include <QCoreApplication>
#include <QDateTime>
#include <QUuid>

#include <algorithm>
#include <unordered_map>
#include <stdexcept>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <protocol.pb.h>
#include "game/currentgamesession.h"
#include "game/playerdata.h"

#include <any>
#include <optional>
#include <vector>
#include <tibia/game/gamenotify.h>

namespace tibia::cyclopedia {

namespace {

using Args = std::vector<std::any>;

/// The message's attack mode (0 melee, 1 ranged, 2 none) as the race's
/// (0 none, 1 melee, 2 ranged); anything else throws.
int attackModeFromProtocol(const uint32_t mode)
{
    switch (mode) {
        case 0: return 1;
        case 1: return 2;
        case 2: return 0;
        default: throw std::runtime_error("unhandled enum value");
    }
}

}

QString capitalizeWords(const QString& name)
{
    if (name.isEmpty())
        return name;
    QStringList words = name.split(QStringLiteral(" "), Qt::SkipEmptyParts);
    for (QString& word : words) {
        if (!word.isEmpty())
            word = QString(word.at(0).toUpper()) + word.mid(1);
    }
    return words.join(QStringLiteral(" "));
}

QString bossName(const int raceId)
{
    return capitalizeWords(QString::fromStdString(tibia::appearances::TAppearancesManager::instance().race(static_cast<uint32_t>(raceId)).name));
}

QString monsterRaceName(const uint16_t raceId)
{
    // The static monster races, then the bosses; unknown races get a placeholder.
    const auto& race = tibia::appearances::TAppearancesManager::instance().race(raceId);
    if (raceId == 0 || race.raceId != raceId)
        return qtTrId("monsters_unknown_name");
    return capitalizeWords(QString::fromStdString(race.name));
}

appearances::TOutfitLook monsterRaceAppearance(const uint16_t raceId)
{
    return tibia::appearances::TAppearancesManager::instance().race(raceId).outfit;
}

TMonsterRaceStorage::TMonsterRaceStorage(QObject* parent)
    : cip::tibia::cyclopedia::TMonsterRaceStorage(parent)
{
}

TMonsterRaceStorage::~TMonsterRaceStorage() = default;

const TMonsterRace* TMonsterRaceStorage::race(const uint16_t raceId) const
{
    const auto it = std::ranges::find(m_classificationRaces, raceId, &TMonsterRace::raceId);
    return it != m_classificationRaces.end() ? &*it : nullptr;
}

void TMonsterRaceStorage::setRaceDetails(TMonsterRace race)
{
    auto it = std::ranges::find(m_classificationRaces, race.raceId, &TMonsterRace::raceId);
    if (it != m_classificationRaces.end()) {
        *it = std::move(race);
    } else {
        m_classificationRaces.push_back(std::move(race));
        it = std::prev(m_classificationRaces.end());
    }
    const TMonsterRace& r = *it;
    Q_EMIT monsterRaceDetailsChanged(r.raceId);
    tibia::game::notify("onUpdateBestiaryMonsterData", r);
}

void TMonsterRaceStorage::setRacesUnlockedForCharms(std::vector<TMonsterRace> races, std::vector<TMonsterRace> minorRaces)
{
    m_racesUnlockedForCharms = std::move(races);
    m_racesUnlockedForMinorCharms = std::move(minorRaces);
    Q_EMIT monsterRacesUnlockedForCharmsChanged();
}

TMonsterBonusEffectStorage::TMonsterBonusEffectStorage(QObject* parent)
    : cip::tibia::cyclopedia::TMonsterBonusEffectStorage(parent)
{
}

TMonsterBonusEffectStorage::~TMonsterBonusEffectStorage() = default;

int TMonsterBonusEffectStorage::finishedRaceState(const uint16_t raceId) const
{
    const auto it = m_finishedRaceStates.find(raceId);
    return it != m_finishedRaceStates.end() ? it->second : -1;
}

void TMonsterBonusEffectStorage::setBonusEffects(const std::vector<TMonsterBonusEffect>& bonusEffects)
{
    for (const TMonsterBonusEffect& effect : bonusEffects)
        m_bonusEffects[effect.id] = effect;
    Q_EMIT bonusEffectsChanged();
}

void TMonsterBonusEffectStorage::clearFinishedRaceStates() { m_finishedRaceStates.clear(); }

void TMonsterBonusEffectStorage::setFinishedRaceState(const uint16_t raceId, const int state) { m_finishedRaceStates[raceId] = state; }

void TMonsterBonusEffectStorage::setRemainingNumberOfAssignableBonusEffects(const uint8_t remaining)
{
    if (m_remainingNumberOfAssignableBonusEffects == remaining)
        return;
    m_remainingNumberOfAssignableBonusEffects = remaining;
    Q_EMIT remainingNumberOfAssignableBonusEffectsChanged();
}

void TMonsterBonusEffectStorage::setResetAllCharmCost(const uint64_t cost)
{
    m_resetAllCharmCost = cost;
    Q_EMIT resetAllCharmCostChanged();
}

void TMonsterRaceStorage::setMonsterClassificationSummary(std::vector<TMonsterClassificationSummary> summary)
{
    if (summary == m_monsterClassificationSummary)
        return;
    m_monsterClassificationSummary = std::move(summary);
    Q_EMIT monsterClassificationSummaryChanged();
}

void TMonsterRaceStorage::setClassificationRaces(const QString& classificationName, std::vector<TMonsterRace> races)
{
    m_classificationName = classificationName;
    m_classificationRaces = std::move(races);
    Q_EMIT monsterClassificationMonstersChanged(m_classificationName);
}

void TMonsterRaceStorage::clearMonsterRaces()
{
    m_classificationRaces.clear();
    m_racesUnlockedForCharms.clear();
    m_racesUnlockedForMinorCharms.clear();
}

} // namespace tibia::cyclopedia

namespace tibia::cyclopedia {

void TCyclopediaProtocolMessageHandler::handleMarketStatisticsMessage(
    const ::tibia::protobuf::protocol::GameserverMessageMarketStatistics& message)
{
    // The average prices of untiered objects; a repeated object keeps its last price.
    std::map<uint16_t, uint64_t> prices;
    for (const auto& entry : message.entries()) {
        if (entry.has_tier() && entry.tier() != 0)
            continue;
        prices[static_cast<uint16_t>(entry.object_id())] = entry.price();
    }
    std::unordered_map<uint16_t, quint64> market;
    market.reserve(prices.size());
    for (const auto& [typeId, price] : prices)
        market.emplace(typeId, price);
    if (m_storages.itemPrices)
        m_storages.itemPrices->setMarketPrices(std::move(market));
}

void TCyclopediaProtocolMessageHandler::handleMonsterCyclopediaMessage(
    const ::tibia::protobuf::protocol::GameserverMessageMonsterCyclopedia& message)
{
    // The classifications in order: name, number of races, known races.
    std::vector<TMonsterRaceStorage::TMonsterClassificationSummary> summary;
    summary.reserve(static_cast<size_t>(message.classes_size()));
    for (const auto& c : message.classes())
        summary.push_back({ QString::fromStdString(c.name()), static_cast<int>(c.total()), static_cast<int>(c.known()) });
    m_storages.monsterRace->setMonsterClassificationSummary(std::move(summary));
}

void TCyclopediaProtocolMessageHandler::handleMonsterCyclopediaNewDetailsMessage(
    const ::tibia::protobuf::protocol::GameserverMessageMonsterCyclopediaNewDetails& message)
{
    Q_EMIT monsterCyclopediaNewDetailsForMonster(static_cast<quint16>(message.race_id()));
}

void TCyclopediaProtocolMessageHandler::handleCyclopediaHouseActionResultMessage(
    const ::tibia::protobuf::protocol::GameserverMessageCyclopediaHouseActionResult& message)
{
    Q_EMIT requestHouseActionResultDialog(message.house_id(), static_cast<quint8>(message.action_type()),
                                          static_cast<quint8>(message.error_code()), message.outbidden());
}

void TCyclopediaProtocolMessageHandler::handleXpChangedMessage(const ::tibia::protobuf::protocol::GameserverMessageXpChanged& message)
{
    m_storages.progress->onExperienceGained(message.raw_experience(), message.final_experience(), analysers::TAnalyserStorages::nowMs());
}

namespace {

std::vector<TObjectCount> itemCounts(
    const google::protobuf::RepeatedPtrField<::tibia::protobuf::protocol::CharacterInfoItemDetail>& list)
{
    std::vector<TObjectCount> out;
    for (const auto& e : list)
        out.push_back({ static_cast<uint16_t>(e.object_id()), static_cast<uint8_t>(e.tier()), e.amount() });
    return out;
}

/// The character info page a wire info type answers.
int characterInfoDataType(const ECharacterInfoPage page)
{
    switch (page) {
        case ECharacterInfoPage::GeneralStats: return TCharacterInfoStorage::GeneralStats;
        case ECharacterInfoPage::RecentDeaths: return TCharacterInfoStorage::RecentDeaths;
        case ECharacterInfoPage::RecentPvpKills: return TCharacterInfoStorage::RecentPvpKills;
        case ECharacterInfoPage::Achievements: return TCharacterInfoStorage::Achievements;
        case ECharacterInfoPage::ItemSummary: return TCharacterInfoStorage::ItemSummary;
        case ECharacterInfoPage::OutfitsAndMounts: return TCharacterInfoStorage::OutfitsMountsSummonSkins;
        case ECharacterInfoPage::StoreSummary: return TCharacterInfoStorage::StoreSummary;
        case ECharacterInfoPage::Inspection: return TCharacterInfoStorage::Inspection;
        case ECharacterInfoPage::Badges: return TCharacterInfoStorage::Badges;
        case ECharacterInfoPage::Titles: return TCharacterInfoStorage::Titles;
        case ECharacterInfoPage::OffenceStats: return TCharacterInfoStorage::OffenceStats;
        case ECharacterInfoPage::DefenceStats: return TCharacterInfoStorage::DefenceStats;
        case ECharacterInfoPage::MiscStats: return TCharacterInfoStorage::MiscStats;
        default: return TCharacterInfoStorage::BaseInformation;
    }
}

} // namespace

void TCyclopediaProtocolMessageHandler::handleCyclopediaCharacterInfoMessage(
    const ::tibia::protobuf::protocol::GameserverMessageCyclopediaCharacterInfo& m)
{
    const auto type = static_cast<ECharacterInfoPage>(m.info_type());
    TCharacterInfoStorage* storage = m_storages.characterInfo.get();
    if (m.error_code() != 0) {
        storage->reportError(characterInfoDataType(type), static_cast<int>(m.error_code()));
        return;
    }
    switch (type) {
    case ECharacterInfoPage::BaseInformation: {
        const auto& b = m.base();
        TCharacterBaseInformation information;
        information.name = QString::fromStdString(b.name());
        information.vocation = QString::fromStdString(b.vocation());
        information.level = static_cast<int>(b.level());
        information.outfit = creatures::outfitFromProtocol(b.outfit(), nullptr);
        information.ownCharacter = b.own_character();
        information.title = QString::fromStdString(b.title());
        storage->setBaseInformation(std::move(information));
        break;
    }
    case ECharacterInfoPage::GeneralStats: {
        storage->setGeneralStatistics(std::make_unique<::tibia::protobuf::protocol::CharacterInfoGeneralStatistics>(m.general()));
        break;
    }
    case ECharacterInfoPage::RecentDeaths: {
        std::vector<TRecentDeath> deaths;
        for (const auto& d : m.deaths())
            deaths.push_back({ d.timestamp(), QString::fromStdString(d.cause()) });
        storage->setRecentDeaths(std::move(deaths), m.current_page(), m.page_count());
        break;
    }
    case ECharacterInfoPage::RecentPvpKills: {
        std::vector<TRecentPvpKill> kills;
        for (const auto& k : m.pvp_kills())
            kills.push_back({ k.timestamp(), QString::fromStdString(k.description()), static_cast<int>(k.status()) });
        storage->setRecentPvpKills(std::move(kills), m.current_page(), m.page_count());
        break;
    }
    case ECharacterInfoPage::Achievements: {
        TAchievementStorage& achievements = storage->achievementStorage();
        achievements.achievements.clear();
        for (const auto& a : m.achievements().achievements()) {
            TAchievementStorage::TAchievement entry;
            entry.id = static_cast<uint16_t>(a.id());
            entry.timestamp = a.timestamp();
            entry.secret = a.secret();
            if (a.secret()) {
                entry.name = QString::fromStdString(a.name());
                entry.description = QString::fromStdString(a.description());
                entry.grade = static_cast<uint8_t>(a.grade());
            } else {
                // A regular achievement takes its texts and grade from the static data; an
                // unknown one is shown as unknown.
                const TStaticAchievement known = staticAchievement(entry.id);
                entry.name = known.name;
                entry.description = known.description;
                entry.grade = known.grade;
            }
            achievements.achievements.push_back(std::move(entry));
        }
        achievements.achievementPoints = static_cast<int>(m.achievements().achievement_points());
        achievements.secretAchievements = static_cast<int>(m.achievements().secret_achievements());
        storage->setAchievementsLoaded();
        break;
    }
    case ECharacterInfoPage::ItemSummary: {
        TItemSummary data;
        data.inventory = itemCounts(m.items().inventory_items());
        data.storeInbox = itemCounts(m.items().store_items());
        data.stash = itemCounts(m.items().stash_items());
        data.depot = itemCounts(m.items().depot_items());
        data.inbox = itemCounts(m.items().inbox_items());
        storage->setItemSummary(std::move(data));
        break;
    }
    case ECharacterInfoPage::OutfitsAndMounts:
        storage->setOutfitsMountsSummonSkins(m);
        break;
    case ECharacterInfoPage::StoreSummary:
        storage->setStoreSummary(m);
        break;
    case ECharacterInfoPage::Inspection: {
        game::TInspectedPlayer player;
        for (const auto& information : m.inspected_objects()) {
            // The entry without an object is the player.
            if (!information.has_object()) {
                player.name = information.name();
                player.outfit = creatures::outfitFromProtocol(information.outfit(), nullptr);
                player.details = game::inspectionDetails(information.details());
                continue;
            }
            game::TInspectedObject& object = player.objects.emplace_back(game::inspectedObject(information.object()));
            object.slot = static_cast<int>(information.inventory_slot());
            object.name = information.name();
            object.imbuementIcons.assign(information.imbuement_slots().begin(), information.imbuement_slots().end());
            object.details = game::inspectionDetails(information.details());
        }
        storage->setInspection(std::move(player));
        break;
    }
    case ECharacterInfoPage::Badges:
        storage->setAccountInfos(m);
        break;
    case ECharacterInfoPage::Titles:
        storage->setTitlesInfo(m);
        break;
    case ECharacterInfoPage::OffenceStats:
        storage->setOffenceStats(std::make_unique<::tibia::protobuf::protocol::CharacterInfoOffenceStats>(m.offence()));
        break;
    case ECharacterInfoPage::DefenceStats:
        storage->setDefenceStats(std::make_unique<::tibia::protobuf::protocol::CharacterInfoDefenceStats>(m.defence()));
        break;
    case ECharacterInfoPage::MiscStats:
        storage->setMiscStats(std::make_unique<::tibia::protobuf::protocol::CharacterInfoMiscStats>(m.misc()));
        break;
    default:
        break;
    }
}

void TCyclopediaProtocolMessageHandler::handleKillTrackingMessage(
    const ::tibia::protobuf::protocol::GameserverMessageKillTracking& message)
{
    const QString monsterName = QString::fromStdString(message.monster().name());
    const appearances::TOutfitLook outfit = creatures::outfitFromProtocol(message.monster().outfit(), nullptr);
    const qint64 now = analysers::TAnalyserStorages::nowMs();
    const auto timestamp = static_cast<quint32>(QDateTime::currentMSecsSinceEpoch() / 1000);
    const QUuid killIdentifier = QUuid::createUuid();
    std::vector<TDroppedLoot> drops;
    drops.reserve(static_cast<std::size_t>(message.items_size()));
    for (const auto& item : message.items()) {
        const auto slot = ::tibia::container::TInventorySlot::fromProtocolInventoryItem(item);
        if (slot.empty())
            continue;
        TDroppedLoot loot;
        loot.killIdentifier = killIdentifier;
        loot.objectType = slot.typeId;
        // A cumulative object drops with its count, any other once.
        loot.count = slot.stackable ? std::max(1, static_cast<int>(slot.count)) : 1;
        loot.monsterName = monsterName;
        loot.outfit = outfit;
        loot.expirationTime = now + TItemTrackingStorage::RecentDropDurationMs;
        loot.timestamp = timestamp;
        drops.push_back(std::move(loot));
    }
    m_storages.itemTracking->addDroppedLoot(drops);
    m_storages.huntingSession->addKill(monsterName);
}

void TCyclopediaProtocolMessageHandler::handleMonsterCyclopediaMonstersMessage(
    const ::tibia::protobuf::protocol::GameserverMessageMonsterCyclopediaMonsters& message)
{
    std::vector<TMonsterRace> races;
    for (const auto& entry : message.monsters()) {
        TMonsterRace race;
        race.raceId = static_cast<uint16_t>(entry.race_id());
        race.leaderKilled = entry.leader_killed();
        race.progress = static_cast<int>(entry.progress());
        if (race.progress == 0) {
            race.name = qtTrId("monsters_unknown_name");
        } else {
            race.name = monsterRaceName(race.raceId);
            race.rating = TMonsterRace::Rating{ .difficulty = static_cast<int>(entry.difficulty()),
                                                .occurrence = static_cast<int>(entry.occurrence()),
                                                .loot = {} };
        }
        race.appearance = monsterRaceAppearance(race.raceId);
        race.animusMasteryBonus = entry.animus_mastery_bonus();
        race.animusMasteryPoints = static_cast<uint16_t>(message.animus_mastery_points());
        races.push_back(std::move(race));
    }
    m_storages.monsterRace->setClassificationRaces(QString::fromStdString(message.class_name()), std::move(races));
}

void TCyclopediaProtocolMessageHandler::handleMonsterCyclopediaRaceMessage(
    const ::tibia::protobuf::protocol::GameserverMessageMonsterCyclopediaRace& m)
{
    TMonsterRace race;
    race.raceId = static_cast<uint16_t>(m.race_id());
    race.classificationName = QString::fromStdString(m.class_name());
    race.progress = static_cast<int>(m.progress());
    race.animusMasteryBonus = m.animus_mastery_bonus();
    race.animusMasteryPoints = static_cast<uint16_t>(m.animus_mastery_points());
    race.name = race.progress == 0 ? qtTrId("monsters_unknown_name") : monsterRaceName(race.raceId);
    race.kills = m.kills();
    race.firstUnlock = static_cast<uint16_t>(m.first_unlock());
    race.secondUnlock = static_cast<uint16_t>(m.second_unlock());
    race.lastUnlock = static_cast<uint16_t>(m.last_unlock());
    race.leaderKilled = m.leader_killed();
    race.appearance = monsterRaceAppearance(race.raceId);
    if (race.progress != 0) {
        TMonsterRace::Rating rating;
        rating.difficulty = static_cast<int>(m.difficulty());
        rating.occurrence = static_cast<int>(m.occurrence());
        rating.loot.reserve(static_cast<std::size_t>(m.loot_size()));
        for (const auto& l : m.loot())
            rating.loot.push_back({ .objectId = static_cast<uint16_t>(l.object_id()),
                                        .name = QString::fromStdString(l.name()),
                                        .rarity = l.has_rarity() ? static_cast<int>(l.rarity()) : 0,
                                        .amount = static_cast<int>(l.amount()),
                                        .specialEvent = l.special_event() });
        race.rating = std::move(rating);
        if (race.progress > 1) {
            race.characteristics = TMonsterRace::Characteristics{ .charmValue = static_cast<uint16_t>(m.charm_value()),
                                                                  .attackMode = attackModeFromProtocol(m.attack_mode()),
                                                                  .castsSpells = m.casts_spells(),
                                                                  .maxHealth = m.max_health(),
                                                                  .experience = m.experience(),
                                                                  .speed = static_cast<uint16_t>(m.speed()),
                                                                  .armor = static_cast<uint16_t>(m.armor()),
                                                                  .mitigation = m.mitigation() };
            if (race.progress > 2) {
                TMonsterRace::Combat combat;
                for (const auto& e : m.elements())
                    combat.elements.emplace(static_cast<int>(e.element()), static_cast<int16_t>(e.value()));
                for (const std::string& location : m.locations())
                    combat.locations.append(QString::fromStdString(location));
                race.combat = std::move(combat);
            }
        }
    }
    m_storages.monsterRace->setRaceDetails(std::move(race));
}

void TCyclopediaProtocolMessageHandler::handlePartyHuntAnalyserMessage(
    const ::tibia::protobuf::protocol::GameserverMessagePartyHuntAnalyser& m)
{
    analysers::TPartyHuntStorage& storage = *m_storages.partyHunt;
    storage.setSessionStart(m.session_start());
    if (m.price_type() == 1)
        storage.setLootType(1);
    else if (m.price_type() == 0)
        storage.setLootType(0);
    storage.setLeaderId(m.leader_id());
    std::vector<analysers::TPartyHuntStorage::Member> members;
    members.reserve(static_cast<std::size_t>(m.members_size()));
    for (const auto& member : m.members())
        members.push_back({ .id = member.member_id(),
                            .name = {},
                            .active = member.highlighted(),
                            .loot = static_cast<qint64>(member.loot()),
                            .supplies = static_cast<qint64>(member.supplies()),
                            .balance = 0,
                            .damage = static_cast<qint64>(member.damage()),
                            .healing = static_cast<qint64>(member.healing()) });
    std::unordered_map<quint32, QString> names;
    for (const auto& name : m.names())
        names[name.member_id()] = QString::fromStdString(name.name());
    storage.setMembers(members, names);
}

void TCyclopediaProtocolMessageHandler::handleImpactTrackingMessage(
    const ::tibia::protobuf::protocol::GameserverMessageImpactTracking& message)
{
    const qint64 now = analysers::TAnalyserStorages::nowMs();
    switch (message.type()) {
    case 0: // healing
        m_storages.impact->addHealing(message.amount(), now);
        break;
    case 1: // damage dealt: its physical part and its elemental part
        m_storages.impact->addDamage(message.amount(), message.elemental_amount(), static_cast<int>(message.elemental_type()), now);
        break;
    case 2: // damage received, with its element and source
        m_storages.damageInput->addHit({ static_cast<int>(message.amount()), static_cast<int>(message.element()),
                                          QString::fromStdString(message.source()), now });
        break;
    default:
        break;
    }
}

void TCyclopediaProtocolMessageHandler::handleItemWastedMessage(const ::tibia::protobuf::protocol::GameserverMessageItemWasted& message)
{
    using ::tibia::appearances::TAppearanceInstanceFactory;
    const auto objectId = static_cast<uint16_t>(message.object_id());
    const TAppearanceType* type = TAppearanceInstanceFactory::installed()->appearanceType(appearances::EAppearanceCategory::Object, objectId);
    const ::tibia::appearances::TAppearanceInstancePtr instance = type && type->isStackable()
        ? ::tibia::appearances::TAppearanceInstancePtr(TAppearanceInstanceFactory::installed()->createCumulativeObject(objectId, 1))
        : TAppearanceInstanceFactory::installed()->createObject(objectId);
    m_storages.gainWaste->addWaste(objectId, 1, analysers::TAnalyserStorages::nowMs(), instance);
}

void TCyclopediaProtocolMessageHandler::handleItemLootedMessage(const ::tibia::protobuf::protocol::GameserverMessageItemLooted& message)
{
    const auto slot = ::tibia::container::TInventorySlot::fromProtocolInventoryItem(message.item());
    const quint32 count = slot.stackable ? std::max<quint32>(1, slot.count) : 1;
    m_storages.gainWaste->addLoot(slot.typeId, count, QString::fromStdString(message.name()), analysers::TAnalyserStorages::nowMs(),
                                  ::tibia::appearances::TAppearanceInstanceFactory::installed()->createObject(
                                      ::tibia::protocol::TObjectData::fromProtocolInventoryItem(message.item())));
}

void TCyclopediaProtocolMessageHandler::handleResourceBalanceMessage(
    const ::tibia::protobuf::protocol::GameserverMessageResourceBalance& message)
{
    switch (message.resource_type()) {
    case tibia::game::CharmPoints:
    case tibia::game::MinorCharmEchoes:
    case tibia::game::UnlockedCharmPoints:
    case tibia::game::UnlockedMinorCharmEchoes:
        if (tibia::game::TPlayerData* data = tibia::game::currentPlayerData())
            data->setResourceBalance(static_cast<tibia::game::EResourceType>(message.resource_type()),
                                     static_cast<uint64_t>(static_cast<uint32_t>(message.small_value())));
        break;
    default:
        break;
    }
}

void TCyclopediaProtocolMessageHandler::handleMonsterCyclopediaBonusEffectsMessage(const ::tibia::protobuf::protocol::GameserverMessageMonsterCyclopediaBonusEffects& MonsterCyclopediaBonusEffectsMessage)
{
    const auto& m = MonsterCyclopediaBonusEffectsMessage;
    TMonsterBonusEffectStorage* bonusEffectStorage = m_storages.monsterBonusEffect.get();
    // A race entry of the charm lists: the race and its appearance.
    const auto raceEntry = [](const uint16_t raceId) {
        TMonsterRace race;
        race.raceId = raceId;
        race.appearance = monsterRaceAppearance(raceId);
        return race;
    };
    std::vector<TMonsterBonusEffect> bonusEffects;
    std::vector<TMonsterRace> racesForCharms;
    std::vector<TMonsterRace> racesForMinorCharms;
    for (const auto& c : m.charms()) {
        const auto charmId = static_cast<uint8_t>(c.charm_id());
        const TCharmInfo* info = charmInfo(charmId);
        uint16_t raceId = 0;
        uint32_t removeCost = 0;
        if (c.has_assignment()) {
            // An assigned race stays in the list of its charm's kind.
            raceId = static_cast<uint16_t>(c.assignment().race_id());
            removeCost = c.assignment().remove_cost();
            if (info && info->kind == 2)
                racesForMinorCharms.push_back(raceEntry(raceId));
            else
                racesForCharms.push_back(raceEntry(raceId));
        }
        TMonsterBonusEffect& effect = bonusEffects.emplace_back();
        effect.id = charmId;
        effect.name = info ? QString::fromUtf8(info->name) : QString();
        effect.description = charmDescription(charmId, static_cast<int>(c.tier()));
        effect.type = info ? info->kind : 0;
        if (c.tier() > 3)
            throw std::runtime_error("unhandled enum value");
        effect.tier = static_cast<int>(c.tier());
        effect.raceId = raceId;
        effect.removeCost = removeCost;
    }
    bonusEffectStorage->clearFinishedRaceStates();
    for (const auto& f : m.finished_races()) {
        const auto raceId = static_cast<uint16_t>(f.race_id());
        // The race's assigned charm: 0 and 1 a major one, 2 a minor one.
        const bool hasState = f.has_second_value();
        const uint32_t state = f.second_value();
        if (hasState) {
            if (state > 2)
                throw std::runtime_error("unhandled enum value");
            bonusEffectStorage->setFinishedRaceState(raceId, static_cast<int>(state));
        }
        // The first flag: the race only takes minor charms.
        const bool onlyMinor = f.first_flag();
        bool forCharms = false;
        bool forMinorCharms = false;
        if (!onlyMinor) {
            forCharms = !hasState || state >= 2;
            forMinorCharms = !hasState || state != 2;
        } else {
            forMinorCharms = !hasState || state != 2;
        }
        if (forCharms)
            racesForCharms.push_back(raceEntry(raceId));
        if (forMinorCharms)
            racesForMinorCharms.push_back(raceEntry(raceId));
    }
    m_storages.monsterRace->setRacesUnlockedForCharms(std::move(racesForCharms), std::move(racesForMinorCharms));
    bonusEffectStorage->setBonusEffects(bonusEffects);
    bonusEffectStorage->setRemainingNumberOfAssignableBonusEffects(
        m.has_available_charm_slots() ? static_cast<uint8_t>(m.available_charm_slots()) : uint8_t{ 0xff });
    bonusEffectStorage->setResetAllCharmCost(m.reset_all_charms_cost());

    tibia::game::notify("onUpdateBestiaryCharmsData", bonusEffects);
}

TCyclopediaProtocolMessageHandler::TCyclopediaProtocolMessageHandler(TStorages Storages, QObject* parent)
    : cip::tibia::cyclopedia::TCyclopediaProtocolMessageHandler(parent)
    , m_storages(std::move(Storages))
{
    if (analysers::TItemPriceStorage* itemPrices = m_storages.itemPrices.get())
        connect(itemPrices, &analysers::TItemPriceStorage::requestMarketStatistics, this, &TCyclopediaProtocolMessageHandler::requestMarketStatistics);
}

void TCyclopediaProtocolMessageHandler::setStaticHouseDataObserver(std::shared_ptr<IStaticHouseDataObserver> pObserver)
{
    m_pStaticHouseDataObserver = std::move(pObserver);
}

void TCyclopediaProtocolMessageHandler::handleDeadMessage(const ::tibia::protobuf::protocol::GameserverMessageDead&)
{
    Q_EMIT requestCloseCyclopediaDialog();
}

void TCyclopediaProtocolMessageHandler::handleCyclopediaCurrentHouseDataMessage(const ::tibia::protobuf::protocol::GameserverMessageCyclopediaCurrentHouseData& CyclopediaCurrentHouseDataMessage)
{
    using namespace ::tibia::protobuf::protocol;
    if (CyclopediaCurrentHouseDataMessage.houses().empty())
        return;
    THousesStorage& storage = *m_storages.houses;
    const auto text = [](const std::string& value) { return QString::fromStdString(value); };
    storage.beginUpdate();
    for (const auto& house : CyclopediaCurrentHouseDataMessage.houses()) {
        const quint32 id = house.house_id();
        const auto state = static_cast<int>(house.state());
        storage.setRentable(id, house.rentable());
        // Rented, transfer pending and move out pending share the rent data;
        // the disable reasons only count for the owner.
        if (state >= 2 && state <= 4) {
            const bool owner = house.is_owner();
            storage.setRented(id, text(house.owner_name()), house.paid_until(), owner,
                              owner ? static_cast<quint8>(house.move_out_disable_reason()) : 0,
                              owner ? static_cast<quint8>(house.transfer_disable_reason()) : 0);
        }
        switch (state) {
            case 0:
                // No bidder: no highest bid; only the bidder knows his limit.
                storage.setAuction(id, text(house.bidder_name()), house.is_bidder(), static_cast<quint8>(house.bid_disable_reason()),
                                   house.bid_end(), house.bidder_name().empty() ? 0 : house.highest_bid(),
                                   house.is_bidder() ? house.bid_limit() : 0);
                break;
            case 1: storage.setNoAuction(id); break;
            case 3:
                storage.setTransferPending(id, house.transfer_date(), text(house.new_owner_name()), house.new_owner_accepted(),
                                           house.transfer_price(), house.is_new_owner(),
                                           static_cast<quint8>(house.accept_transfer_disable_reason()),
                                           static_cast<quint8>(house.reject_transfer_disable_reason()),
                                           static_cast<quint8>(house.cancel_transfer_disable_reason()));
                break;
            case 4:
                storage.setMoveOutPending(id, house.move_out_date(), static_cast<quint8>(house.cancel_move_out_disable_reason()));
                break;
            default: break;
        }
    }
    storage.endUpdate();
}

void TCyclopediaProtocolMessageHandler::handleCyclopediaStaticHouseDataMessage(const ::tibia::protobuf::protocol::GameserverMessageCyclopediaStaticHouseData& CyclopediaStaticHouseDataMessage)
{
    using namespace ::tibia::protobuf::protocol;
    const auto& m = CyclopediaStaticHouseDataMessage;
    const std::vector<uint8_t> counts{ static_cast<uint8_t>(m.first_count()),  static_cast<uint8_t>(m.second_count()),
                                       static_cast<uint8_t>(m.third_count()),  static_cast<uint8_t>(m.fourth_count()),
                                       static_cast<uint8_t>(m.fifth_count()),  static_cast<uint8_t>(m.sixth_count()) };
    const std::vector<uint32_t> shown(m.shown_houses().begin(), m.shown_houses().end());
    const std::vector<uint32_t> others(m.other_houses().begin(), m.other_houses().end());
    m_storages.houses->applyStaticHouseData(m.excluded_until(), counts, shown, others);
    if (m_pStaticHouseDataObserver)
        m_pStaticHouseDataObserver->onStaticHouseDataChanged(*m_storages.houses);

}

void TCyclopediaProtocolMessageHandler::handleCyclopediaMapDataMessage(const ::tibia::protobuf::protocol::GameserverMessageCyclopediaMapData& CyclopediaMapDataMessage)
{
    using namespace ::tibia::protobuf::protocol;
    const auto& m = CyclopediaMapDataMessage;
    const auto coordinate = [](const Coordinate& position) {
        return worldmap::TWorldMapCoordinate(static_cast<int>(position.x()), static_cast<int>(position.y()), static_cast<int>(position.z()));
    };
    // Each part present is one kind of map data; a static marker is added by the
    // minimap's protocol message handler.
    TCyclopediaMapStorage* storage = m_storages.cyclopediaMap.get();
    if (m.has_area_unlock()) { // the main areas and the discovered and discoverable subareas
        std::map<quint16, TCyclopediaMapStorage::TMainArea> mainAreas;
        for (const auto& area : m.area_unlock().main_areas()) {
            const auto areaId = static_cast<quint16>(area.area_id());
            mainAreas.try_emplace(areaId, TCyclopediaMapStorage::TMainArea{ areaId, static_cast<int>(area.status()), area.progress() });
        }
        std::set<quint16> discovered;
        for (const uint32_t subAreaId : m.area_unlock().discovered_areas())
            discovered.insert(static_cast<quint16>(subAreaId));
        std::set<quint16> discoverable;
        for (const uint32_t subAreaId : m.area_unlock().discoverable_areas())
            discoverable.insert(static_cast<quint16>(subAreaId));
        storage->setDiscoveryData(std::move(mainAreas), std::move(discovered), std::move(discoverable));
    }
    if (m.has_raid()) { // an active raid: status 0 starts it, 1 ends it
        if (m.raid().icon() == 1)
            storage->removeActiveRaid(coordinate(m.raid().position()));
        else if (m.raid().icon() == 0)
            storage->addActiveRaid(coordinate(m.raid().position()));
    }
    if (m.has_imminent_raid()) { // an imminent raid in a main area or in a subarea
        const CyclopediaMapDataImminentRaid& raid = m.imminent_raid();
        if (raid.has_area_id())
            storage->setImminentRaidOfArea(static_cast<quint16>(raid.area_id()), static_cast<quint8>(raid.state()));
        if (raid.has_sub_area_id())
            storage->setImminentRaidOfSubArea(static_cast<quint16>(raid.sub_area_id()), static_cast<quint8>(raid.state()));
    }
    if (m.has_viewpoints()) { // a subarea's viewpoints; the first state of a field counts
        const CyclopediaMapDataViewpoints& area = m.viewpoints();
        std::map<worldmap::TWorldMapCoordinate, int> viewpoints;
        for (const auto& point : area.points())
            viewpoints.try_emplace(coordinate(point.position()), static_cast<int>(point.state()));
        storage->setDiscoveryArea(static_cast<quint16>(area.area_id()), area.flag(), static_cast<quint8>(area.target()), viewpoints);
        // Mod API field: (subarea id, active, target, viewpoints as {x, y, z, state}).
        std::vector<std::vector<int>> points;
        points.reserve(static_cast<size_t>(area.points_size()));
        for (const auto& point : area.points())
            points.push_back({ static_cast<int>(point.position().x()), static_cast<int>(point.position().y()),
                               static_cast<int>(point.position().z()), static_cast<int>(point.state()) });
        tibia::game::notify("onCyclopediaMapDiscoveryArea", static_cast<int>(area.area_id()), static_cast<int>(area.flag() ? 1 : 0),
                            static_cast<int>(area.target()), points);
    }
    for (const CyclopediaMapDataPassage& passage : m.passages()) { // a passage and the races beyond it
        std::vector<quint16> raceIds;
        raceIds.reserve(static_cast<size_t>(passage.race_ids_size()));
        for (const uint32_t raceId : passage.race_ids())
            raceIds.push_back(static_cast<quint16>(raceId));
        storage->setPassage(coordinate(passage.position()), raceIds);
    }
    // The monsters of subareas: whether each is known, and its bestiary state.
    for (const auto& subArea : m.sub_area_monsters()) {
        std::vector<TCyclopediaMapStorage::TSubAreaMonster> monsters;
        monsters.reserve(static_cast<size_t>(subArea.monsters_size()));
        for (const auto& monster : subArea.monsters()) {
            const auto raceId = static_cast<quint16>(monster.race_id());
            storage->setMonsterKnown(raceId, monster.known());
            const int state = monster.stage() == 2 ? 2 : (monster.stage() == 1 ? 1 : 0);
            monsters.push_back({ raceId, state });
        }
        storage->setSubAreaMonsters(static_cast<quint16>(subArea.sub_area_id()), std::move(monsters));
    }
    if (m.has_monster_knowledge())
        storage->setMonsterKnown(static_cast<quint16>(m.monster_knowledge().area_id()), m.monster_knowledge().flag());
    if (m.has_area_donations()) { // the donations of the areas and their goal
        std::map<quint16, TCyclopediaMapStorage::TAreaDonation> donations;
        for (const auto& donation : m.area_donations().donations()) {
            const auto areaId = static_cast<quint16>(donation.area_id());
            donations.try_emplace(areaId, TCyclopediaMapStorage::TAreaDonation{ areaId, donation.improved_respawn(), donation.donated() });
        }
        storage->setAreaDonations(std::move(donations));
        storage->setDonationGoal(m.area_donations().donation_goal());
    }
    if (m.has_player_area()) { // the area the player is in
        const uint32_t areaId = m.player_area().area_id();
        storage->setPlayerArea(static_cast<quint16>(areaId));
        // Mod API field: (subarea id the player explores, 0 for none).
        tibia::game::notify("onCyclopediaMapExploringArea", static_cast<int>(areaId));
    }
    if (m.has_exploration_reward()) // the Go Strength exploring a subarea rewards
        storage->setExplorationRewardAmountGoStrength(static_cast<int>(m.exploration_reward().amount()));
}

using namespace ::tibia::protobuf::protocol;

void TCyclopediaProtocolMessageHandler::sendHouseAction(const uint32_t action, const uint32_t houseId)
{
    GameclientMessageCyclopediaHouseAction message;
    message.set_action(action);
    message.set_house_id(houseId);
    Q_EMIT sendCyclopediaHouseAction(message);
}

void TCyclopediaProtocolMessageHandler::sendMonsterBonusEffect(const uint32_t action, const std::optional<uint32_t> charmId,
                                                               const std::optional<uint32_t> raceId)
{
    GameclientMessageMonsterBonusEffectAction message;
    message.set_action(action);
    if (charmId)
        message.set_charm_id(*charmId);
    if (raceId)
        message.set_race_id(*raceId);
    Q_EMIT sendMonsterBonusEffectAction(message);
}

void TCyclopediaProtocolMessageHandler::sendInspectCyclopediaObject(const uint16_t objectId)
{
    GameclientMessageInspectObject message;
    message.set_inspection_type(static_cast<uint32_t>(tibia::protocol::EInspectionSource::Cyclopedia));
    message.mutable_object_identifier()->set_type_id(objectId);
    Q_EMIT sendInspectObject(message);
}

void TCyclopediaProtocolMessageHandler::requestMarketStatistics()
{
    Q_EMIT sendMarketStatistics(GameclientMessageMarketStatistics());
}

void TCyclopediaProtocolMessageHandler::requestMonsterCyclopedia()
{
    Q_EMIT sendOpenMonsterCyclopedia(GameclientMessageOpenMonsterCyclopedia());
}

void TCyclopediaProtocolMessageHandler::requestMonsterCyclopediaMonsters(const QString& classification)
{
    GameclientMessageOpenMonsterCyclopediaMonsters message;
    message.set_request_type(0);
    message.set_category(classification.toStdString());
    Q_EMIT sendOpenMonsterCyclopediaMonsters(message);
}

void TCyclopediaProtocolMessageHandler::requestMonsterCyclopediaMonsters(const std::vector<uint16_t>& raceIds)
{
    GameclientMessageOpenMonsterCyclopediaMonsters message;
    message.set_request_type(1);
    message.mutable_race_ids()->Reserve(static_cast<int>(raceIds.size()));
    for (const uint16_t raceId : raceIds)
        message.add_race_ids(raceId);
    Q_EMIT sendOpenMonsterCyclopediaMonsters(message);
}

void TCyclopediaProtocolMessageHandler::requestMonsterCyclopediaRace(const uint32_t raceId)
{
    GameclientMessageOpenMonsterCyclopediaRace message;
    message.set_race_id(raceId);
    Q_EMIT sendOpenMonsterCyclopediaRace(message);
}

void TCyclopediaProtocolMessageHandler::sendUnlockCharm(const uint32_t charmId)
{
    sendMonsterBonusEffect(0, charmId, std::nullopt);
}

void TCyclopediaProtocolMessageHandler::sendAssignCharm(const uint32_t charmId, const uint32_t raceId)
{
    sendMonsterBonusEffect(1, charmId, raceId);
}

void TCyclopediaProtocolMessageHandler::sendRemoveCharm(const uint32_t charmId)
{
    sendMonsterBonusEffect(2, charmId, std::nullopt);
}

void TCyclopediaProtocolMessageHandler::sendResetAllCharms()
{
    sendMonsterBonusEffect(3, std::nullopt, std::nullopt);
}

void TCyclopediaProtocolMessageHandler::sendRequestMapArea(const uint32_t areaId)
{
    GameclientMessageCyclopediaMapAction message;
    message.set_area_id(areaId);
    Q_EMIT sendCyclopediaMapAction(message);
}

void TCyclopediaProtocolMessageHandler::sendMapDonation(const uint32_t areaId, const uint64_t amount)
{
    GameclientMessageCyclopediaMapAction message;
    message.set_donation_area_id(areaId);
    message.set_donation_amount(static_cast<int64_t>(amount));
    Q_EMIT sendCyclopediaMapAction(message);
}

void TCyclopediaProtocolMessageHandler::sendResetMapAreaViewpoints(const uint32_t areaId)
{
    GameclientMessageCyclopediaMapAction message;
    message.set_reset_area_id(areaId);
    Q_EMIT sendCyclopediaMapAction(message);
}

void TCyclopediaProtocolMessageHandler::sendOpenCharacterInfo(const uint32_t characterId, const ECharacterInfoPage infoType)
{
    GameclientMessageOpenCyclopediaCharacterInfo message;
    message.set_character_id(characterId);
    message.set_info_type(static_cast<uint32_t>(infoType));
    Q_EMIT sendOpenCyclopediaCharacterInfo(message);
}

void TCyclopediaProtocolMessageHandler::sendOpenCharacterInfo(const uint32_t characterId, const ECharacterInfoPage infoType,
                                                              const uint32_t entriesPerPage, const uint32_t page)
{
    GameclientMessageOpenCyclopediaCharacterInfo message;
    message.set_character_id(characterId);
    message.set_info_type(static_cast<uint32_t>(infoType));
    message.set_entries_per_page(entriesPerPage);
    message.set_page(page);
    Q_EMIT sendOpenCyclopediaCharacterInfo(message);
    if (infoType == ECharacterInfoPage::GeneralStats)
        sendOpenCharacterInfo(characterId, ECharacterInfoPage::SkillWheel);
}

void TCyclopediaProtocolMessageHandler::sendRequestTownHouses(const QString& town)
{
    GameclientMessageCyclopediaHouseAction message;
    message.set_action(0);
    // "My Houses" asks for no town.
    message.set_town(town.compare(qtTrId("houses_my_houses_town_name")) == 0 ? std::string() : town.toStdString());
    Q_EMIT sendCyclopediaHouseAction(message);
}

void TCyclopediaProtocolMessageHandler::sendHouseBid(const uint32_t houseId, const uint64_t bid)
{
    GameclientMessageCyclopediaHouseAction message;
    message.set_action(1);
    message.set_house_id(houseId);
    message.set_bid(bid);
    Q_EMIT sendCyclopediaHouseAction(message);
}

void TCyclopediaProtocolMessageHandler::sendHouseMoveOut(const uint32_t houseId, const uint32_t date)
{
    GameclientMessageCyclopediaHouseAction message;
    message.set_action(2);
    message.set_house_id(houseId);
    message.set_timestamp(date);
    Q_EMIT sendCyclopediaHouseAction(message);
}

void TCyclopediaProtocolMessageHandler::sendHouseTransfer(const uint32_t houseId, const uint32_t date, const QString& newOwner,
                                                          const uint64_t price)
{
    GameclientMessageCyclopediaHouseAction message;
    message.set_action(3);
    message.set_house_id(houseId);
    message.set_timestamp(date);
    message.set_new_owner(newOwner.toStdString());
    message.set_bid(price);
    Q_EMIT sendCyclopediaHouseAction(message);
}

void TCyclopediaProtocolMessageHandler::sendHouseCancelMoveOut(const uint32_t houseId)
{
    sendHouseAction(4, houseId);
}

void TCyclopediaProtocolMessageHandler::sendHouseCancelTransfer(const uint32_t houseId)
{
    sendHouseAction(5, houseId);
}

void TCyclopediaProtocolMessageHandler::sendHouseAcceptTransfer(const uint32_t houseId)
{
    sendHouseAction(6, houseId);
}

void TCyclopediaProtocolMessageHandler::sendHouseRejectTransfer(const uint32_t houseId)
{
    sendHouseAction(7, houseId);
}

void TCyclopediaProtocolMessageHandler::sendResetPartyHuntAnalyser()
{
    GameclientMessagePartyHuntAnalyser message;
    message.set_action(0);
    Q_EMIT sendPartyHuntAnalyser(message);
}

void TCyclopediaProtocolMessageHandler::sendPartyHuntLootType(const int lootType)
{
    GameclientMessagePartyHuntAnalyser message;
    message.set_action(1);
    message.set_price_type(lootType != 0 ? 1 : 0);
    Q_EMIT sendPartyHuntAnalyser(message);
    if (lootType != 1)
        return;
    constexpr std::size_t BatchSize = 400;
    std::vector<uint16_t> objectIds;
    objectIds.reserve(BatchSize);
    for (const TAppearanceTypePtr& type : appearances::TAppearancesManager::instance().getCyclopediaObjectTypes()) {
        objectIds.push_back(static_cast<uint16_t>(type->getId()));
        if (objectIds.size() >= BatchSize) {
            sendPartyHuntObjectPrices(objectIds);
            objectIds.clear();
        }
    }
    sendPartyHuntObjectPrices(objectIds);
}

void TCyclopediaProtocolMessageHandler::sendPartyHuntObjectPrices(const std::vector<uint16_t>& objectIds)
{
    if (objectIds.empty())
        return;
    GameclientMessagePartyHuntAnalyser message;
    message.set_action(2);
    analysers::TItemPriceStorage* prices = m_storages.itemPrices.get();
    if (!prices)
        return;
    for (const uint16_t objectId : objectIds) {
        auto* entry = message.add_prices();
        entry->set_object_id(objectId);
        entry->set_price(static_cast<uint64_t>(prices->lootPrice(objectId)));
    }
    Q_EMIT sendPartyHuntAnalyser(message);
}

TBestiaryTrackerProtocolMessageHandler::TBestiaryTrackerProtocolMessageHandler(std::shared_ptr<TCreatureTrackerStorage> pCreatureTrackerStorage,
                                                                               QObject* parent)
    : cip::tibia::cyclopedia::TBestiaryTrackerProtocolMessageHandler(parent)
    , m_pCreatureTrackerStorage(std::move(pCreatureTrackerStorage))
{
}

void TBestiaryTrackerProtocolMessageHandler::handleBestiaryTrackerMessage(
    const ::tibia::protobuf::protocol::GameserverMessageBestiaryTracker& message)
{
    const int trackerType = static_cast<int>(message.tracker_type());
    std::vector<TCreatureTrackerEntry> entries;
    entries.reserve(static_cast<std::size_t>(message.entries_size()));
    // The Mod contract's rows: race, kills, the three unlock thresholds, completed.
    std::vector<std::tuple<uint16_t, uint32_t, uint16_t, uint16_t, uint16_t, uint8_t>> rows;
    for (const auto& e : message.entries()) {
        rows.emplace_back(static_cast<uint16_t>(e.race_id()), e.kills(), static_cast<uint16_t>(e.first_unlock()),
                          static_cast<uint16_t>(e.second_unlock()), static_cast<uint16_t>(e.last_unlock()),
                          static_cast<uint8_t>(e.completed() ? 1 : 0));
        TCreatureTrackerEntry& entry = entries.emplace_back();
        entry.raceId = static_cast<uint16_t>(e.race_id());
        // The monster's or the boss's static race name, each word capitalised.
        entry.name = capitalizeWords(QString::fromStdString(tibia::appearances::TAppearancesManager::instance().race(static_cast<uint32_t>(entry.raceId)).name));
        entry.currentKills = e.kills();
        entry.killsForDetails1 = static_cast<uint16_t>(e.first_unlock());
        entry.killsForDetails2 = static_cast<uint16_t>(e.second_unlock());
        entry.killsForDetails3 = static_cast<uint16_t>(e.last_unlock());
        entry.status = e.completed() ? 1 : 0;
    }
    if (trackerType == 0)
        m_pCreatureTrackerStorage->setTrackedMonsters(entries);
    else
        m_pCreatureTrackerStorage->setTrackedBosses(entries);
    tibia::game::notify("onParseCyclopediaTracker", static_cast<uint8_t>(trackerType), rows);
}

}
