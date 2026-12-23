import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T

import qmlcomponents

Item {
    id: root
    signal hoverEnter()
    signal hoverLeave()
    signal mouseButtonPressed()
    signal containsCheck(var point, bool contained)

    property Component delegate: null
    property var calculateDelegatePositionCallback: null
    property alias item: delegateLoader.item
    property point lastHoverPosition: Qt.point(NaN, NaN)
    property bool enabled: true
    property bool mouseContained: false

    // The watcher object for the current registration, if any. Replaces
    // tooltipHelperConnections.target - plain property bookkeeping instead
    // of a QML Connections element's target. Connections.connectSignalsToMethods()
    // crashes when repeatedly retargeted to fresh JavaScript-owned objects
    // over the item's lifetime (see the minidump analysis that led to this
    // change); plain signal.connect()/disconnect(), used below, goes through
    // a different, unaffected code path and does not have that failure mode.
    property QtObject _currentWatcher: null

    // Where the popup actually lives. A tooltip triggered by an item that is
    // itself inside an open Popup (e.g. a ComboBox's dropdown delegate) must
    // render in that same overlay layer too, or it paints below the popup
    // regardless of z, since window.contentItem() sits underneath
    // Overlay.overlay entirely. Falls back to the plain content item when no
    // overlay exists for this window (e.g. no popup-capable controls used).
    function tooltipHostItem() {
      return T.Overlay.overlay || TooltipHelper.findWindowContentItemForQuickItem(root);
    }

    function callCaculatePositionCallbackCaller(point, contained) {
      const tooltipRoot = root;
      const loader = delegateLoader;

      if (!tooltipRoot || !loader || !loader.item) {
          return;
      }

      const delegateItem = loader.item;
      const positionCallback = tooltipRoot.calculateDelegatePositionCallback;

      if (typeof positionCallback !== "function") {
        return;
      }

      const calculatedPoint =
          positionCallback.call(tooltipRoot, point, contained);

      // The callback may unload the host or replace the delegate.
      if (!tooltipRoot ||
          !loader ||
          !delegateItem ||
          loader.item !== delegateItem) {
        return;
      }

      if (!calculatedPoint ||
          !Number.isFinite(calculatedPoint.x) ||
          !Number.isFinite(calculatedPoint.y)) {
        return;
      }

      const window = tooltipRoot.tooltipHostItem();
      if (!window) {
        return;
      }

      const windowPosition = tooltipRoot.mapToItem(window,
          Qt.point(calculatedPoint.x, calculatedPoint.y));

      if (!Number.isFinite(windowPosition.x) ||
          !Number.isFinite(windowPosition.y)) {
        return;
      }

      if (loader.x !== windowPosition.x) {
        loader.x = windowPosition.x;
      }

      // Changing x may trigger handlers that unload or replace the delegate.
      if (!tooltipRoot ||
          !loader ||
          !delegateItem ||
          loader.item !== delegateItem) {
        return;
      }

      if (loader.y !== windowPosition.y) {
        loader.y = windowPosition.y;
      }
    }

    function showTooltip() {
      let window = root.tooltipHostItem();
      if (!window) {
        return;
      }
      if (item == null) {
        delegateLoader.sourceComponent = delegate;
        delegateLoader.parent = window;
      }
      if (delegateLoader.item) {
        // Within the overlay, ordinary z comparisons among its children
        // apply normally, so give the tooltip a high z to also render above
        // other overlay content (e.g. the open popup itself), not just
        // above the control that triggered it.
        delegateLoader.z = 1000;
      }
      callCaculatePositionCallbackCaller(root.lastHoverPosition, true);
    }

    function hideTooltip() {
      if (item != null) {
        delegateLoader.sourceComponent = undefined;
      }
    }

    function recalculatePointToFitDelegateIntoWindow(point) {
      let window = root.tooltipHostItem();
      if (!window) {
        return point;
      }

      let windowPosition = root.mapToItem(window, point);
      if (delegateLoader.item) {
        let delegateItem = delegateLoader.item;

        var newX = windowPosition.x;
        var newY = windowPosition.y;

        newX = Math.max(0, Math.min(newX, window.width - delegateItem.width));
        newY = Math.max(0, Math.min(newY, window.height - delegateItem.height));

        windowPosition = Qt.point(newX, newY);
      }
      return root.mapFromItem(window, windowPosition);
    }

    onEnabledChanged: {
      if (!root.enabled) {
        const watcher = root._currentWatcher;

        hideTooltip();

        if (watcher) {
          watcher.unregister();
        }
      }
    }

    Loader {
      id: delegateLoader
    }

    MouseArea {
      id: mouseRoot
      anchors.fill: parent
      hoverEnabled: root.enabled
      acceptedButtons: Qt.NoButton
      preventStealing: true

      onEntered: () => {
        const watcher = TooltipHelper.registerTooltip(root);
        if (!watcher) {
          return;
        }

        // Each watcher gets its own closures, bound to that specific
        // instance by capture rather than by a rebindable shared "target" -
        // this is the part that replaces the old Connections element.
        const handleHoverRefresh = () => {
          const contained =
              root &&
              root.enabled &&
              watcher.contained(root) &&
              TooltipHelper.inWindow();

          if (!contained) {
            watcher.unregister();
            return;
          }

          root.mouseContained = true;
          root.lastHoverPosition = watcher.hoverPosition(root);

          root.containsCheck(root.lastHoverPosition, true);

          // The external handler may have removed/replaced the tooltip, or
          // a newer watcher may already have superseded this one.
          if (!root || root._currentWatcher !== watcher) {
            return;
          }

          root.callCaculatePositionCallbackCaller(root.lastHoverPosition, true);
        };

        const handleMouseButtonPressed = () => {
          root.mouseButtonPressed();
        };

        const handleUnregistered = () => {
          watcher.hoverRefresh.disconnect(handleHoverRefresh);
          watcher.unregistered.disconnect(handleUnregistered);
          watcher.mouseButtonPressed.disconnect(handleMouseButtonPressed);

          // root itself may already be destroyed by the time this fires -
          // e.g. the item was torn down and its queued
          // "destroyed -> watcher.unregister()" connection is only now
          // being processed. Nothing further to clean up on a dead item.
          if (!root) {
            return;
          }

          // A newer watcher may already have taken over - only this
          // watcher's own signals get disconnected above; shared root
          // state is only touched if this watcher is still the current one.
          if (root._currentWatcher !== watcher) {
            return;
          }

          const wasContained = root.mouseContained;

          root._currentWatcher = null;
          root.mouseContained = false;

          // Notify external handlers after clearing the internal state.
          if (wasContained) {
            root.hoverLeave();
          }
        };

        watcher.hoverRefresh.connect(handleHoverRefresh);
        watcher.unregistered.connect(handleUnregistered);
        watcher.mouseButtonPressed.connect(handleMouseButtonPressed);

        root._currentWatcher = watcher;
        lastHoverPosition = watcher.hoverPosition(root);
        mouseContained = true;

        // External handlers may unload the tooltip host.
        root.hoverEnter();
      }
    }
  }
