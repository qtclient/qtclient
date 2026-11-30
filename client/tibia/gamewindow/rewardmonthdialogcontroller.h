#pragma once

#include "gamewindow/dialogmanager.h"
#include "qtconnectionmanager.h"

#include <cip_gen.h>

#include <QObject>
#include <QString>

#include <memory>

class QQmlEngine;
class QQuickItem;

namespace tibia {
namespace game {
class IGameSession;
class TGameSessionBase;
}
namespace rewardmonth {
class TRewardMonthListModel;
}
namespace gamewindow {

class TMessageDialogController;

/// RewardMonthDialog.qml (CIP: TRewardMonthDialogController): the reward
/// month's days from the session's TRewardMonthStorage. The session's
/// reward month handler opens it; claiming asks first when the reward would
/// waste prey wildcards or replace the active bonus.
class TRewardMonthDialogController final : public TDialogController<cip::tibia::gamewindow::TRewardMonthDialogController>
{
    Q_OBJECT
public:
    TRewardMonthDialogController(QQmlEngine* Engine, QQuickItem* DialogParentItem, QObject* parent = nullptr);
    ~TRewardMonthDialogController() override;

    /// Closes the dialog and its confirmation, then follows the session's
    /// reward month storage and handler (none without a session).
    void connectToGameSession(const std::shared_ptr<game::IGameSession>& GameSession);

    /// False without a session.
    bool showHint() const override;
    /// The days already claimed.
    int collectedRewards() const override;
    /// The storage's experience in English number format (0 without a session).
    QString experience() const override;
    QObject* rewardDayList() const override;

public Q_SLOTS:
    void claimReward(int Index) override;
    void requestClose() override;
    /// Claims the day the confirmation asked about.
    void onConfirmDialogAccepted() override;

private:
    const game::TGameSessionBase* gameSession() const;
    /// The storage's days into the list.
    void onRewardMonthDataChanged();
    /// Shows the dialog unless it is already there.
    void onOpenRewardMonthDialog();

    std::shared_ptr<game::IGameSession> m_gameSession;
    shared::TQtConnectionManager m_gameSessionConnections;
    std::unique_ptr<rewardmonth::TRewardMonthListModel> m_rewardDayList;
    std::shared_ptr<TMessageDialogController> m_confirmDialog;
    /// The day the confirmation is about, -1 for none.
    int m_pendingClaimIndex = -1;
};

}
}
