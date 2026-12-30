#include "mods/modloader.h"

#include "platform/platform.h"
#include "mods/mod_api.h"
#include "mods/registry.h"

#include "shared/tibiafilesystemhelper.h"

#include <QCoreApplication>
#include <QDebug>
#include <QSet>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>

#include <algorithm>
#include <cstring>
#include <vector>

#if defined(QTCLIENT_HAS_STATIC_ABI_MODS)
// cmake/GenerateStaticAbiMods.cmake: the static-ABI Mods linked into this binary (WASM).
extern "C" QtClientModRegisterFn qtclient_static_abi_mod_entry(const char* id);
#endif

namespace tibia::mods {
namespace {

struct ModMeta {
    QString dir;
    QString id;
    QString qmlModule;
    QString clientBuildId;
    int api = 0;
    int priority = 100;
    bool autoload = true;
    ModIdentity identity;
    ModUrls urls;
};

ModUrls readUrlsObject(const QJsonObject& urlsObj, int priority)
{
    ModUrls u;
    u.priority = priority;
    u.loginBase = urlsObj.value(QStringLiteral("loginBase")).toString().toStdString();
    u.loginPath = urlsObj.value(QStringLiteral("loginPath")).toString().toStdString();
    u.clientServicesPath = urlsObj.value(QStringLiteral("clientServicesPath")).toString().toStdString();
    u.createAccountPath = urlsObj.value(QStringLiteral("createAccountPath")).toString().toStdString();
    u.crashReportPath = urlsObj.value(QStringLiteral("crashReportPath")).toString().toStdString();
    u.assetBase = urlsObj.value(QStringLiteral("assetBase")).toString().toStdString();
    u.paymentsBase = urlsObj.value(QStringLiteral("paymentsBase")).toString().toStdString();
    const QJsonObject pages = urlsObj.value(QStringLiteral("pages")).toObject();
    for (auto it = pages.begin(); it != pages.end(); ++it) {
        const QString v = it.value().toString();
        if (!v.isEmpty())
            u.pages.emplace(it.key().toStdString(), v.toStdString());
    }
    return u;
}

bool readMeta(const QString& modDir, ModMeta* out)
{
    QFile f(QDir(modDir).filePath(QStringLiteral("mod.json")));
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    if (root.isEmpty())
        return false;
    out->dir = modDir;
    out->id = root.value(QStringLiteral("id")).toString();
    out->api = root.value(QStringLiteral("QTCLIENT_MOD_API")).toInt(0);
    out->priority = root.value(QStringLiteral("priority")).toInt(100);
    out->autoload = root.value(QStringLiteral("autoload")).toBool(true);
    out->qmlModule = root.value(QStringLiteral("qmlModule")).toString();
    out->clientBuildId = root.value(QStringLiteral("clientBuildId")).toString();
    const QJsonObject id = root.value(QStringLiteral("identity")).toObject();
    out->identity.id = out->id.toStdString();
    out->identity.displayName = id.value(QStringLiteral("displayName")).toString().toStdString();
    out->identity.organization = id.value(QStringLiteral("organization")).toString().toStdString();
    out->identity.organizationDomain =
        id.value(QStringLiteral("organizationDomain")).toString().toStdString();
    out->identity.companyName = id.value(QStringLiteral("companyName")).toString().toStdString();
    out->identity.companyLegalName = id.value(QStringLiteral("companyLegalName")).toString().toStdString();
    out->identity.bundleId = id.value(QStringLiteral("bundleId")).toString().toStdString();
    out->identity.cdnBaseUrl = id.value(QStringLiteral("cdnBaseUrl")).toString().toStdString();
    out->identity.priority = out->priority;
    out->urls = readUrlsObject(root.value(QStringLiteral("urls")).toObject(), out->priority);
    return !out->id.isEmpty();
}

void registerModQmlPaths(const ModMeta& meta)
{
    const QDir dir(meta.dir);
    const QString qmlDir = dir.filePath(QStringLiteral("qml"));
    if (QDir(qmlDir).exists()) {
        addModQmlImportPath(qmlDir.toStdString());
    }
    const QString overridesDir = dir.filePath(QStringLiteral("overrides"));
    if (QDir(overridesDir).exists())
        addModOverrideRoot(overridesDir.toStdString());
}

bool& skipLoadFlag()
{
    static bool skip = false;
    return skip;
}

QString nativeModulePath(const QString& modDir)
{
    const QString file = QDir(QDir(modDir).filePath(QStringLiteral("native"))).filePath(tibia::platform::nativeModuleFileName());
    return QFile::exists(file) ? file : QString();
}

/// Calls a Mod's entry once with qtclient table (desktop MODULE and static-ABI alike).
void callRegister(const ModMeta& meta, const QtClientModRegisterFn registerFn)
{
    static QSet<QString> registered;
    if (!registerFn || registered.contains(meta.id))
        return;
    registered.insert(meta.id);
    const QtClientModApiV1* api = qtclient_mod_api_v1();
    QtClientModLoadCtx ctx{};
    const QByteArray idBytes = meta.id.toUtf8();
    const QByteArray dirBytes = meta.dir.toUtf8();
    ctx.mod_id = idBytes.constData();
    ctx.mod_dir = dirBytes.constData();
    ctx.client_build_id = api->client_build_id;
    ctx.api_version = api->api_version;
    ctx.game = nullptr;
    registerFn(api, &ctx);
}

bool invokeNativeRegister(const ModMeta& meta)
{
    const QString path = nativeModulePath(meta.dir);
    if (path.isEmpty())
        return false;
    QString loadError;
    const auto registerFn = reinterpret_cast<QtClientModRegisterFn>(
        tibia::platform::loadNativeModule(path, QTCLIENT_MOD_REGISTER_SYMBOL, loadError));
    if (!registerFn) {
        qWarning() << "Failed to load" << path << loadError;
        return false;
    }
    callRegister(meta, registerFn);
    return true;
}

/// A static-ABI Mod's entry for this Mod id (WASM: no native/, the Mod is linked in).
QtClientModRegisterFn staticAbiEntry(const QString& id)
{
#if defined(QTCLIENT_HAS_STATIC_ABI_MODS)
    return qtclient_static_abi_mod_entry(id.toUtf8().constData());
#else
    Q_UNUSED(id);
    return nullptr;
#endif
}

QStringList collectInstalledMods(const QStringList& modRoots)
{
    struct Candidate {
        QString path;
        int priority = 100;
    };
    QList<Candidate> found;
    for (const QString& root : modRoots) {
        QDir dir(root);
        if (!dir.exists())
            continue;
        for (const QFileInfo& info : dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
            if (info.fileName().startsWith(QLatin1Char('_')))
                continue;
            ModMeta meta;
            if (!readMeta(info.absoluteFilePath(), &meta) || !meta.autoload)
                continue;
            found.append({info.absoluteFilePath(), meta.priority});
        }
    }
    std::sort(found.begin(), found.end(), [](const Candidate& a, const Candidate& b) {
        if (a.priority != b.priority)
            return a.priority > b.priority;
        return a.path < b.path;
    });
    QStringList out;
    out.reserve(found.size());
    for (const Candidate& c : found)
        out.append(c.path);
    return out;
}

QStringList collectEnvMods(const QString& envPath)
{
    if (envPath.isEmpty())
        return {};
    const QString cleaned = QDir::cleanPath(envPath);
    if (QFile::exists(QDir(cleaned).filePath(QStringLiteral("mod.json"))))
        return {cleaned};
    QDir dir(cleaned);
    if (!dir.exists()) {
        return {};
    }
    return collectInstalledMods({cleaned});
}

} // namespace

void ModLoader::setSkipLoad(bool skip)
{
    skipLoadFlag() = skip;
}

bool ModLoader::skipLoad()
{
    return skipLoadFlag();
}

namespace {

QStringList installedModsRootsFor(const QString& appDir)
{
    QStringList roots;
    if (!appDir.isEmpty()) {
        const QDir app(appDir);
        const QStringList raw = {
            app.filePath(QStringLiteral("mods")),
            app.absoluteFilePath(QStringLiteral("../Resources/mods")),
            app.absoluteFilePath(QStringLiteral("../mods")),
        };
        for (const QString& r : raw) {
            const QString cleaned = QDir::cleanPath(r);
            if (!cleaned.isEmpty() && !roots.contains(cleaned))
                roots << cleaned;
        }
    }
    return roots;
}

} // namespace

QStringList ModLoader::installedModsRoots()
{
    return QCoreApplication::instance() ? installedModsRootsFor(QCoreApplication::applicationDirPath()) : QStringList{};
}

ModIdentity ModLoader::identityBeforeApplication(const QString& appDir)
{
    if (skipLoad())
        return {};
    const QString env = qEnvironmentVariable("QTCLIENT_MODS_DIR");
    QStringList modPaths;
    if (!env.isEmpty())
        modPaths = collectEnvMods(env);
    // Brand-only QTCLIENT_MODS_DIR (launcher/ with brand.json, no mod.json) must
    // not blank AppData identity — fall through to installed Mods next to the binary.
    if (modPaths.isEmpty())
        modPaths = collectInstalledMods(installedModsRootsFor(appDir));
    modPaths += collectEnvMods(qEnvironmentVariable("QTCLIENT_EXTRA_MODS_DIR"));
    ModIdentity best;
    for (const QString& modPath : modPaths) {
        ModMeta meta;
        if (readMeta(modPath, &meta) && !meta.identity.displayName.empty()
            && (best.displayName.empty() || meta.priority < best.priority))
            best = meta.identity;
    }
    return best;
}

bool ModLoader::loadFromDirectory(const QString& modDir, const ModContext* earlyCtx)
{
    const QString modPath = QDir::cleanPath(modDir);
    ModMeta meta;
    if (!readMeta(modPath, &meta)) {
        return false;
    }
    if (meta.api < kMinApi || meta.api > kSupportedApi) {
        return false;
    }
    meta.dir = modPath;

    const QtClientModApiV1* api = qtclient_mod_api_v1();
    if (!meta.clientBuildId.isEmpty()) {
        const char* clientId = api && api->client_build_id ? api->client_build_id : "";
        if (std::strcmp(clientId, meta.clientBuildId.toUtf8().constData()) != 0) {
            const bool strict = qEnvironmentVariableIsSet("QTCLIENT_MOD_STRICT_BUILD")
                ? qEnvironmentVariableIntValue("QTCLIENT_MOD_STRICT_BUILD") != 0
                : true;
            if (strict)
                return false;
        }
    }

    const bool hasNative = QDir(QDir(modPath).filePath(QStringLiteral("native"))).exists()
        && !nativeModulePath(modPath).isEmpty();

    if (!meta.identity.displayName.empty())
        registerMod({meta.identity, nullptr});
    if (!meta.urls.empty())
        registerModUrls(meta.urls);
    registerModQmlPaths(meta);
    tibia::files::data().addSearchPath(modPath.toStdString(), true);

    Q_UNUSED(earlyCtx);
    bool hasCode = false;
    if (hasNative) {
        if (!invokeNativeRegister(meta))
            return false;
        hasCode = true;
    } else if (const QtClientModRegisterFn entry = staticAbiEntry(meta.id)) {
        callRegister(meta, entry);
        hasCode = true;
    }

    return hasCode || !meta.urls.empty() || !meta.identity.displayName.empty()
        || QDir(QDir(modPath).filePath(QStringLiteral("qml"))).exists()
        || QDir(QDir(modPath).filePath(QStringLiteral("overrides"))).exists();
}

int ModLoader::loadAll(const QStringList& roots, const ModContext* earlyCtx)
{
    if (skipLoad())
        return 0;

    const QStringList modRoots = roots.isEmpty() ? installedModsRoots() : roots;
    QStringList modPaths;

    const QString env = qEnvironmentVariable("QTCLIENT_MODS_DIR");
    if (!env.isEmpty())
        modPaths = collectEnvMods(env);
    // Empty exclusive env (launcher brand dir without mod.json) → installed Mods.
    if (modPaths.isEmpty())
        modPaths = collectInstalledMods(modRoots);
    const QString extra = qEnvironmentVariable("QTCLIENT_EXTRA_MODS_DIR");
    if (!extra.isEmpty()) {
        const QStringList more = collectEnvMods(extra);
        for (const QString& p : more) {
            if (!modPaths.contains(p))
                modPaths.append(p);
        }
    }

    if (modPaths.isEmpty())
        return 0;

    int loaded = 0;
    for (const QString& modDir : modPaths) {
        if (loadFromDirectory(modDir, earlyCtx))
            ++loaded;
    }
    return loaded;
}

} // namespace tibia::mods
