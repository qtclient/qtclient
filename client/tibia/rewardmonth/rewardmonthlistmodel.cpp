#include "rewardmonth/rewardmonthlistmodel.h"

#include <QCoreApplication>
#include <QMetaType>

#include <algorithm>
#include <cstddef>
#include <string>

namespace tibia::rewardmonth {

namespace {

const QLatin1StringView RowStart("<tr>");
const QLatin1StringView RowEnd("</tr>");
const QLatin1StringView IconCellStart("<td style='text-align: right; padding-right: 12px;' rowspan='");
const QLatin1StringView AttributeEnd("'>");
const QLatin1StringView ImageStart("<img src='");
const QLatin1StringView AmountCellStart("<td style='text-align: right; padding-right: 12px;'>");
const QLatin1StringView NameCellStart("<td>");
const QLatin1StringView CellEnd("</td>");

/// The rows rewardInformation lists.
constexpr size_t MaxShownRewards = 5;

/// The icon cell spanning `rows` rows.
void appendIconCell(QString& text, const size_t rows, const QString& icon)
{
    text += IconCellStart;
    text += QString::fromStdString(std::to_string(rows));
    text += AttributeEnd;
    text += ImageStart;
    text += icon;
    text += AttributeEnd;
    text += CellEnd;
}

/// The amount and name cells, then the row's end.
void appendRewardCells(QString& text, const QString& amount, const QString& name)
{
    text += AmountCellStart;
    text += amount;
    text += CellEnd;
    text += NameCellStart;
    text += name;
    text += CellEnd;
    text += RowEnd;
}

} // namespace

QString rewardMonthIconUrl(const uint8_t iconIndex)
{
    return QStringLiteral("image://%1/%2").arg(QLatin1StringView("icons-reward-month")).arg(static_cast<int>(iconIndex));
}

QString rewardInformation(const TRewardData& day)
{
    QString text = QString::fromUtf8("");
    const QString icon = rewardMonthIconUrl(day.iconIndex);
    const size_t count = day.rewards.size();
    if (count != 0) {
        const size_t shown = std::min(count, MaxShownRewards);
        text += RowStart;
        // The icon spans one row more than the rewards it stands beside.
        appendIconCell(text, shown + 1, icon);
        appendRewardCells(text, day.rewards[0].amountText, day.rewards[0].name);
        if (count < 2)
            return text;
        for (size_t i = 1; i < shown; ++i) {
            text += RowStart;
            appendRewardCells(text, day.rewards[i].amountText, day.rewards[i].name);
        }
    }
    if (count > MaxShownRewards) {
        text += RowStart;
        appendRewardCells(text, qtTrId("rewardmonth_singlereward_elide"), qtTrId("rewardmonth_singlereward_elide"));
    }
    return text;
}

QString rewardTooltip(const TRewardData& day)
{
    QString text = QString::fromUtf8("");
    const QString icon = rewardMonthIconUrl(day.iconIndex);
    text += QLatin1StringView("<div style=' text - align : left; margin - bottom : 4px; '>");
    text += day.caption;
    text += QLatin1StringView("</div>");
    text += QLatin1StringView("<hr style=' border : none; border - top : 1px solid #000; margin : 0 0 8px 0; '>");
    text += QLatin1StringView("<table style = ' border - collapse : collapse; width : 100 % ; '>");
    text += QLatin1StringView("<tbody>");
    const size_t count = day.rewards.size();
    if (count == 0)
        return text;
    text += RowStart;
    appendIconCell(text, count, icon);
    appendRewardCells(text, day.rewards[0].amountText, day.rewards[0].name);
    for (size_t i = 1; i < count; ++i) {
        text += RowStart;
        appendRewardCells(text, day.rewards[i].amountText, day.rewards[i].name);
    }
    return text;
}

QHash<int, QByteArray> TRewardMonthListModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[CaptionRole] = "caption";
    roles[ClaimTypeRole] = "claimType";
    roles[ClaimEndTimestampRole] = "claimEndTimestamp";
    roles[IsCurrentDayRole] = "isCurrentDay";
    roles[RewardInformationRole] = "rewardInformation";
    roles[RewardTooltipRole] = "rewardTooltip";
    roles[IsElidedRole] = "isElided";
    return roles;
}

QVariant TRewardMonthListModel::itemData(const TRewardData& item, const int role) const
{
    switch (role) {
    case CaptionRole:
        return item.caption;
    case ClaimTypeRole:
        return QVariant::fromValue(static_cast<cip::tibia::qmlcomponents::enums::ERewardMonthClaimType>(item.claimType));
    case ClaimEndTimestampRole:
        // QML compares it with null while the day has no claim window.
        if (!item.claimEndTimestamp)
            return QVariant::fromMetaType(QMetaType::fromType<std::nullptr_t>());
        return QVariant(*item.claimEndTimestamp);
    case IsCurrentDayRole:
        return item.isCurrentDay;
    case RewardInformationRole:
        return rewardInformation(item);
    case RewardTooltipRole:
        return rewardTooltip(item);
    case IsElidedRole:
        return item.rewards.size() > MaxShownRewards;
    default:
        return {};
    }
}

}
