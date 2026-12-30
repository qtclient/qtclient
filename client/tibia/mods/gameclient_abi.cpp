// Mod API: the game qtclient table (abi/gameclient_api.h) over the game client's
// runtime::TGameClientFacade (its lifecycle signals and character switching) and qtclient's HD flag.
#include "mods/abi_internal.h"

#include "client/gameclient.h"
#include "runtime/gameclientfacade.h"
#include "runtime/appstate.h"

#include <QJsonArray>
#include <QMetaObject>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

namespace tibia::mods {
namespace {

runtime::TGameClientFacade* gameClientFacade()
{
    const ClientObjects* objects = clientObjects();
    return objects && objects->gameClient ? objects->gameClient->gameClientFacade() : nullptr;
}

struct TGameClientWatch
{
    Subscribers<std::function<void(int, const QString&)>> listeners;
    QPointer<runtime::TGameClientFacade> bound;
    std::vector<QMetaObject::Connection> connections;
};

TGameClientWatch& watch()
{
    static TGameClientWatch w;
    return w;
}

void publish(const int event, const QString& arg)
{
    watch().listeners.call(event, arg);
}

/// Connects the game qtclient's signals once (the game client and its game qtclient live as long
/// as the application).
void bindGameClient()
{
    TGameClientWatch& w = watch();
    runtime::TGameClientFacade* facade = gameClientFacade();
    if (!facade || w.bound == facade)
        return;
    for (const QMetaObject::Connection& c : w.connections)
        QObject::disconnect(c);
    w.connections.clear();
    w.bound = facade;
    using H = runtime::TGameClientFacade;
    w.connections.push_back(QObject::connect(facade, &H::mainWindowInitialized, facade,
                                             [] { publish(QTCLIENT_GAMECLIENT_MAIN_WINDOW_INITIALIZED, {}); }));
    w.connections.push_back(QObject::connect(facade, &H::worldLeft, facade, [] { publish(QTCLIENT_GAMECLIENT_WORLD_LEFT, {}); }));
    w.connections.push_back(QObject::connect(facade, &H::characterSelectionRequested, facade,
                                             [] { publish(QTCLIENT_GAMECLIENT_CHARACTER_SELECTION_REQUESTED, {}); }));
    w.connections.push_back(QObject::connect(facade, &H::characterSelectionClosed, facade,
                                             [] { publish(QTCLIENT_GAMECLIENT_CHARACTER_SELECTION_CLOSED, {}); }));
    w.connections.push_back(QObject::connect(facade, &H::characterSwitchRequested, facade, [](const QString& name) {
        publish(QTCLIENT_GAMECLIENT_CHARACTER_SWITCH_REQUESTED, name);
    }));
}

int ghSubscribe(int event, QtClientGameClientEventFn fn, void* user)
{
    if (!fn)
        return 0;
    bindGameClient();
    return watch().listeners.add([event, fn, user](const int e, const QString& arg) {
        if (event != 0 && event != e)
            return;
        const QByteArray utf8 = arg.toUtf8();
        fn(user, e, utf8.constData());
    });
}

void ghUnsubscribe(int id)
{
    watch().listeners.remove(id);
}

int ghCharacterNamesJson(char* buf, size_t buf_len)
{
    runtime::TGameClientFacade* facade = gameClientFacade();
    if (!facade)
        return writeSizedOut(QByteArray("[]"), buf, buf_len);
    return writeSizedOut(compactJson(QJsonArray::fromStringList(facade->characterNames())), buf, buf_len);
}

int ghRequestCharacterSwitch(const char* name_utf8)
{
    runtime::TGameClientFacade* facade = gameClientFacade();
    if (!facade || !name_utf8 || !*name_utf8)
        return 0;
    return facade->requestCharacterSwitch(QString::fromUtf8(name_utf8)) ? 1 : 0;
}

void ghToggleCharacterSelection()
{
    if (runtime::TGameClientFacade* facade = gameClientFacade())
        facade->toggleCharacterSelectionForSwitch();
}

int ghWorldViewActive()
{
    runtime::TGameClientFacade* facade = gameClientFacade();
    return facade && facade->worldMapRenderProvider() ? 1 : 0;
}

int ghHdMode()
{
    return tibia::runtime::app().isHdMode() ? 1 : 0;
}

void ghSetHdMode(int on)
{
    tibia::runtime::app().setHdMode(on != 0);
}

int ghLoginSessionKey(char* buf, size_t buf_len)
{
    const ClientObjects* objects = clientObjects();
    return writeSizedOut(objects && objects->gameClient ? objects->gameClient->account().session.sessionKey : QString(), buf, buf_len);
}

const QtClientGameClientApiV1 g_gameClientApi = {
    .struct_size = sizeof(QtClientGameClientApiV1),
    .subscribe = &ghSubscribe,
    .unsubscribe = &ghUnsubscribe,
    .character_names_json = &ghCharacterNamesJson,
    .request_character_switch = &ghRequestCharacterSwitch,
    .toggle_character_selection_for_switch = &ghToggleCharacterSelection,
    .world_view_active = &ghWorldViewActive,
    .hd_mode = &ghHdMode,
    .set_hd_mode = &ghSetHdMode,
    .login_session_key = &ghLoginSessionKey,
};

} // namespace

/// Called from bindUiWatchersToClient too: a game window means the client exists.
void bindGameClientWatcher()
{
    bindGameClient();
}

const QtClientGameClientApiV1* gameClientApiV1()
{
    return &g_gameClientApi;
}

} // namespace tibia::mods
