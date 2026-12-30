#pragma once

#include "qtconnectionmanager.h"
#include "shared/sortedvectorlistmodel.h"

#include <cip_gen.h>

#include <QCollator>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <vector>

namespace tibia {
namespace analysers {
class TItemPriceStorage;
}
namespace config {
class TClientOptions;
}
namespace container {
class TObjectCountStorage;
}
namespace cyclopedia {
class TItemTrackingStorage;
}
namespace game {
class TPlayerData;
}
namespace proficiency {
class TProficiencyStorage;
}
namespace gamewindow {

/// One object type of the list (CIP: the 0x148-byte entries of
/// TAppearanceTypeListModel, one per type and upgrade tier).
struct TAppearanceTypeEntry
{
    uint16_t typeId = 0;
    uint8_t tier = 0;
    bool hasTier = false;
    QString name;
    int marketCategory = 0;
    int classification = 0;
    int requiredLevel = 0;
    /// Bit (profession - 1) per profession that may use it; 0 for all.
    uint16_t professions = 0;
    bool hasClothSlot = false;
    int clothSlot = 0;
    /// The names the type's imbuement filter matches (CIP: the entries of
    /// the type's list with a non-zero count).
    QStringList imbuements;
};

/// Object types with their counts (CIP: TAppearanceTypeListModel, data
/// with roles 0x101..0x118, roleNames).
class TAppearanceTypeListModel final : public shared::TSortedVectorListModel<cip::tibia::gamewindow::TAppearanceTypeListModel>
{
    Q_OBJECT
public:
    enum Role {
        TypeID = 0x101,
        DisplayTypeID,
        CumulativeCount,
        TypeCount,
        CountString,
        CountAndNameTooltip,
        TypeName,
        LiquideType,
        HookDirection,
        LootvalueImageSourceUnderItem,
        LootvalueImageSourceOverItem,
        HighlightText,
        Classification,
        UpgradeTier,
        MarketCategory,
        DecoItemObjectID,
        TradeableInMarket,
        MarketAverageValue,
        NpcSellValue,
        ProficiencyXP,
        ProficiencyLevel,
        HasProficiencyMastery,
        IsDeliveryTaskItem,
        IsImbuementIngredient,
    };

    using CountProvider = std::function<int(uint16_t typeId, uint8_t tier)>;

    /// Two display flags the roles read, whether the list shows a type under
    /// its display type id, and the client options whose list options
    /// refresh the loot value roles (none: no refresh).
    TAppearanceTypeListModel(bool firstDisplayFlag, bool secondDisplayFlag, bool useDisplayTypeId,
                             config::TClientOptions* clientOptions, QObject* parent = nullptr);
    /// Counts from `counts` until the owner hands over its object count
    /// storage (connectToStorages).
    explicit TAppearanceTypeListModel(CountProvider counts, QObject* parent = nullptr);
    /// qtclient: counts for owners whose counts come from a storage other than an
    /// object count storage (used while no count storage is connected).
    void setCountProvider(CountProvider counts) { m_counts = std::move(counts); }

    /// Takes the storages the roles read and follows their changes (each may
    /// be null): the loot value configuration, the tracked objects, the
    /// object counts and the proficiencies. Earlier storages are dropped.
    void connectToStorages(analysers::TItemPriceStorage* itemPriceStorage,
                           std::shared_ptr<cyclopedia::TItemTrackingStorage> itemTrackingStorage,
                           std::shared_ptr<container::TObjectCountStorage> objectCountStorage,
                           proficiency::TProficiencyStorage* proficiencyStorage);
    /// Drops the storages and their connections.
    void disconnectFromStorages();
    /// The count storage's count of the type (of the tier, with one); 0
    /// without a count storage.
    uint32_t objectCount(uint16_t typeId, std::optional<uint8_t> tier) const;
    /// `amount` with English digit grouping.
    static QString formatAmount(qulonglong amount);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    /// Takes the new types with the fewest row signals: both lists in
    /// (type, tier) order are merged; rows missing from the new list are
    /// removed, new ones inserted, kept ones left alone (an entry whose tier
    /// presence or tier changed is reported changed).
    void setItems(std::vector<TAppearanceTypeEntry> entries);
    void reset(std::vector<TAppearanceTypeEntry> entries) { setItems(std::move(entries)); }
    /// (type, tier) order; an entry without a tier sorts as tier 0.
    static bool lessThan(const TAppearanceTypeEntry& left, const TAppearanceTypeEntry& right);
    static bool sameKey(const TAppearanceTypeEntry& left, const TAppearanceTypeEntry& right);
    /// Same type, same tier presence and tier.
    static bool sameItem(const TAppearanceTypeEntry& left, const TAppearanceTypeEntry& right);
    /// CIP: `entries` holds the shown items (in the shown order, or once
    /// sorted), so setting them changes nothing.
    bool hasSameItems(const std::vector<TAppearanceTypeEntry>& entries) const;
    /// The entry of `row`, or an empty one for a row out of range.
    const TAppearanceTypeEntry& entry(int row) const;
    int size() const { return static_cast<int>(m_entries.size()); }

public Q_SLOTS:
    void onItemPriceVisualizationChanged() override;
    void onItemTrackingChanged() override;
    void onObjectCountsChanged() override;
    void onObjectProficiencyXPChanged() override;
    /// A type's proficiency changed: its roles are announced once the event
    /// loop runs (several changes in a row are announced together).
    void onProficiencyDataChanged(uint16_t AppearanceTypeID);

private:
    /// dataChanged over every row for `roles`.
    void notifyRolesChanged(const QList<int>& roles);
    int count(const TAppearanceTypeEntry& entry) const;
    /// Whether the list has counts (CIP: an object count storage).
    bool hasCounts() const;
    /// The type's cyclopedia type (0 without one).
    uint16_t cyclopediaTypeID(const TAppearanceTypeEntry& entry) const;
    /// The loot value frame under (style 1) or over (2) the type.
    QString lootValueImageSource(const TAppearanceTypeEntry& entry, int style) const;
    /// The type the row shows: with useDisplayTypeId, the market's show-as
    /// type of a market object; otherwise the type's cyclopedia type, or the
    /// type itself without one.
    uint16_t displayTypeID(const TAppearanceTypeEntry& entry) const;

    /// Announces the proficiency roles of every row.
    void onProficiencyTimerTimeout();

    shared::TQtConnectionManager m_clientOptionsConnections;
    shared::TQtConnectionManager m_storageConnections;
    bool m_firstDisplayFlag = false;
    bool m_secondDisplayFlag = false;
    bool m_useDisplayTypeId = false;
    config::TClientOptions* m_clientOptions = nullptr;
    QTimer m_proficiencyTimer;
    analysers::TItemPriceStorage* m_itemPriceStorage = nullptr;
    std::shared_ptr<cyclopedia::TItemTrackingStorage> m_itemTrackingStorage;
    std::shared_ptr<container::TObjectCountStorage> m_objectCountStorage;
    proficiency::TProficiencyStorage* m_proficiencyStorage = nullptr;
    CountProvider m_counts;
    std::vector<TAppearanceTypeEntry> m_entries;
};

/// The filter buttons of the item lists (CIP: TAppearanceTypeFilter, the
/// 0x68-byte value at TAppearanceTypeListModelSortFilterProxy+0x140). Each
/// selection is a mode (0 off, 1 none only, 2 any, 3 `value` only) with the
/// label the drop-down shows.
struct TAppearanceTypeFilter
{
    bool filterByLevel = false;
    bool filterByVocation = false;
    bool onlyOneHandWeapons = false;
    bool onlyTwoHandWeapons = false;
    int classificationMode = 0;
    int classification = 0;
    QString classificationName;
    int tierMode = 0;
    int tier = 0;
    QString tierName;
    int imbuementMode = 0;
    int imbuementValue = 0;
    QString imbuement;

    /// CIP: member-wise, the labels included.
    bool operator==(const TAppearanceTypeFilter& other) const;
    bool operator!=(const TAppearanceTypeFilter& other) const { return !(*this == other); }
    /// Whether `entry` passes the buttons for a player of `level` and
    /// `profession`; `tier` is the row's upgrade tier, if it has one.
    bool accepts(const TAppearanceTypeEntry& entry, std::optional<uint8_t> tier, int level, int profession) const;
};

/// Category, name and filter buttons over the list (CIP:
/// TAppearanceTypeListModelSortFilterProxy). Filter changes are applied on
/// the next event loop turn (a zero-interval single-shot timer started by
/// filterChanged), or at once by applyFilterNow.
class TAppearanceTypeListModelSortFilterProxy final : public cip::tibia::gamewindow::TAppearanceTypeListModelSortFilterProxy
{
    Q_OBJECT
public:
    /// Category identifiers of TQmlObjectCategory.
    static constexpr int AllCategories = 0xff;
    static constexpr int AllWeaponsCategory = 0x1d;
    /// CIP .
    static bool isHandWeaponCategory(int category);

    /// A flag filter (CIP: qmlcomponents::EFlagFilter): rows with the flag
    /// pass regardless, only rows with a shown flag pass, or rows with the
    /// flag are hidden.
    enum EFlagFilter {
        Ignore = 0,
        Show = 1,
        Hide = 2,
    };

    /// The orders of the list (CIP +0x1b4); anything else sorts like
    /// NameAscending.
    enum ESortMode {
        NameAscending = 1,
        NameDescending = 2,
        AverageValueDescending = 5,
        AverageValueAscending = 6,
        TotalAverageValueDescending = 7,
        TotalAverageValueAscending = 8,
        NpcValueDescending = 9,
        NpcValueAscending = 10,
        TotalNpcValueDescending = 11,
        TotalNpcValueAscending = 12,
        CountDescending = 13,
        CountAscending = 14,
        ProficiencyDescending = 15,
    };

    /// Builds its own list model with the model's display flags and client
    /// options (see TAppearanceTypeListModel).
    TAppearanceTypeListModelSortFilterProxy(bool firstDisplayFlag, bool secondDisplayFlag, bool useDisplayTypeId,
                                            config::TClientOptions* clientOptions, QObject* parent = nullptr);

    /// The list model the proxy owns.
    TAppearanceTypeListModel& model() { return m_model; }
    const TAppearanceTypeListModel& model() const { return m_model; }

    /// Takes the player whose level and vocation the filter buttons check
    /// (no rows pass without one) and hands the storages to the model.
    void connectToStorages(std::shared_ptr<game::TPlayerData> playerData, analysers::TItemPriceStorage* itemPriceStorage,
                           std::shared_ptr<cyclopedia::TItemTrackingStorage> itemTrackingStorage,
                           std::shared_ptr<container::TObjectCountStorage> objectCountStorage,
                           proficiency::TProficiencyStorage* proficiencyStorage);
    /// Drops the player and the model's storages.
    void disconnectFromStorages();

    bool filterByLevel() const override { return m_filter.filterByLevel; }
    bool filterByVocation() const override { return m_filter.filterByVocation; }
    bool onlyOneHandWeapons() const override { return m_filter.onlyOneHandWeapons; }
    bool onlyTwoHandWeapons() const override { return m_filter.onlyTwoHandWeapons; }

    /// Clears category, type set, name, buttons, type and the flag filters.
    void resetFilters();
    /// The category (or -1) with the buttons; the other filters are reset
    /// when anything changes.
    void setCategoryFilter(int category, const TAppearanceTypeFilter& filter, bool showLockerOnly);
    void setCategoryFilter(int category, bool filterByLevel, bool filterByVocation, bool oneHand, bool twoHand,
                           TAppearanceTypeFilter filter, bool showLockerOnly);
    /// The name with the buttons; the other filters are reset when the name
    /// or the buttons change.
    void setNameFilter(const QString& name, const TAppearanceTypeFilter& filter, bool showLockerOnly);
    void setNameFilter(const QString& name, bool filterByLevel, bool filterByVocation, bool oneHand, bool twoHand,
                       TAppearanceTypeFilter filter, bool showLockerOnly);
    /// Only the type shown as `typeId`; the other filters are reset.
    void setTypeFilter(uint16_t typeId);
    void setCategory(int category);
    void setFilter(const TAppearanceTypeFilter& filter);
    void setName(const QString& name);
    void setTypeId(uint16_t typeId);
    void setTypeIds(const std::set<int>& typeIds);
    void setShowLockerOnly(bool showLockerOnly);
    /// The EFlagFilter of the delivery task items.
    void setDeliveryTaskItemFilter(int filter);
    /// The EFlagFilter of the imbuement ingredients.
    void setImbuementIngredientFilter(int filter);
    /// Rows pass without any filter set (otherwise the list is empty then).
    void setAcceptWithoutFilter(bool accept);
    void setSortMode(int sortMode);
    /// Replaces the model's entries inside one filter change.
    void resetEntries(std::vector<TAppearanceTypeEntry> entries);
    /// Replaces the model's entries with one tierless row per type, inside
    /// one filter change.
    void resetTypes(const std::vector<TAppearanceTypeEntry>& types);
    /// Applies pending filter changes now.
    void applyFilterNow();

    int category() const { return m_category; }
    QString name() const { return m_name; }
    uint16_t typeId() const { return m_typeId; }
    const TAppearanceTypeFilter& filter() const { return m_filter; }
    bool showLockerOnly() const { return m_showLockerOnly; }
    int deliveryTaskItemFilter() const { return m_deliveryTaskItemFilter; }
    int imbuementIngredientFilter() const { return m_imbuementIngredientFilter; }

    /// The row of the type and tier, or -1.
    int rowOf(uint16_t typeId, uint8_t tier) const;
    /// The type's index among the accepted source rows (source order); the
    /// last accepted index without a match, -1 when no row is accepted.
    int acceptedIndexOf(uint16_t typeId, int tier) const;
    uint16_t typeIdAt(int row) const;
    uint8_t tierAt(int row) const;

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;
    bool lessThan(const QModelIndex& left, const QModelIndex& right) const override;

private:
    TAppearanceTypeListModel m_model;
    QCollator m_collator;
    QTimer m_filterTimer;
    std::shared_ptr<game::TPlayerData> m_playerData;
    int m_category = -1;
    std::set<int> m_typeIds;
    QString m_name;
    uint16_t m_typeId = 0;
    TAppearanceTypeFilter m_filter;
    bool m_acceptWithoutFilter = false;
    bool m_showLockerOnly = false;
    int m_deliveryTaskItemFilter = Ignore;
    int m_imbuementIngredientFilter = Ignore;
    int m_sortMode = NameAscending;
};

}
}
