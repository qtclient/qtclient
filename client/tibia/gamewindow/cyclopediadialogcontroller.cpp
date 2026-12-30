#include "cyclopediadialogcontroller.h"
#include "game/resourcetype.h"

#include "worldmap/coordinates.h"
#include "bossbestiary/bossbestiaryciptypes.h"

#include "cyclopedia/bestiarystorage.h"
#include "cyclopedia/cyclopediaciptypes.h"
#include "cyclopedia/cyclopediainterfaces.h"
#include "cyclopedia/cyclopediamapdata.h"
#include "game/gamesessionbase.h"
#include "gamewindow/cyclopediamapdialogcontroller.h"
#include "gamewindow/characterinfodialogcontroller.h"
#include "gamewindow/magicalarchivedialogcontroller.h"
#include "input/gameaction.h"
#include "qmlcomponents/texthelper.h"

#include <tibia/appearances/appearancetype.h>
#include <tibia/assets/things.h>

#include <QLocale>
#include <QQuickItem>

#include <limits>
#include <tibia/game/gamenotify.h>
#include "game/currentgamesession.h"
#include "game/gamesessionbase.h"
#include "game/playerdata.h"
#include <tibia/game/tgamenotify.h>

namespace tibia::gamewindow {

namespace {

using A = input::EGameAction;
using Tab = cip::tibia::gamewindow::TCyclopediaDialogController::DialogTab;

QString englishNumber(const qulonglong value) { return QLocale(QLocale::English).toString(value); }

/// The local player's balance of `type`, or nothing outside the game.
std::optional<qulonglong> balance(const tibia::game::EResourceType type)
{
    const game::TGameSessionBase* session = tibia::game::currentGameSession();
    if (!session || !session->hasLocalPlayer())
        return std::nullopt;
    return session->playerData() ? session->playerData()->resourceBalance(type) : 0;
}

QString balanceString(const tibia::game::EResourceType type, const char* fallback)
{
    const std::optional<qulonglong> value = balance(type);
    return value ? englishNumber(*value) : QString::fromLatin1(fallback);
}

}

TCyclopediaDialogController::TCyclopediaDialogController(std::shared_ptr<appearances::TAppearancesManager> AppearancesManager,
                                                         config::TClientOptions* ClientOptions,
                                                         std::shared_ptr<input::TGameActionMapper> GameActionMapper, QQmlEngine* Engine,
                                                         QQuickItem* DialogParentItem, QObject* parent)
    : TDialogController(QStringLiteral("CyclopediaDialog.qml"), Engine, DialogParentItem, parent)
    , m_bestiary(new cyclopedia::TBestiaryStorage(this))
    , m_itemInfo(new TItemInfoDialogController(AppearancesManager, ClientOptions, this))
    , m_characterInfo(new TCharacterInfoDialogController(ClientOptions, Engine, DialogParentItem, this))
    , m_monsters(new TMonsterDialogController(ClientOptions, *m_bestiary, this))
    , m_bonusEffects(new TMonsterBonusEffectsDialogController(this))
    , m_bosstiary(new TBosstiaryDialogController(this))
    , m_bossSlots(new TBossSlotsDialogController(this))
    , m_houses(new THousesInfoDialogController(Engine, DialogParentItem, this))
    , m_map(new TCyclopediaMapDialogController(GameActionMapper, Engine, DialogParentItem, this))
    , m_magicalArchive(new TMagicalArchiveDialogController(this))
{
    m_itemInfoDialogController = m_itemInfo;
    m_monstersDialogController = m_monsters;
    m_characterInfoDialogController = m_characterInfo;
    m_bonusEffectsDialogController = m_bonusEffects;
    m_mapDialogController = m_map;
    m_housesDialogController = m_houses;
    m_bosstiaryDialogController = m_bosstiary;
    m_bossSlotsDialogController = m_bossSlots;
    m_magicalArchiveDialogController = m_magicalArchive;
    connect(m_itemInfo, &TItemInfoDialogController::publishGameAction, this, &TCyclopediaDialogController::publishGameAction);
    connect(m_characterInfo, &TCharacterInfoDialogController::publishGameAction, this, &TCyclopediaDialogController::publishGameAction);
    connect(m_monsters, &TMonsterDialogController::publishGameAction, this, &TCyclopediaDialogController::publishGameAction);
    connect(m_bonusEffects, &TMonsterBonusEffectsDialogController::publishGameAction, this, &TCyclopediaDialogController::publishGameAction);
    connect(m_houses, &THousesInfoDialogController::publishGameAction, this, &TCyclopediaDialogController::publishGameAction);
    connect(m_map, &TCyclopediaMapDialogController::publishGameAction, this, &TCyclopediaDialogController::publishGameAction);
    connect(m_magicalArchive, &TMagicalArchiveDialogController::publishGameAction, this, &TCyclopediaDialogController::publishGameAction);
    connect(m_monsters, &TMonsterDialogController::itemInfoDialogRequested, this,
            &TCyclopediaDialogController::onSwitchToItemInfoDialogRequested);

    // qtclient ICyclopediaDialogTab / IDialogTabPage twins (moc floor); live tabs
    // inherit cip::ICyclopediaDialogTab via their CIP T* bases.
    (void)linkICyclopediaDialogTab();
    (void)linkIDialogTabPage();

    hookActions();
    connect(tibia::game::TGameNotify::instance(), &tibia::game::TGameNotify::resourcesBalanceChanged, this,
            [this](qint64, qint64, int type) {
        switch (type) {
            case tibia::game::BankGold:
            case tibia::game::InventoryGold: Q_EMIT goldBalanceChanged(); break;
            case tibia::game::CharmPoints: Q_EMIT availableCharmPointsChanged(); break;
            case tibia::game::UnlockedCharmPoints: Q_EMIT unlockedCharmPointsChanged(); break;
            case tibia::game::MinorCharmEchoes: Q_EMIT availableMinorCharmEchoesChanged(); break;
            case tibia::game::UnlockedMinorCharmEchoes: Q_EMIT unlockedMinorCharmEchoesChanged(); break;
            default: break;
        }
    });
}

void TCyclopediaDialogController::connectToGameSession(const std::shared_ptr<game::IGameSession>& GameSession)
{
    clearBacklog();
    closeDialog();
    // Each page connects to the session.
    m_itemInfo->connectToGameSession(GameSession);
    m_monsters->connectToGameSession(GameSession);
    m_characterInfo->connectToGameSession(GameSession);
    m_map->connectToGameSession(GameSession);
    m_houses->connectToGameSession(GameSession);
    m_bosstiary->connectToGameSession(GameSession);
    m_bossSlots->connectToGameSession(GameSession);
    m_bonusEffects->connectToGameSession(GameSession);
    m_magicalArchive->connectToGameSession(GameSession);
    for (const QMetaObject::Connection& connection : m_sessionConnections)
        disconnect(connection);
    m_sessionConnections.clear();
    const auto* session = dynamic_cast<const game::TGameSessionBase*>(GameSession.get());
    m_monsterRaceStorage = session ? session->monsterRaceStorage() : nullptr;
    m_bestiary->setSessionStorages(m_monsterRaceStorage, session ? session->monsterBonusEffectStorage() : nullptr);
    if (!session)
        return;
    // The charm balances of the session's bonus effects.
    cyclopedia::TMonsterBonusEffectStorage* bonusEffects = session->monsterBonusEffectStorage().get();
    using Storage = cip::tibia::cyclopedia::TMonsterBonusEffectStorage;
    m_sessionConnections.push_back(connect(bonusEffects, &Storage::availableCharmPointsChanged, this,
                                           &TCyclopediaDialogController::availableCharmPointsChanged));
    m_sessionConnections.push_back(connect(bonusEffects, &Storage::unlockedCharmPointsChanged, this,
                                           &TCyclopediaDialogController::unlockedCharmPointsChanged));
    m_sessionConnections.push_back(connect(bonusEffects, &Storage::availableMinorCharmEchoesChanged, this,
                                           &TCyclopediaDialogController::availableMinorCharmEchoesChanged));
    m_sessionConnections.push_back(connect(bonusEffects, &Storage::unlockedMinorCharmEchoesChanged, this,
                                           &TCyclopediaDialogController::unlockedMinorCharmEchoesChanged));
    // The character's death closes the dialog.
    m_sessionConnections.push_back(connect(session->cyclopediaProtocolMessageHandler().get(),
                                           &cyclopedia::TCyclopediaProtocolMessageHandler::requestCloseCyclopediaDialog, this,
                                           &TCyclopediaDialogController::closeDialog));
}

void TCyclopediaDialogController::onSwitchToItemInfoDialogRequested(const uint16_t AppearanceTypeID)
{
    requestTabSwitch(ItemInfo);
    m_itemInfo->showType(AppearanceTypeID);
}

void TCyclopediaDialogController::setAmbientLightStorage(worldmap::TAmbientLightStorage* ambientLight)
{
    m_houses->setAmbientLightStorage(ambientLight);
}

void TCyclopediaDialogController::setPremiumTimeStorage(game::TPremiumTimeStorage* storage)
{
    // The character page's stats read the premium state from the session.
    m_itemInfo->setPremiumTimeStorage(storage);
    m_bonusEffects->setPremiumTimeStorage(storage);
}

void TCyclopediaDialogController::setInstanceStorage(mods::InstanceBackend* instance) { m_map->setInstanceStorage(instance); }

void TCyclopediaDialogController::setControlScheme(const int controlScheme) { m_map->setControlScheme(controlScheme); }

TCyclopediaDialogController::~TCyclopediaDialogController()
{
    clearBacklog();
    closeDialog();
}

QString TCyclopediaDialogController::bankGoldBalanceString() const
{
    const std::optional<qulonglong> value = balance(tibia::game::BankGold);
    return value ? englishNumber(*value) : qtTrId("dummy_unknown");
}

QString TCyclopediaDialogController::inventoryGoldBalanceString() const
{
    const std::optional<qulonglong> value = balance(tibia::game::InventoryGold);
    return value ? englishNumber(*value) : qtTrId("dummy_unknown");
}

qulonglong TCyclopediaDialogController::totalGoldBalance() const
{
    return balance(tibia::game::BankGold).value_or(0) + balance(tibia::game::InventoryGold).value_or(0);
}

QString TCyclopediaDialogController::totalGoldBalanceString() const
{
    if (const game::TGameSessionBase* session = tibia::game::currentGameSession(); !session || !session->hasLocalPlayer())
        return qtTrId("dummy_unknown");
    qmlcomponents::TTextHelperQmlService textHelper;
    return textHelper.formatNumberWithThousandSeparatorsAndThousandShortcutsAsMultiString(static_cast<qlonglong>(totalGoldBalance()),
                                                                                         false);
}

QString TCyclopediaDialogController::availableCharmPointsString() const { return balanceString(tibia::game::CharmPoints, "0"); }
QString TCyclopediaDialogController::unlockedCharmPointsString() const { return balanceString(tibia::game::UnlockedCharmPoints, "0"); }
QString TCyclopediaDialogController::availableMinorCharmEchoesString() const { return balanceString(tibia::game::MinorCharmEchoes, "0"); }
QString TCyclopediaDialogController::unlockedMinorCharmEchoesString() const { return balanceString(tibia::game::UnlockedMinorCharmEchoes, "0"); }

void TCyclopediaDialogController::hookActions()
{
    // Assigning a spell to an action button hides the dialog while the button
    // is picked; the selection's end shows it again, the spell's assign
    // dialog back on top.
    m_gameActions.on(A::REQUEST_ASSIGN_SPELL_TO_ACTION_BUTTON, [this](const input::IGameAction&) {
        m_hiddenForTargetSelection = true;
        dialog()->hide();
        Q_EMIT publishGameAction(std::make_shared<input::TGameActionStartTargetSelection>());
        return true;
    });
    m_gameActions.on(A::TARGET_SELECTION_FINISHED, [this](const input::IGameAction&) {
        if (m_hiddenForTargetSelection && dialog()->item() && !dialog()->item()->isVisible()) {
            m_hiddenForTargetSelection = false;
            dialog()->show();
            if (TDialogStackController* stack = TDialogStackController::instance())
                stack->showDialogOfType<TAssignSpellActionDialogController>();
        }
        return true;
    });
    m_gameActions.on(A::OPEN_CYCLOPEDIA, [this](const input::TGameActionOpenCyclopedia& action) {
        // The action's tab, then the page it opens there.
        switch (action.tab()) {
            case 0:
                captureNavigationBacklogContextIfNeedAndShowDialog(Tab::ItemInfo);
                if (const uint16_t typeId = action.typeId())
                    m_itemInfo->showType(typeId);
                break;
            case 1:
                captureNavigationBacklogContextIfNeedAndShowDialog(Tab::Monsters);
                if (const uint16_t raceId = action.raceId())
                    m_monsters->onMonsterRaceClicked(raceId);
                break;
            case 2:
                captureNavigationBacklogContextIfNeedAndShowDialog(Tab::CharacterInfo);
                if (const std::optional<int> dataType = action.category())
                    m_characterInfo->showDialogTab(*dataType);
                break;
            case 3:
                // Charm 0 is a charm; no charm is 0xff.
                captureNavigationBacklogContextIfNeedAndShowDialog(Tab::BonusEffects);
                if (action.charmId() != 0xff)
                    m_bonusEffects->selectCharm(action.charmId());
                break;
            case 4: {
                captureNavigationBacklogContextIfNeedAndShowDialog(Tab::Map);
                const worldmap::TWorldMapCoordinate& coordinate = action.coordinate();
                if (coordinate.x != 0 || coordinate.y != 0 || coordinate.z != 0)
                    m_map->centerAtWorldMapCoordinate(coordinate, action.zoom());
                break;
            }
            case 5:
                captureNavigationBacklogContextIfNeedAndShowDialog(Tab::Houses);
                if (const uint houseId = action.houseId())
                    m_houses->makeHouseVisible(houseId);
                break;
            case 6:
                captureNavigationBacklogContextIfNeedAndShowDialog(Tab::Bosstiary);
                if (action.raceId() != 0)
                    m_bosstiary->showRace(action.raceId());
                break;
            case 7: captureNavigationBacklogContextIfNeedAndShowDialog(Tab::BossSlots); break;
            case 8:
                // The magical archive opens on the action's spell.
                captureNavigationBacklogContextIfNeedAndShowDialog(Tab::MagicalArchive);
                if (const uint16_t spellId = action.spellId())
                    m_magicalArchive->setInitialSpellID(spellId);
                break;
            default: break;
        }
        return true;
    });
    m_gameActions.on(A::CLOSE_CYCLOPEDIA, [this](const input::IGameAction&) {
        clearBacklog();
        closeDialog();
        return true;
    });
}

void TCyclopediaDialogController::showDialog(const DialogTab& Tab)
{
    closeDialog();
    // CIP asks the server for the charm, bank and inventory balances.
    for (const int resource : { 30, 0, 1 }) {
        auto action = std::make_shared<input::TGameActionRequestResourceBalance>(resource);
        Q_EMIT publishGameAction(action);
    }
    if (!dialog()->isShown())
        dialog()->show();
    switchTab(Tab);
}

void TCyclopediaDialogController::captureNavigationBacklogContextIfNeedAndShowDialog(const DialogTab& NewTab)
{
    // Reopening the shown tab leaves no trace in the backlog.
    if (NewTab != m_dialogTab && page(m_dialogTab))
        pushBacklog(captureContext(m_dialogTab));
    showDialog(NewTab);
}

void TCyclopediaDialogController::closeDialog()
{
    cip::tibia::gamewindow::ICyclopediaDialogTab* previous = page(m_dialogTab);
    m_dialogTab = NoTabInitialState;
    Q_EMIT dialogTabChanged();
    if (previous)
        previous->hideDialogTab();
    // The races and charm data received go with the dialog.
    if (m_monsterRaceStorage)
        m_monsterRaceStorage->clearMonsterRaces();
    m_bestiary->clearCharms();
    dialog()->close();
}

void TCyclopediaDialogController::requestClose()
{
    clearBacklog();
    closeDialog();
}

void TCyclopediaDialogController::requestTabSwitch(const DialogTab& NewTab)
{
    if (NewTab == m_dialogTab)
        return;
    if (page(m_dialogTab))
        pushBacklog(captureContext(m_dialogTab));
    switchTab(NewTab);
}

void TCyclopediaDialogController::requestOpenManageLootContainerDialog()
{
    clearBacklog();
    closeDialog();
    Q_EMIT publishGameAction(input::makeGameAction(A::OPEN_MANAGE_LOOT_CONTAINER));
}

void TCyclopediaDialogController::requestBack()
{
    if (m_backlog.empty())
        return;
    const TCyclopediaDialogContext context = m_backlog.back();
    m_backlog.pop_back();
    // The context's tab shows first, then its page gets the context back.
    switchTab(tabOf(context));
    restoreContext(context);
    Q_EMIT navigationBacklogChanged();
}

void TCyclopediaDialogController::switchTab(const DialogTab tab)
{
    // The new page shows before the tab changes; the old one hides last. A
    // tab without a page closes to the initial state.
    cip::tibia::gamewindow::ICyclopediaDialogTab* previous = page(m_dialogTab);
    cip::tibia::gamewindow::ICyclopediaDialogTab* next = page(tab);
    if (next)
        next->showDialogTab();
    m_dialogTab = next ? tab : NoTabInitialState;
    Q_EMIT dialogTabChanged();
    if (previous)
        previous->hideDialogTab();
}

cip::tibia::gamewindow::ICyclopediaDialogTab* TCyclopediaDialogController::page(const DialogTab tab) const
{
    // Page controllers inherit cip::ICyclopediaDialogTab (via CIP T* bases).
    using cip::tibia::gamewindow::ICyclopediaDialogTab;
    switch (tab) {
        case ItemInfo: return qobject_cast<ICyclopediaDialogTab*>(m_itemInfo);
        case Monsters: return qobject_cast<ICyclopediaDialogTab*>(m_monsters);
        case BonusEffects: return qobject_cast<ICyclopediaDialogTab*>(m_bonusEffects);
        case Map: return qobject_cast<ICyclopediaDialogTab*>(m_map);
        case CharacterInfo: return qobject_cast<ICyclopediaDialogTab*>(m_characterInfo);
        case Houses: return qobject_cast<ICyclopediaDialogTab*>(m_houses);
        case Bosstiary: return qobject_cast<ICyclopediaDialogTab*>(m_bosstiary);
        case BossSlots: return qobject_cast<ICyclopediaDialogTab*>(m_bossSlots);
        case MagicalArchive: return qobject_cast<ICyclopediaDialogTab*>(m_magicalArchive);
        default: return nullptr;
    }
}

TCyclopediaDialogContext TCyclopediaDialogController::captureContext(const DialogTab tab) const
{
    switch (tab) {
        case ItemInfo: return m_itemInfo->captureContext();
        case Monsters: return m_monsters->captureContext();
        case BonusEffects: return m_bonusEffects->captureContext();
        case Map: return m_map->captureContext();
        case CharacterInfo: return m_characterInfo->captureContext();
        case Houses: return m_houses->captureContext();
        case Bosstiary: return m_bosstiary->captureContext();
        case BossSlots: return TBossSlotsCyclopediaContext{};
        case MagicalArchive: return m_magicalArchive->captureContext();
        default: throw std::invalid_argument("Invalid cyclopedia context type.");
    }
}

TCyclopediaDialogController::DialogTab TCyclopediaDialogController::tabOf(const TCyclopediaDialogContext& context)
{
    // In the order of the context kinds.
    static constexpr DialogTab Tabs[] = { ItemInfo, Monsters, BonusEffects, Map, Houses, CharacterInfo, Bosstiary, BossSlots, MagicalArchive };
    return Tabs[context.index()];
}

void TCyclopediaDialogController::restoreContext(const TCyclopediaDialogContext& context)
{
    switch (tabOf(context)) {
        case ItemInfo: m_itemInfo->restoreContext(context); break;
        case Monsters: m_monsters->restoreContext(context); break;
        case BonusEffects: m_bonusEffects->restoreContext(context); break;
        case Map: m_map->restoreContext(context); break;
        case CharacterInfo: m_characterInfo->restoreContext(context); break;
        case Houses: m_houses->restoreContext(context); break;
        case Bosstiary: m_bosstiary->restoreContext(context); break;
        // The boss slots page keeps nothing.
        case BossSlots: break;
        case MagicalArchive: m_magicalArchive->restoreContext(context); break;
        default: break;
    }
}

void TCyclopediaDialogController::pushBacklog(const TCyclopediaDialogContext& context)
{
    // The same context twice in a row is one step back.
    if (!m_backlog.empty() && m_backlog.back() == context)
        return;
    m_backlog.push_back(context);
    // At most 100 steps back; the oldest falls out.
    if (m_backlog.size() > MaxBacklog)
        m_backlog.pop_front();
    Q_EMIT navigationBacklogChanged();
}

void TCyclopediaDialogController::clearBacklog()
{
    m_backlog.clear();
    Q_EMIT navigationBacklogChanged();
}

TCyclopediaButtonController::TCyclopediaButtonController(QObject* parent)
    : cip::tibia::gamewindow::TCyclopediaButtonController(parent)
    , m_highlightTimer(600000)
{
    // A ten-minute highlight; its end forgets what a click opens.
    connect(&m_highlightTimer, &shared::THighlightTimer::changed, this, &TCyclopediaButtonController::changed);
    connect(&m_highlightTimer, &shared::THighlightTimer::timeout, this, &TCyclopediaButtonController::onHighlightCyclopediaButtonEnds);
}

void TCyclopediaButtonController::onCyclopediaButtonClicked()
{
    std::shared_ptr<input::TGameActionOpenCyclopedia> action;
    if (const auto* raceId = std::get_if<uint16_t>(&m_highlightReason)) {
        action = std::make_shared<input::TGameActionOpenCyclopedia>(1);
        action->setRaceId(*raceId);
    } else if (const auto* raid = std::get_if<worldmap::TWorldMapCoordinate>(&m_highlightReason)) {
        action = std::make_shared<input::TGameActionOpenCyclopedia>(4);
        action->setCoordinate(*raid);
    } else if (const auto* imminent = std::get_if<TImminentRaid>(&m_highlightReason)) {
        // An imminent raid opens the map at the raid with the raid's zoom.
        action = std::make_shared<input::TGameActionOpenCyclopedia>(4);
        action->setCoordinate(imminent->coordinate);
        action->setZoom(imminent->scale);
    } else {
        action = std::make_shared<input::TGameActionOpenCyclopedia>(0);
    }
    Q_EMIT publishGameAction(action);
    m_highlightTimer.stop(false);
    m_highlightReason = std::monostate{};
}

void TCyclopediaButtonController::onHighlightCyclopediaButtonEnds()
{
    m_highlightTimer.stop(false);
    m_highlightReason = std::monostate{};
}

void TCyclopediaButtonController::connectToGameSession(const std::shared_ptr<game::IGameSession>& GameSession)
{
    m_highlightTimer.stop(false);
    m_highlightReason = std::monostate{};
    for (const QMetaObject::Connection& connection : m_sessionConnections)
        disconnect(connection);
    m_sessionConnections.clear();
    const auto* session = dynamic_cast<const game::TGameSessionBase*>(GameSession.get());
    if (!session)
        return;
    // New bestiary details, and the map storage's raids.
    m_sessionConnections.push_back(connect(session->cyclopediaProtocolMessageHandler().get(),
                                           &cyclopedia::TCyclopediaProtocolMessageHandler::monsterCyclopediaNewDetailsForMonster, this,
                                           [this](const quint16 raceId) { onMonsterCyclopediaNewDetailsMessage(raceId); }));
    cyclopedia::TCyclopediaMapStorage* mapStorage = session->cyclopediaMapStorage().get();
    m_sessionConnections.push_back(connect(mapStorage, &cyclopedia::TCyclopediaMapStorage::activeRaidAdded, this,
                                           &TCyclopediaButtonController::onCyclopediaMapActiveRaidAdded));
    m_sessionConnections.push_back(connect(mapStorage, &cyclopedia::TCyclopediaMapStorage::imminentRaidAnnouncement, this,
                                           [this](const worldmap::TWorldMapCoordinate& coordinate, const cyclopedia::TMapScaleFactor scale) {
                                               onCyclopediaMapImminentRaidsChanged(coordinate, static_cast<float>(scale.scale));
                                           }));
}

void TCyclopediaButtonController::onMonsterCyclopediaNewDetailsMessage(const uint16_t NewDetailsMonsterRaceID)
{
    m_highlightReason = NewDetailsMonsterRaceID;
    m_highlightTimer.start(false);
}

void TCyclopediaButtonController::onCyclopediaMapActiveRaidAdded(const worldmap::TWorldMapCoordinate& WorldMapCoordinate)
{
    m_highlightReason = WorldMapCoordinate;
    m_highlightTimer.start(false);
}

void TCyclopediaButtonController::onCyclopediaMapImminentRaidsChanged(const worldmap::TWorldMapCoordinate& WorldMapCoordinate,
                                                                      const float MapScaleFactor)
{
    m_highlightReason = TImminentRaid{ WorldMapCoordinate, MapScaleFactor };
    m_highlightTimer.start(false);
}

TBosstiaryButtonController::TBosstiaryButtonController(QObject* parent)
    : cip::tibia::gamewindow::TBosstiaryButtonController(parent)
{
}

void TBosstiaryButtonController::onOpenBosstiaryButtonClicked()
{
    auto action = std::make_shared<input::TGameActionOpenCyclopedia>(6);
    action->setRaceId(static_cast<uint16_t>(m_highlightedBossRaceId));
    Q_EMIT publishGameAction(action);
    if (m_highlightedBossRaceId != 0) {
        m_highlightedBossRaceId = 0;
        Q_EMIT changed();
    }
}

void TBosstiaryButtonController::connectToGameSession(const std::shared_ptr<game::IGameSession>& GameSession)
{
    if (m_highlightedBossRaceId != 0) {
        m_highlightedBossRaceId = 0;
        Q_EMIT changed();
    }
    disconnect(m_highlightConnection);
    const auto* session = dynamic_cast<const game::TGameSessionBase*>(GameSession.get());
    if (!session)
        return;
    m_highlightConnection = connect(session->bossBestiaryProtocolMessageHandler().get(),
                                    &bossbestiary::TBossBestiaryProtocolMessageHandler::requestBosstiaryButtonHighlight, this,
                                    &TBosstiaryButtonController::onHighlightRequested);
}

void TBosstiaryButtonController::onHighlightRequested(const uint16_t BossRaceID)
{
    if (m_highlightedBossRaceId == BossRaceID)
        return;
    m_highlightedBossRaceId = BossRaceID;
    Q_EMIT changed();
}


void TCyclopediaDialogController::handleGameAction(const ::tibia::input::IGameActionPtr& pGameAction)
{
    m_gameActions.handle(pGameAction);
    // Every action also reaches the map, the bosstiary and the magical archive.
    if (m_map)
        m_map->handleGameAction(pGameAction);
    if (m_bosstiary && pGameAction)
        m_bosstiary->handleGameAction(*pGameAction);
    if (m_magicalArchive)
        m_magicalArchive->handleGameAction(pGameAction);
}

}
