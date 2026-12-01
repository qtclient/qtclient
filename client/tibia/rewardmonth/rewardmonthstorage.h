#pragma once

// The reward month: the session's reward month dialog data.

#include <cip_gen.h>

#include <QDateTime>
#include <QObject>
#include <QString>

#include <cstdint>
#include <optional>
#include <vector>

namespace tibia {
namespace rewardmonth {

/// One reward of a day.
struct TSingleReward
{
    /// The server's amount (tenths for a percentage).
    int amount = 0;
    /// The reward kind, 0..13 (2: prey wildcards).
    uint8_t type = 0;
    /// "+" and the amount with its unit ("+1.5%", "+3 x").
    QString amountText;
    QString name;
};

/// One day of the reward month (CIP: rewardmonth::TRewardData).
struct TRewardData
{
    /// The day's date ("December 01" .. "January 09").
    QString caption;
    /// The day's cell of the icons-reward-month strip: the kind of a day with a
    /// single reward, 2 otherwise.
    uint8_t iconIndex = 2;
    /// When the claim window ends (or opens, for a future day).
    std::optional<QDateTime> claimEndTimestamp;
    /// qmlcomponents::enums::ERewardMonthClaimType: 0 claimed, 1 missed, 2 claimable, 3 claimable later.
    int claimType = 3;
    std::vector<TSingleReward> rewards;
    /// Claiming replaces the player's active reward month bonus.
    bool replacesActiveBonus = false;
    bool isCurrentDay = false;
};

/// The reward month dialog's message.
struct TRewardMonthData
{
    bool showHint = false;
    int experience = 0;
    /// The most prey wildcards a player can hold (53 until the server says).
    int preyWildcardLimit = 53;
    std::vector<TRewardData> days;
};

/// The reward month dialog's data of the session (CIP: rewardmonth::TRewardMonthStorage).
class TRewardMonthStorage final : public cip::tibia::rewardmonth::TRewardMonthStorage
{
    Q_OBJECT
public:
    explicit TRewardMonthStorage(QObject* parent = nullptr);
    ~TRewardMonthStorage() override;

    /// Takes the dialog's data; always notifies.
    void setRewardMonthData(const TRewardMonthData& data);
    const TRewardMonthData& rewardMonthData() const { return m_data; }

    int preyWildcardLimit() const { return m_data.preyWildcardLimit; }
    /// The prey wildcards day `dayIndex` gives (its first prey wildcard reward), 0 if none.
    int preyWildcardsOfDay(int dayIndex) const;
    /// Whether claiming day `dayIndex` replaces the active bonus; false for no such day.
    bool replacesActiveBonus(int dayIndex) const;

private:
    TRewardMonthData m_data;
};

}
}
