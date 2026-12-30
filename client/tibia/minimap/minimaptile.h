#pragma once


#include <vector>

#include "worldmap/coordinates.h"

#include <QColor>
#include <QImage>

#include <cstdint>
#include <memory>

namespace tibia {
namespace minimap {

/// Packs a tile id (or any field coordinate) into an ordered map key.
inline uint64_t coordinateKey(const worldmap::TWorldMapCoordinate& p)
{
    return (uint64_t(p.z) << 32) | (uint64_t(uint16_t(p.y)) << 16) | uint16_t(p.x);
}

/// 256x256 fields of one floor (CIP: TMinimapTile, vtable): the
/// automap colours as palette indices and the waypoint costs, both Indexed8.
class TMinimapTile
{
public:
    static constexpr int Size = 256;

    /// The id of the tile holding `coord`: x and y rounded toward zero to a
    /// multiple of the tile size (the top-left field for map coordinates).
    static worldmap::TWorldMapCoordinate idOf(const worldmap::TWorldMapCoordinate& coord)
    {
        const auto origin = [](const int32_t value) { return (value + (value < 0 ? Size - 1 : 0)) & ~(Size - 1); };
        return worldmap::TWorldMapCoordinate(origin(coord.x), origin(coord.y), coord.z);
    }

    /// The automap palette: 6x6x6 web colours, black beyond index 215.
    static QColor paletteColor(int index);
    static uint8_t paletteIndex(const QColor& color);

    /// A tile nothing is known of (colour 0, waypoint 0xfe), not loaded.
    explicit TMinimapTile(const worldmap::TWorldMapCoordinate& id);
    /// A tile read from disk: loaded and unchanged.
    TMinimapTile(const worldmap::TWorldMapCoordinate& id, QImage colors, QImage waypoints);

    const worldmap::TWorldMapCoordinate& id() const { return m_id; }

    QColor colorAt(const worldmap::TWorldMapCoordinate& coord) const;
    uint8_t waypointAt(const worldmap::TWorldMapCoordinate& coord) const;
    /// Each of these marks the tile changed only when the field's value changes.
    void setColorIndex(const worldmap::TWorldMapCoordinate& coord, uint8_t colorIndex);
    /// Records `color` as its eight-bit palette index (setColorIndex).
    void setColor(const worldmap::TWorldMapCoordinate& coord, const QColor& color);
    /// Costs above 250 clamp to 250; blocked fields cost 0xff.
    void setWaypoint(const worldmap::TWorldMapCoordinate& coord, uint8_t cost, bool blocked);
    void setField(const worldmap::TWorldMapCoordinate& coord, uint8_t colorIndex, uint8_t cost, bool blocked);

    const QImage& colorImage() const { return m_colors; }
    const QImage& waypointImage() const { return m_waypoints; }
    /// The fields the minimap has not seen (colour 0) opaque black, all others
    /// transparent; made from the colours on first use and kept from then on.
    QImage unexploredMask();

    /// Fills the fields this tile has not seen (colour 0, waypoint 0xfe) from
    /// `loaded`, then counts as loaded and changed.
    void merge(const TMinimapTile& loaded);

    bool isLoaded() const { return m_loaded; }
    void setLoaded(bool loaded) { m_loaded = loaded; }
    /// Written since it was read from disk.
    bool isChanged() const { return m_changed; }
    void setChanged() { m_changed = true; }

private:
    QPoint pixelOf(const worldmap::TWorldMapCoordinate& coord) const { return QPoint(coord.x - m_id.x, coord.y - m_id.y); }

    worldmap::TWorldMapCoordinate m_id = worldmap::NoCoordinate;
    QImage m_colors;
    QImage m_waypoints;
    QImage m_unexploredMask;
    bool m_loaded = false;
    bool m_changed = false;
};

using TMinimapTilePtr = std::shared_ptr<TMinimapTile>;

}
}
