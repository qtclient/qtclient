#include "playerinventoryandstatuscontroller.h"

#include "worldmap/coordinates.h"
#include "config/clientoptions.h"
#include "container/containerciptypes.h"
#include "container/containergameactionprovider.h"
#include "container/containerslotinformation.h"
#include "game/blessingsprotocolmessagehandler.h"
#include "game/gamesessionbase.h"
#include "gamewindow/contextmenucontroller.h"
#include "gamewindow/draganddropcontroller.h"
#include "gamewindow/mousecursorcontroller.h"
#include "input/gameaction.h"
#include "input/genericobjectgameactionprovider.h"
#include "worldmap/worldmapgameactionprovider.h"

#include <tibia/appearances/appearancetype.h>
#include "game/playerdata.h"

#include <QGuiApplication>
#include <QQmlEngine>
#include <QStringList>
#include <QQuickItem>
#include <tibia/game/gamenotify.h>
#include <tibia/game/tgamenotify.h>
#include <utility>
#include <protocol.pb.h>

namespace tibia::gamewindow {

namespace {

using A = input::EGameAction;

constexpr int ContainerContext = input::TGameActionMapper::ContainerContext;

/// CIP (DAT_1022d037c): a click's candidates, in context-menu order.
constexpr A ClickActionTypes[] = {
    A::LOOK, A::INSPECT_OBJECT, A::OPEN_CYCLOPEDIA, A::OPEN_WEAPON_PROFICIENCY_DIALOG, A::USE, A::USE_WITH, A::OPEN_IN_NEW_WINDOW,
    A::CONTEXT_MENU, A::CONTEXT_MENU_SEPARATOR, A::TRADE_ITEM, A::MARKET_BROWSE, A::SMART_CLICK, A::CONTEXT_MENU_SEPARATOR,
    A::OPEN_MANAGE_LOOT_CONTAINER, A::LOOT_ADD_TO_BLACKWHITELIST, A::LOOT_REMOVE_FROM_BLACKWHITELIST, A::CONTEXT_MENU_SEPARATOR,
    A::STASH_OPEN_STOW_STACK_DIALOG, A::STASH_STOW_CONTAINER_CONTENT, A::CONTEXT_MENU_SEPARATOR, A::GET_TEXT_FOR_REPORT,
};

/// The store inbox's slot.
constexpr int StoreInboxSlot = 11;
constexpr int RightHandSlot = 5;
constexpr int LeftHandSlot = 6;

/// The slots' background images, by slot id (0 and the store inbox have none).
const char* const SlotBackgrounds[] = {
    nullptr,
    "/images/inventory-head.png",
    "/images/inventory-neck.png",
    "/images/inventory-back.png",
    "/images/inventory-torso.png",
    "/images/inventory-right-hand.png",
    "/images/inventory-left-hand.png",
    "/images/inventory-legs.png",
    "/images/inventory-feet.png",
    "/images/inventory-finger.png",
    "/images/inventory-hip.png",
};

/// The blessings' bits, lowest first (CIP: TBlessingsStorage names).
const char* const BlessingNames[] = {
    "blessing_adventurers_blessing", "blessing_twist_of_fate",      "blessing_wisdom_of_solitude",
    "blessing_spark_of_the_phoenix", "blessing_fire_of_the_suns",   "blessing_spritual_shielding",
    "blessing_embrace_of_tibia",     "blessing_heart_of_the_mountain", "blessing_blood_of_the_mountain",
};

/// The blessing button's colour for the server's visual state, from 1.
const char* const BlessingColors[] = { "grey", "gold", "green" };

container::TInventorySlot slotAppearance(const game::TGameSessionBase* session, const int slotId)
{
    if (const std::shared_ptr<container::TInventoryContainer> inventory = session ? session->inventoryContainer() : nullptr)
        return inventory->slotAt(slotId);
    return {};
}

input::IGameActionPtr firstOfType(const input::TGameActionList& actions, const A type)
{
    for (const input::IGameActionPtr& action : actions) {
        if (action->gameActionType() == type)
            return action;
    }
    return nullptr;
}

}

TPlayerInventoryAndStatusController::TPlayerInventoryAndStatusController(
    config::TClientOptions* ClientOptions, std::shared_ptr<input::TGameActionMapper> GameActionMapper, QObject* parent)
    : TSidebarPanelController(parent)
    , m_states(config::SpecialConditionsFilter::Bar)
    , m_pClientOptions(ClientOptions)
    , m_pGameActionMapper(std::move(GameActionMapper))
{
    m_playerStates = m_states.model();
    m_showPlayerStatesInBar = m_states.options().showInBar;
    connect(&m_states, &game::TPlayerStatesTracker::optionsChanged, this,
            [this] { setShowPlayerStatesInBar(m_states.options().showInBar); });
    m_blessingButtonColor = QString::fromLatin1(BlessingColors[0]);
    for (int i = 0; i < SlotCount; ++i) {
        auto* slot = new container::TContainerSlotQmlInformation(this);
        slot->assign({ .slotId = static_cast<uint>(i) });
        if (SlotBackgrounds[i])
            slot->setBackgroundImage(QString::fromLatin1(SlotBackgrounds[i]));
        m_slots[i] = slot;
    }
    readExpireOptions();

    onPlayerDataChanged();
    onInventoryChanged();
    connect(tibia::game::TGameNotify::instance(), &tibia::game::TGameNotify::gameStarted, this, [this]() {
        refreshExpertMode();
    });
    connect(tibia::game::TGameNotify::instance(), &tibia::game::TGameNotify::gameEnded, this, [this]() {
        m_hoveredSlot = -1;
        onInventoryChanged();
        Q_EMIT gamesessionDisconnected();
    });

    if (m_pClientOptions) {
        connect(m_pClientOptions, &config::TClientOptions::optionChanged, this, [this](const config::EClientOption id) {
            if (id == config::EClientOption::showExpireInInventory || id == config::EClientOption::showExpireWhenUnused)
                onInventoryOptionsChanged();
            if (id == config::EClientOption::autoChaseEnabled)
                m_autoChaseEnabled = m_pClientOptions->boolOption(id);
        });
        m_autoChaseEnabled = m_pClientOptions->boolOption(config::EClientOption::autoChaseEnabled);
    }

    m_gameActions.on(A::SET_PVP_MODE, [this](const input::IGameAction& action) { return handleTacticsAction(action); });
    m_gameActions.on(A::SET_CHASE_OPPONENTS, [this](const input::IGameAction& action) { return handleTacticsAction(action); });
    m_gameActions.on(A::TOGGLE_CHASE_OPPONENTS, [this](const input::IGameAction& action) { return handleTacticsAction(action); });
    m_gameActions.on(A::TOGGLE_SECURE_MODE, [this](const input::IGameAction& action) { return handleTacticsAction(action); });
    m_gameActions.on(A::SET_SECURE_MODE, [this](const input::IGameAction& action) { return handleTacticsAction(action); });
    m_gameActions.on(A::SHOW_INVENTORY_CAPACITY_WARNING, [this](const input::IGameAction&) {
        const game::TGameSessionBase* session = gameSession();
        if (session && session->isOnline() && session->playerData() && !session->playerData()->hasReachedMain())
            Q_EMIT showCapacityWarning();
        return true;
    });
    // CIP handleGameAction case 0x94: walking turns chasing off
    // unless auto chase is enabled.
    m_gameActions.on(A::APPLY_AUTOCHASE_SETTING, [this](const input::IGameAction&) {
        if (!m_autoChaseEnabled && m_chaseEnabled)
            onChaseModeChangeRequested(false);
        return true;
    });
}

TPlayerInventoryAndStatusController::~TPlayerInventoryAndStatusController()
{
    // qtclient: the item (which shows this controller's slot objects) goes while the controller is whole.
    if (QQuickItem* const item = panelItem())
        disconnect(item, nullptr, this, nullptr);
    releasePanelItem();
}

void TPlayerInventoryAndStatusController::connectToGameSession(const std::shared_ptr<game::IGameSession>& GameSession)
{
    m_gameSessionConnections.disconnectAll();
    m_gameSession = GameSession;
    if (const game::TGameSessionBase* session = gameSession()) {
        if (game::TPlayerData* player = session->playerData().get())
            m_gameSessionConnections.add(connect(player, &game::TPlayerData::playerDataChanged, this,
                                                 &TPlayerInventoryAndStatusController::onPlayerDataChanged));
        if (const std::shared_ptr<container::TInventoryContainer> inventory = session->inventoryContainer())
            m_gameSessionConnections.add(connect(inventory.get(), &container::TInventoryContainer::inventoryChanged, this,
                                                 &TPlayerInventoryAndStatusController::onInventoryChanged));
    }
    onPlayerDataChanged();
    onInventoryChanged();
}

const game::TGameSessionBase* TPlayerInventoryAndStatusController::gameSession() const
{
    return dynamic_cast<const game::TGameSessionBase*>(m_gameSession.get());
}

void TPlayerInventoryAndStatusController::setPanelItem(QQuickItem* PanelItem)
{
    TSidebarPanelController::setPanelItem(PanelItem);
    QQuickItem* const panel = PanelItem;
    connect(panel, SIGNAL(slotClicked(int, int, int)), this, SLOT(onSlotClicked(int, int, int)));
    connect(panel, SIGNAL(slotEntered(int)), this, SLOT(onSlotEntered(int)));
    connect(panel, SIGNAL(slotExited(int)), this, SLOT(onSlotExited(int)));
    connect(panel, SIGNAL(slotStartDrag(int, QObject*)), this, SLOT(onSlotStartDrag(int, QObject*)));
    connect(panel, SIGNAL(slotDragDropped(int)), this, SLOT(onSlotDragDropped(int)));
    connect(panel, SIGNAL(slotTargetSelected(int)), this, SLOT(onSlotTargetSelected(int)));
    connect(panel, SIGNAL(stopClicked()), this, SLOT(onStopButtonClicked()));
    QVariantList model;
    for (container::TContainerSlotQmlInformation* slot : m_slots)
        model.append(QVariant::fromValue<QObject*>(slot));
    panel->setProperty("inventoryContainerSlotsModel", model);
}

void TPlayerInventoryAndStatusController::setSidebarOptions(config::TSidebarOptions* options)
{
    m_options = options;
    if (!options)
        return;
    specialConditionsOptionsChanged();
    onInventoryChanged();
    refreshSoul();
    refreshCapacity();
    refreshBlessings();
    refreshExpertMode();
    refreshTactics();
    applyPlayerTacticsAndInventorySizeFromOptions();
}

bool TPlayerInventoryAndStatusController::inventoryMinimized() const
{
    return m_options && m_options->sidebarPanelsOptions().minimizeInventory;
}

void TPlayerInventoryAndStatusController::setInventoryMinimized(const bool minimized)
{
    if (!m_options || m_options->sidebarPanelsOptions().minimizeInventory == minimized)
        return;
    config::SidebarPanelsOptions panels = m_options->sidebarPanelsOptions();
    panels.minimizeInventory = minimized;
    m_options->setSidebarPanelsOptions(panels);
    Q_EMIT inventoryMinimizedChanged();
}

void TPlayerInventoryAndStatusController::applyPlayerTacticsAndInventorySizeFromOptions()
{
    if (m_options)
        m_chaseEnabled = m_options->sidebarPanelsOptions().chaseModeEnabled;
    Q_EMIT inventoryMinimizedChanged();
    Q_EMIT chaseModeChanged();
    // CIP's login carries the tactics; CIP's server keeps its own until told.
    const game::TGameSessionBase* session = gameSession();
    const game::TPlayerData* player = session ? session->playerData().get() : nullptr;
    if (session && session->isOnline() && player && m_chaseEnabled != player->chaseOpponents())
        publishTactics();
}

void TPlayerInventoryAndStatusController::specialConditionsOptionsChanged()
{
    m_states.reloadOptions();
    setShowPlayerStatesInBar(m_states.options().showInBar);
}

void TPlayerInventoryAndStatusController::setShowPlayerStatesInBar(const bool show)
{
    if (show == m_showPlayerStatesInBar)
        return;
    m_showPlayerStatesInBar = show;
    Q_EMIT showPlayerStatesInBarChanged();
}

input::TGameActionList TPlayerInventoryAndStatusController::slotActions(const int slotId) const
{
    const game::TGameSessionBase* session = gameSession();
    const std::shared_ptr<container::TContainerGameActionProvider> provider =
        session ? session->containerGameActionProvider() : nullptr;
    return provider ? provider->inventorySlotActions(slotAppearance(session, slotId), slotId) : input::TGameActionList{};
}

void TPlayerInventoryAndStatusController::refreshSlot(const int slotId)
{
    if (slotId < 0 || slotId >= SlotCount)
        return;
    const game::TGameSessionBase* session = gameSession();
    const std::shared_ptr<container::TContainerRenderProvider> provider = session ? session->containerRenderProvider() : nullptr;
    if (!provider)
        return;
    m_slots[slotId]->assign(provider->inventorySlotInfo(slotId, m_showExpire, m_showExpireWhenUnused));
}

void TPlayerInventoryAndStatusController::onInventoryChanged()
{
    for (int i = 0; i < SlotCount; ++i)
        refreshSlot(i);
    refreshDualWielding();
}

void TPlayerInventoryAndStatusController::refreshClocks()
{
    if (!m_showExpire)
        return;
    for (container::TContainerSlotQmlInformation* slot : m_slots) {
        if (!slot->hasClock())
            continue;
        slot->setText(container::slotText(slot->appearance(), m_showExpire, m_showExpireWhenUnused));
    }
}

void TPlayerInventoryAndStatusController::onInventoryOptionsChanged()
{
    readExpireOptions();
    onInventoryChanged();
}

void TPlayerInventoryAndStatusController::readExpireOptions()
{
    m_showExpire = !m_pClientOptions || m_pClientOptions->boolOption(config::EClientOption::showExpireInInventory);
    m_showExpireWhenUnused = m_pClientOptions && m_pClientOptions->boolOption(config::EClientOption::showExpireWhenUnused);
}

void TPlayerInventoryAndStatusController::onPlayerDataChanged()
{
    refreshSoul();
    refreshCapacity();
    refreshBlessings();
    refreshTactics();
    refreshExpertMode();
}

void TPlayerInventoryAndStatusController::refreshSoul()
{
    const game::TGameSessionBase* session = gameSession();
    const game::TPlayerData* player = session && session->isOnline() ? session->playerData().get() : nullptr;
    const int soul = player ? player->soul() : 0;
    if (soul == m_soulpoints)
        return;
    m_soulpoints = soul;
    Q_EMIT soulpointsChanged();
}

void TPlayerInventoryAndStatusController::refreshCapacity()
{
    const game::TGameSessionBase* session = gameSession();
    const game::TPlayerData* player = session && session->isOnline() ? session->playerData().get() : nullptr;
    const int capacity = player ? player->freeCapacity() : 0;
    // CIP: no capacity at all (the server's hundredths), not below one oz.
    const bool zero = player && player->freeCapacityHundredths() == 0;
    const bool boost = player && uint32_t(player->baseCapacity()) < player->totalCapacity();
    if (capacity == m_capacity && zero == m_hasZeroCapacity && boost == m_hasCapacityBoost)
        return;
    m_capacity = capacity;
    m_hasZeroCapacity = zero;
    m_hasCapacityBoost = boost;
    Q_EMIT capacityChanged();
}

void TPlayerInventoryAndStatusController::refreshBlessings()
{
    const game::TGameSessionBase* session = gameSession();
    const game::TPlayerData* player = session && session->isOnline() ? session->playerData().get() : nullptr;
    const uint blessings = player ? player->blessingMask() : 0;
    const int visualState = player ? player->blessVisualState() : 0;

    QStringList names;
    for (size_t bit = 0; bit < std::size(BlessingNames); ++bit) {
        if (blessings & (1u << bit))
            names.append(qtTrId(BlessingNames[bit]));
    }
    const QString tooltip =
        names.isEmpty() ? qtTrId("inventory_blessing_tooltip_empty") : qtTrId("inventory_blessing_tooltip").arg(names.join(QLatin1Char('\n')));
    const int colorIndex = visualState >= 1 && visualState <= static_cast<int>(std::size(BlessingColors)) ? visualState - 1 : 0;
    const QString color = QString::fromLatin1(BlessingColors[colorIndex]);
    const bool adventurers = (blessings & 1) != 0;
    if (tooltip == m_blessings && color == m_blessingButtonColor && adventurers == m_adventurersBlessing)
        return;
    m_blessings = tooltip;
    m_blessingButtonColor = color;
    m_adventurersBlessing = adventurers;
    Q_EMIT blessingChanged();
}

void TPlayerInventoryAndStatusController::refreshTactics()
{
    const game::TGameSessionBase* session = gameSession();
    const game::TPlayerData* player = session ? session->playerData().get() : nullptr;
    if (!player)
        return;
    const bool chase = player->chaseOpponents();
    const bool secure = player->secureMode();
    const int pvpMode = player->pvpMode();
    if (chase != m_chaseEnabled) {
        m_chaseEnabled = chase;
        Q_EMIT chaseModeChanged();
    }
    if (secure != m_secureModeEnabled) {
        m_secureModeEnabled = secure;
        Q_EMIT secureModeEnabledChanged();
    }
    if (pvpMode != m_pvpMode || m_pvpModeDove != (pvpMode == 0)) {
        m_pvpMode = pvpMode;
        m_pvpModeDove = pvpMode == 0;
        m_pvpModeWhiteHand = pvpMode == 1;
        m_pvpModeYellowHand = pvpMode == 2;
        m_pvpModeRedFist = pvpMode == 3;
        Q_EMIT pvpModeChanged();
    }
}

void TPlayerInventoryAndStatusController::refreshDualWielding()
{
    const game::TGameSessionBase* session = gameSession();
    const container::TInventorySlot left = slotAppearance(session, LeftHandSlot);
    const bool dualWield = !left.empty() && left.dualWield;
    const bool hasDualWielding = dualWield && slotAppearance(session, RightHandSlot).empty();
    const int objectId = dualWield ? static_cast<int>(left.typeId) : 0;
    if (hasDualWielding == m_hasDualWielding && objectId == m_dualWieldingObjectID)
        return;
    m_hasDualWielding = hasDualWielding;
    m_dualWieldingObjectID = objectId;
    Q_EMIT dualWieldingChanged();
}

void TPlayerInventoryAndStatusController::refreshExpertMode()
{
    const game::TGameSessionBase* session = gameSession();
    const bool expert = session && session->expertPvpMode();
    if (expert == m_exportModeButtonEnable)
        return;
    m_exportModeButtonEnable = expert;
    Q_EMIT exportModeButtonEnableChanged();
}

void TPlayerInventoryAndStatusController::publishTactics()
{
    Q_EMIT publishGameAction(std::make_shared<input::TGameActionSetTactics>(
        input::TGameActionSetTactics::TTactics{ m_chaseEnabled, m_secureModeEnabled, m_pvpMode }));
}

void TPlayerInventoryAndStatusController::onChaseModeChangeRequested(const bool chaseOpponents)
{
    if (chaseOpponents != m_chaseEnabled) {
        m_chaseEnabled = chaseOpponents;
        if (m_options) {
            config::SidebarPanelsOptions panels = m_options->sidebarPanelsOptions();
            panels.chaseModeEnabled = chaseOpponents;
            m_options->setSidebarPanelsOptions(panels);
        }
        Q_EMIT chaseModeChanged();
        publishTactics();
        return;
    }
    Q_EMIT chaseModeChanged();
}

void TPlayerInventoryAndStatusController::onToggleChaseMode()
{
    onChaseModeChangeRequested(!m_chaseEnabled);
}

void TPlayerInventoryAndStatusController::onSecureModeEnabledRequested(const bool secureModeEnabled)
{
    // Sent even when unchanged.
    m_secureModeEnabled = secureModeEnabled;
    Q_EMIT secureModeEnabledChanged();
    publishTactics();
}

void TPlayerInventoryAndStatusController::requestPvpMode(const int mode)
{
    if (mode == m_pvpMode)
        return;
    m_pvpMode = mode;
    m_pvpModeDove = mode == 0;
    m_pvpModeWhiteHand = mode == 1;
    m_pvpModeYellowHand = mode == 2;
    m_pvpModeRedFist = mode == 3;
    Q_EMIT pvpModeChanged();
    publishTactics();
}

bool TPlayerInventoryAndStatusController::handleTacticsAction(const input::IGameAction& action)
{
    switch (action.gameActionType()) {
    case A::SET_PVP_MODE:
        if (const auto* pvp = input::gameActionAs<input::TGameActionSetPvPMode>(&action))
            requestPvpMode(pvp->pvpMode());
        break;
    case A::SET_CHASE_OPPONENTS:
        if (const auto* chase = input::gameActionAs<input::TGameActionSetChaseMode>(&action))
            onChaseModeChangeRequested(chase->chase());
        break;
    case A::TOGGLE_CHASE_OPPONENTS:
        onToggleChaseMode();
        break;
    case A::TOGGLE_SECURE_MODE:
        onSecureModeEnabledRequested(!m_secureModeEnabled);
        break;
    case A::SET_SECURE_MODE:
        // Unlike the panel's button, the action sends only a change.
        if (const auto* secure = input::gameActionAs<input::TGameActionSetSecureMode>(&action);
            secure && secure->secure() != m_secureModeEnabled) {
            onSecureModeEnabledRequested(secure->secure());
            break;
        }
        Q_EMIT secureModeEnabledChanged();
        break;
    default:
        return false;
    }
    return true;
}

void TPlayerInventoryAndStatusController::onBlessingsButtonClicked()
{
    const game::TGameSessionBase* session = gameSession();
    if (!session)
        return;
    Q_EMIT session->blessingsProtocolMessageHandler()->sendBlessingsDialog(
        ::tibia::protobuf::protocol::GameclientMessageBlessingsDialog());
}

void TPlayerInventoryAndStatusController::onStoreInboxButtonClicked()
{
    if (const input::IGameActionPtr open = firstOfType(slotActions(StoreInboxSlot), A::OPEN_IN_NEW_WINDOW))
        Q_EMIT publishGameAction(open);
}

void TPlayerInventoryAndStatusController::onSlotClicked(const int slotId, const int mouseButton, const int keyboardModifiers)
{
    const input::TGameActionList candidates = input::filterActions(slotActions(slotId), ClickActionTypes);
    const input::IGameActionPtr action = m_pGameActionMapper->map(candidates, ContainerContext, static_cast<Qt::MouseButton>(mouseButton), keyboardModifiers);
    if (!action)
        return;
    if (action->gameActionType() != A::CONTEXT_MENU) {
        Q_EMIT publishGameAction(action);
        return;
    }
    TContextMenuController* menu = TContextMenuController::instance();
    if (!menu || candidates.empty())
        return;
    std::vector<A> order(std::begin(ClickActionTypes), std::end(ClickActionTypes));
    std::erase(order, A::CONTEXT_MENU);
    std::erase(order, A::SMART_CLICK);
    if (const input::TGameActionList entries = input::contextMenuActions(candidates, order); !entries.empty())
        menu->showGameActions(entries, ContainerContext, *m_pGameActionMapper);
}

void TPlayerInventoryAndStatusController::onSlotEntered(const int slotId)
{
    m_hoveredSlot = slotId;
    if (TMouseCursorController* cursor = TMouseCursorController::instance())
        cursor->onContainerEntered();
    updateMouseCursorForCurrentSlot();
}

void TPlayerInventoryAndStatusController::onSlotExited(const int slotId)
{
    if (m_hoveredSlot == slotId)
        m_hoveredSlot = -1;
    if (TMouseCursorController* cursor = TMouseCursorController::instance())
        cursor->onContainerExited();
}

void TPlayerInventoryAndStatusController::updateMouseCursorForCurrentSlot()
{
    TMouseCursorController* cursor = TMouseCursorController::instance();
    if (m_hoveredSlot == -1 || !cursor)
        return;
    const int modifiers = static_cast<int>(QGuiApplication::queryKeyboardModifiers());
    const input::IGameActionPtr action = m_pGameActionMapper->map(slotActions(m_hoveredSlot), ContainerContext, Qt::LeftButton, modifiers);
    cursor->setLayerShape(TMouseCursorController::Container, action ? worldmap::TWorldMapGameActionProvider::cursorShapeOf(action) : TMouseCursorController::Default);
}

void TPlayerInventoryAndStatusController::onSlotStartDrag(const int slotId, QObject* source)
{
    TDragAndDropController* dnd = TDragAndDropController::fromEngine(panelItem() ? qmlEngine(panelItem()) : nullptr);
    if (!dnd)
        return;
    if (auto move = std::dynamic_pointer_cast<const input::TGameActionMoveObject>(firstOfType(slotActions(slotId), A::MOVE_OBJECT)))
        dnd->startDrag(move, source);
}

void TPlayerInventoryAndStatusController::onSlotDragDropped(const int slotId)
{
    TDragAndDropController* dnd = TDragAndDropController::fromEngine(panelItem() ? qmlEngine(panelItem()) : nullptr);
    if (!dnd)
        return;
    const input::TMoveObjectPtr move = dnd->takeAction();
    if (!move)
        return;
    const bool moveAll = m_pClientOptions && m_pClientOptions->boolOption(config::EClientOption::dragAndDropDefaultActionIsMoveAll);
    const worldmap::TWorldMapCoordinate destination(UINT16_MAX, static_cast<uint16_t>(std::max(0, slotId)), 0);
    Q_EMIT publishGameAction(input::finalizeDrop(move, destination, static_cast<int>(dnd->modifiers()), moveAll));
}

void TPlayerInventoryAndStatusController::onSlotTargetSelected(const int slotId)
{
    if (const input::IGameActionPtr target = firstOfType(slotActions(slotId), A::TARGET_SELECTED))
        Q_EMIT publishGameAction(target);
}

void TPlayerInventoryAndStatusController::onStopButtonClicked()
{
    Q_EMIT publishGameAction(input::makeGameAction(A::STOP_ATTACKING_FOLLOWING_WALKING));
}

}
