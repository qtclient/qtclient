#pragma once

#include "worldmap/coordinates.h"
#include "input/gameactiondispatch.h"
#include "game/tgamenotify.h"
#include "input/gameaction.h"
#include "input/gameactionmapper.h"
#include "minimap/minimapgameactionprovider.h"
#include "minimap/minimapvisiblearea.h"
#include "gamewindow/sidebarpanelcontrollerbase.h"

#include <cip_gen.h>

#include <QPointF>
#include <QPointer>

#include <memory>
#include <span>

class QQuickItem;

namespace tibia {
namespace config {
class TSidebarOptions;
}
}
namespace tibia {
namespace minimap {
class TMinimapMarkerOverlayController;
class TMinimapMarkerRenderProvider;
class TMinimapMarkerStorage;
class TMinimapRenderProvider;
class TMinimapTileStorage;
}
}
namespace tibia {
namespace qmlcomponents {
class TMinimapQuickItem;
}
}
namespace tibia {
namespace worldmap {
class TAmbientLightStorage;
}
}

namespace tibia {
namespace gamewindow {

/// MinimapPanel's controller (CIP: TMinimapController,): the
/// visible area follows the player; buttons, the rose, dragging, the wheel and
/// the minimap hotkeys move, zoom and change its floor; clicks map to game
/// actions in rule context 6. Modal hover gate , qtclient context
/// menu / marks, markers, and emulateClickOnAutomapRose are ported.
class TMinimapController final : public TSidebarPanelController<cip::tibia::gamewindow::TMinimapController>
{
    Q_OBJECT
public:
    /// Clicks on the minimap map to game actions through the client's shared mapping.
    explicit TMinimapController(std::shared_ptr<input::TGameActionMapper> GameActionMapper, QObject* parent = nullptr);
    ~TMinimapController() override;

    /// CIP : the minimap data to show; null shows nothing.
    void setTileStorage(minimap::TMinimapTileStorage* storage);
    /// The markers the panel's marker overlay shows; null shows none.
    void setMarkerStorage(minimap::TMinimapMarkerStorage* storage);
    void setAmbientLightStorage(worldmap::TAmbientLightStorage* ambientLight);
    /// The character's options the zoom lives in.
    void setSidebarOptions(config::TSidebarOptions* options);
    /// CIP v14: the base's, then the MinimapPanel's "minimap" and "timedisplay" items.
    void setPanelItem(QQuickItem* PanelItem) override;
    /// CIP v15: lets go of the minimap item, then the base's.
    void releasePanelItem() override;

    /// The minimap hotkeys (CIP , actions 93-101).
    void handleGameAction(const input::IGameAction& action);

    int currentLayer() const override;
    void setCurrentLayer(int layer) override;

    /// The shown area and its item (overlays; currentLayerChanged fires on
    /// every refresh).
    const minimap::TMinimapVisibleArea& visibleArea() const { return m_area; }
    qmlcomponents::TMinimapQuickItem* minimapItem() const;
    minimap::TMinimapTileStorage* tileStorage() const;

public Q_SLOTS:
    void updateMinimapVisibleAreaFromQuickitemSize() override;
    void onMinimapDataChanged() override;
    void onZoomOutButtonClicked() override;
    void onZoomInButtonClicked() override;
    void onMoveUpButtonClicked() override;
    void onMoveDownButtonClicked() override;
    void onCenterButtonClicked() override;
    /// CIP : re-apply rose scroll from last normalised rose mouse.
    void emulateClickOnAutomapRose() override;
    void onMinimapRoseButtonClicked(int offsetX, int offsetY) override;
    void onMinimapDragged(float deltaX, float deltaY) override;
    void onMinimapClick(int x, int y, int triggeringMouseButton, Qt::KeyboardModifiers modifiers) override;
    void onMinimapMarkerClick(QObject* pMinimapMarkerQmlRenderInfo, int TriggeringMouseButton,
                              Qt::KeyboardModifiers Modifiers) override;
    void onMinimapMouseMoved(int x, int y) override;
    void updateMouseCursor() override;
    void updateTimeDisplay() override;
    /// OPEN_CYCLOPEDIA, map tab (4), at the player's field.
    void onCyclopediaMapButtonClicked() override;

private:
    /// CIP : area to the storage, crosshair, repaint, markers, cursor.
    void refresh();
    /// The marker overlay of the panel's "minimapMarkerOverlay" item, when
    /// there are a panel and a marker storage.
    void createMarkerOverlay();
    void onPlayerPositionChanged(const worldmap::TWorldMapCoordinate& position);
    /// Fields one rose click or scroll hotkey moves: round(12 / scale).
    int scrollStep() const;
    /// CIP : the player's field is light (blue 255) on the minimap.
    bool crosshairIsDark() const;
    input::TGameActionList actionsAtMouse() const;
    /// A click on the minimap: the mapped action runs, or the context menu
    /// opens with the actions in `contextMenuOrder`.
    void dispatchClick(const input::TGameActionList& actions, int mouseButton, int modifiers,
                       std::span<const input::EGameAction> contextMenuOrder);

    minimap::TMinimapVisibleArea m_area;
    minimap::TMinimapGameActionProvider m_actions;
    std::shared_ptr<input::TGameActionMapper> m_pGameActionMapper;
    QPointer<minimap::TMinimapTileStorage> m_storage;
    std::unique_ptr<minimap::TMinimapRenderProvider> m_renderProvider;
    QPointer<worldmap::TAmbientLightStorage> m_ambientLight;
    QPointer<qmlcomponents::TMinimapQuickItem> m_minimap;
    QPointer<QQuickItem> m_timeDisplay;
    worldmap::TWorldMapCoordinate m_playerPosition = worldmap::NoCoordinate;
    QPoint m_mouse;
    float m_dragRemainderX = 0;
    float m_dragRemainderY = 0;
    /// The last mouse position on the rose, normalised to 0..1 (unset: NaN).
    QPointF m_roseMouseNormalized{ qSNaN(), qSNaN() };
    tibia::game::SoftHook m_positionHook;
    QPointer<minimap::TMinimapMarkerStorage> m_markerStorage;
    std::shared_ptr<minimap::TMinimapMarkerRenderProvider> m_markerRenderProvider;
    /// Declared after m_area: it keeps a pointer to the area.
    std::shared_ptr<minimap::TMinimapMarkerOverlayController> m_markerOverlayController;

public Q_SLOTS:
    /// The router's game actions (CIP: handleGameAction; connected to
    /// publishGameActionInternal).
    void handleGameAction(const ::tibia::input::IGameActionPtr& pGameAction)
    {
        m_gameActions.handle(pGameAction);
    }

private:
    ::tibia::input::TGameActionDispatch m_gameActions;
};

}
}
