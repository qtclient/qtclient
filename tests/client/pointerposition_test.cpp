#include "input/pointerposition.h"

#include <gtest/gtest.h>

#include <QCursor>
#include <QGuiApplication>
#include <QPointingDevice>
#include <QTouchEvent>
#include <QWindow>
#include <QtGui/qpa/qwindowsysteminterface.h>

using tibia::input::pointerPosition;

TEST(PointerPosition, FollowsTouchesUntilTheMouseMoves)
{
    EXPECT_EQ(pointerPosition(), QCursor::pos());

    QWindow window;
    window.setGeometry(0, 0, 400, 700);
    window.show();
    const QPointingDevice finger(QStringLiteral("finger"), 1, QInputDevice::DeviceType::TouchScreen,
                                 QPointingDevice::PointerType::Finger, QInputDevice::Capability::Position, 1, 0);
    const QPointF tap(52, 640);
    const QEventPoint point(0, QEventPoint::State::Pressed, tap, tap);
    QTouchEvent begin(QEvent::TouchBegin, &finger, Qt::NoModifier, { point });
    QCoreApplication::sendEvent(&window, &begin);
    EXPECT_EQ(pointerPosition(), tap.toPoint());

    // Qt Quick's mouse event for the touch does not end it.
    QMouseEvent synthesized(QEvent::MouseButtonPress, QPointF(1, 1), QPointF(1, 1), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&window, &synthesized);
    EXPECT_EQ(pointerPosition(), tap.toPoint());

    const QPointF mouse(120, 30);
    QWindowSystemInterface::handleMouseEvent(&window, mouse, mouse, Qt::NoButton, Qt::NoButton, QEvent::MouseMove);
    QCoreApplication::processEvents();
    EXPECT_EQ(pointerPosition(), QCursor::pos());
    EXPECT_NE(pointerPosition(), tap.toPoint());
}

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication application(argc, argv);
    tibia::input::trackPointerPosition(&application);
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
