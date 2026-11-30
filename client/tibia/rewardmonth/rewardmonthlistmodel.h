#pragma once

#include "rewardmonth/rewardmonthstorage.h"
#include "shared/simplevectorabstractlistmodel.h"

#include <cip_gen.h>

#include <QHash>
#include <QVariant>

namespace tibia {
namespace rewardmonth {

/// The reward month dialog's days (RewardMonthDialog.qml's rewardDayList; CIP:
/// rewardmonth::TRewardMonthListModel).
class TRewardMonthListModel final
    : public shared::TSimpleVectorAbstractListModel<TRewardData, cip::tibia::rewardmonth::TRewardMonthListModel>
{
    Q_OBJECT
public:
    enum Role
    {
        CaptionRole = 0x102,
        ClaimTypeRole,
        ClaimEndTimestampRole,
        IsCurrentDayRole,
        RewardInformationRole,
        RewardTooltipRole,
        IsElidedRole,
    };

    using TSimpleVectorAbstractListModel::TSimpleVectorAbstractListModel;

    QHash<int, QByteArray> roleNames() const override;

protected:
    QVariant itemData(const TRewardData& item, int role) const override;
};

/// The image URL of the day's icon in the icons-reward-month strip.
QString rewardMonthIconUrl(uint8_t iconIndex);
/// The day's cell text: its icon beside its first five rewards (amount, name),
/// then an elision row when there are more.
QString rewardInformation(const TRewardData& day);
/// The day's tooltip: its date over all its rewards.
QString rewardTooltip(const TRewardData& day);

}
}
