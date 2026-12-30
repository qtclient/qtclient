#include "minimapcontroller.h"

#include "worldmap/coordinates.h"
#include "gamewindow/contextmenucontroller.h"
#include "gamewindow/dialogmanager.h"
#include "gamewindow/mousecursorcontroller.h"
#include "input/gameaction.h"
#include "minimap/minimapmarkeroverlaycontroller.h"
#include "minimap/minimapmarkerqmlrenderinfo.h"
#include "minimap/minimapmarkerrenderprovider.h"
#include "minimap/minimapmarkerstorage.h"
#include "minimap/minimaprenderprovider.h"
#include "minimap/minimaptilestorage.h"
#include "qmlcomponents/minimapquickitem.h"
#include "worldmap/ambientlightstorage.h"
#include "worldmap/worldmapgameactionprovider.h"

#include <QGuiApplication>
#include <QQmlEngine>
#include <QQuickItem>

#include <cmath>
#include <tibia/game/gamenotify.h>
#include "game/currentgamesession.h"
#include "game/gamesessionbase.h"
#include <utility>

namespace tibia::gamewindow {

namespace {

/// The current game session while it has a local player; null otherwise.
const game::TGameSessionBase* playerSession()
{
    const game::TGameSessionBase* session = tibia::game::currentGameSession();
    return session && session->hasLocalPlayer() ? session : nullptr;
}

using A = input::EGameAction;

/// The context menu of a minimap field is "create mark", that of a marker
/// "edit mark" and "delete mark". The fields' actions here already carry the
/// marker's entries when the field has one (there is no marker overlay to
/// click), so one order serves both.
/// CIP: a click on a field offers a new marker, a click on a marker edits
/// or deletes it.
constexpr A FieldContextMenuOrder[] = { A::SHOW_DIALOG_CREATE_MINIMAP_MARKER };
constexpr A MarkerContextMenuOrder[] = { A::SHOW_DIALOG_EDIT_MINIMAP_MARKER, A::DELETE_MINIMAP_MARKER };

/// Rounds half away from zero, as std::lround does.
int roundToInt(const float v)
{
    return static_cast<int>(std::round(v));
}

}

TMinimapController::TMinimapController(std::shared_ptr<input::TGameActionMapper> GameActionMapper, QObject* parent)
    : TSidebarPanelController(parent)
    , m_pGameActionMapper(std::move(GameActionMapper))
{
    // CIP: Thais temple until the player is known.
    m_area.setCenter(worldmap::TWorldMapCoordinate(32369, 32215, 7));

    m_positionHook = tibia::game::SoftHook("onPositionChange", [this](const std::vector<std::any>& args) {
        if (!args.empty())
            if (const auto* position = std::any_cast<worldmap::TWorldMapCoordinate>(&args[0]))
                onPlayerPositionChanged(*position);
        return std::any{};
    });
    using A = input::EGameAction;
    for (const A type : { A::MINIMAP_ONE_FLOOR_UP, A::MINIMAP_ONE_FLOOR_DOWN, A::MINIMAP_ZOOM_IN, A::MINIMAP_ZOOM_OUT,
                          A::MINIMAP_SCROLL_NORTH, A::MINIMAP_SCROLL_EAST, A::MINIMAP_SCROLL_SOUTH, A::MINIMAP_SCROLL_WEST,
                          A::MINIMAP_CENTER })
        m_gameActions.on(type, [this](const input::IGameAction& action) { handleGameAction(action); });
}

TMinimapController::~TMinimapController()
{
    // qtclient: the item (and its marker overlay) goes while this controller is whole.
    releasePanelItem();
    if (m_minimap)
        m_minimap->setRenderProvider(nullptr);
}

void TMinimapController::setTileStorage(minimap::TMinimapTileStorage* storage)
{
    if (m_storage)
        disconnect(m_storage, nullptr, this, nullptr);
    m_storage = storage;
    m_renderProvider = storage ? std::make_unique<minimap::TMinimapRenderProvider>(storage, &m_area) : nullptr;
    if (m_minimap)
        m_minimap->setRenderProvider(m_renderProvider.get());
    if (storage) {
        connect(storage, &minimap::TMinimapTileStorage::minimapTileChanged, this, &TMinimapController::onMinimapDataChanged);
        connect(storage, &minimap::TMinimapTileStorage::reloadVisibleMinimap, this, [this] {
            if (m_storage)
                m_storage->reloadTiles(m_area.topLeft(), m_area.bottomRight());
        });
        if (playerSession()) {
            const worldmap::TWorldMapCoordinate pos = playerSession()->localPlayerPosition();
            if (pos != worldmap::NoCoordinate)
                onPlayerPositionChanged(pos);
        }
    }
    refresh();
}

void TMinimapController::setMarkerStorage(minimap::TMinimapMarkerStorage* storage)
{
    if (m_markerStorage)
        disconnect(m_markerStorage, nullptr, this, nullptr);
    m_markerStorage = storage;
    m_markerOverlayController.reset();
    m_markerRenderProvider = storage ? std::make_shared<minimap::TMinimapMarkerRenderProvider>(&m_area, storage) : nullptr;
    createMarkerOverlay();
    if (storage)
        connect(storage, &minimap::TMinimapMarkerStorage::markersChanged, this, &TMinimapController::onMinimapDataChanged);
    refresh();
}

void TMinimapController::createMarkerOverlay()
{
    m_markerOverlayController.reset();
    QQuickItem* overlay = panelItem() ? panelItem()->findChild<QQuickItem*>(QStringLiteral("minimapMarkerOverlay")) : nullptr;
    if (!m_markerRenderProvider || !overlay || !qmlEngine(overlay))
        return;
    m_markerOverlayController =
        std::make_shared<minimap::TMinimapMarkerOverlayController>(overlay, m_markerRenderProvider, &m_area);
    // The overlay item goes with the panel; its controller must not outlive it.
    connect(overlay, &QObject::destroyed, this, [this] { m_markerOverlayController.reset(); });
}

void TMinimapController::setAmbientLightStorage(worldmap::TAmbientLightStorage* ambientLight)
{
    if (m_ambientLight)
        disconnect(m_ambientLight, nullptr, this, nullptr);
    m_ambientLight = ambientLight;
    if (ambientLight) {
        connect(ambientLight, &worldmap::TAmbientLightStorage::normalizedTibiaTimeOfDayWasChanged, this, &TMinimapController::updateTimeDisplay);
        connect(ambientLight, &worldmap::TAmbientLightStorage::interpolatedTibiaTimeOfDayChanged, this, &TMinimapController::updateTimeDisplay);
    }
    // CIP (session setup): the time display follows the storage's signals only. The player's position
    // arrives through the onPositionChange hook (CIP: the player's positionChanged, queued).
}

void TMinimapController::setSidebarOptions(config::TSidebarOptions* options)
{
    m_area.setOptionsSource(options);
    refresh();
}

void TMinimapController::setPanelItem(QQuickItem* PanelItem)
{
    TSidebarPanelController::setPanelItem(PanelItem);
    m_minimap = PanelItem->findChild<qmlcomponents::TMinimapQuickItem*>(QStringLiteral("minimap"));
    m_timeDisplay = PanelItem->findChild<QQuickItem*>(QStringLiteral("timedisplay"));
    if (m_minimap) {
        connect(m_minimap, &QQuickItem::widthChanged, this, &TMinimapController::updateMinimapVisibleAreaFromQuickitemSize);
        connect(m_minimap, &QQuickItem::heightChanged, this, &TMinimapController::updateMinimapVisibleAreaFromQuickitemSize);
        m_minimap->setRenderProvider(m_renderProvider.get());
    }
    createMarkerOverlay();
    updateMinimapVisibleAreaFromQuickitemSize();
    updateTimeDisplay();
}

void TMinimapController::releasePanelItem()
{
    if (m_minimap) {
        disconnect(m_minimap, nullptr, this, nullptr);
        m_minimap->setRenderProvider(nullptr);
    }
    m_minimap = nullptr;
    m_timeDisplay = nullptr;
    TSidebarPanelController::releasePanelItem();
}

int TMinimapController::currentLayer() const
{
    return m_area.z();
}

// CIP .
void TMinimapController::setCurrentLayer(const int layer)
{
    if (m_area.z() == layer)
        return;
    m_area.setZ(layer);
    refresh();
    Q_EMIT currentLayerChanged();
}

void TMinimapController::updateMinimapVisibleAreaFromQuickitemSize()
{
    if (m_minimap)
        m_area.setViewportSizePx(static_cast<int>(m_minimap->width()), static_cast<int>(m_minimap->height()));
    refresh();
}

void TMinimapController::onMinimapDataChanged()
{
    refresh();
}

void TMinimapController::onZoomOutButtonClicked()
{
    m_area.zoomOut();
    refresh();
}

void TMinimapController::onZoomInButtonClicked()
{
    m_area.zoomIn();
    refresh();
}

void TMinimapController::onMoveUpButtonClicked()
{
    m_area.moveZ(-1);
    refresh();
}

void TMinimapController::onMoveDownButtonClicked()
{
    m_area.moveZ(1);
    refresh();
}

qmlcomponents::TMinimapQuickItem* TMinimapController::minimapItem() const { return m_minimap; }
minimap::TMinimapTileStorage* TMinimapController::tileStorage() const { return m_storage; }

void TMinimapController::onCyclopediaMapButtonClicked()
{
    // The cyclopedia's map tab, at the player's field.
    auto action = std::make_shared<input::TGameActionOpenCyclopedia>(4);
    if (playerSession()) {
        m_playerPosition = playerSession()->localPlayerPosition();
        action->setCoordinate(m_playerPosition);
    }
    Q_EMIT publishGameAction(action);
}

// The rose's centre recentres on the player, its arms scroll, from the last
// mouse position on the rose (normalised to 0..1; unset until known, and
// then nothing scrolls).
void TMinimapController::emulateClickOnAutomapRose()
{
    const double nx = m_roseMouseNormalized.x();
    const double ny = m_roseMouseNormalized.y();
    const double sx = nx + nx - 1.0;
    const double sy = ny + ny - 1.0;
    if (std::sqrt(sx * sx + sy * sy) < double(0.33f)) {
        onCenterButtonClicked();
        refresh();
        return;
    }
    const int step = scrollStep();
    if (nx >= double(0.66f))
        m_area.moveX(step);
    else if (nx <= double(0.33f))
        m_area.moveX(-step);
    if (ny >= double(0.66f))
        m_area.moveY(step);
    else if (ny <= double(0.33f))
        m_area.moveY(-step);
    refresh();
}

// The rose's centre recentres on the player, its arms scroll.
void TMinimapController::onMinimapRoseButtonClicked(const int offsetX, const int offsetY)
{
    if (offsetX == 0 && offsetY == 0) {
        onCenterButtonClicked();
    } else {
        const int step = scrollStep();
        if (offsetX != 0)
            m_area.moveX(offsetX * step);
        if (offsetY != 0)
            m_area.moveY(step * offsetY);
    }
    refresh();
}

// Item pixels to fields, carrying the fraction to the next drag.
void TMinimapController::onMinimapDragged(const float deltaX, const float deltaY)
{
    const float scale = m_area.scale();
    const float x = m_dragRemainderX + deltaX / scale;
    const float y = m_dragRemainderY + deltaY / scale;
    const float fieldsX = std::round(x);
    const float fieldsY = std::round(y);
    m_dragRemainderX = x - fieldsX;
    m_dragRemainderY = y - fieldsY;
    m_area.moveX(static_cast<int>(fieldsX));
    m_area.moveY(static_cast<int>(fieldsY));
    refresh();
}

void TMinimapController::dispatchClick(const input::TGameActionList& actions, const int mouseButton, const int modifiers,
                                       const std::span<const input::EGameAction> contextMenuOrder)
{
    const input::IGameActionPtr action = m_pGameActionMapper->map(actions, input::TGameActionMapper::MinimapContext, static_cast<Qt::MouseButton>(mouseButton), modifiers);
    if (!action)
        return;
    if (action->gameActionType() != A::CONTEXT_MENU) {
        Q_EMIT publishGameAction(action);
        return;
    }
    const input::TGameActionList entries = input::contextMenuActions(actions, contextMenuOrder);
    if (entries.empty())
        return;
    if (TContextMenuController* menu = TContextMenuController::instance())
        menu->showGameActions(entries, input::TGameActionMapper::MinimapContext, *m_pGameActionMapper);
}

void TMinimapController::onMinimapClick(const int x, const int y, const int triggeringMouseButton, const Qt::KeyboardModifiers modifiers)
{
    m_mouse = QPoint(x, y);
    dispatchClick(m_actions.actionsAt(m_area.itemToWorld(m_mouse), m_markerStorage), triggeringMouseButton, static_cast<int>(modifiers),
                  FieldContextMenuOrder);
}

void TMinimapController::onMinimapMarkerClick(QObject* pMinimapMarkerQmlRenderInfo, const int TriggeringMouseButton,
                                              const Qt::KeyboardModifiers Modifiers)
{
    // The clicked marker's actions; the context menu lists edit, then delete.
    const auto* info = qobject_cast<minimap::TMinimapMarkerQmlRenderInfo*>(pMinimapMarkerQmlRenderInfo);
    if (!info)
        return;
    const minimap::TMinimapMarker marker = info->marker();
    dispatchClick(m_actions.markerActions(input::TMinimapMarkerData{ marker.coordinate, marker.icon, marker.description }),
                  TriggeringMouseButton, static_cast<int>(Modifiers),
                  MarkerContextMenuOrder);
}

void TMinimapController::onMinimapMouseMoved(const int x, const int y)
{
    m_mouse = QPoint(x, y);
    updateMouseCursor();
}

// CIP : the shape a left click would show, on the minimap layer.
void TMinimapController::updateMouseCursor()
{
    // CIP : stop hover candidates while a modal dialog is open.
    if (TDialogStackController* dialogs = TDialogStackController::instance(); dialogs && !dialogs->isEmpty()) {
        if (auto* cursor = TMouseCursorController::instance())
            cursor->setLayerShape(TMouseCursorController::Minimap, TMouseCursorController::Default);
        return;
    }
    const int modifiers = static_cast<int>(QGuiApplication::queryKeyboardModifiers());
    const input::IGameActionPtr action = m_pGameActionMapper->map(actionsAtMouse(), input::TGameActionMapper::MinimapContext, Qt::LeftButton, modifiers);
    const int shape = action ? worldmap::TWorldMapGameActionProvider::cursorShapeOf(action) : TMouseCursorController::Default;
    if (auto* cursor = TMouseCursorController::instance())
        cursor->setLayerShape(TMouseCursorController::Minimap, shape);
}

// CIP .
void TMinimapController::updateTimeDisplay()
{
    if (!m_timeDisplay || !m_ambientLight)
        return;
    m_timeOfDayNormalized = m_ambientLight->normalizedTibiaTimeOfDay();
    Q_EMIT timeOfDayChanged();
}

void TMinimapController::handleGameAction(const input::IGameAction& action)
{
    switch (action.gameActionType()) {
    case A::MINIMAP_ONE_FLOOR_UP:
        m_area.moveZ(-1);
        break;
    case A::MINIMAP_ONE_FLOOR_DOWN:
        m_area.moveZ(1);
        break;
    case A::MINIMAP_ZOOM_IN:
        m_area.zoomIn();
        break;
    case A::MINIMAP_ZOOM_OUT:
        m_area.zoomOut();
        break;
    case A::MINIMAP_SCROLL_NORTH:
        m_area.moveY(-scrollStep());
        break;
    case A::MINIMAP_SCROLL_EAST:
        m_area.moveX(scrollStep());
        break;
    case A::MINIMAP_SCROLL_SOUTH:
        m_area.moveY(scrollStep());
        break;
    case A::MINIMAP_SCROLL_WEST:
        m_area.moveX(-scrollStep());
        break;
    case A::MINIMAP_CENTER:
        onCenterButtonClicked();
        return;
    default:
        return;
    }
    refresh();
}

void TMinimapController::refresh()
{
    if (m_storage)
        m_storage->setVisibleArea(m_area.topLeft(), m_area.size());

    bool crosshairVisible = false;
    if (playerSession() && m_minimap) {
        m_playerPosition = playerSession()->localPlayerPosition();
        if (m_playerPosition.z == m_area.topLeft().z) {
            const QPoint crosshair = m_area.worldToItem(m_playerPosition.x, m_playerPosition.y);
            m_minimap->setProperty("crosshairX", crosshair.x());
            m_minimap->setProperty("crosshairY", crosshair.y());
            m_minimap->setProperty("crosshairIsDark", crosshairIsDark());
            crosshairVisible = true;
        }
    }
    if (m_minimap) {
        m_minimap->setProperty("crosshairVisible", crosshairVisible);
        m_minimap->update();
    }
    if (m_markerOverlayController)
        m_markerOverlayController->update();
    updateMouseCursor();
    Q_EMIT currentLayerChanged();
}

// CIP : the area follows the player.
void TMinimapController::onPlayerPositionChanged(const worldmap::TWorldMapCoordinate& position)
{
    if (m_area.center() == position)
        return;
    m_playerPosition = position;
    m_area.setCenter(position);
    refresh();
}

// CIP .
void TMinimapController::onCenterButtonClicked()
{
    if (!playerSession())
        return;
    m_playerPosition = playerSession()->localPlayerPosition();
    if (m_area.center() != m_playerPosition)
        m_area.setCenter(m_playerPosition);
    refresh();
}

int TMinimapController::scrollStep() const
{
    return roundToInt(12.0f / m_area.scale());
}

bool TMinimapController::crosshairIsDark() const
{
    if (!m_storage)
        return false;
    const minimap::TMinimapTilePtr tile = m_storage->tileAt(m_playerPosition);
    return tile && tile->colorAt(m_playerPosition).blue() == 0xff;
}

input::TGameActionList TMinimapController::actionsAtMouse() const
{
    return m_actions.actionsAt(m_area.itemToWorld(m_mouse), m_markerStorage);
}

}
