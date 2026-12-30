#pragma once

#include "container/containerciptypes.h"

#include <cip_gen.h>

#include <QPointer>

#include <vector>

namespace tibia {
namespace analysers {
class TItemPriceStorage;
}
namespace config {
class TClientOptions;
}
namespace gamewindow {

/// A container's slots for container.qml's grid (CIP:
/// TAppearanceInstanceListModel, vtable , data):
/// its objects, then empty slots up to the minimum row count. Loot-value
/// frames and managed-container tooltips follow TItemInfoStorage /
/// container::managedContainerTooltip.
class TAppearanceInstanceListModel final : public cip::tibia::gamewindow::TAppearanceInstanceListModel
{
    Q_OBJECT
public:
    enum Role
    {
        TypeIdRole = Qt::UserRole + 1,
        CumulativeCountRole,
        TypeCountRole,
        CountStringRole,
        AlternativeSlotStringRole,
        LiquidTypeRole,
        HookDirectionRole,
        LootValueImageUnderItemRole,
        LootValueImageOverItemRole,
        ManagedContainerTooltipRole,
        UpgradeTierRole,
        DecoItemObjectIdRole,
    };

    /// The loot-value frames follow `ClientOptions` (colorizeLootStyle,
    /// gameWindowShowLootHighlighting; refreshed on its
    /// appearanceTypeListModelOptionsChanged).
    explicit TAppearanceInstanceListModel(config::TClientOptions* ClientOptions, QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    /// CIP : every row goes and comes back.
    void setMinimumRows(int rows);
    /// CIP : rows come and go at the end, and every row is
    /// signalled as changed. Appearance infos only — no ItemPtr.
    void setObjects(std::vector<container::TInventorySlot> objects);
    const std::vector<container::TInventorySlot>& objects() const { return m_objects; }
    /// Options showExpireInContainers and showExpireWhenUnused.
    void setExpireOptions(bool showExpire, bool whenUnused);
    /// The slots whose text counts down, as time passes.
    void refreshClocks();
    /// Re-read loot-value frames after prices or colorizeLootStyle change.
    void refreshLootValues();
    /// The type counts follow `counts` (the session's inventory counts);
    /// nullptr detaches.
    void setObjectCountStorage(container::TObjectCountStorage* counts);
    /// qtclient: the loot-value frames' prices (the session's item price storage);
    /// nullptr shows none.
    void setItemPriceStorage(analysers::TItemPriceStorage* prices);
    /// Every row's typeCount and countString change.
    void onObjectCountsChanged() override;

private:
    /// The loot-value frame under (style 1) or over (2) the object.
    QString lootValueImageSource(const container::TInventorySlot& slot, int style) const;

    std::vector<container::TInventorySlot> m_objects;
    QPointer<config::TClientOptions> m_clientOptions;
    QPointer<analysers::TItemPriceStorage> m_prices;
    QMetaObject::Connection m_pricesConfigurationChanged;
    QMetaObject::Connection m_pricesMarketAvailable;
    QMetaObject::Connection m_objectCountsChanged;
    QPointer<container::TObjectCountStorage> m_objectCounts;
    int m_minimumRows = 0;
    bool m_showExpire = true;
    bool m_showExpireWhenUnused = false;
};

}
}
