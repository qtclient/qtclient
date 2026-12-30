#include "app/portalurls.h"

#include <gtest/gtest.h>

using tibia::app::LauncherEnv;
using tibia::app::PortalUrls;

// The host reads overrides from the environment; none are set here.
QString LauncherEnv::urlOverride(const char*) const { return {}; }

namespace {

LauncherEnv envFor(const QString& loginBase)
{
    LauncherEnv env;
    env.loginBase = QUrl(loginBase);
    return env;
}

}

TEST(PortalUrls, TextNamesTheDeploymentsWebsite)
{
    const QString text = QStringLiteral("The game server is offline. Check www.tibia.com\nfor more information at www.tibia.com.");
    EXPECT_EQ(PortalUrls::withWebsite(envFor(QStringLiteral("https://play.example/")), text),
              QStringLiteral("The game server is offline. Check play.example\nfor more information at play.example."));
    EXPECT_EQ(PortalUrls::withWebsite(envFor(QStringLiteral("http://127.0.0.1:5173")), QStringLiteral("www.tibia.com")),
              QStringLiteral("127.0.0.1:5173"));
}

TEST(PortalUrls, TextStaysWithoutAnotherWebsite)
{
    const QString text = QStringLiteral("Check www.tibia.com.");
    EXPECT_EQ(PortalUrls::withWebsite(envFor(QString()), text), text);
    EXPECT_EQ(PortalUrls::withWebsite(envFor(QStringLiteral("https://www.tibia.com")), text), text);
}

TEST(PortalUrls, LinkTargetsStay)
{
    const QString link = QStringLiteral("<a href='https://www.tibia.com/support/'>rules</a>");
    EXPECT_EQ(PortalUrls::withWebsite(envFor(QStringLiteral("https://play.example")), link), link);
}
