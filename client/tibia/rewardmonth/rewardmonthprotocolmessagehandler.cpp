#include "rewardmonth/rewardmonthprotocolmessagehandler.h"

#include "rewardmonth/rewardmonthstorage.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QString>

#include <cstdint>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>

namespace tibia::rewardmonth {

namespace {

using namespace ::tibia::protobuf::protocol;

/// The dialog's days, in the order the server sends them.
const char* const DayCaptions[] = {
    "December 01", "December 02", "December 03", "December 04", "December 05", "December 06", "December 07", "December 08",
    "December 09", "December 10", "December 11", "December 12", "December 13", "December 14", "December 15", "December 16",
    "December 17", "December 18", "December 19", "December 20", "December 21", "December 22", "December 23", "December 24",
    "December 25", "December 26", "December 27", "December 28", "December 29", "December 30", "December 31", "January 01",
    "January 02",  "January 03",  "January 04",  "January 05",  "January 06",  "January 07",  "January 08",  "January 09",
};

/// A reward kind of the protocol, 0..13.
uint8_t singleRewardType(const uint32_t value)
{
    if (value > 13)
        throw std::runtime_error("unhandled enum value");
    return static_cast<uint8_t>(value);
}

/// A claim type of the protocol, 0..3.
int claimTypeValue(const uint32_t value)
{
    if (value > 3)
        throw std::runtime_error("unhandled enum value");
    return static_cast<int>(value);
}

/// The icon of a day whose only reward is of `type`.
uint8_t dayIconOfRewardType(const uint8_t type)
{
    static const std::map<uint8_t, uint8_t> Icons = {
        { 13, 13 }, { 6, 8 }, { 0, 6 }, { 8, 14 }, { 1, 1 },  { 7, 12 }, { 4, 3 },
        { 12, 10 }, { 10, 5 }, { 5, 4 }, { 2, 0 }, { 11, 11 }, { 9, 7 }, { 3, 9 },
    };
    return Icons.at(type);
}

/// "+", the amount (a percentage in tenths, through "%1") and the unit; an "x"
/// unit is set apart by a space.
QString amountText(const RewardMonthSingleReward& reward)
{
    QString text = QStringLiteral("+");
    const std::string& unit = reward.unit();
    if (unit == "%")
        text += qtTrId("%1").arg(reward.value() / 10.0, 0, 'g', -1, QLatin1Char(' '));
    else
        text += QString::fromStdString(std::to_string(reward.value()));
    if (unit == "x")
        text += QLatin1Char(' ');
    text += QString::fromStdString(unit);
    return text;
}

} // namespace

TRewardMonthProtocolMessageHandler::TRewardMonthProtocolMessageHandler(std::shared_ptr<TRewardMonthStorage> storage, QObject* parent)
    : cip::tibia::rewardmonth::TRewardMonthProtocolMessageHandler(parent)
    , m_storage(std::move(storage))
{
}

TRewardMonthProtocolMessageHandler::~TRewardMonthProtocolMessageHandler() = default;

void TRewardMonthProtocolMessageHandler::handleRewardMonthDialogMessage(const GameserverMessageRewardMonthDialog& message)
{
    TRewardMonthData data;
    data.showHint = message.show_hint();
    data.experience = static_cast<int>(message.experience());
    data.preyWildcardLimit = static_cast<int>(message.prey_wildcard_limit());
    size_t index = 0;
    for (const RewardMonthDay& day : message.days()) {
        TRewardData entry;
        if (index < std::size(DayCaptions))
            entry.caption = QString::fromUtf8(DayCaptions[index]);
        for (const RewardMonthSingleReward& reward : day.rewards()) {
            TSingleReward single;
            single.amount = reward.value();
            single.type = singleRewardType(reward.reward_type());
            single.name = QString::fromStdString(reward.name());
            single.amountText = amountText(reward);
            entry.rewards.push_back(std::move(single));
        }
        entry.iconIndex = entry.rewards.size() == 1 ? dayIconOfRewardType(entry.rewards.front().type) : 2;
        entry.claimType = claimTypeValue(day.claim_type());
        entry.replacesActiveBonus = day.replaces_active_bonus();
        entry.isCurrentDay = day.current_day();
        if (day.has_claim_end_seconds())
            entry.claimEndTimestamp = QDateTime::currentDateTime().addSecs(static_cast<qint64>(day.claim_end_seconds()));
        data.days.push_back(std::move(entry));
        ++index;
    }
    m_storage->setRewardMonthData(data);
    Q_EMIT openRewardMonthDialog();
}

}
