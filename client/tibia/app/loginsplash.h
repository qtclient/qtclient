#pragma once

#include <QUrl>

class QQuickItem;
class QQuickWindow;

namespace tibia {
namespace app {

/// Canonical release splash shared by login, launcher chrome, and /play transitions.
inline constexpr char kLoginSplashRelPath[] = "images/launcher/BackgroundImage.jpg";

/// RCC fallback when the release splash is missing (CipSoft title art).
inline constexpr char kLoginSplashRccFallback[] = "qrc:/images/title.jpg";

/// `{assetBase}/images/launcher/BackgroundImage.jpg`, or empty when assetBase is unset.
QUrl loginSplashCdnUrl(const QUrl& assetBase);

/// Prefer CDN splash; on Image.Error fall back to CIP title.jpg.
/// Sets `splashImageSource` on the clientwindow placeholder for Mod QML bindings.
void applyLoginSplash(QQuickWindow* window, QQuickItem* placeholder, const QUrl& assetBase);

} // namespace app
} // namespace tibia
