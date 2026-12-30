#include "selectobjectamountdialogcontroller.h"
#include "worldmap/coordinates.h"
#include "game/currentgamesession.h"

#include "appearances/appearanceinstance.h"
#include "container/containerciptypes.h"
#include "container/qmlitemslotdata.h"
#include "game/gamesessionbase.h"
#include "input/gameaction.h"
#include "worldmap/worldmapfield.h"
#include "worldmap/worldmapstorage.h"

#include <tibia/appearances/appearancetype.h>

#include <algorithm>

namespace tibia::gamewindow {

namespace {

using A = input::EGameAction;

int storageSlotCount(const worldmap::TWorldMapCoordinate& position, const int stackPosition)
{
    if (position.x != UINT16_MAX) {
        const game::TGameSessionBase* session = tibia::game::currentGameSession();
        if (worldmap::TWorldMapStorage* storage = session ? session->worldMapStorage().get() : nullptr) {
            if (worldmap::TWorldMapField* field = storage->fieldAt(position)) {
                if (const appearances::TAppearanceInstancePtr appearance = field->appearanceAt(stackPosition)) {
                    if (const auto* object =
                            dynamic_cast<const appearances::TObjectAppearanceInstance*>(appearance.get())) {
                        if (TAppearanceType* type = object->thingType(); type && type->isStackable())
                            return std::max<int>(1, object->count());
                    }
                }
            }
        }
        return 1;
    }
    if (position.y & 0x40) {
        container::TContainerStorage* storage = tibia::game::currentContainerStorage();
        if (!storage)
            return 1;
        const container::TStoredContainer* row = storage->containerAt(position.y & 0x3F);
        if (!row)
            return 1;
        const container::TInventorySlot slot =
            storage->slotAt(row->id(), static_cast<int>(row->firstIndex()) + std::max(0, stackPosition));
        return slot.stackable ? std::max<int>(1, slot.count) : 1;
    }
    container::TInventoryContainer* inventory = tibia::game::currentInventoryContainer();
    if (!inventory)
        return 1;
    const container::TInventorySlot& slot = inventory->slotAt(position.y);
    return slot.stackable ? std::max<int>(1, slot.count) : 1;
}

}

using A = input::EGameAction;

TSelectObjectAmountDialogController::TSelectObjectAmountDialogController(QQmlEngine* Engine, QQuickItem* DialogParentItem, QObject* parent)
    : TDialogController(QStringLiteral("SelectObjectAmountDialog.qml"), Engine, DialogParentItem, parent)
{
    m_gameActions.on(A::SHOW_SPLIT_STACK_DIALOG, [this](const input::IGameAction& action) { return handleSplitStack(action); });
    m_gameActions.on(A::STASH_OPEN_STOW_STACK_DIALOG, [this](const input::IGameAction& action) { return handleStash(action); });
    m_gameActions.on(A::STASH_OPEN_RETRIEVE_DIALOG, [this](const input::IGameAction& action) { return handleStash(action); });
}

TSelectObjectAmountDialogController::~TSelectObjectAmountDialogController()
{
}

bool TSelectObjectAmountDialogController::handleSplitStack(const input::IGameAction& action)
{
    const auto* split = input::gameActionAs<input::TGameActionShowSplitStackDialog>(&action);
    const input::TMoveObjectPtr move = split ? split->moveObject() : nullptr;
    if (!move)
        return false;
    // Without an amount to pick the move goes as it is. Creatures use wire id
    // A creature: never a stackable item amount.
    const int count = !move->objectClientId() || input::creatureOfObject(move->context())
        ? 1
        : move->amount() > 0 ? move->amount() : storageSlotCount(move->position(), move->stackPosition());
    if (count <= 1) {
        Q_EMIT publishGameAction(move);
        return false;
    }
    m_inner = move;
    open(static_cast<int>(move->objectClientId()), static_cast<uint>(count));
    return true;
}

bool TSelectObjectAmountDialogController::handleStash(const input::IGameAction& action)
{
    input::IGameActionPtr inner;
    int typeId = 0;
    int amount = 0;
    if (const auto* retrieve = input::gameActionAs<input::TGameActionStashOpenRetrieveDialog>(&action)) {
        if (!retrieve->retrieve())
            return false;
        inner = retrieve->retrieve();
        typeId = retrieve->retrieve()->typeId();
        amount = retrieve->retrieve()->amount();
    } else if (const auto* stow = input::gameActionAs<input::TGameActionStashOpenStowStackDialog>(&action)) {
        if (!stow->stowStack() || !stow->stowStack()->objectClientId())
            return false;
        inner = stow->stowStack();
        typeId = static_cast<int>(stow->stowStack()->objectClientId());
        amount = stow->stowStack()->amount();
    } else {
        return false;
    }
    if (amount == 1) {
        Q_EMIT publishGameAction(inner);
        return true;
    }
    if (amount > 1) {
        m_inner = inner;
        open(typeId, static_cast<uint>(amount));
    }
    return true;
}

void TSelectObjectAmountDialogController::open(const int typeId, const uint count)
{
    dialog()->destroy();
    if (m_slot)
        m_slot->deleteLater();
    m_slot = new container::TQMLItemSlotData(typeId, count, {}, this);
    m_slotData = m_slot;
    m_maxAmount = count;
    // CIP.
    const A type = m_inner ? m_inner->gameActionType() : A::MOVE_OBJECT;
    const char* caption = type == A::STASH_STOW_STACK ? "selectamount_stow_caption"
                          : type == A::STASH_RETRIEVE ? "selectamount_retrieve_caption"
                                                      : "selectamount_move_caption";
    const char* verb = type == A::STASH_STOW_STACK ? "selectamount_stow" : type == A::STASH_RETRIEVE ? "selectamount_retrieve" : "selectamount_move";
    m_caption = qtTrId(caption);
    m_message = qtTrId("selectamount_set_desired_number").arg(qtTrId(verb));
    dialog()->create();
    dialog()->show();
}

void TSelectObjectAmountDialogController::okButtonClicked()
{
    if (m_inner && m_slot) {
        // The pending action takes the chosen amount and is published.
        const uint amount = m_slot->count();
        bool publish = true;
        if (const auto* retrieve = input::gameActionAs<input::TGameActionStashRetrieve>(m_inner))
            retrieve->setAmount(amount);
        else if (const auto* stow = input::gameActionAs<input::TGameActionStashStowStack>(m_inner))
            stow->setAmount(static_cast<uint8_t>(amount));
        else if (const auto* move = input::gameActionAs<input::TGameActionMoveObject>(m_inner))
            move->setAmount(static_cast<uint8_t>(amount));
        else
            publish = false;
        if (publish)
            Q_EMIT publishGameAction(m_inner);
    }
    finish();
}

void TSelectObjectAmountDialogController::cancelButtonClicked()
{
    finish();
}

void TSelectObjectAmountDialogController::closeDialog()
{
    finish();
}

void TSelectObjectAmountDialogController::setCurrentAmount(const uint amount)
{
    if (m_slot)
        m_slot->setCount(amount);
}

void TSelectObjectAmountDialogController::connectToGameSession(const std::shared_ptr<game::IGameSession>& GameSession)
{
    finish();
    m_gameSessionConnections.disconnectAll();
    m_gameSession = GameSession;
    if (!m_gameSession)
        return;
    const auto* session = dynamic_cast<const game::TGameSessionBase*>(m_gameSession.get());
    if (container::TContainerProtocolMessageHandler* handler = session ? session->containerProtocolMessageHandler().get() : nullptr)
        m_gameSessionConnections.add(connect(handler, &container::TContainerProtocolMessageHandler::requestCloseStashDialog, this,
                                             &TSelectObjectAmountDialogController::onStashNoLongerAvailable));
}

void TSelectObjectAmountDialogController::onStashNoLongerAvailable()
{
    if (!m_inner)
        return;
    if (m_inner->gameActionType() != A::STASH_RETRIEVE && m_inner->gameActionType() != A::STASH_STOW_STACK)
        return;
    finish();
}

void TSelectObjectAmountDialogController::finish()
{
    dialog()->close();
    m_inner.reset();
    m_slotData = nullptr;
    if (m_slot) {
        m_slot->deleteLater();
        m_slot = nullptr;
    }
}

}
