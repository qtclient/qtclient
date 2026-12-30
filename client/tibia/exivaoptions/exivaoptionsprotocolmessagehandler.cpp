#include "exivaoptions/exivaoptionsprotocolmessagehandler.h"

#include "input/gameaction.h"


#include <protocol.pb.h>

#include <string>
#include <utility>

namespace tibia::exivaoptions {

namespace {

TExivaOptionsStorage::Names names(const google::protobuf::RepeatedPtrField<std::string>& strings)
{
    TExivaOptionsStorage::Names result;
    for (const std::string& name : strings)
        result.insert(QString::fromStdString(name));
    return result;
}

void addNames(google::protobuf::RepeatedPtrField<std::string>* field, const std::vector<QString>& names)
{
    for (const QString& name : names)
        field->Add(name.toStdString());
}

}

TExivaOptionsProtocolMessageHandler::TExivaOptionsProtocolMessageHandler(std::shared_ptr<TExivaOptionsStorage> storage)
    : m_storage(std::move(storage))
{
}

void TExivaOptionsProtocolMessageHandler::handleExivaSuppressedMessage(const ::tibia::protobuf::protocol::GameserverMessageExivaSuppressed&)
{
    Q_EMIT publishGameAction(input::makeGameAction(input::EGameAction::EXIVA_WAS_SUPPRESSED));
}

void TExivaOptionsProtocolMessageHandler::handleUpdateExivaOptionsMessage(const ::tibia::protobuf::protocol::GameserverMessageUpdateExivaOptions& message)
{
    TExivaOptionsStorage* storage = m_storage.get();
    if (!storage)
        return;
    const auto& options = message.options();
    storage->setAllowEveryone(options.allow_all());
    storage->setAllowedGroups(options.allow_own_guild(), options.allow_own_party(), options.allow_vip_list(),
                              options.allow_character_whitelist(), options.allow_guild_whitelist());
    storage->addToCharacterWhitelist(names(options.characters()));
    storage->removeFromCharacterWhitelist(names(options.removed_characters()));
    storage->addToGuildWhitelist(names(options.guilds()));
    storage->removeFromGuildWhitelist(names(options.removed_guilds()));
}

void TExivaOptionsProtocolMessageHandler::setExivaOptions(const TExivaOptionsStorage::Options& options, const WhitelistChanges& changes)
{
    ::tibia::protobuf::protocol::GameclientMessageUpdateExivaOptions message;
    auto* update = message.mutable_options();
    update->set_allow_all(options.allowAll);
    update->set_allow_own_guild(options.allowOwnGuild);
    update->set_allow_own_party(options.allowOwnParty);
    update->set_allow_vip_list(options.allowVipList);
    update->set_allow_character_whitelist(options.allowPlayerWhitelist);
    update->set_allow_guild_whitelist(options.allowGuildWhitelist);
    addNames(update->mutable_characters(), changes.addedCharacters);
    addNames(update->mutable_removed_characters(), changes.removedCharacters);
    addNames(update->mutable_guilds(), changes.addedGuilds);
    addNames(update->mutable_removed_guilds(), changes.removedGuilds);
    Q_EMIT sendSetExivaOptions(message);
}

}
