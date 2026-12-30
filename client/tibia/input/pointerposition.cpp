#include "input/pointerposition.h"

#include <QCoreApplication>
#include <QCursor>
#include <QEvent>
#include <QObject>
#include <QTouchEvent>

#include <optional>

namespace tibia::input {

namespace {

/// The last touch, until the mouse is used again.
std::optional<QPoint> g_touchPosition;

class TPointerPositionEventFilter final : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject*, QEvent* event) override
    {
        switch (event->type()) {
        case QEvent::TouchBegin:
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd: {
            const auto* touch = static_cast<const QTouchEvent*>(event);
            if (touch->pointCount() > 0)
                g_touchPosition = touch->points().first().globalPosition().toPoint();
            break;
        }
        case QEvent::MouseMove:
        case QEvent::MouseButtonPress:
            // Only the window system's own: Qt Quick also sends its items mouse events for touches.
            if (event->spontaneous())
                g_touchPosition.reset();
            break;
        default:
            break;
        }
        return false;
    }
};

}

QPoint pointerPosition()
{
    return g_touchPosition ? *g_touchPosition : QCursor::pos();
}

void trackPointerPosition(QCoreApplication* application)
{
    application->installEventFilter(new TPointerPositionEventFilter(application));
}

}
