#include "fpslatencyindicatorcontroller.h"

#include <QQuickItem>

#include "config/clientoptions.h"
#include "input/gameaction.h"

namespace tibia::gamewindow {

namespace {

/// The latency band QML colours the ping by: "measuring" until a ping
/// is known, then low below 200 ms, medium below 500 ms, else high.
QString latencyStateFor(const qint64 latencyMs, const bool measured)
{
    if (!measured)
        return QStringLiteral("measuring");
    if (latencyMs < 200)
        return QStringLiteral("low");
    if (latencyMs < 500)
        return QStringLiteral("medium");
    return QStringLiteral("high");
}

/// CipSoft TFPSLatencyIndicatorController getter : QString::number(d, 'f', 2).
QString formatFps(const double fps)
{
    return QString::number(fps, 'f', 2);
}

}

TFPSLatencyIndicatorController::TFPSLatencyIndicatorController(config::TClientOptions* ClientOptions, QObject* parent)
    : cip::tibia::gamewindow::TFPSLatencyIndicatorController(parent)
    , m_pClientOptions(ClientOptions)
{
    m_currentFrameRate = QStringLiteral("0");
    m_currentLatencyState = QStringLiteral("low");
    if (m_pClientOptions)
        connect(m_pClientOptions, &config::TClientOptions::fpsLagIndicatorOptionsChanged, this,
                &TFPSLatencyIndicatorController::visibilityChanged);
    Q_EMIT visibilityChanged();
}

TFPSLatencyIndicatorController::~TFPSLatencyIndicatorController() = default;

bool TFPSLatencyIndicatorController::visible() const
{
    return m_pClientOptions && m_pClientOptions->boolOption(config::EClientOption::showFpsLagIndicator);
}

void TFPSLatencyIndicatorController::update(const double frameRate, const qint64 latencyMs, const bool latencyMeasured,
                                            const bool optimizedConnectionStability, const int frameCount)
{
    m_frameCount = frameCount;
    if (m_frameRate != frameRate) {
        m_frameRate = frameRate;
        m_currentFrameRate = formatFps(frameRate);
        Q_EMIT currentFrameRateChanged();
    }
    if (m_currentLatency != latencyMs) {
        m_currentLatency = static_cast<int>(latencyMs);
        Q_EMIT currentLatencyChanged();
    }
    m_latencyMeasured = latencyMeasured;
    const QString state = latencyStateFor(latencyMs, latencyMeasured);
    if (state != m_currentLatencyState) {
        m_currentLatencyState = state;
        Q_EMIT currentLatencyStateChanged();
    }
    if (m_optimizedConnectionStability != optimizedConnectionStability) {
        m_optimizedConnectionStability = optimizedConnectionStability;
        Q_EMIT optimizedConnectionStabilityChanged();
    }
}

/// The frame count is formatted when it is read.
QString TFPSLatencyIndicatorController::currentFrameCount() const { return QString::number(m_frameCount); }

void TFPSLatencyIndicatorController::setWidgetItem(QQuickItem* item)
{
    detachWidgetItem();
    m_widgetItem = item;
    if (!item)
        return;
    item->setProperty("controller", QVariant::fromValue<QObject*>(this));
    connect(item, &QObject::destroyed, this, &TFPSLatencyIndicatorController::onWidgetQuickItemDestroyed);
}

void TFPSLatencyIndicatorController::detachWidgetItem()
{
    if (!m_widgetItem)
        return;
    disconnect(m_widgetItem, &QObject::destroyed, this, &TFPSLatencyIndicatorController::onWidgetQuickItemDestroyed);
    m_widgetItem->setProperty("controller", QVariant::fromValue<QObject*>(nullptr));
    m_widgetItem = nullptr;
}

void TFPSLatencyIndicatorController::onWidgetQuickItemDestroyed()
{
    m_widgetItem = nullptr;
}

}
