#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

class QQmlEngine;
class QQuickItem;
class QObject;
class QImage;

namespace tibia {
namespace client {
class TGameClient;
}
}
namespace tibia {
namespace runtime {
class TGameClientFacade;
}
}

namespace tibia {
namespace mods {

class MissionBackend;
class AttentionBackend;
class InstanceBackend;

struct ModIdentity {
    std::string id;
    std::string displayName;
    std::string organization; ///< Names the data folders; not shown.
    std::string organizationDomain;
    std::string companyName; ///< Shown where CIP's texts name CipSoft.
    std::string companyLegalName; ///< Shown in the copyright notice (CIP: CipSoft GmbH).
    std::string bundleId;
    std::string cdnBaseUrl;
    int priority = 100;
};

/// CIP `[URLS]`-shaped login/AAC config from mod.json `urls` (changing it needs no rebuild).
struct ModUrls {
    std::string loginBase; ///< Full origin, e.g. http://127.0.0.1 or http://127.0.0.1:5173
    std::string loginPath;
    std::string clientServicesPath;
    std::string createAccountPath;
    /// CIP `[URLS] crashReportUrl` path (e.g. /clientservices/crashreceiver.php); empty = no crash reports.
    std::string crashReportPath;
    std::string assetBase;
    std::string paymentsBase;
    /// QTCLIENT_URL_* page overrides (path or absolute URL).
    std::unordered_map<std::string, std::string> pages;
    int priority = 100;
    bool empty() const
    {
        return loginBase.empty() && loginPath.empty() && clientServicesPath.empty()
            && createAccountPath.empty() && crashReportPath.empty() && assetBase.empty() && paymentsBase.empty()
            && pages.empty();
    }
};

/// CIP objects Mods may need. Parent long-lived objects to `qtclient`.
struct ModContext {
    QQmlEngine* engine = nullptr;
    QQuickItem* rootItem = nullptr;
    QQuickItem* mapWindowPane = nullptr;
    QQuickItem* gameWindowItem = nullptr;
    /// The game client (bare wiring). Mods prefer `gameClientFacade`.
    client::TGameClient* gameClient = nullptr;
    /// Mod-facing façade (allowlisted `runtime/gameclientfacade.h`).
    runtime::TGameClientFacade* gameClientFacade = nullptr;
    QObject* dialogStack = nullptr;
    QObject* lifetime = nullptr;
    /// Optional `app::LauncherEnv*` (typed void to keep registry free of app headers).
    const void* launcherEnv = nullptr;
};

using ModBootstrapFn = void (*)(const ModContext& ctx);

struct ModEntry {
    ModIdentity identity;
    ModBootstrapFn bootstrap = nullptr;
};

void registerMod(ModEntry entry);
const std::vector<ModEntry>& registeredMods();
void bootstrapAll(const ModContext& ctx);
/// Bootstraps that must run before gameClient.start (login chrome, etc.).
void registerEarlyBootstrap(ModBootstrapFn fn);
void earlyBootstrapAll(const ModContext& ctx);
const ModIdentity* primaryIdentity();
/// Register Mod urls (sorted by priority ascending; lower wins like identity).
void registerModUrls(ModUrls urls);
/// First non-empty urls after priority sort (Mod priority 10 beats the default portal Mod's 50).
const ModUrls* primaryUrls();

/// Mod `qml/` dirs discovered by ModLoader (startup). Applied when the QML engine is created.
void addModQmlImportPath(const std::string& absolutePath);
const std::vector<std::string>& modQmlImportPaths();

/// Mod `overrides/` roots (mods/<id>/overrides). Remap qrc:/qt/qml/qmlcomponents/…
/// onto FS files at runtime (same layout as configure-time CIP forks; live-reload friendly).
void addModOverrideRoot(const std::string& absolutePath);
const std::vector<std::string>& modOverrideRoots();

void setMissionBackend(MissionBackend* backend);
MissionBackend* missionBackend();
void setAttentionBackend(AttentionBackend* backend);
AttentionBackend* attentionBackend();
void setInstanceBackend(InstanceBackend* backend);
InstanceBackend* instanceBackend();

/// Mod hook (Mod API): a map walk target the planner refused (QTCLIENT_WALK_UNREACHABLE_*).
using WalkUnreachableFn = int (*)(void* user, int x, int y, int z, int reason);
void setWalkUnreachableHook(WalkUnreachableFn fn, void* user);
/// True when a Mod took the target over (no failure message).
bool claimWalkUnreachable(int x, int y, int z, int reason);

using LoginSyncEnqueueFn = void (*)(std::function<void()> fn);
void setLoginSyncEnqueueHook(LoginSyncEnqueueFn fn);
void enqueueLoginSync(std::function<void()> fn);


}
}
