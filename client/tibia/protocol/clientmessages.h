#pragma once

// CIP client messages (see clientmessages.cpp): one builder per message.

#include "appearances/outfitlook.h"
#include "worldmap/coordinates.h"
#include "teamfinder/teamfinder_types.h"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace tibia::input {
class IGameActionContext;
}

namespace tibia::protobuf::protocol {
class ObjectIdentifier;
class ObjectPosition;
}

namespace tibia::protocol {

/// Where an inspected object type was picked.
enum class EInspectionSource : uint8_t { NpcTrade = 1, PlayerTrade = 2, Cyclopedia = 3, WeaponProficiency = 4 };

/// What the player asks of a weapon's proficiency.
enum class EWeaponProficiencyCommand : uint8_t {
    RequestWeapon = 0,
    RequestAllWeapons = 1,
    ResetPerks = 2,
    ApplyPerks = 3,
    ModifyPerk = 4,
    RefinePerk = 5,
    MaximisePerk = 6,
    ReshapePerk = 7,
    PickOffer = 8,
    ClearPerk = 9,
};

/// What the player imbues.
enum class EImbuingTarget : uint8_t { Object = 1, Scroll = 2 };

}

namespace tibia::protocol::gameclient {

/// A classic object (position, stack position, type) as the ObjectPosition and
/// ObjectIdentifier of a client message (CipSoft's TGameActionContextHelper
/// fills them from the location the classic position names). The identifier
/// may be null.
void setClassicObject(::tibia::protobuf::protocol::ObjectPosition* objectPosition,
                      ::tibia::protobuf::protocol::ObjectIdentifier* objectIdentifier, const worldmap::TWorldMapCoordinate& position,
                      int stackPosition, uint16_t typeId);

void quitGame();
void turnNorth();
void turnEast();
void turnSouth();
void turnWest();
void useObject(const worldmap::TWorldMapCoordinate& position, uint16_t itemId, uint8_t stackpos, uint8_t index);
void useTwoObjects(const worldmap::TWorldMapCoordinate& fromPos, uint16_t itemId, uint8_t fromStackPos, const worldmap::TWorldMapCoordinate& toPos, uint16_t toThingId, uint8_t toStackPos);
void useOnCreature(const worldmap::TWorldMapCoordinate& pos, uint16_t thingId, uint8_t stackpos, uint32_t creatureId);
/// `mode` is CIP's chat message mode (the protocol's).
void talk(uint32_t mode, uint16_t channelId, std::string_view receiver, std::string_view message);
void openPrivateChannel(std::string_view receiver);
void joinParty(uint32_t creatureId);
void disbandParty();
void assembleTeam(uint8_t action, uint32_t memberId = 0, uint8_t memberStatus = 0, const TeamFinderAssemble& assemble = {});
void joinTeam(uint8_t action, uint32_t leaderId = 0);
void inviteToChannel(std::string_view name);
void excludeFromChannel(std::string_view name);
void openBlessingsDialog();
void reportBug(uint8_t category, std::string_view comment, std::string_view typoSpeaker, std::string_view typoText, const worldmap::TWorldMapCoordinate& position);
void getQuestLog();
void getQuestLine(uint16_t questId);
void applyImbuement(uint8_t slot, uint32_t imbuementId, bool protectionCharm);
void applyClearingCharm(uint8_t slot);
void closeImbuingDialog();
void pickObjectToImbue(EImbuingTarget type, uint16_t itemId = 0, const worldmap::TWorldMapCoordinate& pos = worldmap::NoCoordinate, uint8_t stackpos = 0);
void trackImbuements(bool isOpen = false);
void fightSoulSealsMonster(const uint16_t raceId);
void friendSystemAction(uint8_t action, uint8_t value = 0);
/// CIP FriendSystemAction with an account: 3 invite, 4 accept into group `value`, 5 decline,
/// 6 cancel invite, 7 blacklist, 8 unblacklist, 9 remove friend, 10 move to group `value`.
void friendSystemAccountAction(uint8_t action, uint32_t accountId, uint8_t value = 0);
/// CIP FriendSystemAction 11: search an account by character name.
void friendSystemSearch(const std::string& characterName);
/// CIP FriendSystemAction 13: show or hide a badge.
void friendSystemBadgeVisibility(uint32_t badgeId, bool visible);
/// CIP FriendSystemAction 16: what one friend group may see.
void friendSystemSetting(uint8_t settingType, bool showCharacterInfo, bool showAccountInfo, bool allowInspect);
void characterTradeConfigurationAction(uint8_t action, uint32_t price = 0, uint32_t endTimestamp = 0, const std::vector<std::tuple<uint16_t, uint8_t>>& items = {}, const std::vector<std::tuple<uint16_t, uint8_t>>& storeItems = {}, const std::vector<uint16_t>& highlights = {});
void clientCheck(const std::vector<uint8_t>& data = {});
void openBosstiary();
void openBossSlots();
void editBossSlot(uint8_t action, uint32_t raceId);
void trackBestiaryRace(uint16_t raceId, bool status);
void quickLootBlackWhitelist(uint8_t filter, uint16_t size, const std::vector<uint16_t>& listedItems);
void managedContainer(uint8_t action, uint8_t category, const worldmap::TWorldMapCoordinate& pos, uint16_t itemId, uint8_t stackpos, bool useMainAsFallback);
void inspectObject(EInspectionSource inspectionType, uint16_t itemId, uint8_t itemCount);
void weaponProficiencyCommand(EWeaponProficiencyCommand actionType, uint16_t itemId = 0);
void applyWeaponProficiencyPerks(uint16_t itemId, const std::vector<uint8_t>& levels, const std::vector<uint8_t>& perkPositions);
void weaponProficiencyPerkCommand(EWeaponProficiencyCommand actionType, uint16_t itemId, uint8_t level, uint8_t perkPosition, int offerIndex = 0);

}
