#include "stashdialogcontroller.h"

#include "appearances/appearancecategory.h"
#include "platform/platform.h"

#include "analysers/itempricestorage.h"
#include "config/clientoptions.h"
#include "container/containerciptypes.h"
#include "container/containergameactionprovider.h"
#include "game/gamesessionbase.h"
#include "gamewindow/contextmenucontroller.h"
#include "gamewindow/marketcontroller.h"
#include "gamewindow/messagedialogcontroller.h"
#include "gamewindow/remainingdialogs.h"
#include "input/gameaction.h"
#include "input/genericobjectgameactionprovider.h"
#include "protocol/clientmessages.h"

#include <tibia/appearances/appearancetype.h>
#include <tibia/assets/things.h>

#include <algorithm>
#include <set>
#include <type_traits>
#include <utility>
#include <tibia/appearances/appearanceinstance.h>

namespace tibia::gamewindow {

namespace {

using A = input::EGameAction;
using Proxy = TAppearanceTypeListModelSortFilterProxy;
using Order = cip::tibia::qmlcomponents::enums::ESortOrder;

/// CIP: the mouse mapping context of stash slots ((.., 8, ..)).
constexpr int StashContext = 8;
/// CIP DAT_102793cf0 (filled from): a stash slot's context menu.
constexpr A ContextMenuOrder[] = {
    A::STASH_OPEN_RETRIEVE_DIALOG, A::CONTEXT_MENU_SEPARATOR, A::OPEN_CYCLOPEDIA, A::CONTEXT_MENU_SEPARATOR,
    A::MARKET_BROWSE, A::CONTEXT_MENU_SEPARATOR, A::LOOT_ADD_TO_BLACKWHITELIST, A::LOOT_REMOVE_FROM_BLACKWHITELIST,
};


QList<TMessageDialogButton*> okButton()
{
    return { new TMessageDialogButton(qtTrId("ok"), TMessageDialogController::Button::OK, QKeySequence(QStringLiteral("Return"))) };
}

using Flag = TStashDialogController::EShowFlagEntry;

/// "Show <category>" or "Show <flag>" of a category list entry.
QString categoryEntryText(const std::variant<int, Flag>& entry)
{
    const QString name = std::visit(
        [](const auto& value) -> QString {
            if constexpr (std::is_same_v<std::decay_t<decltype(value)>, Flag>) {
                if (value == Flag::ImbuementIngredients)
                    return qtTrId("astral_sources");
                if (value == Flag::DeliveryTaskItems)
                    return qtTrId("delivery_task_items");
                return {};
            } else {
                return TQmlObjectCategory::translate(value);
            }
        },
        entry);
    return QStringLiteral("%1 %2").arg(qtTrId("show"), name);
}

TAppearanceType* typeOf(const uint16_t typeId)
{
    const TAppearanceTypePtr& type = tibia::appearances::TAppearanceInstanceFactory::installed()->appearanceType(appearances::EAppearanceCategory::Object, typeId);
    return type && type->getId() != 0 ? type : nullptr;
}

QString typeName(TAppearanceType* type)
{
    const auto* market = type->marketProperties();
    return market && !market->name.isEmpty() ? market->name : type->name();
}


/// What the NPCs pay for one, the best offer (CIP: the sell value).
uint32_t sellValue(TAppearanceType* type)
{
    uint32_t best = 0;
    for (const auto& npc : type->npcTradeData())
        best = std::max(best, npc.buyPrice);
    return best;
}

}

/// The NPCs the stash and depot search trader filters offer.
std::set<QString> traderNames()
{
    std::set<QString> names = tibia::appearances::TAppearancesManager::instance().creatureProductBuyerNames();
    names.insert({ QStringLiteral("Alesar"), QStringLiteral("Alexander"), QStringLiteral("Avan"), QStringLiteral("Brengus"),
             QStringLiteral("Chondur"), QStringLiteral("Flint"), QStringLiteral("Gnomission"), QStringLiteral("Haroun"),
             QStringLiteral("Kiru"), QStringLiteral("Lailene"), QStringLiteral("Mugruu"), QStringLiteral("Nah'bob"),
             QStringLiteral("Rafzan"), QStringLiteral("Rashid"), QStringLiteral("Talila"), QStringLiteral("Tamoril"),
             QStringLiteral("Tamru"), QStringLiteral("Valindara"), QStringLiteral("Yaman"), QStringLiteral("Tom") });
    return names;
}

TStashProxyModel::TStashProxyModel(TAppearanceTypeListModel* model, std::function<int(uint16_t)> counts, QObject* parent)
    : QSortFilterProxyModel(parent)
    , m_model(model)
    , m_counts(std::move(counts))
{
    setSourceModel(model);
    tibia::platform::configureNaturalCollator(m_collator);
    sort(0);
}

void TStashProxyModel::setNameFilter(const QString& name)
{
    beginFilterChange();
    m_name = name;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

void TStashProxyModel::setCategory(const int category)
{
    beginFilterChange();
    m_category = category;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

void TStashProxyModel::setTrader(const QString& trader)
{
    beginFilterChange();
    m_trader = trader;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

void TStashProxyModel::setSortOrder(const int order)
{
    if (m_sortOrder == order)
        return;
    m_sortOrder = order;
    invalidate();
}

void TStashProxyModel::setDeliveryTaskItemFilter(const int filter)
{
    if (m_deliveryTaskItemFilter == filter)
        return;
    beginFilterChange();
    m_deliveryTaskItemFilter = filter;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

void TStashProxyModel::setImbuementIngredientFilter(const int filter)
{
    if (m_imbuementIngredientFilter == filter)
        return;
    beginFilterChange();
    m_imbuementIngredientFilter = filter;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

void TStashProxyModel::resetFilters()
{
    beginFilterChange();
    m_category = -1;
    m_name.clear();
    m_trader.clear();
    m_deliveryTaskItemFilter = NoFlagFilter;
    m_imbuementIngredientFilter = NoFlagFilter;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

bool TStashProxyModel::filterAcceptsRow(const int sourceRow, const QModelIndex&) const
{
    if (sourceRow < 0 || sourceRow >= m_model->size())
        return false;
    const TAppearanceTypeEntry& entry = m_model->entry(sourceRow);
    if (!m_name.isEmpty() && !entry.name.contains(m_name, Qt::CaseInsensitive))
        return false;
    if (m_category != Proxy::AllCategories && entry.marketCategory != m_category
        && !(m_category == Proxy::AllWeaponsCategory && Proxy::isHandWeaponCategory(entry.marketCategory)))
        return false;
    if (!m_trader.isEmpty()) {
        TAppearanceType* type = typeOf(entry.typeId);
        if (!type)
            return false;
        const auto& npcs = type->npcTradeData();
        if (std::ranges::none_of(npcs, [this](const auto& npc) { return npc.buyPrice > 0 && npc.name == m_trader; }))
            return false;
    }
    if (m_deliveryTaskItemFilter == NoFlagFilter && m_imbuementIngredientFilter == NoFlagFilter)
        return true;
    // Hiding a flag drops its types; "show only" flags keep the types with
    // any of them.
    TAppearanceType* type = typeOf(entry.typeId);
    const bool deliveryTaskItem = type && type->isDeliveryTaskItem();
    const bool imbuementIngredient = type && type->isImbuementIngredient();
    if (m_deliveryTaskItemFilter == HideFlagged && deliveryTaskItem)
        return false;
    bool showOnly = m_deliveryTaskItemFilter == ShowOnlyFlagged;
    bool flagged = showOnly && deliveryTaskItem;
    if (m_imbuementIngredientFilter == ShowOnlyFlagged) {
        showOnly = true;
        flagged = flagged || imbuementIngredient;
    } else if (m_imbuementIngredientFilter == HideFlagged && imbuementIngredient) {
        return false;
    }
    return flagged || !showOnly;
}

bool TStashProxyModel::lessThan(const QModelIndex& left, const QModelIndex& right) const
{
    const TAppearanceTypeEntry& a = m_model->entry(left.row());
    const TAppearanceTypeEntry& b = m_model->entry(right.row());
    const int byName = m_collator.compare(a.name, b.name);
    const auto compare = [byName](const uint64_t x, const uint64_t y, const bool largestFirst) {
        if (x != y)
            return largestFirst ? x > y : x < y;
        return byName < 0;
    };
    const auto sell = [](const TAppearanceTypeEntry& entry) -> uint64_t {
        TAppearanceType* type = typeOf(entry.typeId);
        return type ? sellValue(type) : 0;
    };
    const auto total = [&](const TAppearanceTypeEntry& entry) { return sell(entry) * static_cast<uint64_t>(m_counts(entry.typeId)); };
    switch (static_cast<Order>(m_sortOrder)) {
    case Order::ZtoA:
        return byName > 0;
    case Order::SellExpensiveOnTop:
        return compare(sell(a), sell(b), true);
    case Order::SellExpensiveOnBottom:
        return compare(sell(a), sell(b), false);
    case Order::TotalSellExpensiveOnTop:
        return compare(total(a), total(b), true);
    case Order::TotalSellExpensiveOnBottom:
        return compare(total(a), total(b), false);
    case Order::LargestStockOnTop:
        return compare(m_counts(a.typeId), m_counts(b.typeId), true);
    case Order::LargestStockOnBottom:
        return compare(m_counts(a.typeId), m_counts(b.typeId), false);
    default:
        // The market sorts need the market's average prices, which the
        // client only learns while browsing a type in the market.
        return byName < 0;
    }
}

TStashDialogController::TStashDialogController(std::shared_ptr<input::TGameActionMapper> GameActionMapper,
                                               std::shared_ptr<appearances::TAppearancesManager> AppearancesManager,
                                               std::shared_ptr<game::TTraderStorage> TraderStorage,
                                               config::TClientOptions* ClientOptions, QQmlEngine* Engine,
                                               QQuickItem* DialogParentItem, QObject* parent)
    : TDialogController(QStringLiteral("StashDialog.qml"), Engine, DialogParentItem, parent)
    , m_pGameActionMapper(std::move(GameActionMapper))
    , m_pAppearancesManager(std::move(AppearancesManager))
    , m_pTraderStorage(std::move(TraderStorage))
    , m_pClientOptions(ClientOptions)
    , m_model([this](const uint16_t typeId, uint8_t) { return count(typeId); })
    , m_proxy(&m_model, [this](const uint16_t typeId) { return count(typeId); })
    , m_info(new TMessageDialogController(Engine, DialogParentItem, this))
{
    m_stashModel = &m_proxy;
    m_info->setCloseOnButtonClicked(true);
    setCategories({}, {});
    // The trader filter offers the appearances' traders.
    std::set<QString> traders;
    if (m_pAppearancesManager)
        traders = traderNames();
    setTraders(traders);
    if (m_pClientOptions)
        connect(m_pClientOptions, &config::TClientOptions::stashOptionsChanged, this,
                &TStashDialogController::onStashOptionsChanged);

    m_gameActions.on(A::MARKET_BROWSE, [this](const input::IGameAction& action) { handleGameAction(action); });
}

TStashDialogController::~TStashDialogController()
{
    closeDialog();
}

int TStashDialogController::count(const uint16_t typeId) const
{
    const uint32_t amount = m_stashStorage ? m_stashStorage->count(typeId) : 0;
    return static_cast<int>(std::min<uint32_t>(amount, INT32_MAX));
}

/// Lists the stored types; the category list offers their categories and
/// flags ("all weapons" always).
void TStashDialogController::onStashContentChanged()
{
    std::set<int> categories{ Proxy::AllWeaponsCategory };
    std::set<EShowFlagEntry> flags;
    if (m_stashStorage) {
        std::vector<TAppearanceTypeEntry> entries;
        const container::TObjectCountStorage::TCounts& counts = m_stashStorage->counts();
        entries.reserve(counts.size());
        for (const auto& [key, amount] : counts) {
            const uint16_t typeId = key.first;
            TAppearanceType* type = typeOf(typeId);
            TAppearanceTypeEntry entry;
            entry.typeId = typeId;
            if (type) {
                entry.name = typeName(type);
                entry.marketCategory = type->marketCategory();
                if (type->marketProperties())
                    categories.insert(type->marketCategory());
                if (type->isDeliveryTaskItem())
                    flags.insert(EShowFlagEntry::DeliveryTaskItems);
                if (type->isImbuementIngredient())
                    flags.insert(EShowFlagEntry::ImbuementIngredients);
            }
            entries.push_back(std::move(entry));
        }
        m_model.reset(std::move(entries));
    }
    setCategories(categories, flags);
}

void TStashDialogController::setCategories(const std::set<int>& categories, const std::set<EShowFlagEntry>& flags)
{
    const TCategoryEntry selected = selectedCategoryEntry();
    std::vector<TCategoryEntry> flagEntries(flags.begin(), flags.end());
    std::sort(flagEntries.begin(), flagEntries.end(), [](const TCategoryEntry& a, const TCategoryEntry& b) {
        return categoryEntryText(a).compare(categoryEntryText(b), Qt::CaseInsensitive) < 0;
    });
    std::vector<int> sorted(categories.begin(), categories.end());
    std::sort(sorted.begin(), sorted.end(), [](const int a, const int b) {
        return TQmlObjectCategory::translate(a).compare(TQmlObjectCategory::translate(b), Qt::CaseInsensitive) < 0;
    });
    sorted.insert(sorted.begin(), Proxy::AllCategories);

    m_categories.clear();
    m_categories.reserve(sorted.size() + flagEntries.size());
    for (const int category : sorted)
        m_categories.emplace_back(category);
    m_categories.insert(m_categories.end(), flagEntries.begin(), flagEntries.end());

    m_categoryFilterModel.clear();
    for (const TCategoryEntry& entry : m_categories)
        m_categoryFilterModel << categoryEntryText(entry);
    Q_EMIT categoryFilterModelChanged();

    setCategoryFilter(selected, m_filter.deliveryTaskItems, m_filter.imbuementIngredients);
    Q_EMIT categoryFilterIndexChanged();
}

void TStashDialogController::setTraders(const std::set<QString>& traders)
{
    const QString selected = m_filter.trader;
    QStringList sorted(traders.begin(), traders.end());
    std::sort(sorted.begin(), sorted.end());
    sorted.prepend(qtTrId("all_trader"));
    m_traders = sorted;

    m_traderFilterModel.clear();
    m_traderFilterModel << qtTrId("stash_no_trader_filter");
    for (qsizetype i = 1; i < m_traders.size(); ++i)
        m_traderFilterModel << QStringLiteral("%1 %2").arg(qtTrId("bought_by"), m_traders[i]);
    Q_EMIT traderFilterModelChanged();

    setTraderFilter(selected);
    Q_EMIT traderFilterIndexChanged();
}

void TStashDialogController::setNameFilter(const QString& name)
{
    if (m_filter.name == name)
        return;
    m_filter.name = name;
    m_proxy.setNameFilter(m_filter.name);
    Q_EMIT nameFilterChanged();
}

TStashDialogController::TCategoryEntry TStashDialogController::selectedCategoryEntry() const
{
    if (m_filter.deliveryTaskItems == TStashProxyModel::ShowOnlyFlagged)
        return EShowFlagEntry::DeliveryTaskItems;
    if (m_filter.imbuementIngredients == TStashProxyModel::ShowOnlyFlagged)
        return EShowFlagEntry::ImbuementIngredients;
    return m_filter.category;
}

int TStashDialogController::categoryFilterIndex() const
{
    const auto it = std::ranges::find(m_categories, selectedCategoryEntry());
    return it == m_categories.end() ? 0 : static_cast<int>(it - m_categories.begin());
}

void TStashDialogController::setCategoryFilterIndex(const int index)
{
    const TCategoryEntry entry = index >= 0 && index < static_cast<int>(m_categories.size())
        ? m_categories[static_cast<size_t>(index)]
        : TCategoryEntry(Proxy::AllCategories);
    setCategoryFilter(entry, m_filter.deliveryTaskItems, m_filter.imbuementIngredients);
}

void TStashDialogController::setCategoryFilter(TCategoryEntry entry, const int deliveryTaskItems, const int imbuementIngredients)
{
    if (std::ranges::find(m_categories, entry) == m_categories.end())
        entry = Proxy::AllCategories;
    Filter filter = m_filter;
    filter.category = Proxy::AllCategories;
    filter.deliveryTaskItems = deliveryTaskItems == TStashProxyModel::ShowOnlyFlagged ? TStashProxyModel::NoFlagFilter : deliveryTaskItems;
    filter.imbuementIngredients =
        imbuementIngredients == TStashProxyModel::ShowOnlyFlagged ? TStashProxyModel::NoFlagFilter : imbuementIngredients;
    if (const int* category = std::get_if<int>(&entry))
        filter.category = *category;
    else if (std::get<EShowFlagEntry>(entry) == EShowFlagEntry::ImbuementIngredients)
        filter.imbuementIngredients = TStashProxyModel::ShowOnlyFlagged;
    else if (std::get<EShowFlagEntry>(entry) == EShowFlagEntry::DeliveryTaskItems)
        filter.deliveryTaskItems = TStashProxyModel::ShowOnlyFlagged;

    const Filter previous = std::exchange(m_filter, std::move(filter));
    const bool categoryChanged = previous.category != m_filter.category;
    const bool deliveryTaskItemsChanged = previous.deliveryTaskItems != m_filter.deliveryTaskItems;
    const bool imbuementIngredientsChanged = previous.imbuementIngredients != m_filter.imbuementIngredients;
    if (categoryChanged)
        m_proxy.setCategory(m_filter.category);
    if (deliveryTaskItemsChanged)
        m_proxy.setDeliveryTaskItemFilter(m_filter.deliveryTaskItems);
    if (imbuementIngredientsChanged)
        m_proxy.setImbuementIngredientFilter(m_filter.imbuementIngredients);
    if (deliveryTaskItemsChanged || imbuementIngredientsChanged)
        Q_EMIT flagFilterChanged();
    if (categoryChanged || deliveryTaskItemsChanged || imbuementIngredientsChanged)
        Q_EMIT categoryFilterIndexChanged();
}

int TStashDialogController::traderFilterIndex() const
{
    if (m_filter.trader.isEmpty())
        return 0;
    return std::max(static_cast<int>(m_traders.indexOf(m_filter.trader, 1)), 0);
}

void TStashDialogController::setTraderFilterIndex(const int index)
{
    // Index 0 and indices past the list are no trader.
    setTraderFilter(index >= 1 && index < m_traders.size() ? m_traders[index] : QString());
}

void TStashDialogController::setTraderFilter(const QString& trader)
{
    QString selected;
    if (!trader.isEmpty()) {
        const qsizetype index = m_traders.indexOf(trader, 1);
        if (index >= 1 && index < m_traders.size())
            selected = m_traders[index];
    }
    if (m_filter.trader == selected)
        return;
    m_filter.trader = selected;
    m_proxy.setTrader(m_filter.trader);
    Q_EMIT traderFilterIndexChanged();
}

void TStashDialogController::setHideIsDeliveryTaskItem(const bool hide)
{
    if (hide == (m_filter.deliveryTaskItems == TStashProxyModel::HideFlagged))
        return;
    m_filter.deliveryTaskItems = hide ? TStashProxyModel::HideFlagged : TStashProxyModel::NoFlagFilter;
    m_proxy.setDeliveryTaskItemFilter(m_filter.deliveryTaskItems);
    Q_EMIT flagFilterChanged();
    Q_EMIT categoryFilterIndexChanged();
}

void TStashDialogController::setHideIsImbuementIngredient(const bool hide)
{
    if (hide == (m_filter.imbuementIngredients == TStashProxyModel::HideFlagged))
        return;
    m_filter.imbuementIngredients = hide ? TStashProxyModel::HideFlagged : TStashProxyModel::NoFlagFilter;
    m_proxy.setImbuementIngredientFilter(m_filter.imbuementIngredients);
    Q_EMIT flagFilterChanged();
    Q_EMIT categoryFilterIndexChanged();
}

void TStashDialogController::setSortOrder(const int order)
{
    if (m_proxy.sortOrder() == order)
        return;
    m_proxy.setSortOrder(order);
    Q_EMIT sortOrderChanged();
    if (m_pClientOptions)
        m_pClientOptions->setIntOption(config::EClientOption::stashSortOrder, order);
}

/// Applies the name and trader of `filter`, then its category (its "show
/// only" flag when it has one) with its flag filters.
void TStashDialogController::applyFilter(const Filter& filter)
{
    setNameFilter(filter.name);
    setTraderFilter(filter.trader);
    TCategoryEntry entry = filter.category;
    if (filter.deliveryTaskItems == TStashProxyModel::ShowOnlyFlagged)
        entry = EShowFlagEntry::DeliveryTaskItems;
    else if (filter.imbuementIngredients == TStashProxyModel::ShowOnlyFlagged)
        entry = EShowFlagEntry::ImbuementIngredients;
    setCategoryFilter(entry, filter.deliveryTaskItems, filter.imbuementIngredients);
}

void TStashDialogController::saveFilter()
{
    m_savedFilter = m_filter;
}

void TStashDialogController::showDialog()
{
    if (const auto* session = dynamic_cast<const game::TGameSessionBase*>(m_gameSession.get())) {
        if (analysers::TItemPriceStorage* prices = session->itemPriceStorage().get(); prices && prices->hasMarketPricesForWorld())
            prices->requestMarketPricesIfMissing();
    }
    if (m_proxy.category() == -1)
        m_proxy.setCategory(Proxy::AllCategories);
    onStashContentChanged();
    if (dialog()->item())
        return;
    dialog()->create();
    dialog()->show();
    if (dialog()->isInStack())
        onStashOptionsChanged();
    applyFilter(m_savedFilter);
}

void TStashDialogController::closeDialog()
{
    m_info->dialog()->close();
    saveFilter();
    applyFilter({});
    if (m_stashStorage)
        m_stashStorage->clear();
    dialog()->close();
}

void TStashDialogController::resetCurrentFilters()
{
    applyFilter({});
}

void TStashDialogController::resetAllFilters()
{
    applyFilter({});
    saveFilter();
    m_proxy.resetFilters();
}

void TStashDialogController::closeButtonClicked()
{
    applyFilter({});
    closeDialog();
}

input::TGameActionList TStashDialogController::typeActions(const uint16_t typeId) const
{
    if (!m_stashStorage)
        return {};
    const auto& counts = m_stashStorage->counts();
    const auto stored = counts.find({ typeId, 0 });
    if (stored == counts.end())
        return {};
    const auto* session = dynamic_cast<const game::TGameSessionBase*>(m_gameSession.get());
    const std::shared_ptr<container::TContainerGameActionProvider> provider =
        session ? session->containerGameActionProvider() : nullptr;
    return provider ? provider->stashTypeActions(typeId, stored->second) : input::TGameActionList{};
}

void TStashDialogController::slotClicked(const int TypeID, const int MouseButtonRaw, const int KeyboardModifiersRaw)
{
    const input::TGameActionList candidates = typeActions(static_cast<uint16_t>(TypeID));
    const input::IGameActionPtr action = m_pGameActionMapper->map(candidates, StashContext, static_cast<Qt::MouseButton>(MouseButtonRaw), KeyboardModifiersRaw);
    if (!action)
        return;
    if (action->gameActionType() != A::CONTEXT_MENU) {
        Q_EMIT publishGameAction(action);
        return;
    }
    TContextMenuController* menu = TContextMenuController::instance();
    if (!menu)
        return;
    if (const input::TGameActionList entries = input::contextMenuActions(candidates, ContextMenuOrder); !entries.empty())
        menu->showGameActions(entries, StashContext, *m_pGameActionMapper);
}

void TStashDialogController::requestOpenManageLootContainerDialog()
{
    if (dialog()->isInStack()) {
        m_reopenAfterManageLoot = true;
        closeDialog();
    }
    Q_EMIT publishGameAction(input::makeGameAction(A::OPEN_MANAGE_LOOT_CONTAINER_STASH));
}

void TStashDialogController::handleGameAction(const input::IGameAction& action)
{
    // The stash makes way for the market and comes back when it closes.
    if (action.gameActionType() == A::MARKET_BROWSE && dialog()->isInStack()) {
        m_positionBeforeMarket = dialog()->item()->position();
        closeDialog();
    }
}

void TStashDialogController::onStashOptionsChanged()
{
    if (!dialog()->isInStack())
        return;
    if (!m_pClientOptions)
        return;
    const int order = m_pClientOptions->intOption(config::EClientOption::stashSortOrder);
    if (m_proxy.sortOrder() != order) {
        m_proxy.setSortOrder(order);
        Q_EMIT sortOrderChanged();
    }
}

void TStashDialogController::reopenStash()
{
    if (!m_positionBeforeMarket && !m_reopenAfterManageLoot)
        return;
    Q_EMIT publishGameAction(input::makeGameAction(A::STASH_REQUEST_REOPEN));
}

void TStashDialogController::beforeShow()
{
    if (!m_positionBeforeMarket)
        return;
    dialog()->item()->setPosition(*m_positionBeforeMarket);
    m_positionBeforeMarket.reset();
    m_reopenAfterManageLoot = false;
}

void TStashDialogController::onMarketDialogClosed()
{
    reopenStash();
}

void TStashDialogController::onManageLootContainerDialogClosed()
{
    reopenStash();
}

void TStashDialogController::onRequestShowStashMessageDialog(const QString& Message)
{
    m_info->setButtons(okButton());
    m_info->showMessage(qtTrId("info"), Message);
}

}

void tibia::gamewindow::TStashDialogController::connectToGameSession(const std::shared_ptr<game::IGameSession>& GameSession)
{
    resetAllFilters();
    m_model.reset({});
    m_positionBeforeMarket.reset();
    m_reopenAfterManageLoot = false;
    closeDialog();
    m_gameSessionConnections.disconnectAll();
    m_stashStorage.reset();
    m_containerProtocolMessageHandler.reset();
    m_gameSession = GameSession;
    const auto* session = dynamic_cast<const game::TGameSessionBase*>(m_gameSession.get());
    if (!session)
        return;
    m_stashStorage = session->stashStorage();
    m_containerProtocolMessageHandler = session->containerProtocolMessageHandler();
    using Handler = container::TContainerProtocolMessageHandler;
    Handler* handler = m_containerProtocolMessageHandler.get();
    m_gameSessionConnections.add(connect(handler, &Handler::requestShowOrRefreshStashDialog, this, &TStashDialogController::showDialog));
    m_gameSessionConnections.add(connect(handler, &Handler::requestCloseStashDialog, this, &TStashDialogController::closeButtonClicked));
    m_gameSessionConnections.add(
        connect(handler, &Handler::requestShowStashMessageDialog, this, &TStashDialogController::onRequestShowStashMessageDialog));
    m_gameSessionConnections.add(connect(m_stashStorage.get(), &cip::tibia::container::TObjectCountStorage::objectCountsChanged, this,
                                         &TStashDialogController::onStashContentChanged));
}
