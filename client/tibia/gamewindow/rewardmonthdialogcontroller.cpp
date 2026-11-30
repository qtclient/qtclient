#include "gamewindow/rewardmonthdialogcontroller.h"

#include "game/gamesessionbase.h"
#include "gamewindow/messagedialogcontroller.h"
#include "prey/preystorage.h"
#include "rewardmonth/rewardmonthlistmodel.h"
#include "rewardmonth/rewardmonthprotocolmessagehandler.h"
#include "rewardmonth/rewardmonthstorage.h"

#include <protocol.pb.h>

#include <QCoreApplication>
#include <QLocale>

#include <algorithm>

namespace tibia::gamewindow {

namespace {

/// Asks the server for the reward of day `dayIndex`.
void sendClaim(rewardmonth::TRewardMonthProtocolMessageHandler* handler, const int dayIndex)
{
    ::tibia::protobuf::protocol::GameclientMessageRewardMonthClaim message;
    message.set_day_index(static_cast<uint32_t>(dayIndex));
    Q_EMIT handler->sendRewardMonthClaim(message);
}

} // namespace

TRewardMonthDialogController::TRewardMonthDialogController(QQmlEngine* Engine, QQuickItem* DialogParentItem, QObject* parent)
    : TDialogController(QStringLiteral("RewardMonthDialog.qml"), Engine, DialogParentItem, parent)
    , m_rewardDayList(std::make_unique<rewardmonth::TRewardMonthListModel>())
    , m_confirmDialog(std::make_shared<TMessageDialogController>(Engine, DialogParentItem))
{
    m_confirmDialog->setCloseOnButtonClicked(true);
    connect(m_confirmDialog.get(), &TMessageDialogController::acceptClicked, this,
            &TRewardMonthDialogController::onConfirmDialogAccepted);
}

TRewardMonthDialogController::~TRewardMonthDialogController() = default;

const game::TGameSessionBase* TRewardMonthDialogController::gameSession() const
{
    return dynamic_cast<const game::TGameSessionBase*>(m_gameSession.get());
}

void TRewardMonthDialogController::connectToGameSession(const std::shared_ptr<game::IGameSession>& GameSession)
{
    dialog()->close();
    m_confirmDialog->dialog()->close();
    m_pendingClaimIndex = -1;
    m_gameSessionConnections.disconnectAll();
    m_gameSession = GameSession;
    const game::TGameSessionBase* session = gameSession();
    if (!session)
        return;
    // The storage's notification is not one of the session's connections: it
    // lives as long as the storage.
    if (rewardmonth::TRewardMonthStorage* storage = session->rewardMonthStorage().get())
        connect(storage, &rewardmonth::TRewardMonthStorage::rewardMonthDataChanged, this,
                &TRewardMonthDialogController::onRewardMonthDataChanged);
    m_gameSessionConnections.add(connect(session->rewardMonthProtocolMessageHandler(),
                                         &rewardmonth::TRewardMonthProtocolMessageHandler::openRewardMonthDialog, this,
                                         &TRewardMonthDialogController::onOpenRewardMonthDialog, Qt::QueuedConnection));
}

void TRewardMonthDialogController::onRewardMonthDataChanged()
{
    const game::TGameSessionBase* session = gameSession();
    if (!session)
        return;
    m_rewardDayList->setItems(session->rewardMonthStorage()->rewardMonthData().days);
    Q_EMIT dataChanged();
}

void TRewardMonthDialogController::onOpenRewardMonthDialog()
{
    if (dialog()->item())
        return;
    dialog()->create();
    dialog()->show();
}

bool TRewardMonthDialogController::showHint() const
{
    const game::TGameSessionBase* session = gameSession();
    return session && session->rewardMonthStorage()->rewardMonthData().showHint;
}

int TRewardMonthDialogController::collectedRewards() const
{
    const game::TGameSessionBase* session = gameSession();
    if (!session)
        return 0;
    const std::vector<rewardmonth::TRewardData>& days = session->rewardMonthStorage()->rewardMonthData().days;
    // ERewardMonthClaimType::AlreadyClaimed.
    return static_cast<int>(std::count_if(days.begin(), days.end(), [](const rewardmonth::TRewardData& day) { return day.claimType == 0; }));
}

QString TRewardMonthDialogController::experience() const
{
    const game::TGameSessionBase* session = gameSession();
    const int value = session ? session->rewardMonthStorage()->rewardMonthData().experience : 0;
    return qtTrId("rewardmonth_experience").arg(QLocale(QLocale::English).toString(static_cast<qlonglong>(value)));
}

QObject* TRewardMonthDialogController::rewardDayList() const
{
    return m_rewardDayList.get();
}

/// More prey wildcards than the player can hold ask first, with the number
/// lost; so does a day that replaces the active bonus. Otherwise the claim goes
/// out at once.
void TRewardMonthDialogController::claimReward(const int Index)
{
    const game::TGameSessionBase* session = gameSession();
    if (!session)
        return;
    const rewardmonth::TRewardMonthStorage& storage = *session->rewardMonthStorage();
    const int rewardWildcards = storage.preyWildcardsOfDay(Index);
    const int currentWildcards = session->preyStorage()->preyWildcards();
    const int lostWildcards = currentWildcards + rewardWildcards - storage.preyWildcardLimit();
    if (lostWildcards > 0) {
        m_pendingClaimIndex = Index;
        m_confirmDialog->setYesNoButtons();
        m_confirmDialog->showMessage(qtTrId("rewardmonth_confirmationdialog_caption"),
                                     qtTrId("rewardmonth_confirmationdialog_text").arg(static_cast<qlonglong>(lostWildcards)));
        return;
    }
    if (storage.replacesActiveBonus(Index)) {
        m_pendingClaimIndex = Index;
        m_confirmDialog->setYesNoButtons();
        m_confirmDialog->showMessage(qtTrId("rewardmonth_confirmationdialog_bonusoverwrite_caption"),
                                     qtTrId("rewardmonth_confirmationdialog_bonusoverwrite_text"));
        return;
    }
    sendClaim(session->rewardMonthProtocolMessageHandler(), Index);
}

void TRewardMonthDialogController::requestClose()
{
    dialog()->close();
}

void TRewardMonthDialogController::onConfirmDialogAccepted()
{
    if (const game::TGameSessionBase* session = gameSession())
        sendClaim(session->rewardMonthProtocolMessageHandler(), m_pendingClaimIndex);
    m_pendingClaimIndex = -1;
}

}
