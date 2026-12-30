#include "mapsession.h"

#include "worldmap/coordinates.h"
#include <tibia/worldmap/worldmapstorage.h>
#include "cyclopedia/cyclopediamapstaticdatastorage.h"
#include "game/currentgamesession.h"
#include "minimap/waypointcosts.h"
#include "worldmap/worldmapfield.h"

#include <cstdlib>
#include <set>

namespace tibia::game {
namespace {

using tibia::worldmap::TWorldMapField;
using tibia::worldmap::TWorldMapStorage;
using TStaticData = tibia::cyclopedia::TCyclopediaMapStaticDataStorage;

/// Where waypointCostsSnapshot takes the live minimap's costs from.
WaypointCostFactory g_waypointCostFactory;

MapPos toMapPos(const tibia::worldmap::TWorldMapCoordinate& coordinate)
{
    return { coordinate.x, coordinate.y, coordinate.z };
}

worldmap::TWorldMapCoordinate toPosition(const MapPos& p)
{
    return worldmap::TWorldMapCoordinate(p.x, p.y, static_cast<uint8_t>(p.z));
}

MapUseHit fromFieldHit(const TWorldMapField::TFieldItemHit& hit)
{
    if (!hit.ok())
        return {};
    return { true, hit.typeId, hit.stackPos };
}

/// The current session's map (null between sessions).
TWorldMapStorage* storage()
{
    return currentWorldMapStorage();
}

} // namespace

bool isWalkable(const MapPos pos, const bool ignoreCreatures)
{
    if (const TWorldMapField* tile = tibia::worldmap::fieldAt(toPosition(pos)))
        return tile->isWalkable(ignoreCreatures);
    return false;
}

MapAwareRange awareRange()
{
    const TWorldMapStorage* map = storage();
    if (!map)
        return {};
    const tibia::worldmap::TKnownAreaMargins margins = map->knownAreaMargins();
    return { .left = static_cast<uint8_t>(margins.left),
             .top = static_cast<uint8_t>(margins.top),
             .right = static_cast<uint8_t>(margins.right),
             .bottom = static_cast<uint8_t>(margins.bottom) };
}

std::vector<MapUseHit> itemHits(const MapPos pos)
{
    const TWorldMapField* tile = tibia::worldmap::fieldAt(toPosition(pos));
    if (!tile)
        return {};
    std::vector<MapUseHit> out;
    for (const auto& hit : tile->itemHits()) {
        if (const MapUseHit peeled = fromFieldHit(hit); peeled.ok)
            out.push_back(peeled);
    }
    return out;
}

MapUseHit topUseHit(const MapPos pos)
{
    const TWorldMapField* tile = tibia::worldmap::fieldAt(toPosition(pos));
    if (!tile)
        return {};
    return fromFieldHit(tile->topUseHit());
}

std::vector<MapFieldInfo> storedFieldsOnFloor(const int z)
{
    TWorldMapStorage* map = storage();
    if (!map || z < 0 || z > 15)
        return {};
    std::vector<MapFieldInfo> out;
    for (const auto& field : map->fieldList(static_cast<int8_t>(z))) {
        const worldmap::TWorldMapCoordinate& pos = field->getPosition();
        out.push_back({ { pos.x, pos.y, pos.z }, field->movementGroundSpeed(), field->isWalkable(false), !field->hasAvoidedObject() });
    }
    return out;
}

bool isKnownPosition(const MapPos pos)
{
    const TWorldMapStorage* map = storage();
    return map && map->isKnownPosition(toPosition(pos));
}

void setWaypointCostFactory(WaypointCostFactory factory)
{
    g_waypointCostFactory = std::move(factory);
}

void clearWaypointCostFactory()
{
    g_waypointCostFactory = {};
}

std::shared_ptr<tibia::minimap::TWaypointCosts> waypointCostsSnapshot()
{
    if (g_waypointCostFactory) {
        if (auto costs = g_waypointCostFactory())
            return costs;
    }
    return tibia::minimap::snapshotWaypointCosts(nullptr);
}

uint16_t staticMapSubAreaAt(const MapPos pos)
{
    return TStaticData::instance().subAreaAt(worldmap::TWorldMapCoordinate(pos.x, pos.y, pos.z));
}

bool staticMapArea(const uint16_t id, const bool subArea, StaticMapArea& out)
{
    const TStaticData& data = TStaticData::instance();
    out = {};
    out.id = id;
    out.isSubArea = subArea;
    if (subArea) {
        const TStaticData::TSubArea* found = data.subArea(id);
        if (!found)
            return false;
        out.areaId = found->areaId;
        out.name = found->name.toStdString();
        out.alias = found->alias.toStdString();
        out.label = toMapPos(found->labelCoordinate);
        out.hasMaskFile = !found->fileName.isEmpty();
        if (out.hasMaskFile) {
            out.maskOrigin = toMapPos(found->extent.origin);
            out.maskWidth = found->extent.extent.width;
            out.maskHeight = found->extent.extent.height;
        }
        return true;
    }
    const TStaticData::TArea* found = data.area(id);
    if (!found)
        return false;
    out.name = found->name.toStdString();
    out.alias = found->alias.toStdString();
    out.label = toMapPos(found->labelCoordinate);
    return true;
}

std::vector<uint16_t> staticMapAreaIds(const bool subAreas)
{
    const TStaticData& data = TStaticData::instance();
    std::vector<uint16_t> ids;
    if (subAreas) {
        for (const auto& [id, subArea] : data.subAreas())
            ids.push_back(id);
    } else {
        for (const auto& [id, area] : data.areas())
            ids.push_back(id);
    }
    return ids;
}

std::vector<uint16_t> staticMapSubAreasOfArea(const uint16_t areaId)
{
    const std::set<quint16> ids = TStaticData::instance().subAreaIdsOfArea(areaId);
    return { ids.begin(), ids.end() };
}

} // namespace tibia::game
