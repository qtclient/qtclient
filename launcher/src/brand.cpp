#include "brand.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

namespace {

LauncherBrand g_brand;

QString installedModsRoot()
{
    return QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("mods"));
}

bool readBrandJson(const QString& path, LauncherBrand* out)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QJsonObject obj = QJsonDocument::fromJson(file.readAll()).object();
    if (obj.isEmpty())
        return false;
    out->modRoot = QFileInfo(path).absolutePath();
    out->id = obj.value(QStringLiteral("id")).toString();
    if (out->id.isEmpty())
        out->id = QFileInfo(out->modRoot).fileName();
    const auto str = [&](const char* key, QString* dest) {
        const QString v = obj.value(QLatin1String(key)).toString();
        if (!v.isEmpty())
            *dest = v;
    };
    str("productName", &out->productName);
    str("productOrg", &out->productOrg);
    out->companyName = out->productOrg;
    str("companyName", &out->companyName);
    str("productUrl", &out->productUrl);
    str("defaultCdn", &out->defaultCdn);
    if (const QJsonValue section = obj.value(QStringLiteral("smallScreen")); section.isObject()) {
        LauncherBrand::SmallScreen& small = out->smallScreen;
        small.enabled = true;
        const QJsonArray button = section[QStringLiteral("actionButton")].toArray();
        if (button.size() == 2)
            small.actionButton = QSize(button.at(0).toInt(), button.at(1).toInt());
        for (const QJsonValue& line : section[QStringLiteral("styleSheet")].toArray())
            small.styleSheet += line.toString() + QLatin1Char('\n');
    }
    out->loaded = true;
    return true;
}

bool tryLoadBrandDir(const QString& modDir)
{
    const QString brandPath = QDir(modDir).filePath(QStringLiteral("brand.json"));
    if (!readBrandJson(brandPath, &g_brand))
        return false;
    return true;
}

QString resolveEnvBrandMod(const QString& envPath)
{
    if (envPath.isEmpty())
        return {};
    if (QFile::exists(QDir(envPath).filePath(QStringLiteral("brand.json"))))
        return envPath;
    if (QFile::exists(QDir(envPath).filePath(QStringLiteral("mod.json"))))
        return envPath; // client Mod without brand — no chrome override
    QDir dir(envPath);
    if (!dir.exists())
        return {};
    const QFileInfoList entries =
        dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QFileInfo& info : entries) {
        if (info.fileName().startsWith(QLatin1Char('_')))
            continue;
        if (QFile::exists(QDir(info.absoluteFilePath()).filePath(QStringLiteral("brand.json"))))
            return info.absoluteFilePath();
    }
    return {};
}

LauncherMods g_launcherMods;

void readLauncherChannels(const QString& modDir)
{
    QFile file(QDir(modDir).filePath(QStringLiteral("launcher.json")));
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonObject obj = QJsonDocument::fromJson(file.readAll()).object();
    for (const QJsonValue& v : obj.value(QStringLiteral("channels")).toArray()) {
        const QString channel = v.toString();
        if (!channel.isEmpty() && !g_launcherMods.channels.contains(channel))
            g_launcherMods.channels.append(channel);
    }
}

/// launcher.json of every Mod under `modsRoot`, and of `modsRoot` itself when
/// it is one Mod (QTCLIENT_MODS_DIR may name a Mod's launcher/ dir).
void scanLauncherChannels(const QString& modsRoot)
{
    QDir mods(modsRoot);
    if (!mods.exists())
        return;
    readLauncherChannels(modsRoot);
    const QFileInfoList entries = mods.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QFileInfo& info : entries) {
        if (info.fileName().startsWith(QLatin1Char('_')))
            continue;
        readLauncherChannels(info.absoluteFilePath());
    }
}

} // namespace

LauncherBrand& LauncherBrand::instance()
{
    return g_brand;
}

LauncherMods& LauncherMods::instance()
{
    return g_launcherMods;
}

void LauncherMods::load(bool noMods)
{
    g_launcherMods = LauncherMods{};
    if (noMods)
        return;
    const QString env = qEnvironmentVariable("QTCLIENT_MODS_DIR");
    if (!env.isEmpty()) {
        scanLauncherChannels(env);
        return;
    }
    scanLauncherChannels(installedModsRoot());
}

void LauncherBrand::load(int argc, char* argv[])
{
    g_brand = LauncherBrand{};
    for (int i = 1; i < argc; ++i) {
        if (qstrcmp(argv[i], "--no-mods") == 0)
            g_brand.noMods = true;
    }
    LauncherMods::load(g_brand.noMods);
    if (g_brand.noMods) {
        return;
    }

    const QString env = qEnvironmentVariable("QTCLIENT_MODS_DIR");
    if (!env.isEmpty()) {
        const QString modDir = resolveEnvBrandMod(env);
        if (!modDir.isEmpty() && tryLoadBrandDir(modDir))
            return;
        // Exclusive env may be a client-only Mod (mod.json, no brand) — keep CIP chrome.
        return;
    }

    const QDir mods(installedModsRoot());
    if (!mods.exists())
        return;

    // First installed Mod with brand.json wins (builds with Mods ship one branded mods/<id>/).
    const QFileInfoList entries = mods.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QFileInfo& info : entries) {
        if (info.fileName().startsWith(QLatin1Char('_')))
            continue;
        if (tryLoadBrandDir(info.absoluteFilePath()))
            return;
    }
}

QString LauncherBrand::chromePath(const QString& fileName) const
{
    if (!modRoot.isEmpty()) {
        const QString disk = QDir(modRoot).filePath(QStringLiteral("images/launcher/") + fileName);
        if (QFileInfo::exists(disk))
            return disk;
    }
    return {};
}

QString LauncherBrand::chromeCdnUrl(const QString& fileName) const
{
    QString cdn = qEnvironmentVariable("QTCLIENT_CDN_URL");
    if (cdn.isEmpty())
        cdn = qEnvironmentVariable("QTCLIENT_ASSET_BASE");
    if (cdn.isEmpty())
        cdn = defaultCdn;
    while (cdn.endsWith(u'/'))
        cdn.chop(1);
    if (cdn.isEmpty())
        return {};
    return cdn + QStringLiteral("/images/launcher/") + fileName;
}

QString LauncherBrand::chromeUrl(const QString& fileName) const
{
    const QString disk = chromePath(fileName);
    if (!disk.isEmpty())
        return QUrl::fromLocalFile(disk).toString();
    const QString cdnUrl = chromeCdnUrl(fileName);
    if (!cdnUrl.isEmpty())
        return cdnUrl;
    return QStringLiteral(":/images/launcher/") + fileName;
}

QString LauncherBrand::imagePath(const QString& fileName) const
{
    const QString disk = chromePath(fileName);
    return disk.isEmpty() ? QStringLiteral(":/images/launcher/") + fileName : disk;
}
