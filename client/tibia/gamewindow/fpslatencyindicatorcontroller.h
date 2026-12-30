#pragma once

class QQuickItem;

#include <cip_gen.h>

#include <QPointer>

namespace tibia {
namespace config {
class TClientOptions;
}
}

namespace tibia {
namespace gamewindow {

/// FpsLatencyIndicator.qml (CIP TFPSLatencyIndicatorController): the frame
/// rate, frame count, latency (and its band) and the connection stability
/// optimisation the game client hands it; visible while the client options'
/// showFpsLagIndicator is set (TOGGLE_FPS_LATENCY_INDICATOR flips it).
class TFPSLatencyIndicatorController final : public cip::tibia::gamewindow::TFPSLatencyIndicatorController
{
    Q_OBJECT
public:
    /// CIP: the indicator item shows this controller; a destroyed item lets go of it.
    void setWidgetItem(QQuickItem* item);
    /// CIP: made with the client options; their FPS lag indicator options
    /// signal the visibility.
    explicit TFPSLatencyIndicatorController(config::TClientOptions* ClientOptions, QObject* parent = nullptr);
    ~TFPSLatencyIndicatorController() override;

    /// CIP: the client options' showFpsLagIndicator (false without options).
    bool visible() const override;

    /// CIP: the game client's values before a frame renders; each property
    /// signals when it changed (the frame count silently).
    void update(double frameRate, qint64 latencyMs, bool latencyMeasured, bool optimizedConnectionStability, int frameCount);
    QString currentFrameCount() const override;

private:
    /// CIP: the item lets go of this controller.
    void detachWidgetItem();
    /// CIP: the destroyed item is forgotten.
    void onWidgetQuickItemDestroyed();
    QPointer<QQuickItem> m_widgetItem;

    config::TClientOptions* m_pClientOptions = nullptr;
    double m_frameRate = 0.0;
    bool m_latencyMeasured = true;
    /// The frame count of the last update.
    int m_frameCount = 0;
};

}
}
