#include "minimapmanager.h"

#include "cyclopedia/cyclopediamapstaticdatastorage.h"
#include "platform/platform.h"

#include <QQmlContext>

namespace tibia::minimap {

TMinimapManager::TMinimapManager(std::shared_ptr<cyclopedia::TCyclopediaMapStaticDataStorage> CyclopediaMapStaticDataStorage)
    : cip::tibia::minimap::TMinimapManager(nullptr)
    , m_pCyclopediaMapStaticDataStorage(std::move(CyclopediaMapStaticDataStorage))
{
}

void TMinimapManager::registerInQmlContext(QQmlContext* Context)
{
    Context->setContextProperty(QStringLiteral("MinimapManager"), this);
}

QString TMinimapManager::minimapDir()
{
    return tibia::platform::dataDirectory() + QStringLiteral("/minimap");
}

}
