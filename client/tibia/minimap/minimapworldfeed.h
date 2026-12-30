#pragma once

#include "worldmap/coordinates.h"
#include "minimap/minimaptilestorage.h"

namespace tibia {
namespace minimap {

/// qtclient IMinimapWorld over engine tiles (CIP fieldData / isKnown / areaOn).
/// Tile/volume churn is driven by TWorldMapStorage signals on TMinimapManager.
class TMinimapWorldFeed final : public IMinimapWorld
{
public:
    explicit TMinimapWorldFeed(TMinimapTileStorage& storage);
    ~TMinimapWorldFeed() override;

    bool isKnown(const worldmap::TWorldMapCoordinate& coord) const override;
    TMinimapDataOfOneField fieldData(const worldmap::TWorldMapCoordinate& coord) const override;
    void forEachKnownField(int z, const std::function<void(const worldmap::TWorldMapCoordinate&)>& visit) const override;
    QRect areaOn(int z) const override;

private:
    TMinimapTileStorage& m_storage;
};

}
}
