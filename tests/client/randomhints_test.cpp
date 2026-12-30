#include "producttext.h"
#include "randomhints.h"

#include <gtest/gtest.h>

#include <QFile>
#include <QRegularExpression>

using tibia::shared::Hint;
using tibia::shared::withDeployment;
using tibia::shared::withVendorNames;

namespace {

const QString kProduct = QStringLiteral("Example");
const QString kCompany = QStringLiteral("Example Org");
const QUrl kWebsite(QStringLiteral("https://play.example/"));

Hint hintWith(const QString& title, const QString& richText)
{
    Hint hint;
    hint.title = title;
    hint.richText = richText;
    return hint;
}

}

TEST(ProductText, NamesTheProduct)
{
    EXPECT_EQ(withVendorNames(QStringLiteral("Tibia, and Tibia's shores"), kProduct, kCompany),
              QStringLiteral("Example, and Example's shores"));
}

TEST(ProductText, NamesTheCompany)
{
    EXPECT_EQ(withVendorNames(QStringLiteral("The CipSoft Team runs CipSoft's servers"), kProduct, kCompany),
              QStringLiteral("The Example Org Team runs Example Org's servers"));
}

TEST(ProductText, GameContentKeepsItsName)
{
    for (const char* text : { "Tibia Coins", "Tibia coins", "Embrace of Tibia", "The \"Royal Tibia Mail\"", "Tibians",
                              "King Tibianus", "Tibiasula" })
        EXPECT_EQ(withVendorNames(QString::fromLatin1(text), kProduct, kCompany), QString::fromLatin1(text));
}

TEST(RandomHints, NamesTheDeployment)
{
    const Hint hint = withDeployment(
        hintWith(QStringLiteral("About Tibia"),
                 QStringLiteral("Tibia: www.tibia.com. See https://www.tibia.com/gameguides/?subtopic=manual.")),
        kProduct, kCompany, kWebsite);
    EXPECT_EQ(hint.title, QStringLiteral("About Example"));
    EXPECT_EQ(hint.richText,
              QStringLiteral("Example: play.example. See https://play.example/gameguides/?subtopic=manual."));
}

TEST(RandomHints, KeepsTheWebsitesSchemeAndPort)
{
    EXPECT_EQ(withDeployment(hintWith({}, QStringLiteral("https://www.tibia.com/news/")), kProduct, kCompany,
                             QUrl(QStringLiteral("http://127.0.0.1:5173")))
                  .richText,
              QStringLiteral("http://127.0.0.1:5173/news/"));
}

TEST(RandomHints, TibiaTextStays)
{
    const QString text = QStringLiteral("Tibia by CipSoft: www.tibia.com, https://www.tibia.com/news/");
    EXPECT_EQ(withDeployment(hintWith({}, text), QStringLiteral("Tibia"), QStringLiteral("CipSoft"),
                             QUrl(QStringLiteral("https://www.tibia.com/")))
                  .richText,
              text);
}

// The hints CIP publishes: none keeps the bare name or the website.
TEST(RandomHints, PublishedHintsNameTheDeployment)
{
    QFile file(QStringLiteral(QTCLIENT_HINTS_FILE));
    if (!file.open(QIODevice::ReadOnly))
        GTEST_SKIP() << "no published hints";
    const QVector<Hint> hints = tibia::shared::parseHints(file.readAll());
    ASSERT_FALSE(hints.isEmpty());
    static const QRegularExpression left(
        QStringLiteral("(?<!Embrace of )(?<!Royal )\\bTibia\\b(?! [Cc]oin)|CipSoft|www\\.tibia\\.com"));
    for (const Hint& published : hints) {
        const Hint hint = withDeployment(published, kProduct, kCompany, kWebsite);
        EXPECT_FALSE(hint.title.contains(left)) << hint.title.toStdString();
        EXPECT_FALSE(hint.richText.contains(left)) << hint.richText.toStdString();
    }
}
