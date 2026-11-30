#pragma once

#include <QStringList>
#include <QVariantList>

#include <map>

namespace tibia::gamewindow {

/// The marker icons of one calendar day for TibiaCalendarDay.qml: one
/// `{icon, text}` map per marker type of `MarkerEvents` (marker type → the
/// tooltips of its events), the tooltips joined by blank lines, sorted by
/// icon. A marker type without an icon is logged and left out.
QVariantList buildMarkerEvents(const std::map<int, QStringList>& MarkerEvents);

}
