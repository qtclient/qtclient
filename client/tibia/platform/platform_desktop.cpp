// qtclient: behaviour shared by every desktop platform (Windows, macOS, Linux).
// OS-specific pieces live in platform_{mac,windows,linux}.cpp.

#include "platform/platform.h"

#include <QCollator>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLibrary>
#include <QNetworkInterface>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>

#include <algorithm>

namespace tibia::platform {

namespace {

/// CIP package Resources next to the binary (macOS Contents/Resources).
QString packageResourcesPath()
{
    QDir directory(QCoreApplication::applicationDirPath());
    directory.cdUp();
    directory.cd(QStringLiteral("./Resources"));
    return directory.absolutePath();
}

bool copyPathRecursive(const QString& src, const QString& dst)
{
    const QFileInfo info(src);
    if (!info.exists())
        return false;
    if (info.isSymLink() || info.isFile()) {
        QDir().mkpath(QFileInfo(dst).absolutePath());
        QFile::remove(dst);
        return QFile::copy(src, dst);
    }
    if (!info.isDir())
        return false;
    QDir().mkpath(dst);
    const QDir dir(src);
    const QFileInfoList entries = dir.entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot);
    bool ok = true;
    for (const QFileInfo& entry : entries) {
        const QString childDst = dst + QLatin1Char('/') + entry.fileName();
        if (!copyPathRecursive(entry.absoluteFilePath(), childDst))
            ok = false;
    }
    return ok;
}

/// Seed AppData from a build-tree Resources runtime dir (conf / characterdata / …).
/// Missing AppData trees are copied whole; existing conf files are refreshed when the
/// Resources copy is newer (so a client that wrote into Resources before this switch keeps
/// its email / Client Mod options without clobbering richer AppData character layouts).
void seedDevAppDataFromResources(const QString& resources, const QString& appData)
{
    static const char* const kRuntime[] = {
        "conf", "characterdata", "minimap", "cache", "log", "crashdump", "screenshots",
    };
    QDir().mkpath(appData);
    for (const char* name : kRuntime) {
        const QString src = resources + QLatin1Char('/') + QLatin1String(name);
        const QString dst = appData + QLatin1Char('/') + QLatin1String(name);
        if (!QFileInfo::exists(src))
            continue;
        if (!QFileInfo::exists(dst)) {
            copyPathRecursive(src, dst);
            continue;
        }
        if (QLatin1String(name) != QLatin1String("conf") || !QFileInfo(src).isDir())
            continue;
        const QDir conf(src);
        for (const QFileInfo& entry : conf.entryInfoList(QDir::Files)) {
            const QString out = dst + QLatin1Char('/') + entry.fileName();
            const QFileInfo existing(out);
            if (existing.exists() && existing.lastModified() >= entry.lastModified())
                continue;
            QDir().mkpath(dst);
            QFile::remove(out);
            QFile::copy(entry.absoluteFilePath(), out);
        }
    }
}

} // namespace

quint32 defaultSpritesheetCacheCapacity()
{
    // CIP: half the physical RAM, at most 512 MB of decoded 384² RGBA, at least
    // 350 sheets (see sprites::TSpriteSystem::defaultCacheCapacity).
    const quint64 bytes = std::min<quint64>(physicalMemory() / 2, 0x20000000ull);
    const quint32 spritesheets = static_cast<quint32>(bytes / (384u * 384u * 4u));
    return std::max<quint32>(spritesheets, 350u);
}

bool usesWebGpu()
{
    return false;
}

int autoRenderer(const int requested)
{
    return requested;
}

std::optional<QFont::HintingPreference> uiTextHinting()
{
    // CipSoft's PreferDefaultHinting: the native font engine keeps Verdana's advances.
    return std::nullopt;
}

bool adaptMainWindow(QQuickWindow*)
{
    return false;
}

void resetVertexAttribArraysAfterFrames(QQuickWindow*)
{
}

void configureNaturalCollator(QCollator& collator)
{
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
}

bool startDetached(const QString& program, const QStringList& arguments, const QHash<QString, QString>& environment,
                   const QString& workingDirectory)
{
    QProcess process;
    process.setProgram(program);
    process.setArguments(arguments);
    if (!workingDirectory.isEmpty())
        process.setWorkingDirectory(workingDirectory);
    if (!environment.isEmpty()) {
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        for (auto it = environment.cbegin(); it != environment.cend(); ++it)
            env.insert(it.key(), it.value());
        process.setProcessEnvironment(env);
    }
    return process.startDetached();
}

QString launcherProgram()
{
    return {};
}

void restartApplication()
{
    QProcess::startDetached(QCoreApplication::applicationFilePath(), QCoreApplication::arguments().mid(1));
    QCoreApplication::quit();
}

QList<QByteArray> hardwareAddresses()
{
    QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
    std::sort(interfaces.begin(), interfaces.end(),
              [](const QNetworkInterface& a, const QNetworkInterface& b) { return a.index() < b.index(); });
    QList<QByteArray> addresses;
    for (const QNetworkInterface& networkInterface : interfaces)
        addresses << networkInterface.hardwareAddress().toLocal8Bit();
    return addresses;
}

QStringList extraDataRoots()
{
    return {};
}

QString dataDirectory()
{
    if (QStandardPaths::isTestModeEnabled())
        return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

    const QString resources = packageResourcesPath();
    // Dev client (link-cip-resources.sh): Resources is a rebuild-volatile link farm.
    // Keep writable state in AppData (same place as launcher packages / browser).
    if (QFile::exists(resources + QStringLiteral("/.qtclient-dev-resources"))) {
        const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        static const bool seeded = (seedDevAppDataFromResources(resources, appData), true);
        Q_UNUSED(seeded);
        return appData;
    }

    // Packaged CIP layout: conf/characterdata live next to the binary's Resources.
    return resources;
}

QStringList extraArguments()
{
    return {};
}

void* loadNativeModule(const QString& path, const char* symbol, QString& error)
{
    auto* library = new QLibrary(path);
    if (!library->load()) {
        error = library->errorString();
        delete library;
        return nullptr;
    }
    void* resolved = reinterpret_cast<void*>(library->resolve(symbol));
    if (!resolved) {
        error = library->errorString();
        library->unload();
        delete library;
        return nullptr;
    }
    // Mod modules stay loaded for the process lifetime.
    return resolved;
}

void initializeProcess()
{
}

void notifyUiReady()
{
}

void reportFatalException(const char*)
{
}

void installAudioUnlock()
{
}

void setAudioSuspended(bool)
{
}

} // namespace tibia::platform
