#pragma once

#include "input/gameactiondispatch.h"
#include "input/gameaction.h"
#include "input/gameactionmapper.h"

#include <cip_gen.h>
#include "worldmap/coordinates.h"

#include <QPointer>
#include <QPointF>

#include <memory>
#include <optional>

class QQmlEngine;
class QQuickItem;

namespace tibia::game {
class IGameSession;
}
namespace tibia::config {
class TClientOptions;
}

namespace tibia {
namespace worldmap {
class TCreatureHUDOverlayController;
class TWorldMapGameActionProvider;
class TWorldMapTutorialMarkerOverlayController;
class TWorldMapViewport;
}
namespace qmlcomponents {
class TLightmapPaintedItem;
class TNumericalEffectOverlayQuickItem;
class TSpeechBubbleOverlayQuickItem;
class TWorldMapQuickItem;
class TWorldMapRenderProvider;
class TLenshelpManager;
}
}

namespace tibia {
namespace gamewindow {

/// MapWindowPane's mapWindowController (CIP: TMapWindowController): binds the
/// pane's items (worldmap, lightmap, worldmapCreatureHUDOverlay,
/// tutorialMarkerOverlay, speechBubbleOverlay, numericalEffectOverlay and
/// mapWindow, by objectName) to the game session's world, turns the pane's mouse
/// input into game actions, keeps the hovered thing and cursor shape per frame,
/// and holds the render options and the pane's unused width.
class TMapWindowController final : public cip::tibia::gamewindow::TMapWindowController
{
    Q_OBJECT
    /// FOV in fields. Always CIP 15×11 (HUD and classic share the same world size).
    Q_PROPERTY(int fovWidth READ fovWidth NOTIFY fovChanged)
    Q_PROPERTY(int fovHeight READ fovHeight NOTIFY fovChanged)
    /// CIP map scale: map window height / 352.
    Q_PROPERTY(qreal viewScale READ viewScale NOTIFY fovChanged)
public:
    /// `pane` is the MapWindowPane item; the controller is its mapWindowController.
    /// Clicks on the map map to game actions through the client's shared mapping;
    /// the render options come from `clientOptions`; in lenshelp mode the hovered
    /// object's lenshelp shows. qtclient: `softwareRenderer` (no light map) is the
    /// running renderer, which CipSoft reads from its global renderer choice.
    TMapWindowController(QQmlEngine* engine, QQuickItem* pane, config::TClientOptions* clientOptions,
                         std::shared_ptr<input::TGameActionMapper> GameActionMapper,
                         qmlcomponents::TLenshelpManager* lenshelpManager, bool softwareRenderer, QObject* parent = nullptr);
    ~TMapWindowController() override;

    /// Drops the game session.
    void unbind();
    /// CIP connector: the pane's items draw `GameSession`'s world, texts and
    /// numerical effects, and the mouse picks in its view; null unsets them.
    void connectToGameSession(const std::shared_ptr<game::IGameSession>& GameSession);
    /// False when the pane lacks the world map.
    bool isBound() const { return m_worldMap != nullptr; }

    int fovWidth() const { return m_fovWidth; }
    int fovHeight() const { return m_fovHeight; }
    qreal viewScale() const { return m_viewScale; }

    /// The render options: textual effects, antialiasing mode, even-multiple
    /// scaling and the light map (which needs a GPU renderer).
    void onMapWindowControllerOptionsChanged() override;
    void onMapWindowEntered() override;
    /// Also drops the provider's hover object.
    void onMapWindowExited() override;
    /// Re-emits the pane's unusedWidth.
    void onUnusedWidthChanged() override;
    void clearTrackedUseAtMouseCursorGameAction() override;
    /// Keep FOV at CIP 15×11 and refresh viewScale from the map window height.
    void syncFov();
    /// The window went full screen: with a session its camera takes the
    /// pane's mapWindowScaleFactor, then the creature HUDs refresh.
    void onFullscreenModeEntered();

public Q_SLOTS:
    /// MapWindowPane's mapWindowClicked: mouse in mapWindow pixels.
    void onMapWindowClicked(int mouseX, int mouseY, int mouseButton, int keyboardModifiers);
    /// MapWindowPane's mapWindowStartDrag: the first MOVE_OBJECT under the mouse.
    void onMapWindowStartDrag(int mouseX, int mouseY, QObject* source);
    /// MapWindowPane's mapWindowDragDropped: the drag moves to the picked field.
    void onMapWindowDragDropped(int mouseX, int mouseY);
    /// MapWindowPane's TibiaTargetSelection: publishes the TARGET_SELECTED under the click.
    void onMapWindowTargetSelected(int mouseX, int mouseY);
    /// qtclient (overlay input): an item drawn over the map window that takes the
    /// mouse itself (a Mod's chrome) reports the mouse at `mouseX`, `mouseY`
    /// in mapWindow pixels while `hovering`; the map's hover follows it like the
    /// pane's own hover. Clicks and drags under such an item go through
    /// onMapWindowClicked / onMapWindowStartDrag. Unused without one.
    void setOverlayHover(bool hovering, qreal mouseX, qreal mouseY);

Q_SIGNALS:
    void fovChanged();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    /// The use goes to the TARGET_SELECTED under the mouse; it is tracked
    /// until the next frames tell whether a window took it.
    void handleGameActionAtMouseCursor(const std::shared_ptr<const input::TGameActionUseAtMouseCursor>& action);
    /// The spell's talk aimed at the field under the mouse.
    void handleGameActionCastSpellAtMouseCursor(const input::TGameActionSpellAtMouseCursor& action);
    /// A use at the mouse waits a frame for a handler.
    void trackUseAtMouseCursorGameAction(const std::shared_ptr<const input::TGameActionUseAtMouseCursor>& action);
    /// Per frame: an untaken use at the mouse reports "no target".
    void updateTrackedUseAtMouseCursor();
    /// The mouse cursor in mapWindow pixels; none when it is off the map or a dialog is up.
    std::optional<QPointF> mouseCursorPosition() const;
    /// The field under the mouse cursor on the player's floor; none off the
    /// map, under a dialog or without a player.
    std::optional<worldmap::TWorldMapCoordinate> mouseCursorCoordinate() const;
    void applyTargetHighlightOption();
    /// In lenshelp mode: the hovered candidates' LENSHELP_SHOW, placed over its
    /// field in scene coordinates; LENSHELP_HIDE once nothing with a lenshelp is
    /// hovered any more.
    void updateLenshelpAtMouseCursor(const input::TGameActionList& candidates);

    QPoint toMapPixel(const QPointF& mapWindowPoint) const;
    /// The TARGET_SELECTED candidate at a mapWindow point, creatures first.
    input::TTargetSelectedPtr targetAt(const QPointF& mapWindowPoint) const;
    /// The hover's cursor shape and highlighted thing, once per frame.
    void updateMouseTarget();

    QQmlEngine* m_pEngine = nullptr;
    QPointer<QQuickItem> m_pane;
    QPointer<QQuickItem> m_mapWindow;
    QPointer<qmlcomponents::TWorldMapQuickItem> m_worldMap;
    QPointer<qmlcomponents::TNumericalEffectOverlayQuickItem> m_numericalEffects;
    QPointer<qmlcomponents::TSpeechBubbleOverlayQuickItem> m_speechBubbles;
    QPointer<qmlcomponents::TLightmapPaintedItem> m_lightMap;
    worldmap::TCreatureHUDOverlayController* m_creatureHuds = nullptr;
    worldmap::TWorldMapTutorialMarkerOverlayController* m_tutorialMarkers = nullptr;
    /// The game session the map shows; its pieces below.
    std::shared_ptr<game::IGameSession> m_gameSession;
    qmlcomponents::TWorldMapRenderProvider* m_provider = nullptr;
    /// The session's view: the picker reads the player's floor and visible
    /// area from it.
    worldmap::TWorldMapViewport* m_viewport = nullptr;
    std::shared_ptr<worldmap::TWorldMapGameActionProvider> m_actions;
    config::TClientOptions* m_pClientOptions = nullptr;
    std::shared_ptr<input::TGameActionMapper> m_pGameActionMapper;
    QPointer<qmlcomponents::TLenshelpManager> m_pLenshelpManager;
    /// A LENSHELP_SHOW went out for the last hover.
    bool m_lenshelpShown = false;
    bool m_softwareRenderer = false;
    int m_fovWidth = 15;
    int m_fovHeight = 11;
    qreal m_viewScale = 1;
    bool m_hovering = false;
    QPointF m_hoverPosition;
    /// CIP +0x140: the tracked use at the mouse cursor, and the frames since (+0x150).
    std::shared_ptr<const input::TGameActionUseAtMouseCursor> m_trackedUseAtMouseCursor;
    int m_trackedUseAtMouseCursorFrames = 0;

    /// MapWindowPane's mouseAreaDrag: the hover comes from its events.
    QPointer<QQuickItem> m_mapMouseArea;

public Q_SLOTS:
    /// CIP: USE_AT_MOUSECURSOR and SPELL_AT_MOUSE_CURSOR from the router
    /// (connected to publishGameActionInternal).
    void handleGameAction(const ::tibia::input::IGameActionPtr& pGameAction);
};

}
}
