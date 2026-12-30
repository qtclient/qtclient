#pragma once

#include "input/gameactiondispatch.h"
#include <QStringList>

#include <functional>
#include "gamewindow/appearancetypelistmodel.h"
#include "gamewindow/dialogmanager.h"
#include "input/gameaction.h"
#include "input/gameactionmapper.h"
#include "qtconnectionmanager.h"

#include <cip_gen.h>

#include <QCollator>
#include <QPointF>
#include <QSortFilterProxyModel>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <variant>
#include <vector>

class QQmlEngine;
class QQuickItem;

namespace tibia::game {
class IGameSession;
class TTraderStorage;
}
namespace tibia::appearances {
class TAppearancesManager;
}
namespace tibia::config {
class TClientOptions;
}

namespace tibia {
namespace container {
class TContainerProtocolMessageHandler;
class TStashStorage;
}
namespace gamewindow {

class TMessageDialogController;

/// The stash's name, category and trader filters and its sort order (CIP:
/// the TAppearanceTypeListModelSortFilterProxy at TStashDialogController
/// +0x138, setters /).
class TStashProxyModel final : public QSortFilterProxyModel
{
    Q_OBJECT
public:
    explicit TStashProxyModel(TAppearanceTypeListModel* model, std::function<int(uint16_t)> counts, QObject* parent = nullptr);

    void setNameFilter(const QString& name);
    /// A TQmlObjectCategory identifier; AllCategories shows every type.
    void setCategory(int category);
    /// The NPC buying the type, empty for any.
    void setTrader(const QString& trader);
    /// cip::tibia::qmlcomponents::enums::ESortOrder.
    void setSortOrder(int order);
    /// How the delivery task item flag filters the types (EFlagFilter).
    void setDeliveryTaskItemFilter(int filter);
    /// How the imbuement ingredient flag filters the types (EFlagFilter).
    void setImbuementIngredientFilter(int filter);
    int category() const { return m_category; }
    int sortOrder() const { return m_sortOrder; }
    /// No name, category -1 (nothing passes), no trader and no flag filter.
    void resetFilters();

    /// How a flag of the types filters them.
    enum EFlagFilter
    {
        NoFlagFilter = 0,
        /// Only the flagged types (chosen in the category list).
        ShowOnlyFlagged = 1,
        /// The flagged types are hidden.
        HideFlagged = 2,
    };

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;
    bool lessThan(const QModelIndex& left, const QModelIndex& right) const override;

private:
    TAppearanceTypeListModel* m_model;
    std::function<int(uint16_t)> m_counts;
    QString m_name;
    int m_category = TAppearanceTypeListModelSortFilterProxy::AllCategories;
    QString m_trader;
    int m_deliveryTaskItemFilter = NoFlagFilter;
    int m_imbuementIngredientFilter = NoFlagFilter;
    int m_sortOrder = 1;
    QCollator m_collator;
};

/// The NPCs the stash and depot search trader filters offer.
std::set<QString> traderNames();

/// StashDialog.qml: the supply stash's types (CIP: TStashDialogController).
/// It shows the session's stash storage and follows the container protocol
/// handler's requests to show, refresh and close it and to show the stash's
/// messages. Also runs the stash game actions.

class TStashDialogController final : public TDialogController<cip::tibia::gamewindow::TStashDialogController>
{
    Q_OBJECT
public:
    /// CIP: made with the client's mouse mapping, the appearances, the trader
    /// storage, the client options, the engine and the dialog parent item.
    TStashDialogController(std::shared_ptr<input::TGameActionMapper> GameActionMapper,
                           std::shared_ptr<appearances::TAppearancesManager> AppearancesManager,
                           std::shared_ptr<game::TTraderStorage> TraderStorage, config::TClientOptions* ClientOptions,
                           QQmlEngine* Engine, QQuickItem* DialogParentItem, QObject* parent = nullptr);
    ~TStashDialogController() override;

    /// A flag entry of the category list: shows only the stored types with that flag.
    enum class EShowFlagEntry
    {
        DeliveryTaskItems = 0,
        ImbuementIngredients = 1,
    };

    QString nameFilter() const override { return m_filter.name; }
    void setNameFilter(const QString& name) override;
    int categoryFilterIndex() const override;
    void setCategoryFilterIndex(int index) override;
    int traderFilterIndex() const override;
    void setTraderFilterIndex(int index) override;
    void setSortOrder(int order) override;
    int sortOrder() const override { return m_proxy.sortOrder(); }
    bool hideIsDeliveryTaskItem() const override { return m_filter.deliveryTaskItems == TStashProxyModel::HideFlagged; }
    void setHideIsDeliveryTaskItem(bool hide) override;
    bool hideIsImbuementIngredient() const override { return m_filter.imbuementIngredients == TStashProxyModel::HideFlagged; }
    void setHideIsImbuementIngredient(bool hide) override;

public Q_SLOTS:
    /// CIP .
    void showDialog() override;
    void closeDialog() override;
    void resetCurrentFilters() override;
    void resetAllFilters() override;
    /// CIP .
    void closeButtonClicked() override;
    /// CIP .
    void slotClicked(int TypeID, int MouseButtonRaw, int KeyboardModifiersRaw) override;
    void requestOpenManageLootContainerDialog() override;
    /// CIP .
    void onRequestShowStashMessageDialog(const QString& Message) override;
    /// CIP .
    void onStashContentChanged() override;
    void onStashOptionsChanged() override;
    /// CIP connector: the dialog closes and its filters and list reset; then it
    /// follows `GameSession`'s stash storage and container protocol handler.
    void connectToGameSession(const std::shared_ptr<game::IGameSession>& GameSession);
    void onMarketDialogClosed() override;
    void onManageLootContainerDialogClosed() override;
    /// CIP: after the market the dialog comes back where it was.
    void onDialogsBecomesVisible() override { beforeShow(); }

protected:
    void beforeShow() override;

private:
    /// An entry of the category list: a market category or a flag.
    using TCategoryEntry = std::variant<int, EShowFlagEntry>;

    /// The name, category, trader and flag filters, applied and remembered together.
    struct Filter
    {
        QString name;
        int category = TAppearanceTypeListModelSortFilterProxy::AllCategories;
        QString trader;
        /// TStashProxyModel::EFlagFilter of each flag.
        int deliveryTaskItems = TStashProxyModel::NoFlagFilter;
        int imbuementIngredients = TStashProxyModel::NoFlagFilter;
    };

    /// CIP TContainerGameActionProvider::v4 for a stash type.
    input::TGameActionList typeActions(uint16_t typeId) const;
    int count(uint16_t typeId) const;
    void applyFilter(const Filter& filter);
    void saveFilter();
    /// The category list entry the filter selects: a "show only" flag, else its category.
    TCategoryEntry selectedCategoryEntry() const;
    /// Selects `entry` of the category list (all categories when it is not
    /// listed) with the given flag filters; a "show only" flag filter only
    /// stays when `entry` is that flag.
    void setCategoryFilter(TCategoryEntry entry, int deliveryTaskItems, int imbuementIngredients);
    /// Filters by the trader `trader` of the trader list, none when it is not listed.
    void setTraderFilter(const QString& trader);
    /// The category list: "all" first, then the categories of the stored
    /// types, then the flags they carry, each by name.
    void setCategories(const std::set<int>& categories, const std::set<EShowFlagEntry>& flags);
    /// The NPCs the trader filter offers, "all" first.
    void setTraders(const std::set<QString>& traders);
    /// The market or loot container dialog closed after the stash made way for it.
    void reopenStash();
    void handleGameAction(const input::IGameAction& action);

    shared::TQtConnectionManager m_gameSessionConnections;
    std::shared_ptr<input::TGameActionMapper> m_pGameActionMapper;
    std::shared_ptr<appearances::TAppearancesManager> m_pAppearancesManager;
    std::shared_ptr<game::TTraderStorage> m_pTraderStorage;
    config::TClientOptions* m_pClientOptions = nullptr;
    std::shared_ptr<game::IGameSession> m_gameSession;
    std::shared_ptr<container::TStashStorage> m_stashStorage;
    std::shared_ptr<container::TContainerProtocolMessageHandler> m_containerProtocolMessageHandler;
    std::vector<TCategoryEntry> m_categories;
    QStringList m_traders;
    Filter m_filter;
    Filter m_savedFilter;
    TAppearanceTypeListModel m_model;
    TStashProxyModel m_proxy;
    TMessageDialogController* m_info;
    /// Where the dialog was when it made way for the market.
    std::optional<QPointF> m_positionBeforeMarket;
    bool m_reopenAfterManageLoot = false;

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
