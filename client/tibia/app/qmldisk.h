#pragma once

#include <QQmlAbstractUrlInterceptor>
#include <QString>
#include <QStringList>
#include <QUrl>

class QObject;
class QQmlEngine;

namespace tibia {
namespace app {

#if defined(TIBIA_QML_DISK)

/// Disk-QML interceptor for the macos-dev / linux-dev presets.
///
/// Remaps only Mod trees to live files (dev / TIBIA_QML_DISK):
/// qrc:/qt/qml/<module>/…         → Mod qml/<module>/… (FS module;
/// in-tree mods and QTCLIENT_DEV_MOD_SOURCES)
/// qrc:/qt/qml/… under overrides  → Mod overrides/ roots (colon list)
/// Production always uses ModQmlInterceptor for Mod qrc→file remaps.
///
/// Never remaps bare qmlcomponents / LegacyControls off qrc — CipSoft QML
/// stays the cmake module so `import qmlcomponents` works and CipSoft's files are not
/// forked at runtime. Absolute /images/… from file:// documents rewrite to qrc.
class DiskQmlInterceptor final : public QQmlAbstractUrlInterceptor
{
public:
    /// overridesDirs: colon-separated Mod override roots.
    DiskQmlInterceptor(QString cipQmlDir, QString modQmlDir, QString overridesDirs);

    QUrl intercept(const QUrl& url, DataType type) override;

private:
    QUrl rewriteCipResourceUrl(const QUrl& url) const;
    QString findOverride(const QString& rel) const;

    QString m_cipQml;
    QString m_modQml;
    QStringList m_overrideRoots;
};

/// Watches QML trees and clears the component cache; F5 also clears it.
/// Existing instances keep their old tree until recreated (reopen dialog / restart).
void installQmlDiskHotReload(QQmlEngine* engine, QObject* context);

#endif

}
}
