#include "launcherconfigurationhandler.h"

#include "brand.h"
#include "downloadpool.h"
#include "qnetworkaccessmanagerwrapper.h"
#include "launcherfilesystemhelper.h"
#include "package.h"

#include <QDateTime>
#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>

namespace launcher {

namespace {

const QString kCachedConfigurationFileName = QStringLiteral("launchermetadata.json");

} // namespace

TLauncherConfigurationException::TLauncherConfigurationException(const QString& message)
    : std::runtime_error(message.toStdString())
{
}

// --- TLauncherConfigurationReader --------------------------------------------------------

TLauncherConfigurationReader::TLauncherConfigurationReader(const QByteArray& data, const QUrl& baseUrl)
    : m_baseUrl(baseUrl)
    , m_data(data)
{
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError)
        throw TLauncherConfigurationException(error.errorString());
    parse(document.object());
}

void TLauncherConfigurationReader::parse(const QJsonObject& object)
{
    if (object.value(QStringLiteral("launcher")).isObject()) {
        m_launcherPackage = std::make_shared<TPackage>(TPackage::LauncherPackageType,
                                                       object.value(QStringLiteral("launcher")).toObject(), m_baseUrl);
    }
    m_packages.clear();
    if (object.value(QStringLiteral("packages")).isArray()) {
        int type = 0;
        for (const QJsonValue& package : object.value(QStringLiteral("packages")).toArray())
            m_packages.push_back(std::make_shared<TPackage>(type++, package.toObject(), m_baseUrl));
    }
    m_hardwareSurveyUrl = QUrl(object.value(QStringLiteral("hardwaresurvey")).toString());
    m_hintsUrl = QUrl(object.value(QStringLiteral("hints")).toString());
    m_preventDefaultAutostart = object.value(QStringLiteral("preventdefaultautostart")).toBool();
    m_showPackageNames = object.value(QStringLiteral("showpackagenames")).toBool();
}

// --- TLauncherConfigurationHandler -------------------------------------------------------

TLauncherConfigurationHandler::TLauncherConfigurationHandler(std::shared_ptr<tibia::shared::TDownloadPool> downloadPool,
                                                             std::shared_ptr<TLauncherFilesystemHelper> filesystemHelper)
    : m_downloadPool(std::move(downloadPool))
    , m_filesystemHelper(std::move(filesystemHelper))
    , m_mainConfigurationUrl(m_filesystemHelper->launcherConfigurationUrl())
{
    connect(m_downloadPool.get(), &tibia::shared::TDownloadPool::success, this,
            &TLauncherConfigurationHandler::onConfigurationDownloadFinished);
    connect(m_downloadPool.get(), &tibia::shared::TDownloadPool::failed, this,
            &TLauncherConfigurationHandler::onConfigurationDownloadFailed);
    m_errorTimer.setSingleShot(true);
    m_errorTimer.setInterval(m_filesystemHelper->downloadErrorTimeout());
    connect(&m_errorTimer, &QTimer::timeout, this, &TLauncherConfigurationHandler::onErrorTimerExpired);
}

TLauncherConfigurationHandler::~TLauncherConfigurationHandler() = default;

std::shared_ptr<TPackage> TLauncherConfigurationHandler::launcherPackage() const
{
    return m_configuration ? m_configuration->launcherPackage() : nullptr;
}

bool TLauncherConfigurationHandler::preventDefaultAutostart() const
{
    return m_configuration && m_configuration->preventDefaultAutostart();
}

bool TLauncherConfigurationHandler::showPackageNames() const
{
    return m_configuration && m_configuration->showPackageNames();
}

QUrl TLauncherConfigurationHandler::hardwareSurveyUrl() const
{
    return m_configuration ? m_configuration->hardwareSurveyUrl() : QUrl();
}

void TLauncherConfigurationHandler::downloadMainConfiguration()
{
    qInfo() << "Loading main configuration from" << m_mainConfigurationUrl.toString();
    m_usingLocalBackup = false;
    m_mainConfigurationPending = true;
    m_errorTimer.start();
    if (!m_mainConfigurationUrl.isValid() || m_mainConfigurationUrl.isEmpty()) {
        mainConfigurationFailed();
        return;
    }
    if (m_mainConfigurationUrl.isLocalFile()) {
        // qtclient: a tibiametadata.json next to the launcher (release sidecar).
        onConfigurationDownloadFinished(m_mainConfigurationUrl,
                                        TLauncherFilesystemHelper::readFile(m_mainConfigurationUrl.toLocalFile()));
        return;
    }
    m_downloadPool->download(m_mainConfigurationUrl, m_filesystemHelper->retries(),
                             m_filesystemHelper->configurationTransportTimeout());
}

void TLauncherConfigurationHandler::addPendingConfiguration(const std::shared_ptr<TPackage>& package)
{
    TPackageBuild* build = package ? package->buildForCurrentPlatform() : nullptr;
    if (!build)
        return;
    TPendingPackageConfiguration pending;
    pending.build = build;
    if (m_usingLocalBackup) {
        // Without the network the installed packages describe themselves, so they can still be started.
        const QDir directory = TLauncherFilesystemHelper::packageDirectory(*package);
        const auto localUrl = [&directory](const QString& fileName) {
            return QUrl::fromLocalFile(directory.absoluteFilePath(fileName));
        };
        pending.url = localUrl(TLauncherFilesystemHelper::packageMetaDataFileName());
        pending.versionUrl = localUrl(TLauncherFilesystemHelper::packageMarkerFileName());
        pending.assetsUrl = localUrl(TLauncherFilesystemHelper::assetMetaDataFileName());
        pending.assetsVersionUrl = localUrl(TLauncherFilesystemHelper::assetVersionFileName());
    } else {
        // The setting busts caches in front of the CDN for the four urls of a build.
        const bool nocache = m_filesystemHelper->appendNocacheToPackageUrls();
        const auto packageUrl = [nocache](const QUrl& url) {
            return nocache ? tibia::shared::TDownloadPool::appendNocache(url) : url;
        };
        pending.url = packageUrl(build->url);
        pending.versionUrl = packageUrl(build->versionUrl);
        pending.assetsUrl = packageUrl(build->assetsUrl);
        pending.assetsVersionUrl = packageUrl(build->assetsVersionUrl);
        // qtclient channels count only with assets (their files install with them).
        if (build->assetsUrl.isValid() && !build->assetsUrl.isEmpty()) {
            for (const TExtraChannel& channel : TLauncherFilesystemHelper::enabledExtraChannels(*build)) {
                if (channel.versionUrl.isValid() && !channel.versionUrl.isEmpty())
                    pending.extraChannelVersionUrls.emplace_back(channel.name, channel.versionUrl);
            }
        }
    }
    if (package->isLauncher()) {
        qInfo().noquote() << QStringLiteral("Loading launcher package configuration version %1 from \"%2\"")
                                 .arg(describeBuild(*build), pending.versionUrl.toString());
    } else {
        qInfo().noquote() << QStringLiteral("Loading package configuration version for %1 from \"%2\" / \"%3\"")
                                 .arg(describeBuild(*build), pending.versionUrl.toString(),
                                      pending.assetsVersionUrl.toString());
    }
    m_pendingPackageConfigurations.push_back(pending);
}

void TLauncherConfigurationHandler::downloadPackageConfigurations()
{
    if (!m_configuration)
        return;
    if (!m_usingLocalBackup)
        addPendingConfiguration(m_configuration->launcherPackage());
    for (const std::shared_ptr<TPackage>& package : m_configuration->packages())
        addPendingConfiguration(package);
    if (m_pendingPackageConfigurations.empty()) {
        Q_EMIT packageConfigurationDownloadsFinished();
        return;
    }
    // Copy: finishing an entry erases it from the list.
    const auto pending = m_pendingPackageConfigurations;
    for (const TPendingPackageConfiguration& configuration : pending) {
        bool requested = false;
        std::vector<QUrl> urls{configuration.versionUrl, configuration.assetsVersionUrl};
        for (const auto& channel : configuration.extraChannelVersionUrls)
            urls.push_back(channel.second);
        for (const QUrl& url : urls) {
            if (!url.isValid() || url.isEmpty())
                continue;
            requested = true;
            m_downloadPool->download(url, m_filesystemHelper->retries(),
                                     m_filesystemHelper->configurationTransportTimeout());
        }
        if (!requested) {
            for (auto it = m_pendingPackageConfigurations.begin(); it != m_pendingPackageConfigurations.end(); ++it) {
                if (it->build == configuration.build) {
                    finishPendingConfiguration(it);
                    break;
                }
            }
        }
    }
}

void TLauncherConfigurationHandler::downloadHints()
{
    if (!m_configuration || !m_configuration->hintsUrl().isValid() || m_configuration->hintsUrl().isEmpty())
        return;
    m_downloadPool->download(m_configuration->hintsUrl(), m_filesystemHelper->retries(),
                             m_filesystemHelper->configurationTransportTimeout());
}

bool TLauncherConfigurationHandler::loadMainConfiguration(const QByteArray& data, const QUrl& baseUrl)
{
    try {
        m_configuration = std::make_shared<TLauncherConfigurationReader>(data, baseUrl);
    } catch (const TLauncherConfigurationException& exception) {
        return false;
    }
    return true;
}

void TLauncherConfigurationHandler::onConfigurationDownloadFinished(const QUrl& url, const QByteArray& data)
{
    if (data.isEmpty()) {
        onConfigurationDownloadFailed(url, QNetworkReply::UnknownContentError, QStringLiteral("Data stream is empty"));
        return;
    }
    if (url == m_mainConfigurationUrl && m_mainConfigurationPending) {
        m_errorTimer.stop();
        qInfo() << "Finished download of main configuration from " << url.toString();
        if (!loadMainConfiguration(data, m_mainConfigurationUrl.adjusted(QUrl::RemoveFilename))) {
            mainConfigurationFailed();
            return;
        }
        m_mainConfigurationPending = false;
        // Keep the last good configuration for offline starts.
        const QString cache = TLauncherFilesystemHelper::dataDirectory().filePath(kCachedConfigurationFileName);
        if (!TLauncherFilesystemHelper::writeFile(cache, data))
            Q_EMIT diskAccessFailed(cache);
        Q_EMIT mainConfigurationLoaded();
        return;
    }
    if (m_configuration && url == m_configuration->hintsUrl()) {
        const std::optional<THint> hint =
            tibia::shared::selectHint(tibia::shared::parseHints(data), QDateTime::currentDateTimeUtc());
        if (!hint)
            return;
        // qtclient: the hint names the brand's product, company and website.
        const LauncherBrand& brand = LauncherBrand::instance();
        m_hint = tibia::shared::withDeployment(*hint, brand.productName, brand.companyName, QUrl(brand.productUrl));
        Q_EMIT hintAreaDataReceived(m_hint);
        return;
    }
    // CipSoft releases use a distinct assetsversionurl host per package (static vs
    // static.test). Local multi-client releases may share one assets-current URL —
    // apply the payload to every pending build that asked for it (the download
    // pool only fetches a given url once).
    for (qsizetype index = 0; index < static_cast<qsizetype>(m_pendingPackageConfigurations.size());) {
        auto it = m_pendingPackageConfigurations.begin() + index;
        const bool extraChannel = takeExtraChannelVersion(*it, url, &data);
        if (!extraChannel && url != it->versionUrl && url != it->assetsVersionUrl) {
            ++index;
            continue;
        }
        qInfo() << "Finished downloading file for package " << describeBuild(*it->build) << ": " << url.toString();
        if (url == it->versionUrl)
            it->version = data;
        if (url == it->assetsVersionUrl)
            it->assetsVersion = data;
        if (isComplete(*it)) {
            qInfo() << "Package configuration for" << describeBuild(*it->build) << "loaded completely";
            finishPendingConfiguration(it);
            continue;
        }
        ++index;
    }
}

bool TLauncherConfigurationHandler::isComplete(const TPendingPackageConfiguration& pending)
{
    const bool versionDone = !pending.versionUrl.isValid() || pending.versionUrl.isEmpty() || !pending.version.isEmpty();
    const bool assetsDone = !pending.assetsVersionUrl.isValid() || pending.assetsVersionUrl.isEmpty()
                            || !pending.assetsVersion.isEmpty();
    return versionDone && assetsDone && pending.extraChannelVersionUrls.empty();
}

bool TLauncherConfigurationHandler::takeExtraChannelVersion(TPendingPackageConfiguration& pending, const QUrl& url,
                                                           const QByteArray* data)
{
    for (auto channel = pending.extraChannelVersionUrls.begin(); channel != pending.extraChannelVersionUrls.end();
         ++channel) {
        if (channel->second != url)
            continue;
        // A failed channel version leaves the channel out; the client still installs.
        if (data)
            pending.extraChannelVersions.emplace_back(channel->first, *data);
        pending.extraChannelVersionUrls.erase(channel);
        return true;
    }
    return false;
}

void TLauncherConfigurationHandler::finishPendingConfiguration(
    std::vector<TPendingPackageConfiguration>::iterator pending)
{
    pending->build->configuration = std::make_unique<TPackageConfiguration>(
        pending->version, compositeAssetsVersion(pending->assetsVersion, pending->extraChannelVersions),
        pending->url, pending->assetsUrl);
    pending->build->activeExtraChannels.clear();
    for (const auto& channel : pending->extraChannelVersions)
        pending->build->activeExtraChannels.append(channel.first);
    m_pendingPackageConfigurations.erase(pending);
    if (m_pendingPackageConfigurations.empty())
        Q_EMIT packageConfigurationDownloadsFinished();
}

void TLauncherConfigurationHandler::onConfigurationDownloadFailed(const QUrl& url, QNetworkReply::NetworkError,
                                                                  const QString& errorString)
{
    if (url == m_mainConfigurationUrl) {
        qCritical() << "Download of main configuration failed:" << errorString;
        m_errorTimer.stop();
        mainConfigurationFailed();
        return;
    }
    bool matched = false;
    for (qsizetype index = 0; index < static_cast<qsizetype>(m_pendingPackageConfigurations.size());) {
        auto it = m_pendingPackageConfigurations.begin() + index;
        if (takeExtraChannelVersion(*it, url, nullptr)) {
            matched = true;
            if (isComplete(*it)) {
                finishPendingConfiguration(it);
                continue;
            }
            ++index;
            continue;
        }
        if (url != it->url && url != it->versionUrl && url != it->assetsUrl && url != it->assetsVersionUrl) {
            ++index;
            continue;
        }
        matched = true;
        qCritical() << "Download of package configuration for " << describeBuild(*it->build) << "from configuration"
                    << url.toString() << "failed:" << errorString;
        m_pendingPackageConfigurations.erase(it);
        if (m_pendingPackageConfigurations.empty()) {
            Q_EMIT packageConfigurationDownloadsFinished();
            return;
        }
        // erased; stay on this index
    }
    if (!matched)
        return;
}

void TLauncherConfigurationHandler::onErrorTimerExpired()
{
    m_errorTimer.stop();
    mainConfigurationFailed();
}

void TLauncherConfigurationHandler::mainConfigurationFailed()
{
    if (!m_mainConfigurationPending)
        return;
    m_mainConfigurationPending = false;
    // Fall back to the configuration of the last successful start.
    const QString cache = TLauncherFilesystemHelper::dataDirectory().filePath(kCachedConfigurationFileName);
    const QByteArray cached = TLauncherFilesystemHelper::readFile(cache);
    if (!cached.isEmpty()
        && loadMainConfiguration(cached, QUrl::fromLocalFile(cache).adjusted(QUrl::RemoveFilename))) {
        m_usingLocalBackup = true;
        qCritical() << "Using local backup configuration " << cache;
        Q_EMIT mainConfigurationLoaded();
        return;
    }
    Q_EMIT mainConfigurationDownloadFailed();
}

} // namespace launcher
