#pragma once

#include <QPoint>

class QCoreApplication;

namespace tibia::input {

/// qtclient: where the player points, in global coordinates. QCursor::pos() only knows the
/// mouse: Qt Quick consumes every touch before Qt moves the cursor for it, so on a
/// touch screen the cursor stays where it was (off every screen if there never was a
/// mouse).
QPoint pointerPosition();

/// Follows the touches of `application`; call once, before the first window shows.
void trackPointerPosition(QCoreApplication* application);

}
