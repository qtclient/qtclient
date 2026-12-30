#pragma once

#include "game/gameciptypes.h"
#include "gamewindow/dialogmanager.h"
#include "qtconnectionmanager.h"

#include <cip_gen.h>

#include <QTimer>

#include <memory>

namespace tibia {
namespace game {
class IGameSession;
}
namespace gamewindow {

/// BossDifficultySelectionDialog.qml (CIP: gamewindow::TBossDifficultySelectionDialogController).
/// The server opens it before a lever boss fight; changing the spinner previews
/// the difficulty after 500 ms, Start / Cancel answer (Start at most once a
/// second). The server closes it.
class TBossDifficultySelectionDialogController final
    : public TDialogController<cip::tibia::gamewindow::TBossDifficultySelectionDialogController>
{
    Q_OBJECT
public:
    TBossDifficultySelectionDialogController(QQmlEngine* engine, QQuickItem* dialogParentItem, QObject* parent = nullptr);

    /// Restarts the preview timer when the value changes (no notify: the
    /// spinner already shows it).
    void setSelectedDifficulty(int v) override;

    /// Takes the open message's data and shows the dialog.
    void showDialog(const game::TBossDifficultySelectionDialogData& data);
    /// Closes the dialog and follows the session's boss difficulty selection
    /// handler: it opens, updates and closes the dialog.
    void connectToGameSession(const std::shared_ptr<game::IGameSession>& GameSession);
    /// Stops both timers and closes the dialog.
    void close();

public Q_SLOTS:
    /// Drops a pending preview and answers "cancel" with the selection context.
    void onCancelClicked() override;
    /// Only for the active user, and not again within a second of the last
    /// start: drops a pending preview and answers "start" with the selection
    /// context and the selected difficulty.
    void onStartClicked() override;

private:
    /// Takes new modifiers when they differ; the selection follows the server's
    /// only when this player cannot change it.
    void updateDialog(const game::TBossDifficultySelectionDialogUpdateData& data);
    /// Sends the boss difficulty selection client message.
    void sendSelection(uint32_t action, bool withDifficulty) const;

    shared::TQtConnectionManager m_gameSessionConnections;
    std::shared_ptr<game::IGameSession> m_gameSession;
    /// The last update part, compared against the next update.
    game::TBossDifficultySelectionDialogUpdateData m_updateData;
    uint32_t m_context = 0;
    /// Single shot, 500 ms: sends a preview of the selected difficulty.
    QTimer m_previewTimer;
    /// Single shot, 1000 ms: Start is ignored while it runs.
    QTimer m_startCooldownTimer;
};

}
}
