#include "installationmanager.h"
#include "launcherconfigurationhandler.h"
#include "launcherfilesystemhelper.h"
#include "package.h"

#include "downloadpool.h"
#include "qnetworkaccessmanagerwrapper.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>

#include <gtest/gtest.h>

using namespace launcher;

namespace {

QString sha256(const QByteArray& data)
{
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
}

void write(const QString& path, const QByteArray& data)
{
    ASSERT_TRUE(TLauncherFilesystemHelper::writeFile(path, data));
}

/// A CDN directory with one client package; files are stored unpacked.
class LauncherInstallation : public ::testing::Test
{
protected:
    void SetUp() override
    {
        QStandardPaths::setTestModeEnabled(true);
        QDir(TLauncherFilesystemHelper::dataDirectory()).removeRecursively();
        ASSERT_TRUE(m_cdn.isValid());
        setConfigurationUrl(QUrl::fromLocalFile(m_cdn.filePath(QStringLiteral("tibiametadata.json"))));
        const QString os = QStringLiteral(
#if defined(Q_OS_MACOS)
            "macos"
#elif defined(Q_OS_WIN)
            "windows"
#else
            "linux"
#endif
        );
        const QJsonObject build{{"os", os},
                                {"architecture", "x86_64;arm64"},
                                {"url", "client/package.json"},
                                {"versionurl", "client/package.json.version"},
                                {"assetsurl", "client/assets.json"},
                                {"assetsversionurl", "client/assets.json.sha256"}};
        const QJsonObject package{
            {"name", "Client"}, {"variant", "regular"}, {"directoryname", "Client"}, {"builds", QJsonArray{build}}};
        write(m_cdn.filePath(QStringLiteral("tibiametadata.json")),
              QJsonDocument(QJsonObject{{"packages", QJsonArray{package}}}).toJson());
        publish("1", {{"bin/client", "program"}}, {{"a", "same"}, {"b", "same"}, {"c", "same"}, {"d", "other"}});
    }

    void TearDown() override { QDir(TLauncherFilesystemHelper::dataDirectory()).removeRecursively(); }

    void setConfigurationUrl(const QUrl& url) { qputenv("QTCLIENT_URL", url.toEncoded()); }

    using TFiles = std::map<QString, QByteArray>;
    QByteArray manifest(const TFiles& files)
    {
        QJsonArray records;
        for (const auto& [name, data] : files) {
            write(m_cdn.filePath(QStringLiteral("client/files/") + name), data);
            records.append(QJsonObject{{"url", QStringLiteral("files/") + name},
                                       {"localfile", name},
                                       {"packedhash", sha256(data)},
                                       {"packedsize", data.size()},
                                       {"unpackedhash", sha256(data)},
                                       {"unpackedsize", data.size()},
                                       {"unpack", false}});
        }
        return QJsonDocument(QJsonObject{{"executable", "bin/client"}, {"files", records}}).toJson();
    }

    void publish(const QByteArray& version, const TFiles& package, const TFiles& assets)
    {
        write(m_cdn.filePath(QStringLiteral("client/package.json")), manifest(package));
        write(m_cdn.filePath(QStringLiteral("client/package.json.version")), version);
        write(m_cdn.filePath(QStringLiteral("client/assets.json")), manifest(assets));
        write(m_cdn.filePath(QStringLiteral("client/assets.json.sha256")), "a" + version);
    }

    /// One launcher start up to the loaded package configurations.
    void startLauncher()
    {
        m_manager.reset();
        m_handler.reset();
        m_network = std::make_shared<QNetworkAccessManager>();
        m_helper = std::make_shared<TLauncherFilesystemHelper>();
        auto pool = std::make_shared<tibia::shared::TDownloadPool>(
            6, std::make_shared<tibia::shared::QNetworkAccessManagerWrapper>(m_network));
        m_handler = std::make_unique<TLauncherConfigurationHandler>(pool, m_helper);
        QEventLoop loop;
        QObject::connect(m_handler.get(), &TLauncherConfigurationHandler::mainConfigurationLoaded, m_handler.get(),
                         [this]() { m_handler->downloadPackageConfigurations(); }, Qt::QueuedConnection);
        QObject::connect(m_handler.get(), &TLauncherConfigurationHandler::packageConfigurationDownloadsFinished, &loop,
                         &QEventLoop::quit, Qt::QueuedConnection);
        QTimer::singleShot(15000, &loop, [&loop]() { loop.exit(1); });
        m_handler->downloadMainConfiguration();
        ASSERT_EQ(loop.exec(), 0);
        m_manager = std::make_unique<TInstallationManager>(m_handler->configuration(), m_network, m_helper);
    }

    bool install()
    {
        QEventLoop loop;
        bool succeeded = false;
        const auto connection = QObject::connect(m_manager.get(), &TInstallationManager::installationOrUpdateFinished,
                                                 &loop, [&](TPackageInstallation* installation) {
                                                     succeeded = installation->succeeded();
                                                     loop.quit();
                                                 });
        QTimer::singleShot(15000, &loop, &QEventLoop::quit);
        m_manager->installOrUpdate(package());
        loop.exec();
        QObject::disconnect(connection);
        return succeeded;
    }

    std::shared_ptr<TPackage> package() const { return m_manager->packages().front(); }
    QString installedPath(const QString& file) const
    {
        return TLauncherFilesystemHelper::packageDirectory(*package()).filePath(file);
    }
    QByteArray installed(const QString& file) const
    {
        return TLauncherFilesystemHelper::readFile(installedPath(file));
    }

    QTemporaryDir m_cdn;
    std::shared_ptr<QNetworkAccessManager> m_network;
    std::shared_ptr<TLauncherFilesystemHelper> m_helper;
    std::unique_ptr<TLauncherConfigurationHandler> m_handler;
    std::unique_ptr<TInstallationManager> m_manager;
};

} // namespace

TEST_F(LauncherInstallation, DownloadsOneFileOfEachContentAndCopiesTheOthers)
{
    // Only the first of the three equal files exists on the CDN.
    QFile::remove(m_cdn.filePath(QStringLiteral("client/files/b")));
    QFile::remove(m_cdn.filePath(QStringLiteral("client/files/c")));
    startLauncher();
    EXPECT_EQ(package()->localStatus(), TPackage::NotInstalled);
    ASSERT_TRUE(install());
    EXPECT_EQ(package()->localStatus(), TPackage::InstalledAndUsable);
    for (const char* name : {"a", "b", "c"}) {
        EXPECT_EQ(installed(QString::fromLatin1(name)), "same");
        EXPECT_FALSE(QFileInfo(installedPath(QString::fromLatin1(name))).isSymLink());
    }
    EXPECT_EQ(installed(QStringLiteral("d")), "other");
    EXPECT_TRUE(QFileInfo(installedPath(QStringLiteral("bin/client"))).isExecutable());
}

TEST_F(LauncherInstallation, PathInBothManifestsInstallsTheAssetsFile)
{
    write(m_cdn.filePath(QStringLiteral("client/package.json")), manifest({{"bin/client", "program"}, {"a", "same"}}));
    write(m_cdn.filePath(QStringLiteral("client/assets.json")), manifest({{"a", "same"}, {"b", "same"}}));
    startLauncher();
    ASSERT_TRUE(install());
    EXPECT_EQ(installed(QStringLiteral("a")), "same");
    EXPECT_EQ(installed(QStringLiteral("b")), "same");
}

TEST_F(LauncherInstallation, UpdateRemovesOldFilesAndRepairsChangedOnes)
{
    startLauncher();
    ASSERT_TRUE(install());
    write(installedPath(QStringLiteral("d")), "broken");
    publish("2", {{"bin/client", "program 2"}}, {{"a", "same"}, {"b", "new"}, {"d", "other"}});
    startLauncher();
    EXPECT_EQ(package()->localStatus(), TPackage::PartiallyInstalled);
    ASSERT_TRUE(install());
    EXPECT_EQ(installed(QStringLiteral("bin/client")), "program 2");
    EXPECT_EQ(installed(QStringLiteral("b")), "new");
    EXPECT_EQ(installed(QStringLiteral("d")), "other");
    EXPECT_FALSE(QFileInfo::exists(installedPath(QStringLiteral("c"))));
    startLauncher();
    EXPECT_EQ(package()->localStatus(), TPackage::InstalledAndUsable);
}

TEST_F(LauncherInstallation, UpdateKeepsTheUsersCopyOfAKeepExistingFile)
{
    const auto publishMarkers = [this](const QByteArray& version, const QByteArray& data) {
        publish(version, {{"bin/client", "program " + version}}, {{"markers", data}});
        QJsonObject assets = QJsonDocument::fromJson(manifest({{"markers", data}})).object();
        QJsonArray files = assets.value("files").toArray();
        QJsonObject file = files.at(0).toObject();
        file.insert("keepexisting", true);
        files.replace(0, file);
        assets.insert("files", files);
        write(m_cdn.filePath(QStringLiteral("client/assets.json")), QJsonDocument(assets).toJson());
    };
    publishMarkers("1", "published");
    startLauncher();
    ASSERT_TRUE(install());
    EXPECT_EQ(installed(QStringLiteral("markers")), "published");
    write(installedPath(QStringLiteral("markers")), "the user's");
    publishMarkers("2", "published again");
    startLauncher();
    ASSERT_TRUE(install());
    EXPECT_EQ(installed(QStringLiteral("bin/client")), "program 2");
    EXPECT_EQ(installed(QStringLiteral("markers")), "the user's");
}

TEST_F(LauncherInstallation, FailedInstallationCanBeRetried)
{
    const QString file = m_cdn.filePath(QStringLiteral("client/files/a"));
    ASSERT_TRUE(QFile::rename(file, file + QStringLiteral(".gone")));
    startLauncher();
    EXPECT_FALSE(install());
    EXPECT_EQ(package()->localStatus(), TPackage::PartiallyInstalled);
    ASSERT_TRUE(QFile::rename(file + QStringLiteral(".gone"), file));
    ASSERT_TRUE(install());
    EXPECT_EQ(installed(QStringLiteral("c")), "same");
}

TEST_F(LauncherInstallation, PartialInstallationFetchesTheMetaDataAgain)
{
    startLauncher();
    ASSERT_TRUE(install());
    // An interrupted installation: the metadata on disk is of another release.
    ASSERT_TRUE(QFile::rename(installedPath(QStringLiteral("package.json.version")),
                              installedPath(QStringLiteral("partial.package.json.version"))));
    write(installedPath(QStringLiteral("package.json")), manifest({{"bin/client", "stale"}}));
    startLauncher();
    ASSERT_TRUE(install());
    EXPECT_EQ(installed(QStringLiteral("bin/client")), "program");
}

TEST_F(LauncherInstallation, InstalledPackageStartsWithoutTheNetwork)
{
    startLauncher();
    ASSERT_TRUE(install());
    m_cdn.remove();
    setConfigurationUrl(QUrl(QStringLiteral("http://127.0.0.1:9/tibiametadata.json")));
    startLauncher();
    EXPECT_EQ(package()->localStatus(), TPackage::InstalledAndUsable);
    m_manager->loadInstalledConfiguration(*package());
    EXPECT_EQ(m_manager->executablePath(*package()), installedPath(QStringLiteral("bin/client")));
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    QCoreApplication application(argc, argv);
    // Tests run in parallel processes, each with its own home.
    QCoreApplication::setApplicationName(
        QStringLiteral("qtclient-launcher-installation-test-%1").arg(QCoreApplication::applicationPid()));
    return RUN_ALL_TESTS();
}
