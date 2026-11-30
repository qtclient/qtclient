#include "taskboard/taskboardrewardlistmodel.h"

#include "common/plural.h"
#include "cyclopedia/cyclopediaciptypes.h"

#include <QLocale>

namespace tibia::taskboard {

int shopRewardTypeValue(const EShopRewardType type)
{
    const int value = static_cast<int>(type);
    return static_cast<unsigned>(value) - 1u < 7u ? value : 0;
}

bool paidWithEliteBountyPoints(const EShopRewardType type)
{
    return static_cast<unsigned>(type) - 5u < 3u;
}

QHash<int, QByteArray> TTaskboardRewardListModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[TitleRole] = "title";
    roles[DescriptionRole] = "description";
    roles[CostRole] = "cost";
    roles[CostStringRole] = "costString";
    roles[RewardTypeRole] = "rewardType";
    roles[IdRole] = "id";
    roles[OptionalIdRole] = "optionalId";
    roles[AddOn1Role] = "addOn1";
    roles[AddOn2Role] = "addOn2";
    roles[CanBuyRole] = "canBuy";
    roles[NoBuyReasonStringRole] = "noBuyReasonString";
    roles[AlreadyOwnedRole] = "alreadyOwned";
    roles[PaidWithEliteBountyPointsRole] = "paidWithEliteBountyPoints";
    roles[AppearanceIdRole] = "appearanceId";
    return roles;
}

QVariant TTaskboardRewardListModel::itemData(const TShopReward& item, const int role) const
{
    switch (role) {
    case TitleRole:
        // The name without its article, every word capitalised.
        return cyclopedia::capitalizeWords(
            QString::fromUtf8(common::plural(item.name.toStdString(), -1)));
    case DescriptionRole:
        return item.description;
    case CostRole:
        return item.price;
    case CostStringRole:
        return QLocale(QLocale::English).toString(static_cast<qulonglong>(item.price));
    case RewardTypeRole:
        return shopRewardTypeValue(item.type);
    case IdRole:
    case AppearanceIdRole:
        return item.appearanceId;
    case OptionalIdRole:
        return item.secondObjectTypeId;
    case AddOn1Role:
        return item.firstAddon;
    case AddOn2Role:
        return item.secondAddon;
    case CanBuyRole:
        return item.status == EShopRewardStatus::Available;
    case NoBuyReasonStringRole:
        switch (item.status) {
        case EShopRewardStatus::Available:
            return QString::fromUtf8("");
        case EShopRewardStatus::NotAvailable:
            return qtTrId("taskboard_shop_tooltip_unknown_availability");
        case EShopRewardStatus::NotEnoughPoints:
            return qtTrId("taskboard_shop_tooltip_cannot_afford");
        case EShopRewardStatus::RequiresBaseOutfit:
            return qtTrId("taskboard_shop_tooltip_requires_base_outfit");
        case EShopRewardStatus::Bought:
            return qtTrId("taskboard_shop_tooltip_already_owned");
        }
        // An unknown status answers like canBuy.
        return item.status == EShopRewardStatus::Available;
    case AlreadyOwnedRole:
        return item.status == EShopRewardStatus::Bought;
    case PaidWithEliteBountyPointsRole:
        return paidWithEliteBountyPoints(item.type);
    default:
        return {};
    }
}

}
