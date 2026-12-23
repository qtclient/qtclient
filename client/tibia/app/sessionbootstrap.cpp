#include "app/sessionbootstrap.h"

#include "platform/platform.h"

#include "app/clientoptions.h"
#include "app/graphicsrestart.h"
#include "client/gameclient.h"
#include "controllers/characterselectioncontroller.h"
#include "gamewindow/createaccountdialogcontroller.h"
#include "gamewindow/createcharacterdialogcontroller.h"
#include "gamewindow/dialogmanager.h"
#include "gamewindow/gamewindowcontroller.h"
#include "gamewindow/messagedialogcontroller.h"
#include "input/gameaction.h"

#include <QCoreApplication>
#include <QPointer>
#include <QProcess>
#include <QTimer>
#include <client/const.h>
#include <client/declarations.h>
#include <client/outfit.h>
#include <client/position.h>
#include <client/staticdata.h>
#include "container/containerciptypes.h"
#include "game/currentgamesession.h"
#include "game/gamesessionbase.h"
#include "game/mapsession.h"
#include "game/objectreference.h"

namespace tibia::app {

namespace {

using Box = gamewindow::TMessageDialogController;
using Button = Box::Button;

Box* makeBox(QObject* parent, const QString& accept, const QString& discard)
{
    auto* box = new Box(parent);
    box->setCloseOnButtonClicked(true);
    box->setTextCentered(true);
    QList<gamewindow::TMessageDialogButton*> buttons;
    if (!accept.isEmpty())
        buttons.append(new gamewindow::TMessageDialogButton(accept, Button::OK, QKeySequence(QStringLiteral("Return"))));
    if (!discard.isEmpty())
        buttons.append(new gamewindow::TMessageDialogButton(discard, Button::CANCEL, QKeySequence(QStringLiteral("Esc"))));
    box->setButtons(buttons);
    return box;
}

}

TSessionBootstrap::TSessionBootstrap(client::TGameClient* client, const LauncherEnv& env,
                                     gamewindow::TGameWindowController* gameWindow, QObject* parent)
    : QObject(parent)
    , m_client(client)
    , m_gameWindow(gameWindow)
    , m_keepRenderer(makeBox(this, {}, {}))
{
    m_keepRenderer->setYesNoButtons();

    m_createAccountService = env.createAccountUrl();

    connect(m_keepRenderer, &Box::acceptClicked, this, [] { graphicsrestart::clearPendingConfirm(); });
    connect(m_keepRenderer, &Box::discardClicked, this, [] {
        graphicsrestart::revertPending();
        tibia::platform::restartApplication();
    });
    QTimer::singleShot(0, this, &TSessionBootstrap::promptKeepGraphicsEngine);

    wireCreateCharacter();

    connect(createAccount(), &gamewindow::TCreateAccountDialogController::accountCreated, this,
            [this](const QString& email, const QString& password) {
                if (m_gameWindow) {
                    m_gameWindow->setAuthenticated(true);
                }
                m_client->submitCredentials(email, password);
            });
    if (m_gameWindow)
        bindLoginMask(m_gameWindow);
}

TSessionBootstrap::~TSessionBootstrap()
{
}

gamewindow::TCreateCharacterDialogController* TSessionBootstrap::createCharacter() const
{
    return m_client->createCharacterDialogController();
}

gamewindow::TCreateAccountDialogController* TSessionBootstrap::createAccount() const
{
    return m_client->createAccountDialogController();
}

void TSessionBootstrap::installCreateCharacter(gamewindow::TCreateCharacterDialogController* controller)
{
    if (!controller || controller == createCharacter())
        return;
    m_client->setCreateCharacterDialogController(controller);
    controller->setServiceUrl(m_createAccountService);
    wireCreateCharacter();
}

void TSessionBootstrap::wireCreateCharacter()
{
    QObject::disconnect(m_characterCreated);

    m_characterCreated =
        connect(createCharacter(), &gamewindow::TCreateCharacterDialogController::characterCreated, this,
                [this](const QString& name, const QJsonObject& reply) {
                    m_client->refreshAccount(reply);
                });
}

void TSessionBootstrap::handleGameAction(const input::IGameActionPtr& pGameAction)
{
    // CIP: the create-character dialog takes SHOW_CREATE_CHARACTER_DIALOG and the
    // character selection's auto close itself; the login session goes first.
    if (gamewindow::TCreateCharacterDialogController* controller = createCharacter(); controller && pGameAction) {
        if (pGameAction->gameActionType() == input::EGameAction::SHOW_CREATE_CHARACTER_DIALOG)
            controller->setSessionKey(m_client->loginRequestUploader()->playSessionData().sessionKey);
        controller->handleGameAction(pGameAction);
    }
    m_gameActions.handle(pGameAction);
}

void TSessionBootstrap::bindLoginMask(gamewindow::TGameWindowController* gameWindow)
{
    connect(gameWindow, &gamewindow::TGameWindowController::loginRequested, this,
            [this, gameWindow](const QString& email, const QString& password) {
                if (email.trimmed().isEmpty() || password.isEmpty())
                    return;
                // CIP hides the login mask while the account service answers.
                gameWindow->setAuthenticated(true);
            });
    connect(m_client, &client::TGameClient::showErrorAsPopupAndCriticalLog, this, [this, gameWindow](const QString&) {
        // Password login failed before a session exists: show the mask again.
        if (m_client->account().session.sessionKey.isEmpty())
            gameWindow->setAuthenticated(false);
    });
}

void TSessionBootstrap::openCreateAccount()
{
    m_client->onRequestCreateAccount();
}

void TSessionBootstrap::promptKeepGraphicsEngine()
{
    if (!graphicsrestart::pendingConfirm())
        return;
    const int renderer = ClientOptions::load().rendererIndex();
    m_keepRenderer->showMessage(qtTrId("info"),
                                qtTrId("keep_renderer_after_restart").arg(graphicsrestart::rendererDisplayName(renderer)));
}

}
