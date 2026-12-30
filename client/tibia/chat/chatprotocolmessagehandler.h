#pragma once

#include "chat/chatchannel.h"
#include "game/tgamenotify.h"
#include "worldmap/coordinates.h"

#include <QColor>

#include <cip_gen.h>

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace tibia {
namespace creatures {
class TCreature;
}
namespace protobuf {
namespace protocol {
class GameserverMessageChannelEvent;
class GameserverMessageChannels;
class GameserverMessageCloseChannel;
class GameserverMessageMessage;
class GameserverMessageNpcTalkParters;
class GameserverMessageOpenChannel;
class GameserverMessageOpenOwnChannel;
class GameserverMessagePrivateChannel;
class GameserverMessageTalk;
}
}
}

namespace tibia {
namespace analysers {
class TItemPriceStorage;
}
namespace config {
class TClientOptions;
}
namespace effects {
class TEffectStorage;
}
namespace game {
class IGameSession;
}
namespace chat {

class TChatChannelStorage;
class TChatStorage;
class TTextStorage;

/// The ignore and white lists (CIP: chat::TWhiteBlacklist, vtable slots
/// 12-36). Both lists are kept sorted by lower-case name; only permanent
/// entries are stored, in the client options' white/blacklist options. The
/// flags are not stored: blacklist and whitelist start active, the rest off.
class TWhiteBlacklist final : public cip::tibia::chat::TWhiteBlacklist
{
    Q_OBJECT
public:
    struct Entry
    {
        QString name;
        bool permanently = false;
    };
    using Entries = std::vector<Entry>;

    /// Keeps the client options the lists load from and save to; the game
    /// client loads them right after.
    explicit TWhiteBlacklist(config::TClientOptions* pClientOptions);

    /// v12: allowVips looks names up in this session's VIP list.
    void setGameSession(const std::shared_ptr<game::IGameSession>& GameSession) { m_gameSession = GameSession; }
    /// v13: a name already listed is replaced.
    void addToBlacklist(const QString& name, bool permanently);
    /// v14.
    void removeFromBlacklist(const QString& name);
    /// v15.
    const Entries& blacklist() const { return m_blacklist; }
    /// v16.
    void addToWhitelist(const QString& name, bool permanently);
    /// v17.
    const Entries& whitelist() const { return m_whitelist; }
    /// v18.
    void setLists(const Entries& whitelist, const Entries& blacklist);
    /// v19: the stored permanent names.
    void loadFromOptions();
    /// v20.
    void saveToOptions() const;
    /// v21: a message from `name` is dropped (messageFiltered).
    bool isBlacklisted(const QString& name);
    /// v22: a yell from `name` is dropped (messageFiltered).
    bool filtersYell(const QString& name);
    /// v23: a private message from `name` is dropped (messageFiltered).
    bool filtersPrivateMessage(const QString& name);
    /// v24.
    bool isOnBlacklist(const QString& name) const;
    /// v25: the whitelist is active and has the name, or allows VIPs and
    /// the name is one.
    bool isWhitelisted(const QString& name) const;
    /// v26: message modes no list filters.
    static bool isExemptMode(int mode);
    /// v27 / v28.
    bool blacklistActive() const { return m_blacklistActive; }
    void setBlacklistActive(bool active) { m_blacklistActive = active; }
    /// v29 / v30.
    bool whitelistActive() const { return m_whitelistActive; }
    void setWhitelistActive(bool active) { m_whitelistActive = active; }
    /// v31 / v32.
    bool ignoreYelling() const { return m_ignoreYelling; }
    void setIgnoreYelling(bool ignore) { m_ignoreYelling = ignore; }
    /// v33 / v34.
    bool ignorePrivateMessages() const { return m_ignorePrivateMessages; }
    void setIgnorePrivateMessages(bool ignore) { m_ignorePrivateMessages = ignore; }
    /// v35 / v36.
    bool allowVips() const { return m_allowVips; }
    void setAllowVips(bool allow) { m_allowVips = allow; }

    /// The map's speech applies the same rules as the console, which reports
    /// the filtered message; these do not signal.
    bool blocksName(const QString& name) const;
    bool blocksYell(const QString& name) const;
    bool blocksPrivateMessage(const QString& name) const;

    bool isIgnored(const QString& name) const { return isOnBlacklist(name); }
    /// IGNORE_NAME / UNIGNORE_NAME.
    void ignore(const QString& name) { addToBlacklist(name, false); }
    void unignore(const QString& name) { removeFromBlacklist(name); }
    void setFlags(bool blacklistActive, bool whitelistActive, bool ignoreYelling, bool ignorePrivateMessages, bool allowVips);

private:
    static Entries::iterator findEntry(Entries& entries, const QString& name);
    static Entries::const_iterator findEntry(const Entries& entries, const QString& name);
    /// Replaces an entry of the same name, else appends.
    static void insertEntry(Entries& entries, const Entry& entry);
    static void sortEntries(Entries& entries);
    bool isVip(const QString& name) const;

    /// +0x10 (CipSoft holds the client's options shared; qtclient's client keeps them as a pointer).
    config::TClientOptions* m_pClientOptions;
    std::shared_ptr<game::IGameSession> m_gameSession;
    Entries m_blacklist;
    Entries m_whitelist;
    bool m_blacklistActive = true;
    bool m_whitelistActive = true;
    bool m_ignoreYelling = false;
    bool m_ignorePrivateMessages = false;
    bool m_allowVips = false;
};

/// The console side of the server's chat messages (CIP:
/// TChatProtocolMessageHandler, vtable): talk ,
/// text messages , channels (open, 
/// own channel, close, list, private,
/// events). The map side is TGameMessageHandler.
///
/// Each message also applies to the map (speech, numbers) and the game
/// session's notifies, which the console listens on.
class TChatProtocolMessageHandler final : public cip::tibia::chat::TChatProtocolMessageHandler
{
    Q_OBJECT
public:
    /// Reads the console options of `ClientOptions` (and again on their
    /// chatProtocolMessageHandlerOptionsChanged) and keeps the own name of
    /// `pPlayer` when the player is already known.
    TChatProtocolMessageHandler(TChatChannelStorage& storage, TChatStorage& chatStorage,
                                std::weak_ptr<::tibia::creatures::TCreature> pPlayer,
                                std::shared_ptr<config::TClientOptions> ClientOptions, QObject* parent = nullptr);
    ~TChatProtocolMessageHandler() override;
    /// CIP +0x20: the session's texts.
    void setTextStorage(TTextStorage* textStorage) { m_textStorage = textStorage; }
    /// CIP +0x10: the session's numerical effects.
    void setEffectStorage(effects::TEffectStorage* effects) { m_effects = effects; }
    /// The session's item prices the loot lines are coloured with.
    void setItemPriceStorage(analysers::TItemPriceStorage* itemPrices) { m_itemPrices = itemPrices; }
    /// CIP +0x98: the client's ignore and white lists (null filters nothing).
    void setWhiteBlacklist(TWhiteBlacklist* whiteBlacklist) { m_whiteBlacklist = whiteBlacklist; }
    TWhiteBlacklist* whiteBlacklist() const { return m_whiteBlacklist; }
    /// CIP slots (protobuf args; empty layouts → classic notify remains live apply).
    void handleTalkMessage(const ::tibia::protobuf::protocol::GameserverMessageTalk& TalkMessage);
    void handleMessageMessage(const ::tibia::protobuf::protocol::GameserverMessageMessage& MessageMessage);
    void handleOpenChannelMessage(const ::tibia::protobuf::protocol::GameserverMessageOpenChannel& OpenChannelMessage);
    void handleOpenOwnChannelMessage(const ::tibia::protobuf::protocol::GameserverMessageOpenOwnChannel& OpenChannelMessage);
    void handleCloseChannelMessage(const ::tibia::protobuf::protocol::GameserverMessageCloseChannel& CloseChannelMessage);
    void handleChannelsMessage(const ::tibia::protobuf::protocol::GameserverMessageChannels& ChannelsMessage);
    void handlePrivateChannelMessage(const ::tibia::protobuf::protocol::GameserverMessagePrivateChannel& PrivateChannel);
    void handleChannelEventMessage(const ::tibia::protobuf::protocol::GameserverMessageChannelEvent& ChannelEvent);
    void handleNpcTalkPartersMessage(const ::tibia::protobuf::protocol::GameserverMessageNpcTalkParters& Message);

public Q_SLOTS:
    /// CIP: reads the console and game window message options.
    void onChatProtocolMessageHandlerOptionsChanged() override;
    /// CIP moc slot (shared_ptr skipped from cip_gen) — own-name for filter/sound.
    void onPlayerCreatureAddedToCreatureStorage(std::weak_ptr<::tibia::creatures::TCreature> pPlayer);

Q_SIGNALS:
    /// A private tab opened for an incoming message.
    void privateChannelOpened(const QString& name);
    /// The channels the open-channel dialog offers.
    void currentlyAvailableChannels(const std::vector<TChatChannelIdentifier>& ChannelList);
    /// CIP moc signal (shared_ptr arg skipped from cip_gen); qtclient name parity.

private:
    /// Local Chat: yells upper case (CIP volume 2).
    void addLocalChatEntry(const QString& name, int level, bool traded, uint32_t statementId, int volume, const QColor& color,
                           const QString& text);
    /// A private message; opens its tab first when new private messages
    /// open one.
    void addPrivateChatEntry(const QString& name, int level, bool traded, uint32_t statementId, const QString& text,
                             const QColor& color);
    /// The speech over the creature, when the game window shows messages.
    void showCreatureSpeech(const QString& name, int mode, const QString& text, const worldmap::TWorldMapCoordinate& position);
    /// The loot message on the map and in the loot or server log channel.
    void handleLootMessageForChannelAndStatusMessage(const QString& text);
    /// Whether the console options hide this mode's server log line.
    bool consoleFilters(int mode) const;
    /// .
    bool isOwnName(const QString& name) const;

    TChatChannelStorage& m_storage;
    /// CIP +0x40: the NPC conversation's partners and keyword buttons.
    TChatStorage& m_chatStorage;
    TTextStorage* m_textStorage = nullptr;
    effects::TEffectStorage* m_effects = nullptr;
    TWhiteBlacklist* m_whiteBlacklist = nullptr;
    analysers::TItemPriceStorage* m_itemPrices = nullptr;
    /// CIP +0x70: the client's options.
    std::shared_ptr<config::TClientOptions> m_clientOptions;

    /// Read from the options by the constructor.
    bool m_showEventMessages = true;
    bool m_showInfoMessages = true;
    bool m_showStatusMessagesOwn = true;
    bool m_showStatusMessagesOfOthers = true;
    bool m_showJoinLeaveMessages = true;
    bool m_openPrivateMessagesInNewTab = false;
    bool m_showOwnSpells = true;
    bool m_showOthersSpells = true;
    /// The game window options (CIP +0x80, +0x83..+0x8a).
    bool m_showTextualEffects = true;
    bool m_showMessages = true;
    bool m_showPrivateMessages = true;
    bool m_showBoostedCreatureMessages = true;
    bool m_showOfflineTrainingMessages = true;
    bool m_showStoreMessages = true;
    bool m_showPotionMessages = true;
    bool m_showHotkeyUsageMessages = true;
    bool m_showLootMessages = true;
    /// CIP +0x94: the colorizeLootStyle option (nonzero → loot lines in white).
    int m_colorizeLootStyle = 0;
};

}
}
