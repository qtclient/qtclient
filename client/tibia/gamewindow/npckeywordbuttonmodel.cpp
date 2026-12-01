#include "npckeywordbuttonmodel.h"

#include <map>

namespace tibia::gamewindow {

namespace {

/// KEYWORDBUTTONICON_* -> strip cell (GENERALTRADE 0, POTIONTRADE 1, EQUIPMENTTRADE 2, SAIL 3,
/// DEPOSITALL 4, WITHDRAW 5, BALANCE 6, YES 7, NO 8, BYE 9).
const std::map<int, int>& iconCells()
{
    static const std::map<int, int> Cells = {
        { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 }, { 4, 5 }, { 5, 6 }, { 6, 4 }, { 7, 7 }, { 8, 8 }, { 9, 9 },
    };
    return Cells;
}

}

QVariant TNpcKeywordButtonModel::itemData(const TKeywordButton& button, const int role) const
{
    switch (role) {
    case ButtonImageRole:
        return imageOf(button.icon);
    case KeywordRole:
        return button.keyword;
    default:
        return {};
    }
}

QHash<int, QByteArray> TNpcKeywordButtonModel::roleNames() const
{
    return { { ButtonImageRole, "buttonImage" }, { KeywordRole, "keyword" } };
}

QString TNpcKeywordButtonModel::imageOf(const int icon)
{
    return QStringLiteral("image://%1/%2").arg(QStringLiteral("icons-npcdialog")).arg(iconCells().at(icon));
}

}
