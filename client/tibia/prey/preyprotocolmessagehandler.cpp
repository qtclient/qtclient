#include "prey/preyprotocolmessagehandler.h"
#include "game/resourcetype.h"

#include "appearances/outfitlook.h"
#include "creatures/creatureprotocolapply.h"
#include "prey/preystorage.h"


#include <protocol.pb.h>

#include <stdexcept>
#include <utility>

namespace tibia::prey {

namespace {

/// A prey slot's state in the prey data message.
enum class EPreySlotState : uint32_t {
    Locked = 0,
    Inactive = 1,
    Active = 2,
    Selection = 3,
    ChangeMonster = 4,
    ListSelection = 5,
    WildcardSelection = 6,
};

/// A PreyAction of one slot.
::tibia::protobuf::protocol::GameclientMessagePreyAction preyActionMessage(const int preyId, const uint32_t action)
{
    ::tibia::protobuf::protocol::GameclientMessagePreyAction message;
    message.set_slot(static_cast<uint32_t>(preyId));
    message.set_action(action);
    return message;
}

/// A monster is its name and its outfit.
TPreyMonster preyMonster(const ::tibia::protobuf::protocol::NameAndOutfit& monster)
{
    const appearances::TOutfitLook outfit = creatures::outfitFromProtocol(monster.outfit(), nullptr);
    return { .name = QString::fromStdString(monster.name()),
             .outfitId = outfit.typeId,
             .head = outfit.colors.head,
             .torso = outfit.colors.body,
             .legs = outfit.colors.legs,
             .detail = outfit.colors.feet,
             .firstAddOn = (outfit.addons & 1) != 0,
             .secondAddOn = (outfit.addons & 2) != 0 };
}

}

TPreyProtocolMessageHandler::TPreyProtocolMessageHandler(std::shared_ptr<TPreyStorage> preyStorage)
    : m_preyStorage(std::move(preyStorage))
{
}

void TPreyProtocolMessageHandler::requestListReroll(const int preyId)
{
    Q_EMIT sendPreyAction(preyActionMessage(preyId, 0));
}

void TPreyProtocolMessageHandler::requestBonusReroll(const int preyId)
{
    Q_EMIT sendPreyAction(preyActionMessage(preyId, 1));
}

void TPreyProtocolMessageHandler::selectMonsterFromList(const int preyId, const int index)
{
    auto message = preyActionMessage(preyId, 2);
    message.set_index(static_cast<uint32_t>(index));
    Q_EMIT sendPreyAction(message);
}

void TPreyProtocolMessageHandler::requestFreezeAndShowBestiaryMonsters(const int preyId)
{
    Q_EMIT sendPreyAction(preyActionMessage(preyId, 3));
}

void TPreyProtocolMessageHandler::selectMonsterFromBestiary(const int preyId, const int raceId)
{
    auto message = preyActionMessage(preyId, 4);
    message.set_race_id(static_cast<uint32_t>(raceId));
    Q_EMIT sendPreyAction(message);
}

void TPreyProtocolMessageHandler::setAutomaticExtendType(const int preyId, const int option)
{
    if (static_cast<unsigned>(option) >= 3)
        throw std::invalid_argument("Invalid enum value");
    auto message = preyActionMessage(preyId, 5);
    message.set_automatic_extend_type(static_cast<uint32_t>(option));
    Q_EMIT sendPreyAction(message);
}

void TPreyProtocolMessageHandler::handlePreyTimeLeftMessage(const ::tibia::protobuf::protocol::GameserverMessagePreyTimeLeft& message)
{
    m_preyStorage->setSlotTimeLeft(static_cast<int>(message.slot()), static_cast<int>(message.time_left()));
}

void TPreyProtocolMessageHandler::handlePreyDataMessage(const ::tibia::protobuf::protocol::GameserverMessagePreyData& m)
{
    const int preyId = static_cast<int>(m.slot());
    // Every state carries the next free list reroll (seconds from now) and the
    // automatic extension option.
    m_preyStorage->setSlotNextFreeListReroll(preyId, static_cast<qint64>(m.next_free_reroll()));
    m_preyStorage->setSlotAutomaticExtendType(preyId, static_cast<int>(static_cast<uint8_t>(m.option())));
    const TPreyBonus bonus{ .type = static_cast<int>(static_cast<uint8_t>(m.bonus_type())),
                            .value = static_cast<int>(static_cast<uint16_t>(m.bonus_value())),
                            .grade = static_cast<int>(static_cast<uint8_t>(m.bonus_grade())) };
    QList<TPreyMonster> monsters;
    for (const auto& monster : m.monsters())
        monsters.append(preyMonster(monster));
    QList<uint16_t> races;
    for (const uint32_t race : m.race_ids())
        races.append(static_cast<uint16_t>(race));
    switch (static_cast<EPreySlotState>(m.state())) {
    case EPreySlotState::Locked:
        m_preyStorage->setSlotLocked(preyId, static_cast<int>(m.unlock_state()));
        break;
    case EPreySlotState::Inactive:
        m_preyStorage->setSlotInactive(preyId);
        break;
    case EPreySlotState::Active:
        // The active monster is the first one; the time left is set after the state.
        if (!monsters.isEmpty())
            m_preyStorage->setSlotActive(preyId, bonus, monsters.front());
        m_preyStorage->setSlotTimeLeft(preyId, static_cast<int>(m.time_left()));
        break;
    case EPreySlotState::Selection:
        m_preyStorage->setSlotSelection(preyId, std::move(monsters));
        break;
    case EPreySlotState::ChangeMonster:
        m_preyStorage->setSlotSelectionChangeMonster(preyId, bonus, std::move(monsters));
        break;
    case EPreySlotState::ListSelection:
        m_preyStorage->setSlotListSelection(preyId, std::move(races));
        break;
    case EPreySlotState::WildcardSelection:
        m_preyStorage->setSlotWildcardSelection(preyId, bonus, std::move(races));
        break;
    default:
        break;
    }
}

void TPreyProtocolMessageHandler::handleShowMessageDialogMessage(const ::tibia::protobuf::protocol::GameserverMessageShowMessageDialog& message)
{
    if ((message.dialog_type() & ~1u) == 0x14)
        Q_EMIT requestShowMessageDialog(QString::fromStdString(message.message()));
}

void TPreyProtocolMessageHandler::handleResourceBalanceMessage(const ::tibia::protobuf::protocol::GameserverMessageResourceBalance& message)
{
    if (message.resource_type() != tibia::game::PreyWildcards)
        return;
    m_preyStorage->setPreyWildcards(static_cast<int>(message.value()));
}

void TPreyProtocolMessageHandler::handlePreyPricesMessage(const ::tibia::protobuf::protocol::GameserverMessagePreyPrices& message)
{
    m_preyStorage->setPrices(static_cast<int>(message.reroll_price()), static_cast<int>(static_cast<uint8_t>(message.wildcard_price())),
                             static_cast<int>(static_cast<uint8_t>(message.selection_price())));
}

}
