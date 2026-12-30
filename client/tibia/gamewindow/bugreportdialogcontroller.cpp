#include "bugreportdialogcontroller.h"
#include "worldmap/coordinates.h"
#include "game/currentgamesession.h"
#include "game/gamesessionbase.h"
#include "protocol/clientmessages.h"
#include "reporting/reportingstorage.h"

#include "input/gameaction.h"

#include <QQuickItem>

#include <iterator>

namespace tibia::gamewindow {

namespace {

using A = input::EGameAction;

constexpr A Handled[] = { A::REPORT_BUG_OTHER, A::REPORT_BUG_MAP, A::REPORT_BUG_TYPO };

/// The classification rows, in the dialog's order.
constexpr TBugReportDialogController::ECategory Classifications[] = {
    TBugReportDialogController::Map,
    TBugReportDialogController::Typo,
    TBugReportDialogController::Technical,
    TBugReportDialogController::Other,
};

}

TBugReportDialogController::TBugReportDialogController(QQmlEngine* engine, QQuickItem* dialogParentItem,
                                                       QObject* parent)
    : TDialogController(QStringLiteral("BugReportDialog.qml"), engine, dialogParentItem, parent)
{
    for (const A type : Handled)
        m_gameActions.on(type, [this](const input::IGameAction& action) { return handleAction(action); });
}

TBugReportDialogController::~TBugReportDialogController()
{
}

/// REPORT_BUG_OTHER keeps the category, REPORT_BUG_MAP and REPORT_BUG_TYPO
/// (speaker and text) set theirs.
bool TBugReportDialogController::handleAction(const input::IGameAction& action)
{
    switch (action.gameActionType()) {
    case A::REPORT_BUG_OTHER:
        showReportOtherDialog();
        return true;
    case A::REPORT_BUG_MAP:
        if (const auto* bug = input::gameActionAs<input::TGameActionReportMapBug>(&action))
            showReportMapDialog(bug->coordinate());
        return true;
    case A::REPORT_BUG_TYPO:
        if (const auto* typo = input::gameActionAs<input::TGameActionReportTypo>(&action))
            showReportTypoDialog(typo->speaker(), typo->text());
        return true;
    default:
        return false;
    }
}

void TBugReportDialogController::showReportOtherDialog()
{
    closeDialog();
    show();
}

void TBugReportDialogController::showReportTypoDialog(const QString& SpeakerName, const QString& Text)
{
    closeDialog();
    m_category = Typo;
    m_speaker = SpeakerName;
    m_text = Text;
    show();
}

void TBugReportDialogController::showReportMapDialog(const worldmap::TWorldMapCoordinate& position)
{
    closeDialog();
    m_category = Map;
    m_position = position;
    show();
}

void TBugReportDialogController::show()
{
    dialog()->create();
    // The QML preselection handler first runs while the table has no rows yet.
    if (QQuickItem* item = dialog()->item()) {
        item->setProperty("preselectedClassificationIndex", -1);
        item->setProperty("preselectedClassificationIndex", preselectedClassificationIndex());
    }
    dialog()->show();
}

void TBugReportDialogController::connectToGameSession(const std::shared_ptr<game::IGameSession>& GameSession)
{
    closeDialog();
    for (const QMetaObject::Connection& connection : m_gameSessionConnections)
        disconnect(connection);
    m_gameSessionConnections.clear();
    m_gameSession = GameSession;
}

void TBugReportDialogController::closeDialog()
{
    dialog()->close();
    m_category = Other;
    m_position = worldmap::NoCoordinate;
    m_speaker.clear();
    m_text.clear();
}

void TBugReportDialogController::requestClose()
{
    closeDialog();
}

int TBugReportDialogController::preselectedClassificationIndex() const
{
    for (int row = 0; row < static_cast<int>(std::size(Classifications)); ++row) {
        if (Classifications[row] == m_category)
            return row;
    }
    return -1;
}

QStringList TBugReportDialogController::classifications() const
{
    QStringList list;
    for (const ECategory category : Classifications) {
        switch (category) {
        case Map: list.append(qtTrId("bugreport_type_map")); break;
        case Typo: list.append(qtTrId("bugreport_type_typo")); break;
        case Technical: list.append(qtTrId("bugreport_type_technical")); break;
        case Other: list.append(qtTrId("bugreport_type_other")); break;
        }
    }
    return list;
}

QString TBugReportDialogController::notAllowedReason() const
{
    const game::TGameSessionBase* session = tibia::game::currentGameSession();
    if (!session || !session->isOnline() || !session->reportingStorage())
        return qtTrId("bugreport_not_allowed_reason_not_yet_set");
    switch (session->reportingStorage()->bugReportState()) {
    case 0: return {};
    case 1: return qtTrId("bugreport_not_allowed_reason_blacklisted");
    case 2: return qtTrId("bugreport_not_allowed_reason_not_enough_loyalty");
    case 3: return qtTrId("bugreport_not_allowed_reason_too_many_reports");
    default: return qtTrId("bugreport_not_allowed_reason_not_yet_set");
    }
}

/// A row outside the table reports "other"; the dialog closes either way.
void TBugReportDialogController::requestSendBugReport(const int ClassificationIndex, const QString& Comment)
{
    const game::TGameSessionBase* session = tibia::game::currentGameSession();
    if (session && session->isOnline()) {
        const ECategory category = ClassificationIndex >= 0 && ClassificationIndex < static_cast<int>(std::size(Classifications))
            ? Classifications[ClassificationIndex]
            : Other;
        const std::string comment = Comment.toStdString();
        switch (category) {
        case Map: {
            // A map report without a field reports where the player stands.
            const worldmap::TWorldMapCoordinate position = m_position != worldmap::NoCoordinate ? m_position : session->localPlayerPosition();
            tibia::protocol::gameclient::reportBug(Map, comment, {}, {}, position);
            break;
        }
        case Typo:
            tibia::protocol::gameclient::reportBug(Typo, comment, m_speaker.toStdString(), m_text.toStdString(), worldmap::NoCoordinate);
            break;
        default: tibia::protocol::gameclient::reportBug(category, comment, {}, {}, worldmap::NoCoordinate); break;
        }
    }
    closeDialog();
}

}
