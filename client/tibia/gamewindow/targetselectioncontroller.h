#pragma once

#include "gamewindow/gamewindowciptypes.h"
#include "input/gameaction.h"

#include <QObject>

class QQmlContext;
class QQuickItem;

namespace tibia {
namespace gamewindow {

/// CIP TTargetSelectionController: START_TARGET_SELECTION shows the target
/// cursor and lets TTargetSelectionEventFilter watch the application until a
/// mouse button or Escape ends the selection. The clicked item publishes
/// TARGET_SELECTED, then this controller TARGET_SELECTION_FINISHED.
class TTargetSelectionController final : public cip::tibia::gamewindow::TTargetSelectionController
{
    Q_OBJECT
public:
    explicit TTargetSelectionController(QQuickItem* root, QObject* parent = nullptr);
    ~TTargetSelectionController() override;

    /// Publishes this controller in the root context as
    /// tibiaTargetSelectionController.
    void registerInQmlContext(QQmlContext* RootContext);
    /// Starts a selection, whatever dialog is shown (the session's request).
    void startTargetSelection();
    bool isSelecting() const { return m_selecting; }

public Q_SLOTS:
    /// START_TARGET_SELECTION; under a shielding dialog it ends at once.
    void handleGameAction(const ::tibia::input::IGameActionPtr& pGameAction);
    /// A shielding dialog shown while selecting ends the selection.
    void onDialogVisibleChanged(bool Visible) override;
    void onTargetSelectionFinished();

Q_SIGNALS:
    void publishGameAction(const input::IGameActionPtr& action);

private:
    TTargetSelectionEventFilter* m_filter = nullptr;
    bool m_selecting = false;
};

}
}
