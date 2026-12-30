#pragma once

#include "minimap/minimaptile.h"
#include "minimap/waypointsectors.h"
#include "worldmap/coordinates.h"

#include <cip_gen.h>

#include <QRect>
#include <QTimer>

#include <functional>
#include <map>
#include <set>
#include <vector>

namespace tibia {
namespace minimap {

/// What the minimap records of one field. The defaults are an unknown field's:
/// no colour, no ground, impassable and avoided.
struct TMinimapDataOfOneField
{
    /// Automap palette index; 0 when no object has an automap colour.
    uint8_t color = 0;
    /// Ground speed, 0xfe without ground.
    uint8_t cost = 0xfe;
    bool blocked = true;
    /// The planner keeps off the field: a creature or an object to avoid on
    /// it, or a walk state other than free.
    bool avoid = true;
};

/// The fields the client knows (CIP: the world storage the minimap reads).
class IMinimapWorld
{
public:
    virtual ~IMinimapWorld() = default;
    /// Whether the server described the field.
    virtual bool isKnown(const worldmap::TWorldMapCoordinate& coord) const = 0;
    virtual TMinimapDataOfOneField fieldData(const worldmap::TWorldMapCoordinate& coord) const = 0;
    /// Calls `visit` for every known field of floor `z`.
    virtual void forEachKnownField(int z, const std::function<void(const worldmap::TWorldMapCoordinate&)>& visit) const = 0;
    /// The world area projected onto floor `z`, in fields.
    virtual QRect areaOn(int z) const = 0;
};

/// The minimap tiles near the visible area and the player (CIP:
/// TMinimapTileStorage, vtable). Fields of the player's floor are
/// recorded as the server describes them; tiles leaving the area are written
/// to disk and dropped. The player movement intent handler plans on its
/// waypoint costs and its fields to avoid.
class TMinimapTileStorage final : public cip::tibia::minimap::TMinimapTileStorage
{
    Q_OBJECT
public:
    using Tiles = std::map<uint64_t, TMinimapTilePtr>;

    explicit TMinimapTileStorage(QObject* parent = nullptr);
    ~TMinimapTileStorage() override;

    void setWorld(const IMinimapWorld* world) { m_world = world; }

    /// The floor whose fields are recorded; a change records every known field of it.
    void setPlayerZ(int z);
    int playerZ() const { return m_playerZ; }
    /// Marks the fields of the world area the server left out as unseen (black).
    void markUnseen();
    /// A field the server described, or created, changed or deleted an object
    /// on: recorded when it lies on the minimap's floor.
    void onFieldChanged(const worldmap::TWorldMapCoordinate& coord);
    /// Records the world's data of the field (the defaults without one).
    void updateField(const worldmap::TWorldMapCoordinate& coord);
    void setField(const worldmap::TWorldMapCoordinate& coord, const TMinimapDataOfOneField& field);

    /// Writes and drops loaded tiles away from the area, and loads its tiles.
    void setVisibleArea(const worldmap::TWorldMapCoordinate& topLeft, const QSize& size);
    /// loadTile for the tile holding `coord`.
    void loadTileContaining(const worldmap::TWorldMapCoordinate& coord);
    /// A tile not stored yet is created empty and asked for from disk.
    void loadTile(const worldmap::TWorldMapCoordinate& id);
    /// Drops every stored tile (unsaved, its changes forgotten) and asks for
    /// the tiles of `from`'s floor from `from` to one tile past `to` from disk
    /// again (the minimap controller's answer to reloadVisibleMinimap).
    void reloadTiles(const worldmap::TWorldMapCoordinate& from, const worldmap::TWorldMapCoordinate& to);
    const Tiles& tiles() const { return m_tiles; }
    TMinimapTilePtr tileAt(const worldmap::TWorldMapCoordinate& coord) const;

    /// LOAD_DEFAULT_MINIMAP_TILES_FROM_RESOURCES: every colour + waypoint pair
    /// of Minimap_* files in `directory` (tiles named by either file, in
    /// coordinate order) replaces the stored tile, filled from it where the
    /// pair has no data, and is then read from disk again to merge the user's tile.
    void loadDefaultMinimapTilesFromResources(const QString& directory);

    /// The fields the path planner keeps off (recorded by setField).
    const std::set<worldmap::TWorldMapCoordinate>& avoidedFields() const { return m_avoidedFields; }
    /// Drops the fields to avoid the world no longer knows.
    void removeUnknownAvoidedFields();
    /// The waypoint costs of the stored tiles, per tile, as the path planner
    /// reads them.
    const TWaypointSectors& waypointSectors() const { return m_waypointSectors; }
    /// Drops the waypoint costs of the tiles `ids`.
    void removeTiles(const std::vector<worldmap::TWorldMapCoordinate>& ids);
    /// The waypoint costs of the stored tile `id` are taken from its waypoint
    /// image again; the tile must be stored.
    void updateWaypointSector(const worldmap::TWorldMapCoordinate& id);

    /// Disk results (CIP: slots 0xe8 / 0xf0).
    void onLoadingSucceeded(const TMinimapTilePtr& loaded);
    void onLoadingFailed(const worldmap::TWorldMapCoordinate& id);

public Q_SLOTS:
    /// Writes and drops every loaded tile.
    void saveAllTilesToDisk() override;

Q_SIGNALS:
    void startLoadingMinimapTileFromDisk(const worldmap::TWorldMapCoordinate& id);
    void startSavingMinimapTileToDisk(const TMinimapTilePtr& tile);
    /// Batched per event loop turn.
    void minimapTileChanged(const TMinimapTilePtr& tile);
    /// The tiles on disk were replaced (an options import): the visible
    /// minimap reads them again.
    void reloadVisibleMinimap();

private:
    /// loadTile, then the stored tile.
    TMinimapTile& ensureLoaded(const worldmap::TWorldMapCoordinate& id);
    /// Stores an empty tile for `id` (replacing any) and asks for it from disk.
    void createTile(const worldmap::TWorldMapCoordinate& id);
    /// Stores `tile` in place of its stored tile (whose data fills the fields
    /// `tile` has none for), not loaded but changed, and asks for it from disk.
    void insertDefaultTile(const TMinimapTilePtr& tile);
    void unloadOutside(const worldmap::TWorldMapCoordinate& topLeft, const QSize& size);
    void notifyChangedTiles();

    const IMinimapWorld* m_world = nullptr;
    Tiles m_tiles;
    std::set<worldmap::TWorldMapCoordinate> m_avoidedFields;
    std::set<uint64_t> m_changed;
    QTimer m_notifyTimer;
    TWaypointSectors m_waypointSectors;
    int m_playerZ = 0;
};

}
}
