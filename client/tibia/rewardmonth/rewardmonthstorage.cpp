#include "rewardmonth/rewardmonthstorage.h"

namespace tibia::rewardmonth {

namespace {

/// TSingleReward::type of a prey wildcard reward.
constexpr uint8_t PreyWildcardRewardType = 2;

} // namespace

TRewardMonthStorage::TRewardMonthStorage(QObject* parent)
    : cip::tibia::rewardmonth::TRewardMonthStorage(parent)
{
}

TRewardMonthStorage::~TRewardMonthStorage() = default;

void TRewardMonthStorage::setRewardMonthData(const TRewardMonthData& data)
{
    if (&m_data != &data)
        m_data = data;
    Q_EMIT rewardMonthDataChanged();
}

int TRewardMonthStorage::preyWildcardsOfDay(const int dayIndex) const
{
    if (dayIndex >= 0 && dayIndex < static_cast<int>(m_data.days.size())) {
        for (const TSingleReward& reward : m_data.days[static_cast<size_t>(dayIndex)].rewards) {
            if (reward.type == PreyWildcardRewardType)
                return reward.amount;
        }
    }
    return 0;
}

bool TRewardMonthStorage::replacesActiveBonus(const int dayIndex) const
{
    if (dayIndex < 0 || static_cast<size_t>(dayIndex) >= m_data.days.size())
        return false;
    return m_data.days[static_cast<size_t>(dayIndex)].replacesActiveBonus;
}

}
