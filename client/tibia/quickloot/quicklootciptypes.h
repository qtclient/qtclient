#pragma once

#include "input/gameactiondispatch.h"
#include <set>

// CIP-named quickloot surfaces (promoted from cipwire).


#include <cip_gen.h>

#include <protocol.pb.h>

#include "worldmap/coordinates.h"

#include <QByteArray>
#include <QObject>

#include <cstdint>
#include <memory>

namespace tibia::protobuf::protocol {
class GameserverMessageUpdateManagedContainers;
}

namespace tibia {
namespace config {
class TCharacterConfigurationManager;
class TClientOptions;
}
namespace input {
class IGameAction;
}
namespace quickloot {

class TManagedContainerStorage;
class TQuickLootBlackWhitelistStorage;

/// The session's managed container messages, into its managed container
/// storage; it sends the character's quick loot list whenever the character
/// configuration is loaded or the list changes.
class TManagedContainersProtocolMessageHandler final : public cip::tibia::quickloot::TManagedContainersProtocolMessageHandler
{
    Q_OBJECT
public:
    /// Follows the manager's configurationLoadedForCharacter and its quick loot
    /// list storage's configurationChangedFromUserInput.
    explicit TManagedContainersProtocolMessageHandler(TManagedContainerStorage* storage,
                                                      config::TCharacterConfigurationManager* characterConfigurationManager = nullptr,
                                                      QObject* parent = nullptr);
    /// Replaces the stored assignments, then the fallback flag. A category outside
    /// the known ones rejects the whole message.
    void handleUpdateManagedContainersMessage(const ::tibia::protobuf::protocol::GameserverMessageUpdateManagedContainers& message);
    /// The ManagedContainer message's actions.
    enum EManagedContainerAction : uint8_t
    {
        SelectLootContainer = 0,
        ClearLootContainer = 1,
        OpenLootContainer = 2,
        SelectObtainContainer = 4,
        ClearObtainContainer = 5,
        OpenObtainContainer = 6,
    };

    /// Tells the server whether loot falls back to the main backpack.
    void setLootContainerFallback(bool useMainBackpack);
    /// Loots the object; with `allCorpsesInArea` a corpse on the map loots
    /// every corpse around it.
    void quickLoot(const worldmap::TWorldMapCoordinate& position, uint16_t objectId, int stackPosition, bool allCorpsesInArea);
    /// Loots every corpse around the player.
    void quickLootAreaAtPlayer();
    /// Sends the quick loot list of `listType` (0 black-, 1 whitelist), the
    /// object type ids in ascending order.
    void setQuickLootBlackWhitelist(int listType, const std::set<uint16_t>& objectTypeIds);
    /// One ManagedContainer action for an object category; select actions
    /// carry the chosen container.
    void manageContainer(EManagedContainerAction action, int category, const worldmap::TWorldMapCoordinate& position = worldmap::NoCoordinate, uint16_t objectId = 0,
                         int stackPosition = 0);

public Q_SLOTS:
    /// Once the character's configuration is loaded: sends its active quick
    /// loot list.
    void onQuickLootBlackWhitelistConfigurationChanged();

Q_SIGNALS:
    void sendQuickLoot(const ::tibia::protobuf::protocol::GameclientMessageQuickLoot& QuickLootMessage);
    void sendManagedContainer(const ::tibia::protobuf::protocol::GameclientMessageManagedContainer& ManagedContainerMessage);
    void sendQuickLootBlackWhitelist(const ::tibia::protobuf::protocol::GameclientMessageQuickLootBlackWhitelist& QuickLootBlackWhitelistMessage);

private:
    TManagedContainerStorage* m_storage;
    config::TCharacterConfigurationManager* m_characterConfigurationManager = nullptr;
};

/// The quick-loot game actions: loot, the managed loot / obtain containers,
/// the fallback flag and the loot black/whitelist.
class TQuickLootGameActionHandler final : public cip::tibia::quickloot::TQuickLootGameActionHandler
{
    Q_OBJECT
public:
    /// The requests go through the session's managed containers protocol
    /// message handler; the list is the session's black/whitelist and the
    /// area loot follows the client's options.
    TQuickLootGameActionHandler(std::shared_ptr<TManagedContainersProtocolMessageHandler> protocolMessageHandler,
                                std::shared_ptr<TQuickLootBlackWhitelistStorage> blackWhitelistStorage,
                                std::shared_ptr<config::TClientOptions> clientOptions, QObject* parent = nullptr);
    ~TQuickLootGameActionHandler() override;

    bool handleGameAction(const input::IGameAction& action);

private:
    /// A full list refuses the object with a status line.
    void handleAddToBlackWhitelistStatusAction(uint16_t objectId);

    std::shared_ptr<TManagedContainersProtocolMessageHandler> m_protocolMessageHandler;
    std::shared_ptr<TQuickLootBlackWhitelistStorage> m_blackWhitelistStorage;
    /// CIP +0x30: the client's options.
    std::shared_ptr<config::TClientOptions> m_clientOptions;

public Q_SLOTS:
    /// The router's game actions (CIP: handleGameAction; connected to
    /// publishGameActionInternal).
    void handleGameAction(const ::tibia::input::IGameActionPtr& pGameAction)
    {
        m_gameActions.handle(pGameAction);
    }

private:
    ::tibia::input::TGameActionDispatch m_gameActions;
};

}
}

