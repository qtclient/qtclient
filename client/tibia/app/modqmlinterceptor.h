#pragma once

#include <QQmlAbstractUrlInterceptor>
#include <QUrl>

namespace tibia {
namespace app {

/// Remap qrc:/qt/qml/… onto Mod filesystem trees:
/// - Mod qml modules: mods/<id>/qml/<module>/… (modQmlImportPaths)
/// - CIP bare forks: mods/<id>/overrides/<rel> for qmlcomponents/… (modOverrideRoots)
/// qtclient qrc stays bare; Mods overlay at runtime (live-reload friendly).
class ModQmlInterceptor final : public QQmlAbstractUrlInterceptor
{
public:
    QUrl intercept(const QUrl& url, DataType type) override;
};

}
}
