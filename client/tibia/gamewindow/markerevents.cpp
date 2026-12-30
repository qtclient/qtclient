#include "markerevents.h"

#include <QDebug>
#include <QVariantMap>

#include <algorithm>
#include <utility>
#include <vector>

namespace tibia::gamewindow {

QVariantList buildMarkerEvents(const std::map<int, QStringList>& MarkerEvents)
{
    std::vector<std::pair<QString, QString>> iconsAndTexts;
    for (const auto& [markerType, tooltips] : MarkerEvents) {
        QString icon;
        if (markerType == 1)
            icon = QStringLiteral("icon-rewardevent.png");
        else if (markerType == 0)
            icon = QStringLiteral("icon-seasonalevent.png");
        if (icon.isEmpty()) {
            qWarning() << "BuildMarkerEvents: no icon for marker type:" << markerType;
            continue;
        }
        iconsAndTexts.emplace_back(icon, tooltips.join(QStringLiteral("<br><br>\n")));
    }
    std::stable_sort(iconsAndTexts.begin(), iconsAndTexts.end(),
                     [](const auto& left, const auto& right) { return left.first < right.first; });

    QVariantList markers;
    markers.reserve(qsizetype(iconsAndTexts.size()));
    for (const auto& [icon, text] : iconsAndTexts)
        markers.append(QVariantMap{ { QStringLiteral("icon"), icon }, { QStringLiteral("text"), text } });
    return markers;
}

}
