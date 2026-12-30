#include "minimapgameactionprovider.h"

#include "worldmap/coordinates.h"
#include "minimap/minimapmarkerstorage.h"

namespace tibia::minimap {

using A = input::EGameAction;

input::TGameActionList TMinimapGameActionProvider::actionsAt(const worldmap::TWorldMapCoordinate& coord, const TMinimapMarkerStorage* markers) const
{
    if (markers && markers->markerAt(coord))
        return markerActions(markers->markerData(coord));
    return fieldActions(coord);
}

input::TGameActionList TMinimapGameActionProvider::fieldActions(const worldmap::TWorldMapCoordinate& coord) const
{
    const auto movement = input::makeMovementIntent(coord, false);
    return {
        movement,
        input::makeSmartClick(movement),
        std::make_shared<input::TGameActionTeleportToCoordinate>(coord),
        std::make_shared<input::TGameActionContextMenu>(),
        std::make_shared<input::TGameActionShowDialogCreateMinimapMarker>(coord),
    };
}

input::TGameActionList TMinimapGameActionProvider::markerActions(const input::TMinimapMarkerData& marker) const
{
    const worldmap::TWorldMapCoordinate& coord = marker.coordinate;
    const auto movement = input::makeMovementIntent(coord, false);
    return {
        movement,
        input::makeSmartClick(movement),
        std::make_shared<input::TGameActionTeleportToCoordinate>(coord),
        std::make_shared<input::TGameActionContextMenu>(),
        std::make_shared<input::TGameActionShowDialogEditMinimapMarker>(marker),
        std::make_shared<input::TGameActionDeleteMinimapMarker>(coord),
    };
}

}
