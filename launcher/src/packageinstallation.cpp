#include "packageinstallation.h"

#include "downloadpool.h"
#include "qnetworkaccessmanagerwrapper.h"
#include "launcherfilesystemhelper.h"
#include "package.h"

#include <QDebug>
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>

namespace launcher {

namespace {

/// The local metadata serves only a completely installed package of the
/// published version; a partial installation always fetches it again.
bool isCompletelyInstalled(const TPackage& package)
{
    return TLauncherFilesystemHelper::fileExists(TLauncherFilesystemHelper::packageDirectory(package).filePath(
        TLauncherFilesystemHelper::packageMarkerFileName()));
}

bool versionDiffers(const TPackage& package, const QString& versionFileName, const QString& publishedVersion)
{
    const QString path = TLauncherFilesystemHelper::packageDirectory(package).filePath(versionFileName);
    const QByteArray installedVersion = TLauncherFilesystemHelper::readFile(path);
    qDebug() << "PackageVersion in " << path << "is" << installedVersion;
    qDebug() << "Downloadpackage version is " << publishedVersion;
    return QString::fromUtf8(installedVersion).compare(publishedVersion) != 0;
}

bool needsPackageMetaData(const TPackage& package)
{
    const TPackageConfiguration* configuration = package.configurationForCurrentPlatform();
    if (!configuration || configuration->packageVersion().isEmpty() || !isCompletelyInstalled(package))
        return true;
    return versionDiffers(package, TLauncherFilesystemHelper::packageMarkerFileName(), configuration->packageVersion());
}

bool needsAssetMetaData(const TPackage& package)
{
    const TPackageBuild* build = package.buildForCurrentPlatform();
    if (!build || !build->assetsUrl.isValid() || build->assetsUrl.isEmpty())
        return false;
    const TPackageConfiguration* configuration = package.configurationForCurrentPlatform();
    if (!configuration || configuration->assetsVersion().isEmpty() || !isCompletelyInstalled(package))
        return true;
    return versionDiffers(package, TLauncherFilesystemHelper::assetVersionFileName(), configuration->assetsVersion());
}

} // namespace

TPackageInstallation::TPackageInstallation(std::shared_ptr<TPackage> package,
                                           std::shared_ptr<QNetworkAccessManager> networkAccessManager,
                                           std::shared_ptr<TLauncherFilesystemHelper> filesystemHelper)
    : m_package(std::move(package))
    , m_filesystemHelper(std::move(filesystemHelper))
{
    auto pool = std::make_shared<tibia::shared::TDownloadPool>(
        6, std::make_shared<tibia::shared::QNetworkAccessManagerWrapper>(std::move(networkAccessManager)));
    m_downloader = new TPackageFileDownloader(pool, m_filesystemHelper);
    connect(m_downloader, &TPackageFileDownloader::packageMetaDataReceived, this,
            &TPackageInstallation::onPackageMetaDataReceived);
    connect(m_downloader, &TPackageFileDownloader::assetMetaDataReceived, this,
            &TPackageInstallation::onAssetMetaDataReceived);
    connect(m_downloader, &TPackageFileDownloader::downloadCompleted, this, &TPackageInstallation::onDownloadCompleted);
    connect(m_downloader, &TPackageFileDownloader::downloadFailed, this, &TPackageInstallation::onDownloadFailed);
    connect(m_downloader, &TPackageFileDownloader::extraChannelMetaDataReceived, this,
            &TPackageInstallation::onExtraChannelMetaDataReceived);
    connect(m_downloader, &TPackageFileDownloader::extraChannelMetaDataFailed, this,
            &TPackageInstallation::onExtraChannelMetaDataFailed);
    m_downloader->setTargetDirectory(TLauncherFilesystemHelper::packageDirectory(*m_package));
}

TPackageInstallation::~TPackageInstallation()
{
    if (m_downloader) {
        m_downloader->deleteLater();
        m_downloader = nullptr;
    }
}

void TPackageInstallation::start()
{
    const TPackageBuild* build = m_package->buildForCurrentPlatform();
    if (!needsPackageMetaData(*m_package)) {
        m_packageMetaData = TLauncherFilesystemHelper::localPackageMetaData(*m_package);
    } else {
        qDebug() << "downloading package meta data for package " << m_package->name() << " from " << build->url;
        m_downloader->downloadPackageMetaData(build->url);
        m_waitingForPackageMetaData = true;
    }
    if (!needsAssetMetaData(*m_package)) {
        // The installed assets.json already carries qtclient channel files.
        m_assetMetaData = TLauncherFilesystemHelper::localAssetMetaData(*m_package);
        if (!m_waitingForPackageMetaData && !m_waitingForAssetMetaData)
            Q_EMIT metaDataDownloadCompleted(m_package, m_packageMetaData, m_assetMetaData);
    } else {
        qDebug() << "downloading asset meta data for package " << m_package->name() << " from " << build->assetsUrl;
        m_downloader->downloadAssetMetaData(build->assetsUrl);
        m_waitingForAssetMetaData = true;
        // qtclient: channel manifests whose versions the configuration counted.
        for (const TExtraChannel& channel : TLauncherFilesystemHelper::enabledExtraChannels(*build)) {
            if (!build->activeExtraChannels.contains(channel.name))
                continue;
            ++m_waitingForExtraChannels;
            m_downloader->downloadExtraChannelMetaData(channel.url);
        }
    }
}

void TPackageInstallation::emitMetaDataIfComplete()
{
    if (m_waitingForPackageMetaData || m_waitingForAssetMetaData || m_waitingForExtraChannels > 0)
        return;
    if (!m_extraChannelManifests.empty()) {
        m_assetMetaData = mergeExtraChannelManifests(m_assetMetaData, m_extraChannelManifests);
        m_extraChannelManifests.clear();
    }
    Q_EMIT metaDataDownloadCompleted(m_package, m_packageMetaData, m_assetMetaData);
}

void TPackageInstallation::onPackageMetaDataReceived(QByteArray data)
{
    m_packageMetaData = data;
    m_waitingForPackageMetaData = false;
    emitMetaDataIfComplete();
}

void TPackageInstallation::onAssetMetaDataReceived(QByteArray data)
{
    m_assetMetaData = data;
    m_waitingForAssetMetaData = false;
    emitMetaDataIfComplete();
}

void TPackageInstallation::onExtraChannelMetaDataReceived(QUrl url, QByteArray data)
{
    m_extraChannelManifests.emplace_back(url, data);
    --m_waitingForExtraChannels;
    emitMetaDataIfComplete();
}

void TPackageInstallation::onExtraChannelMetaDataFailed(QUrl)
{
    // The channel's version is already part of the target version: fail the
    // installation instead of recording channel files that never arrived.
    m_waitingForExtraChannels = 0;
    m_waitingForAssetMetaData = false;
    m_waitingForPackageMetaData = false;
    m_succeeded = false;
    m_errorReason = DownloadFailed;
    Q_EMIT installationFinished(m_package);
}

void TPackageInstallation::onDownloadCompleted()
{
    // qtclient: the copies are made off the main thread, as the downloads were stored.
    auto* watcher = new QFutureWatcher<bool>(this);
    connect(watcher, &QFutureWatcher<bool>::finished, this, [this, watcher]() {
        watcher->deleteLater();
        onDuplicatesCopied(watcher->result());
    });
    watcher->setFuture(QtConcurrent::run(
        [directory = TLauncherFilesystemHelper::packageDirectory(*m_package), duplicates = m_duplicates]() {
            for (const auto& [hash, file] : duplicates) {
                for (const QString& copy : file.copies) {
                    if (!TLauncherFilesystemHelper::copyFile(directory.filePath(file.source), directory.filePath(copy)))
                        return false;
                }
            }
            return true;
        }));
}

void TPackageInstallation::onDuplicatesCopied(bool succeeded)
{
    // qtclient (macOS): bundles lose their framework symlinks in the file list.
    TLauncherFilesystemHelper::repairMacFrameworkVersions(TLauncherFilesystemHelper::packageDirectory(*m_package));
    m_succeeded = succeeded;
    m_errorReason = succeeded ? NoError : DiskAccessFailed;
    Q_EMIT installationFinished(m_package);
}

void TPackageInstallation::onDownloadFailed(EPackageDownloaderError errorReason)
{
    m_succeeded = false;
    m_errorReason = errorReason;
    Q_EMIT installationFinished(m_package);
}

void TPackageInstallation::setVersions(QString& installedVersion, QString& targetVersion)
{
    std::swap(m_installedVersion, installedVersion);
    std::swap(m_targetVersion, targetVersion);
}

void TPackageInstallation::setFilesToDownload(const std::vector<TFileInPackage>& files)
{
    m_filesToDownload = files;
}

void TPackageInstallation::setFilesToRemove(const std::vector<TFileInPackage>& files)
{
    m_filesToRemove = files;
}

void TPackageInstallation::setDuplicates(const std::map<QString, TDuplicatedFile>& duplicates)
{
    m_duplicates = duplicates;
}

void TPackageInstallation::startDownload()
{
    removeFiles();
    downloadFiles();
}

void TPackageInstallation::removeFiles()
{
    const QDir directory = TLauncherFilesystemHelper::packageDirectory(*m_package);
    for (const TFileInPackage& file : m_filesToRemove)
        TLauncherFilesystemHelper::removeFile(directory.filePath(file.localFile));
}

void TPackageInstallation::downloadFiles()
{
    if (m_filesToDownload.empty()) {
        m_succeeded = true;
        m_errorReason = NoError;
        Q_EMIT installationFinished(m_package);
        return;
    }
    m_downloader->setUpdateMode(m_updateMode);
    m_downloader->setFiles(m_filesToDownload);
    m_downloader->start();
    qInfo() << "Starting download of" << m_filesToDownload.size() << "files for package" << m_package->name();
    for (const TFileInPackage& file : m_filesToDownload)
        qInfo() << "Queued file for download:" << file.url.toString();
}

} // namespace launcher
