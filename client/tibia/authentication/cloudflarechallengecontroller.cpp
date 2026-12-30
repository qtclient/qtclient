#include "cloudflarechallengecontroller.h"

#include <QMetaType>
#include <QNetworkCookie>

#if defined(TIBIA_DESKTOP_WEBENGINE)
#include <QtWebEngineCore/QWebEngineCookieStore>
#include <QtWebEngineQuick/QQuickWebEngineProfile>
#endif

namespace tibia::authentication {

namespace {

constexpr auto ClearanceCookieName = "cf_clearance";

}

TCloudflareChallengeController::TCloudflareChallengeController(QObject* parent)
    : gamewindow::TDialogController<::cip::TCloudflareChallengeController>(QStringLiteral("CloudflareChallengeDialog.qml"), parent)
{
    qRegisterMetaType<TCloudflareChallengeClearanceInfo>("tibia::authentication::TCloudflareChallengeClearanceInfo");
    qRegisterMetaType<TCloudflareChallengeError>("tibia::authentication::TCloudflareChallengeError");
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, &TCloudflareChallengeController::onSolveTimeout);
}

TCloudflareChallengeController::~TCloudflareChallengeController()
{
    m_timeout.stop();
}

#if defined(TIBIA_DESKTOP_WEBENGINE)
void TCloudflareChallengeController::createProfile()
{
    if (m_profile)
        return;
    m_profile = new QQuickWebEngineProfile(QStringLiteral("CloudflareChallenge"), this);
    m_profile->setHttpAcceptLanguage(QStringLiteral("en-GB,en;q=0.9"));
    m_profile->setOffTheRecord(true);
    m_profile->setPersistentCookiesPolicy(QQuickWebEngineProfile::NoPersistentCookies);
    connect(m_profile->cookieStore(), &QWebEngineCookieStore::cookieAdded, this, &TCloudflareChallengeController::onCookieAdded);
    m_profile->cookieStore()->loadAllCookies();
}
#endif

QObject* TCloudflareChallengeController::webProfileObject() const
{
#if defined(TIBIA_DESKTOP_WEBENGINE)
    return m_profile;
#else
    return nullptr;
#endif
}

QUrl TCloudflareChallengeController::targetUrl() const
{
    return m_targetUrl;
}

void TCloudflareChallengeController::setTargetUrl(const QUrl& v)
{
    ::cip::TCloudflareChallengeController::setTargetUrl(v);
}

bool TCloudflareChallengeController::isRunning()
{
    return m_running;
}

void TCloudflareChallengeController::cancel(const QString& Reason)
{
    fail(TCloudflareChallengeError::Cancelled, Reason);
}

void TCloudflareChallengeController::cancel()
{
    cancel(QString());
}

void TCloudflareChallengeController::start(const int Timeout)
{
    // A running challenge is cancelled first.
    if (m_running)
        cancel(QStringLiteral("Restarted"));
    m_clearance = TCloudflareChallengeClearanceInfo{ QNetworkCookie(), QString() };
    m_error.reset();

#if !defined(TIBIA_DESKTOP_WEBENGINE)
    failWithoutSolver();
    return;
#else
    if (!m_targetUrl.isValid()) {
        failWithoutSolver();
        return;
    }
    m_running = true;
    createProfile();
    // The solver starts without cookies.
    m_profile->cookieStore()->deleteAllCookies();
    m_timeout.start(Timeout);
    dialog()->create();
    dialog()->show();
    Q_EMIT challengeSolveStarted(m_targetUrl);
#endif
}

void TCloudflareChallengeController::onCookieAdded(const QNetworkCookie& Cookie)
{
    // Only the clearance cookie is kept; succeed() ignores it unless a challenge runs.
    if (Cookie.name() != QByteArray(ClearanceCookieName))
        return;
    m_clearance.cookie = Cookie;
    succeed();
}

void TCloudflareChallengeController::stopAndCloseDialog()
{
    m_running = false;
    m_timeout.stop();
    dialog()->close();
}

void TCloudflareChallengeController::onSolveTimeout()
{
    fail(TCloudflareChallengeError::Timeout, QString());
}

void TCloudflareChallengeController::fail(const int code, const QString& reason)
{
    if (!m_running)
        return;
    stopAndCloseDialog();
    m_error = TCloudflareChallengeError{ code, reason };
    Q_EMIT challengeSolveFailed(*m_error);
}

void TCloudflareChallengeController::failWithoutSolver()
{
    // qtclient: no WebEngine solver (browser build) or no usable target; the challenge fails at once.
    m_error = TCloudflareChallengeError{};
    Q_EMIT challengeSolveFailed(*m_error);
}

void TCloudflareChallengeController::succeed()
{
    if (!m_running)
        return;
    stopAndCloseDialog();
#if defined(TIBIA_DESKTOP_WEBENGINE)
    m_clearance.userAgent = m_profile->httpUserAgent();
#endif
    Q_EMIT challengeSolveSuccess(m_clearance);
}

}
