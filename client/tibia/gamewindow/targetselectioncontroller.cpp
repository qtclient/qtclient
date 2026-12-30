#include "targetselectioncontroller.h"

#include "gamewindow/dialogmanager.h"
#include "gamewindow/mousecursorcontroller.h"

#include <QGuiApplication>
#include <QQmlContext>

namespace tibia::gamewindow {

namespace {

void showTargetCursor(const bool selecting)
{
    if (TMouseCursorController* cursor = TMouseCursorController::instance())
        cursor->setTargetSelection(selecting);
}

}

TTargetSelectionController::TTargetSelectionController(QQuickItem* root, QObject* parent)
    : cip::tibia::gamewindow::TTargetSelectionController(parent)
    , m_filter(new TTargetSelectionEventFilter(root, this))
{
    connect(m_filter, &TTargetSelectionEventFilter::targetSelectionFinished, this,
            &TTargetSelectionController::onTargetSelectionFinished);
}

TTargetSelectionController::~TTargetSelectionController() = default;

void TTargetSelectionController::registerInQmlContext(QQmlContext* RootContext)
{
    RootContext->setContextProperty(QStringLiteral("tibiaTargetSelectionController"), this);
}

void TTargetSelectionController::startTargetSelection()
{
    m_selecting = true;
    showTargetCursor(true);
    m_filter->setInitialButtons(QGuiApplication::mouseButtons());
    qApp->installEventFilter(m_filter);
}

void TTargetSelectionController::handleGameAction(const input::IGameActionPtr& pGameAction)
{
    if (!pGameAction || pGameAction->gameActionType() != input::EGameAction::START_TARGET_SELECTION)
        return;
    if (TDialogStackController::isAnyShieldingDialogStacked())
        onTargetSelectionFinished();
    else
        startTargetSelection();
}

void TTargetSelectionController::onDialogVisibleChanged(const bool Visible)
{
    if (m_selecting && Visible && TDialogStackController::isAnyShieldingDialogStacked())
        onTargetSelectionFinished();
}

void TTargetSelectionController::onTargetSelectionFinished()
{
    m_selecting = false;
    showTargetCursor(false);
    qApp->removeEventFilter(m_filter);
    Q_EMIT publishGameAction(input::makeGameAction(input::EGameAction::TARGET_SELECTION_FINISHED));
}

}
