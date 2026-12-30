#include "gameservergamesession.h"

#include "worldmap/coordinates.h"
#include "assets/things.h"
#include "authentication/authenticationandencryptioninfo.h"
#include "authentication/gameserverloginprocesscontroller.h"
#include "authentication/loginprotocolmessagehandler.h"
#include "bossbestiary/bossbestiaryciptypes.h"
#include "chat/chatgameactionhandler.h"
#include "config/characterconfigurationmanager.h"
#include "container/containerciptypes.h"
#include "container/containergameactionhandler.h"
#include "creatures/creaturesciptypes.h"
#include "creatures/creaturesgameactionhandler.h"
#include "creatures/creaturestorage.h"
#include "cyclopedia/cyclopediaciptypes.h"
#include "dailyreward/dailyrewardciptypes.h"
#include "exaltation/exaltationprotocolmessagehandler.h"
#include "exivaoptions/exivaoptionsprotocolmessagehandler.h"
#include "friends/friendsciptypes.h"
#include "game/blessingsprotocolmessagehandler.h"
#include "game/gameactionrouter.h"
#include "game/gameciptypes.h"
#include "game/playergameactionhandler.h"
#include "game/tgamenotify.h"
#include "highscores/highscoresciptypes.h"
#include "imbuing/imbuingciptypes.h"
#include "input/actionbuttongameactionhandler.h"
#include "input/crosshairgameactionhandlers.h"
#include "input/domainhandlers.h"
#include "input/genericgameactionhandler.h"
#include "input/playermovementgameactionhandler.h"
#include "input/playermovementintenthandler.h"
#include "market/marketciptypes.h"
#include "network/dualconnectioninfo.h"
#include "network/gameserverdualconnection.h"
#include "network/gameservernetworkpacket.h"
#include "network/gameservernetworkpacketconnection.h"
#include "network/gameservernetworkpacketrawdataprocessor.h"
#include "network/gameservernetworkpacketsequenceflowprocessor.h"
#include "network/gameservertcpconnection.h"
#include "network/networkqualityprotocolmessagehandler.h"
#include "network/modtransport.h"
#include "protocol/protobufclientmessagetranslator.h"
#include "protocol/protobufobjectpositionhelper.h"
#include "protocol/protocolclientmessageprocessor.h"
#include "protocol/protocolwriter.h"
#include "shared/iodevicewriter.h"
#include "protocol/protocolserverpacketprocessor.h"
#include "protocol/protocolservermessageprocessor.h"
#include "network/unencryptedrawmessagestream.h"
#include "prey/preyprotocolmessagehandler.h"
#include "proficiency/proficiencyciptypes.h"
#include "protocol/extendedopcode.h"
#include "protocol/protocolciptypes.h"
#include "protocol/protocolmessagequeue.h"
#include "protocol/protocolreader.h"
#include "questlog/questlogciptypes.h"
#include "questlog/questloggameactionhandler.h"
#include "quickloot/quicklootciptypes.h"
#include "reporting/reportingciptypes.h"
#include "shared/iodevicereader.h"
#include "shared/tibiafilesystemhelper.h"
#include "skillwheel/skillwheelciptypes.h"
#include "store/storestorage.h"
#include "taskboard/taskboardciptypes.h"
#include "teamfinder/teamfinderciptypes.h"
#include "trade/tradeciptypes.h"
#include "worldmap/worldmapgameactionhandler.h"
#include "worldmap/worldmapstorage.h"
#include "input/movementpathplanner.h"
#include "mods/registry.h"
#include "protocol/clientmessages.h"
#include "qtclient/abi/const.h"

#include "config/clientoptions.h"
#include "config/specialconditionsoptions.h"

#include "clockservice.h"
#include "compressionhelper.h"
#include "crashhandler.h"
#include "hashhelper.h"
#include "rsahelper.h"
#include "sessiondump/clientsessiondumprecorder.h"

#include <protocol.pb.h>

#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <utility>

#include <QFile>
#include <QUrl>
#include <QtGlobal>
#include <format>
#include <limits>

#include <tibia/game/gamenotify.h>
#include <tibia/runtime/appstate.h>
#include <tibia/schedule/schedule.h>

namespace tibia::game {

namespace {

/// CIP's TClientSessiondumpRecorder keep time (a constant in initialize).
constexpr int64_t SessiondumpKeepSeconds = 10;

/// qtclient: --record keeps the whole session (its recorder starts no new segment).
constexpr int64_t RecordKeepSeconds = std::numeric_limits<int64_t>::max() / 4000;

/// qtclient: the game server's login RSA modulus (the open servers' common key,
/// big-endian; the exponent is 65537) instead of CipSoft's.
QByteArray loginRsaPublicKey()
{
    static const QByteArray LoginModulus = QByteArray::fromHex(
        "9b646903b45b07ac956568d87353bd7165139dd7940703b03e6dd079399661b4"
        "a837aa60561d7ccb9452fa0080594909882ab5bca58a1a1b35f8b1059b72b121"
        "2611c6152ad3dbb3cfbee7adc142a75d3d75971509c321c5c24a5bd51fd460f0"
        "1b4e15beb0de1930528a5d3f15c1e3cbf5c401d6777e10acaab33dbe8d5b7ff5");
    return LoginModulus;
}

std::shared_ptr<network::TGameserverNetworkPacketConnection> newGameserverNetworkPacketConnection()
{
    auto socket = std::make_shared<network::TGameserverSocket>();
    auto tcpConnection = std::make_shared<network::TGameserverTCPConnection>(socket);
    return std::make_shared<network::TGameserverNetworkPacketConnection>(tcpConnection);
}

/// The game server login from the meta info's login and character data.
authentication::TGameserverLoginRequestData gameserverLoginRequestData(const TGameserverGameSessionMetaInfo& MetaInfo,
                                                                       const appearances::TAppearancesManager& AppearancesManager)
{
    const authentication::TLoginRequestData& login = MetaInfo.loginRequestData;
    const gamewindow::TCharacterLoginData& character = MetaInfo.characterLoginData;
    authentication::TGameserverLoginRequestData data;
    data.email = login.email;
    data.password = login.password;
    data.sessionKey = login.sessionKey;
    data.characterName = character.characterName;
    data.worldAddressUnprotected = character.worldAddressUnprotected;
    data.worldAddressProtected = character.worldAddressProtected;
    data.worldPortUnprotected = character.worldPortUnprotected;
    data.worldPortProtected = character.worldPortProtected;
    data.worldName = character.worldName;
    data.assetsIdentifier = QString::fromStdString(AppearancesManager.getAssetIdentifier());
    return data;
}

/// qtclient inputs of the player movement intent handler: the known area and the
/// Mod's unreachable-goal claim.
input::TPlayerMovementIntentHandler::Environment playerMovementIntentEnvironment(
    const std::weak_ptr<worldmap::TWorldMapStorage>& worldMapStorage)
{
    input::TPlayerMovementIntentHandler::Environment env;
    env.isInView = [worldMapStorage](const worldmap::TWorldMapCoordinate& coordinate) {
        const std::shared_ptr<worldmap::TWorldMapStorage> storage = worldMapStorage.lock();
        return storage && storage->isKnownPosition(coordinate);
    };
    env.claimUnreachable = [](const worldmap::TWorldMapCoordinate& goal, const int result) {
        int reason = 0;
        switch (result) {
        case input::PathNoWay: reason = QTCLIENT_WALK_UNREACHABLE_NO_WAY; break;
        case input::PathOutOfRange: reason = QTCLIENT_WALK_UNREACHABLE_OUT_OF_RANGE; break;
        case input::PathGoDownstairs: reason = QTCLIENT_WALK_UNREACHABLE_GO_DOWNSTAIRS; break;
        case input::PathGoUpstairs: reason = QTCLIENT_WALK_UNREACHABLE_GO_UPSTAIRS; break;
        default: return false;
        }
        return tibia::mods::claimWalkUnreachable(goal.x, goal.y, goal.z, reason);
    };
    return env;
}

} // namespace

TGameserverGameSession::TGameserverGameSession(
    std::shared_ptr<shared::TTibiaFileSystemHelper> tibiaFileSystemHelper,
    std::shared_ptr<appearances::TAppearancesManager> appearancesManager,
    std::shared_ptr<appearances::TAppearanceInstanceFactory> appearanceInstanceFactory,
    std::shared_ptr<config::TClientOptions> clientOptions, std::shared_ptr<shared::TTibiaClipboardHelper> clipboardHelper,
    std::shared_ptr<shared::TTibiaUrlTools> urlTools, std::shared_ptr<shared::IClockService> clientClockService,
    std::shared_ptr<analysers::TItemPriceStorage> itemPriceStorage, std::shared_ptr<sound::TSoundController> soundController,
    std::shared_ptr<input::TKeyboardShortcutHandler> keyboardShortcutHandler, spells::TSpellInfoStorage* spellInfoStorage,
    TPassiveAbilityInfoStorage* passiveAbilityInfoStorage, proficiency::TProficiencyStorage* proficiencyStorage,
    QObject* parent)
    : TGameSessionBase(std::move(tibiaFileSystemHelper), std::move(appearancesManager), std::move(appearanceInstanceFactory),
                       std::move(clientOptions), std::move(clipboardHelper), std::move(urlTools),
                       std::move(clientClockService), std::move(itemPriceStorage), std::move(soundController),
                       std::move(keyboardShortcutHandler), spellInfoStorage, passiveAbilityInfoStorage, proficiencyStorage,
                       parent)
    , m_authenticationAndEncryptionInfo(std::make_shared<authentication::TAuthenticationAndEncryptionInfo>())
{
    // CIP typed lifecycle (TGameNotify).
    // The base announces worldEntered for every WorldEntered message.
    connect(TGameNotify::instance(), &TGameNotify::gameEnded, this, [this] {
        // Same-socket alt switch ends the session in-process. The socket stays
        // open, so this must not look like a logout (that reopens CharacterSelection).
        if (isSwitchingCharacter())
            return;
        announceDisconnected();
    });
}

TGameserverGameSession::~TGameserverGameSession()
{
    m_connectionManager.disconnectAll();
    m_clientMessageConnections.disconnectAll();
    writeRecording();
    // The Mod's sender holds the transport weakly: it sends nothing any more.
    if (m_modTransport)
        m_modTransport->setOpen(false);
    if (m_dualConnection) {
        m_dualConnection->disconnect(this);
        m_dualConnection->disconnectFromGameserver();
    }
    // Released from the event loop: the session can end inside one of their signals.
    QTimer::singleShot(0, [dualConnection = std::move(m_dualConnection),
                           loginProcessController = std::move(m_gameserverLoginProcessController),
                           sequenceFlowProcessor = std::move(m_sequenceFlowProcessor),
                           loginProtocolMessageHandler = std::move(m_loginProtocolMessageHandler),
                           networkQualityProtocolMessageHandler = std::move(m_networkQualityProtocolMessageHandler)] {});
}

void TGameserverGameSession::initialize(const std::shared_ptr<const TGameSessionMetaInfo>& metaInfo)
{
    TGameSessionBase::initialize(metaInfo);
    const auto gameserverMetaInfo = std::dynamic_pointer_cast<const TGameserverGameSessionMetaInfo>(metaInfo);
    if (!gameserverMetaInfo)
        throw std::invalid_argument("wrong type of TGameSessionMetaInfo submitted");
    createStorages();
    // The player's creature loads its character's configuration.
    config::TCharacterConfigurationManager* manager = characterConfigurationManager().get();
    connect(creatureStorage().get(), &creatures::TCreatureStorage::playerAdded, manager,
            [manager](const std::weak_ptr<creatures::TCreature>& player) {
                // qtclient: qtclient's manager takes the creature's id.
                if (const std::shared_ptr<creatures::TCreature> locked = player.lock())
                    manager->onPlayerCreatureLoaded(locked->creatureId());
            });
    createProtocolMessageHandlers();
    createRenderProviders();
    createSoundProviders();
    createGameActionProvidersAndHandlers();
    createNetworkStack();
    m_loginData = gameserverLoginRequestData(*gameserverMetaInfo, *appearancesManager());
    m_recordTo = gameserverMetaInfo->recordTo;
    createSessionControllers();
    // qtclient: --record keeps every server message of the session in CipSoft's
    // dump format (played back by --replay through the dump player).
    if (!m_recordTo.isEmpty()) {
        m_sessionRecorder = std::make_shared<sessiondump::TClientSessiondumpRecorder>(RecordKeepSeconds);
        m_sessionRecorder->start(m_loginData.characterName, m_loginData.worldName, m_loginData.sessionKey);
    }
    m_playerMovementGameActionHandler =
        std::make_shared<input::TPlayerMovementGameActionHandler>(m_playerMovementIntentHandler);
    // The action bar's handler. qtclient: qtclient's handler reads the hotkey
    // options, the keyboard shortcut handler's action factory and the ping
    // from the process instances CipSoft passes in.
    m_actionButtonGameActionHandler = std::make_shared<input::TActionButtonGameActionHandler>(
        spellInfoStorage(), cooldownStorage(), playerData(), objectAppearanceInstanceInfoStorage(), clockService());
    // CIP: the session records its last server messages (kept 10 to 20 seconds)
    // and hands them to the crash handler as the report's session dump.
    m_sessiondumpRecorder = std::make_shared<sessiondump::TClientSessiondumpRecorder>(SessiondumpKeepSeconds);
    m_sessiondumpRecorder->start(m_loginData.characterName, m_loginData.worldName, m_loginData.sessionKey);
    // qtclient: CipSoft's provider captures the session; a weak pointer keeps a crash
    // after this session ended from reading a destroyed recorder.
    shared::TCrashHandler::instance().setSessiondumpProvider(
        [recorder = std::weak_ptr<sessiondump::TClientSessiondumpRecorder>(m_sessiondumpRecorder)] {
            const auto live = recorder.lock();
            return live ? live->sessiondump() : QByteArray();
        });
    connectProtocolMessageHandlers();
    connectGameActionHandlers();
}

void TGameserverGameSession::createProtocolMessageHandlers()
{
    TGameSessionBase::createProtocolMessageHandlers();
    m_loginProtocolMessageHandler = std::make_shared<authentication::TLoginProtocolMessageHandler>(
        m_authenticationAndEncryptionInfo, shared::isEpicDistribution(files::data()));
    m_networkQualityProtocolMessageHandler = std::make_shared<network::TNetworkQualityProtocolMessageHandler>(clockService());
    using authentication::TLoginProtocolMessageHandler;
    TLoginProtocolMessageHandler* login = m_loginProtocolMessageHandler.get();
    // The login's outcome is the session's.
    connect(login, &TLoginProtocolMessageHandler::gameLoginErrorMessage, this, &TGameserverGameSession::gameLoginErrorMessage);
    connect(login, &TLoginProtocolMessageHandler::gameLoginAdviceMessage, this, &TGameserverGameSession::gameLoginAdviceMessage);
    connect(login, &TLoginProtocolMessageHandler::gameLoginWaitMessage, this, &TGameserverGameSession::gameLoginWaitMessage);
    connect(login, &TLoginProtocolMessageHandler::gameLoginChallengeMessage, this,
            &TGameserverGameSession::gameLoginChallengeMessage);
    connect(login, &TLoginProtocolMessageHandler::gameReadyForSecondaryConnection, this,
            &TGameserverGameSession::onGameReadyForSecondaryConnection);
}

void TGameserverGameSession::createNetworkStack()
{
    using network::TGameserverDualConnection;
    using network::TGameserverNetworkPacketSequenceFlowProcessor;
    auto primaryConnection = newGameserverNetworkPacketConnection();
    auto secondaryConnection = newGameserverNetworkPacketConnection();
    auto dualConnectionInfo = std::make_shared<network::TDualConnectionInfo>(primaryConnection, secondaryConnection);
    m_dualConnection = std::make_shared<TGameserverDualConnection>(dualConnectionInfo, clockService(), clientOptions());
    m_serverMessageStream = std::make_shared<network::TUnencryptedRawMessageStream>();
    m_compressionHelper = std::make_shared<shared::TCompressionHelper>();
    m_sequenceFlowProcessor = std::make_shared<TGameserverNetworkPacketSequenceFlowProcessor>();
    // The client translator writes each message into the client message stream;
    // the client message processor reads it back into the message's packet.
    // Its RSA helper encrypts the login blocks with the game server's public key
    // (qtclient: the game server's key instead of CipSoft's).
    auto clientMessageStream = std::make_shared<network::TUnencryptedRawMessageStream>();
    auto rsaHelper = std::make_shared<shared::TRsaHelper>();
    rsaHelper->setPublicKey(loginRsaPublicKey());
    m_clientMessageTranslator = std::make_shared<protocol::TProtobufClientMessageTranslator>(
        std::make_shared<protocol::TProtocolWriter>(
            std::make_shared<shared::TIODeviceWriter>(clientMessageStream, QDataStream::LittleEndian)),
        rsaHelper, std::make_shared<protocol::TProtobufObjectPositionHelper>(),
        appearancesManager()->specialAppearancesForProtocolParsing());
    m_clientMessageProcessor = std::make_shared<protocol::TProtocolClientMessageProcessor>(
        m_clientMessageTranslator, clientMessageStream);
    m_rawDataProcessor = std::make_shared<network::TGameserverNetworkPacketRawDataProcessor>(
        m_authenticationAndEncryptionInfo->xteaHelper(), m_compressionHelper);
    // A live game server's messages are all known: an unknown one throws.
    auto serverMessageProcessor = std::make_shared<protocol::TProtocolServerMessageProcessor>(
        std::make_shared<protocol::TProtobufServerMessageTranslator>(std::make_shared<protocol::TProtocolReader>(
            std::make_shared<shared::TIODeviceReader>(m_serverMessageStream, QDataStream::LittleEndian))),
        protocolMessageQueue(), true);
    m_serverPacketProcessor =
        std::make_shared<protocol::TProtocolServerPacketProcessor>(m_serverMessageStream, serverMessageProcessor);

    protocol::TProtocolMessageQueue* queue = protocolMessageQueue().get();
    TGameserverDualConnection* dualConnection = m_dualConnection.get();
    TGameserverNetworkPacketSequenceFlowProcessor* sequenceFlowProcessor = m_sequenceFlowProcessor.get();
    // Packets of both connections are put in order, then decoded and parsed.
    connect(dualConnection, &TGameserverDualConnection::packetReceived, sequenceFlowProcessor,
            &TGameserverNetworkPacketSequenceFlowProcessor::processPacket);
    connect(dualConnection, &TGameserverDualConnection::connectionsUsedChanged, sequenceFlowProcessor,
            &TGameserverNetworkPacketSequenceFlowProcessor::onConnectionsUsedChanged);
    connect(queue, &protocol::TProtocolMessageQueue::receivedMessage, sequenceFlowProcessor,
            &TGameserverNetworkPacketSequenceFlowProcessor::handleAnyMessage);
    connect(sequenceFlowProcessor, &TGameserverNetworkPacketSequenceFlowProcessor::sendConnectionPing,
            m_networkQualityProtocolMessageHandler.get(), &network::TNetworkQualityProtocolMessageHandler::sendConnectionPingBack);
    m_connectionManager.add(connect(sequenceFlowProcessor, &TGameserverNetworkPacketSequenceFlowProcessor::packetReady, this,
                                    &TGameserverGameSession::onPacketReady));
    // The queue's client messages become packets for the connections.
    m_connectionManager.add(connect(queue, &protocol::TProtocolMessageQueue::clientMessageReadyToProcess, this,
                                    &TGameserverGameSession::sendClientFrame));
    connect(dualConnection, &TGameserverDualConnection::error, this, [this](const QString& ErrorDescription) {
        Q_EMIT connectionError(ErrorDescription);
        onConnectionLost(ErrorDescription, false);
    });
    // Queued (qtclient): the connection announces the game world right after its
    // connected signal, before anything the session does on connect can reach the wire.
    connect(dualConnection, &TGameserverDualConnection::connected, this, [this](const QUrl&) { Q_EMIT connected(); },
            Qt::QueuedConnection);
    // qtclient: the session's game state ends the game when the server closes the
    // connection. The end of a game announces disconnected; a connection that
    // ends before the world was entered announces it here.
    connect(dualConnection, &TGameserverDualConnection::disconnected, this, [this] {
        onConnectionLost({}, true);
        announceDisconnected();
    });
    // qtclient: the session's game connection is up while a connection is in use.
    connect(dualConnection, &TGameserverDualConnection::connectionsUsedChanged, this,
            [this](const network::EConnectionsUsed ConnectionsUsed) {
                setGameConnected(ConnectionsUsed != network::EConnectionsUsed::None);
            });
    // Session end (logout / Cmd+G character switch): stop dual-connection reconnect.
    // If only the primary socket dies and the stability secondary stays up, the client
    // flaps primary reconnects until the backup times out (connection-lost UI).
    connect(this, &IGameSession::sessionEndInformation, this, [this](int) {
        if (m_dualConnection)
            m_dualConnection->disconnectFromGameserver();
    });
}

void TGameserverGameSession::createSessionControllers()
{
    m_gameserverLoginProcessController = std::make_shared<authentication::TGameserverLoginProcessController>(
        m_dualConnection, m_authenticationAndEncryptionInfo, std::make_shared<shared::THashHelper>());

    using input::TPlayerMovementIntentHandler;
    // qtclient: qtclient's client options are the process-wide instance, and the
    // planner's map inputs come from the session state.
    m_playerMovementIntentHandler = std::make_shared<TPlayerMovementIntentHandler>(
        metaInfo() ? metaInfo()->playerMovementIntentHandlerConfiguration : nullptr, config::TClientOptions::instance(),
        clockService(), worldMapStorage(), textStorage(), creatureStorage(), creatureMovementSpeedCalculator(), playerData(),
        playerMovementIntentEnvironment(worldMapStorage()));
    TPlayerMovementIntentHandler* intent = m_playerMovementIntentHandler.get();
    if (const std::shared_ptr<creatures::TCreature> player = playerCreature().lock())
        intent->setPlayer(player);
    connect(this, &IGameSession::playerCreatureAddedToCreatureStorage, intent, &TPlayerMovementIntentHandler::setPlayer);
    createPlayerMovementTimer();
    // CipSoft then starts its client check timer, whose only work is the
    // anti-cheat library's tick (not part of this client).
}

void TGameserverGameSession::createPlayerMovementTimer()
{
    using input::TPlayerMovementIntentHandler;
    TPlayerMovementIntentHandler* intent = m_playerMovementIntentHandler.get();
    m_playerMovementTimer.setTimerType(Qt::PreciseTimer);
    m_playerMovementTimer.setSingleShot(true);
    connect(&m_playerMovementTimer, &QTimer::timeout, intent, &TPlayerMovementIntentHandler::tick);
    // The handler asks to be called again at a time of the session's clock.
    connect(intent, &TPlayerMovementIntentHandler::requestTimedCallback, this, [this](const std::chrono::milliseconds when) {
        const qint64 remaining = when.count() - clockService()->nowMillis();
        m_playerMovementTimer.start(static_cast<int>(std::max<qint64>(remaining, 0)));
    });
}

void TGameserverGameSession::connectProtocolMessageHandlers()
{
    using Queue = protocol::TProtocolMessageQueue;
    Queue* queue = protocolMessageQueue().get();
    // The game window relinks the queue: the links are made again.
    m_clientMessageConnections.disconnectAll();
    const auto link = [this](const QMetaObject::Connection& connection) { m_clientMessageConnections.add(connection); };

    link(connect(queue, &Queue::receivedMessage, m_sessiondumpRecorder.get(),
                 &sessiondump::TClientSessiondumpRecorder::handleAnyMessage));
    if (m_sessionRecorder)
        link(connect(queue, &Queue::receivedMessage, m_sessionRecorder.get(),
                     &sessiondump::TClientSessiondumpRecorder::handleAnyMessage));
    TGameSessionBase::connectProtocolMessageHandlers();

    using authentication::TLoginProtocolMessageHandler;
    TLoginProtocolMessageHandler* login = m_loginProtocolMessageHandler.get();
    link(connect(queue, &Queue::receivedMessage, login, &TLoginProtocolMessageHandler::handleAnyMessage));
    link(connect(queue, &Queue::receivedLoginErrorMessage, login, &TLoginProtocolMessageHandler::handleLoginErrorMessage));
    link(connect(queue, &Queue::receivedLoginWaitMessage, login, &TLoginProtocolMessageHandler::handleLoginWaitMessage));
    link(connect(queue, &Queue::receivedLoginAdviceMessage, login, &TLoginProtocolMessageHandler::handleLoginAdviceMessage));
    link(connect(queue, &Queue::receivedLoginSuccessMessage, login, &TLoginProtocolMessageHandler::handleLoginSuccessMessage));
    link(connect(queue, &Queue::receivedReadyForSecondaryConnectionMessage, login,
                 &TLoginProtocolMessageHandler::handleReadyForSecondaryConnectionMessage));
    link(connect(login, &TLoginProtocolMessageHandler::sendLoginMessage, queue, &Queue::sendLogin));
    link(connect(login, &TLoginProtocolMessageHandler::sendSecondaryLoginMessage, queue, &Queue::sendSecondaryLogin));

    TGameProtocolMessageHandler* game = gameProtocolMessageHandler().get();
    link(connect(queue, &Queue::receivedPendingStateEnteredMessage, game, &TGameProtocolMessageHandler::handlePendingStateEnteredMessage));
    link(connect(queue, &Queue::receivedDeadMessage, game, &TGameProtocolMessageHandler::handleDeadMessage));
    link(connect(game, &TGameProtocolMessageHandler::sendEnterWorldMessage, queue, &Queue::sendEnterWorld));
    link(connect(game, &TGameProtocolMessageHandler::sendClientDetails, queue, &Queue::sendClientDetails));
    link(connect(game, &TGameProtocolMessageHandler::sendSetClientOptions, queue, &Queue::sendSetClientOptions));
    link(connect(game, &TGameProtocolMessageHandler::sendSetVocation, queue, &Queue::sendSetVocationMessage));

    using network::TNetworkQualityProtocolMessageHandler;
    TNetworkQualityProtocolMessageHandler* networkQuality = m_networkQualityProtocolMessageHandler.get();
    link(connect(queue, &Queue::receivedMessage, networkQuality, &TNetworkQualityProtocolMessageHandler::handleAnyMessage));
    link(connect(queue, &Queue::receivedPingMessage, networkQuality, &TNetworkQualityProtocolMessageHandler::handlePingMessage));
    link(connect(queue, &Queue::receivedPingBackMessage, networkQuality,
                 &TNetworkQualityProtocolMessageHandler::handlePingBackMessage));
    link(connect(queue, &Queue::receivedLoginSuccessMessage, networkQuality, &TNetworkQualityProtocolMessageHandler::reset));
    link(connect(networkQuality, &TNetworkQualityProtocolMessageHandler::sendConnectionPingBackMessage, queue,
                 &Queue::sendConnectionPingBack));
    link(connect(networkQuality, &TNetworkQualityProtocolMessageHandler::sendPingBackMessage, queue, &Queue::sendPingBack));
    link(connect(networkQuality, &TNetworkQualityProtocolMessageHandler::sendPingMessage, queue, &Queue::sendPing));
    link(connect(networkQuality, &TNetworkQualityProtocolMessageHandler::pingTimeoutOccurred, this,
                 &TGameserverGameSession::pingTimeout));
    link(connect(networkQuality, &TNetworkQualityProtocolMessageHandler::pingTimeoutRecovered, this,
                 &TGameserverGameSession::pingTimeoutRecovered));

    using container::TContainerProtocolMessageHandler;
    TContainerProtocolMessageHandler* containers = containerProtocolMessageHandler().get();
    link(connect(containers, &TContainerProtocolMessageHandler::sendCloseContainerMessage, queue, &Queue::sendCloseContainer));
    link(connect(containers, &TContainerProtocolMessageHandler::sendUpContainerMessage, queue, &Queue::sendUpContainer));
    link(connect(containers, &TContainerProtocolMessageHandler::sendSeekInContainerMessage, queue, &Queue::sendSeekInContainer));
    link(connect(containers, &TContainerProtocolMessageHandler::sendGetObjectInfoMessage, queue, &Queue::sendGetObjectInfo));
    link(connect(containers, &TContainerProtocolMessageHandler::sendContainerActionMessage, queue,
                 &Queue::sendContainerActionMessage));

    using input::TGenericGameActionHandler;
    TGenericGameActionHandler* generic = genericGameActionHandler().get();
    link(connect(generic, &TGenericGameActionHandler::sendToggleWrapState, queue, &Queue::sendToggleWrapState));
    link(connect(generic, &TGenericGameActionHandler::sendTurnObject, queue, &Queue::sendTurnObject));
    link(connect(generic, &TGenericGameActionHandler::sendConfigureShowOffSocket, queue, &Queue::sendConfigureShowOffSocket));
    link(connect(generic, &TGenericGameActionHandler::sendUseObject, queue, &Queue::sendUseObject));
    link(connect(generic, &TGenericGameActionHandler::sendLook, queue, &Queue::sendLook));
    link(connect(generic, &TGenericGameActionHandler::sendBrowseField, queue, &Queue::sendBrowseField));
    link(connect(generic, &TGenericGameActionHandler::sendMoveObject, queue, &Queue::sendMoveObject));
    link(connect(generic, &TGenericGameActionHandler::sendQuitGame, queue, &Queue::sendQuitGame));
    link(connect(generic, &TGenericGameActionHandler::showCharacterSelectionDialog, this,
                 &IGameSession::showCharacterSelectionDialog));
    link(connect(generic, &TGenericGameActionHandler::sendRequestResourceBalance, queue, &Queue::sendRequestResourceBalance));
    link(connect(generic, &TGenericGameActionHandler::sendTeleport, queue, &Queue::sendTeleport));

    using creatures::TCreaturesGameActionHandler;
    namespace pb = ::tibia::protobuf::protocol;
    TCreaturesGameActionHandler* creaturesHandler = creaturesGameActionHandler().get();
    // qtclient: the session's attack and follow ids follow the creature
    // storage's targets (providers, the world map and Mods read them), and
    // Mods get onAttack for each attack request.
    link(connect(creaturesHandler, &TCreaturesGameActionHandler::sendAttack, queue, [this, queue](const pb::GameclientMessageAttack& message) {
        setAttackingCreatureId(message.creature_id());
        setFollowingCreatureId(creatureStorage()->followID());
        queue->sendAttack(message);
        tibia::game::notify("onAttack", static_cast<uint32_t>(message.creature_id()));
    }));
    link(connect(creaturesHandler, &TCreaturesGameActionHandler::sendFollow, queue, [this, queue](const pb::GameclientMessageFollow& message) {
        setFollowingCreatureId(message.creature_id());
        setAttackingCreatureId(creatureStorage()->attackID());
        queue->sendFollow(message);
    }));
    link(connect(creaturesHandler, &TCreaturesGameActionHandler::sendLookAtCreature, queue, &Queue::sendLookAtCreature));
    link(connect(creaturesHandler, &TCreaturesGameActionHandler::sendInspectPlayer, queue, &Queue::sendInspectPlayer));
    link(connect(creaturesHandler, &TCreaturesGameActionHandler::sendInviteToParty, queue, &Queue::sendInviteToParty));
    link(connect(creaturesHandler, &TCreaturesGameActionHandler::sendJoinParty, queue, &Queue::sendJoinParty));
    link(connect(creaturesHandler, &TCreaturesGameActionHandler::sendRevokeInvitation, queue, &Queue::sendRevokeInvitation));
    link(connect(creaturesHandler, &TCreaturesGameActionHandler::sendPassLeadership, queue, &Queue::sendPassLeadership));
    link(connect(creaturesHandler, &TCreaturesGameActionHandler::sendLeaveParty, queue, &Queue::sendLeaveParty));
    link(connect(creaturesHandler, &TCreaturesGameActionHandler::sendShareExperience, queue, &Queue::sendShareExperience));
    link(connect(creaturesHandler, &TCreaturesGameActionHandler::sendJoinAggression, queue, &Queue::sendJoinAggression));
    link(connect(creaturesHandler, &TCreaturesGameActionHandler::sendGreet, queue, &Queue::sendGreet));

    TPlayerGameActionHandler* player = playerGameActionHandler().get();
    link(connect(player, &TPlayerGameActionHandler::sendMount, queue, &Queue::sendMount));
    link(connect(player, &TPlayerGameActionHandler::sendGetOutfit, queue, &Queue::sendGetOutfit));
    link(connect(player, &TPlayerGameActionHandler::sendSetOutfit, queue, &Queue::sendSetOutfit));
    link(connect(player, &TPlayerGameActionHandler::sendSetCreaturePodiumConfiguration, queue,
                 &Queue::sendSetCreaturePodiumConfiguration));
    link(connect(player, &TPlayerGameActionHandler::sendInspectPlayer, queue, &Queue::sendInspectPlayer));
    link(connect(player, &TPlayerGameActionHandler::sendSetHirelingName, queue, &Queue::sendSetHirelingName));

    using container::TContainerGameActionHandler;
    TContainerGameActionHandler* containerActions = containerGameActionHandler().get();
    link(connect(containerActions, &TContainerGameActionHandler::sendMoveObject, queue, &Queue::sendMoveObject));
    link(connect(containerActions, &TContainerGameActionHandler::sendEquipObject, queue, &Queue::sendEquipObject));
    link(connect(containerActions, &TContainerGameActionHandler::sendStashAction, queue, &Queue::sendStashAction));
    link(connect(containerActions, &TContainerGameActionHandler::sendOpenDepotSearch, queue, &Queue::sendOpenDepotSearch));
    link(connect(containerActions, &TContainerGameActionHandler::sendCloseDepotSearch, queue, &Queue::sendCloseDepotSearch));
    link(connect(containerActions, &TContainerGameActionHandler::sendDepotSearchType, queue, &Queue::sendDepotSearchType));
    link(connect(containerActions, &TContainerGameActionHandler::sendOpenParentContainer, queue, &Queue::sendOpenParentContainer));
    link(connect(containerActions, &TContainerGameActionHandler::sendDepotSearchRetrieve, queue, &Queue::sendDepotSearchRetrieve));

    link(connect(worldMapGameActionHandler().get(), &worldmap::TWorldMapGameActionHandler::sendMoveObject, queue,
                 &Queue::sendMoveObject));
    using input::TUseWithGameActionHandler;
    TUseWithGameActionHandler* useWith = useWithGameActionHandler().get();
    link(connect(useWith, &TUseWithGameActionHandler::sendUseTwoObjects, queue, &Queue::sendUseTwoObjects));
    link(connect(useWith, &TUseWithGameActionHandler::sendUseOnCreature, queue, &Queue::sendUseOnCreature));
    link(connect(game, &TGameProtocolMessageHandler::sendStartOfflineTraining, queue, &Queue::sendStartOfflineTrainingMessage));
    link(connect(player, &TPlayerGameActionHandler::sendSetTactics, queue, &Queue::sendSetTactics));
    TPlayerProtocolMessageHandler* playerMessages = playerProtocolMessageHandler().get();
    link(connect(queue, &Queue::receivedWorldEnteredMessage, playerMessages, &TPlayerProtocolMessageHandler::handleWorldEnteredMessage));

    using chat::TChatGameActionHandler;
    TChatGameActionHandler* chat = chatGameActionHandler().get();
    link(connect(chat, &TChatGameActionHandler::sendGetChanneList, queue, &Queue::sendGetChanneList));
    link(connect(chat, &TChatGameActionHandler::sendJoinChannel, queue, &Queue::sendJoinChannel));
    link(connect(chat, &TChatGameActionHandler::sendOpenChannel, queue, &Queue::sendOpenChannel));
    link(connect(chat, &TChatGameActionHandler::sendPrivateChannel, queue, &Queue::sendPrivateChannel));
    link(connect(chat, &TChatGameActionHandler::sendCloseNPCChannel, queue, &Queue::sendCloseNPCChannel));
    link(connect(chat, &TChatGameActionHandler::sendLeaveChannel, queue, &Queue::sendLeaveChannel));
    link(connect(chat, &TChatGameActionHandler::sendInviteToChannel, queue, &Queue::sendInviteToChannel));
    link(connect(chat, &TChatGameActionHandler::sendExcludeFromChannel, queue, &Queue::sendExcludeFromChannel));
    link(connect(chat, &TChatGameActionHandler::sendGuildMessage, queue, &Queue::sendGuildMessage));
    link(connect(chat, &TChatGameActionHandler::sendTalkMessage, queue, &Queue::sendTalkMessage));
    link(connect(crossHairSpellGameActionHandler().get(), &input::TCrossHairSpellGameActionHandler::sendTalkMessage, queue,
                 &Queue::sendTalkMessage));

    using market::TMarketProtocolMessageHandler;
    TMarketProtocolMessageHandler* market = marketProtocolMessageHandler().get();
    link(connect(market, &TMarketProtocolMessageHandler::sendMarketLeave, queue, &Queue::sendMarketLeave));
    link(connect(market, &TMarketProtocolMessageHandler::sendMarketBrowse, queue, &Queue::sendMarketBrowse));
    link(connect(market, &TMarketProtocolMessageHandler::sendMarketCancel, queue, &Queue::sendMarketCancel));
    link(connect(market, &TMarketProtocolMessageHandler::sendMarketAccept, queue, &Queue::sendMarketAccept));
    link(connect(market, &TMarketProtocolMessageHandler::sendMarketCreate, queue, &Queue::sendMarketCreate));

    connectPlayerMovementIntentHandler();
    // STOP_ATTACKING_FOLLOWING_WALKING: the movement handler's cancel goes out
    // through the player messages (the base links their cancel to the queue too).
    link(connect(m_playerMovementGameActionHandler.get(), &input::TPlayerMovementGameActionHandler::sendCancel, playerMessages,
                 &TPlayerProtocolMessageHandler::cancel));
    link(connect(playerMessages, &TPlayerProtocolMessageHandler::sendCancel, queue, &Queue::sendCancel));

    using trade::TNPCTradeProtocolMessageHandler;
    TNPCTradeProtocolMessageHandler* npcTrade = npcTradeProtocolMessageHandler().get();
    link(connect(npcTrade, &TNPCTradeProtocolMessageHandler::sendCloseNPCTrade, queue, &Queue::sendCloseNPCTrade));
    link(connect(npcTrade, &TNPCTradeProtocolMessageHandler::sendLookNPCTrade, queue, &Queue::sendLookNPCTrade));
    link(connect(npcTrade, &TNPCTradeProtocolMessageHandler::sendInspectObject, queue, &Queue::sendInspectObject));
    link(connect(npcTrade, &TNPCTradeProtocolMessageHandler::sendBuyObject, queue, &Queue::sendBuyObject));
    link(connect(npcTrade, &TNPCTradeProtocolMessageHandler::sendSellObject, queue, &Queue::sendSellObject));

    using trade::TPlayerTradeProtocolMessageHandler;
    TPlayerTradeProtocolMessageHandler* playerTrade = playerTradeProtocolMessageHandler().get();
    link(connect(playerTrade, &TPlayerTradeProtocolMessageHandler::sendAcceptTrade, queue, &Queue::sendAcceptTrade));
    link(connect(playerTrade, &TPlayerTradeProtocolMessageHandler::sendRejectTrade, queue, &Queue::sendRejectTrade));
    link(connect(playerTrade, &TPlayerTradeProtocolMessageHandler::sendLookTrade, queue, &Queue::sendLookTrade));
    link(connect(playerTrade, &TPlayerTradeProtocolMessageHandler::sendInspectObject, queue, &Queue::sendInspectObject));
    link(connect(playerTradeGameActionHandler().get(), &trade::TPlayerTradeGameActionHandler::sendTradeObject, queue,
                 &Queue::sendTradeObject));

    using creatures::TVipGameActionHandler;
    TVipGameActionHandler* vip = vipGameActionHandler().get();
    link(connect(vip, &TVipGameActionHandler::sendAddBuddy, queue, &Queue::sendAddBuddy));
    link(connect(vip, &TVipGameActionHandler::sendRemoveBuddy, queue, &Queue::sendRemoveBuddy));
    link(connect(vip, &TVipGameActionHandler::sendEditBuddy, queue, &Queue::sendEditBuddy));
    link(connect(vip, &TVipGameActionHandler::sendBuddyGroup, queue, &Queue::sendBuddyGroup));

    using questlog::TQuestLogProtocolMessageHandler;
    TQuestLogProtocolMessageHandler* questLog = questLogProtocolMessageHandler().get();
    link(connect(questLog, &TQuestLogProtocolMessageHandler::sendGetQuestLog, queue, &Queue::sendGetQuestLog));
    link(connect(questLog, &TQuestLogProtocolMessageHandler::sendGetQuestLine, queue, &Queue::sendGetQuestLine));
    link(connect(questLogGameActionHandler().get(), &questlog::TQuestLogGameActionHandler::sendTrackQuestFlags, queue,
                 &Queue::sendTrackQuestFlags));

    link(connect(serverModalDialogProtocolMessageHandler().get(), &TServerModalDialogProtocolMessageHandler::sendAnswerModalDialog,
                 queue, &Queue::sendAnswerModalDialog));

    using reporting::TRuleViolationProtocolMessageHandler;
    TRuleViolationProtocolMessageHandler* ruleViolation = ruleViolationProtocolMessageHandler().get();
    link(connect(ruleViolation, &TRuleViolationProtocolMessageHandler::sendRuleViolationReport, queue, &Queue::sendRuleViolationReport));
    link(connect(ruleViolation, &TRuleViolationProtocolMessageHandler::sendGetTextForReport, queue, &Queue::sendGetTextForReport));
    link(connect(bugReportProtocolMessageHandler().get(), &reporting::TBugReportProtocolMessageHandler::sendBugReport, queue,
                 &Queue::sendBugReport));

    TEditTextProtocolMessageHandler* editText = editTextProtocolMessageHandler().get();
    link(connect(editText, &TEditTextProtocolMessageHandler::sendEditText, queue, &Queue::sendEditText));
    link(connect(editText, &TEditTextProtocolMessageHandler::sendEditList, queue, &Queue::sendEditList));
    link(connect(editText, &TEditTextProtocolMessageHandler::sendEditGuildMessage, queue, &Queue::sendEditGuildMessage));

    using store::TStoreProtocolMessageHandler;
    TStoreProtocolMessageHandler* store = storeProtocolMessageHandler().get();
    link(connect(store, &TStoreProtocolMessageHandler::sendRequestStoreCategories, queue, &Queue::sendRequestStoreCategories));
    link(connect(store, &TStoreProtocolMessageHandler::sendRequestStoreOffers, queue, &Queue::sendRequestStoreOffers));
    link(connect(store, &TStoreProtocolMessageHandler::sendBuyStoreOffer, queue, &Queue::sendBuyStoreOffer));
    link(connect(store, &TStoreProtocolMessageHandler::sendOpenTransactionHistory, queue, &Queue::sendOpenTransactionHistory));
    link(connect(store, &TStoreProtocolMessageHandler::sendGetTransactionHistory, queue, &Queue::sendGetTransactionHistory));
    link(connect(store, &TStoreProtocolMessageHandler::sendTransferCurrency, queue, &Queue::sendTransferCurrency));
    link(connect(store, &TStoreProtocolMessageHandler::sendStoreEvent, queue, &Queue::sendStoreEvent));
    link(connect(store, &TStoreProtocolMessageHandler::sendGetOfferDescription, queue, &Queue::sendGetOfferDescription));
    link(connect(store, &TStoreProtocolMessageHandler::sendRequestTransactionDetails, queue, &Queue::sendOpenTransactionDetails));

    link(connect(game, &TGameProtocolMessageHandler::sendInspectObject, queue, &Queue::sendInspectObject));
    using ::tibia::cyclopedia::TCyclopediaProtocolMessageHandler;
    TCyclopediaProtocolMessageHandler* cyclopediaMessages = cyclopediaProtocolMessageHandler().get();
    link(connect(cyclopediaMessages, &TCyclopediaProtocolMessageHandler::sendInspectObject, queue, &Queue::sendInspectObject));

    using imbuing::TImbuingProtocolMessageHandler;
    TImbuingProtocolMessageHandler* imbuing = imbuingProtocolMessageHandler().get();
    link(connect(imbuing, &TImbuingProtocolMessageHandler::sendPickObjectToImbue, queue, &Queue::sendPickObjectToImbue));
    link(connect(imbuing, &TImbuingProtocolMessageHandler::sendApplyImbuement, queue, &Queue::sendApplyImbuement));
    link(connect(imbuing, &TImbuingProtocolMessageHandler::sendApplyClearingCharm, queue, &Queue::sendApplyClearingCharm));
    link(connect(imbuing, &TImbuingProtocolMessageHandler::sendCloseImbuingDialog, queue, &Queue::sendCloseImbuingDialog));
    link(connect(imbuing, &TImbuingProtocolMessageHandler::sendTrackImbuementsMessage, queue, &Queue::sendTrackImbuementsMessage));

    link(connect(preyProtocolMessageHandler().get(), &prey::TPreyProtocolMessageHandler::sendPreyAction, queue, &Queue::sendPreyAction));
    link(connect(blessingsProtocolMessageHandler().get(), &TBlessingsProtocolMessageHandler::sendBlessingsDialog, queue,
                 &Queue::sendBlessingsDialog));

    using dailyreward::TDailyRewardProtocolMessageHandler;
    TDailyRewardProtocolMessageHandler* dailyReward = dailyRewardProtocolMessageHandler().get();
    link(connect(dailyReward, &TDailyRewardProtocolMessageHandler::sendOpenRewardWall, queue, &Queue::sendOpenRewardWall));
    link(connect(dailyReward, &TDailyRewardProtocolMessageHandler::sendDailyRewardHistory, queue, &Queue::sendDailyRewardHistory));
    link(connect(dailyReward, &TDailyRewardProtocolMessageHandler::sendCollectDailyReward, queue, &Queue::sendCollectDailyReward));

    link(connect(cyclopediaMessages, &TCyclopediaProtocolMessageHandler::sendMarketStatistics, queue, &Queue::sendMarketStatistics));
    link(connect(cyclopediaMessages, &TCyclopediaProtocolMessageHandler::sendOpenMonsterCyclopedia, queue,
                 &Queue::sendOpenMonsterCyclopedia));
    link(connect(cyclopediaMessages, &TCyclopediaProtocolMessageHandler::sendOpenMonsterCyclopediaMonsters, queue,
                 &Queue::sendOpenMonsterCyclopediaMonsters));
    link(connect(cyclopediaMessages, &TCyclopediaProtocolMessageHandler::sendOpenMonsterCyclopediaRace, queue,
                 &Queue::sendOpenMonsterCyclopediaRace));
    link(connect(cyclopediaMessages, &TCyclopediaProtocolMessageHandler::sendMonsterBonusEffectAction, queue,
                 &Queue::sendMonsterBonusEffectAction));
    link(connect(cyclopediaMessages, &TCyclopediaProtocolMessageHandler::sendCyclopediaMapAction, queue,
                 &Queue::sendCyclopediaMapAction));
    link(connect(cyclopediaMessages, &TCyclopediaProtocolMessageHandler::sendOpenCyclopediaCharacterInfo, queue,
                 &Queue::sendOpenCyclopediaCharacterInfo));
    link(connect(cyclopediaMessages, &TCyclopediaProtocolMessageHandler::sendCyclopediaHouseAction, queue,
                 &Queue::sendCyclopediaHouseAction));
    link(connect(cyclopediaMessages, &TCyclopediaProtocolMessageHandler::sendPartyHuntAnalyser, queue,
                 &Queue::sendPartyHuntAnalyser));
    link(connect(bestiaryTrackerProtocolMessageHandler().get(), &cyclopedia::TBestiaryTrackerProtocolMessageHandler::sendTrackBestiaryRace,
                 queue, &Queue::sendTrackBestiaryRace));

    using quickloot::TManagedContainersProtocolMessageHandler;
    TManagedContainersProtocolMessageHandler* managedContainers = managedContainersProtocolMessageHandler().get();
    link(connect(managedContainers, &TManagedContainersProtocolMessageHandler::sendQuickLoot, queue, &Queue::sendQuickLoot));
    link(connect(managedContainers, &TManagedContainersProtocolMessageHandler::sendManagedContainer, queue, &Queue::sendManagedContainer));
    link(connect(managedContainers, &TManagedContainersProtocolMessageHandler::sendQuickLootBlackWhitelist, queue,
                 &Queue::sendQuickLootBlackWhitelist));

    link(connect(exivaOptionsProtocolMessageHandler().get(), &exivaoptions::TExivaOptionsProtocolMessageHandler::sendSetExivaOptions, queue,
                 &Queue::sendSetExivaOptions));
    link(connect(friendsProtocolMessageHandler().get(), &friends::TFriendsProtocolMessageHandler::sendFriendSystemAction, queue,
                 &Queue::sendFriendSystemAction));
    link(connect(highscoresProtocolMessageHandler().get(), &highscores::THighscoresProtocolMessageHandler::sendHighscoresMessage, queue,
                 &Queue::sendHighscoresMessage));

    using teamfinder::TTeamFinderProtocolMessageHandler;
    TTeamFinderProtocolMessageHandler* teamFinder = teamFinderProtocolMessageHandler().get();
    link(connect(teamFinder, &TTeamFinderProtocolMessageHandler::sendTeamFinderAssembleTeam, queue, &Queue::sendTeamFinderAssembleTeam));
    link(connect(teamFinder, &TTeamFinderProtocolMessageHandler::sendTeamFinderJoinTeam, queue, &Queue::sendTeamFinderJoinTeam));

    link(connect(characterTradeProtocolMessageHandler().get(), &trade::TCharacterTradeProtocolMessageHandler::sendCharacterTradeConfigurationAction,
                 queue, &Queue::sendCharacterTradeConfiguration));

    using exaltation::TExaltationProtocolMessageHandler;
    TExaltationProtocolMessageHandler* exaltation = exaltationProtocolMessageHandler().get();
    link(connect(exaltation, &TExaltationProtocolMessageHandler::sendExaltationAction, queue, &Queue::sendExaltationAction));
    link(connect(exaltation, &TExaltationProtocolMessageHandler::sendOpenExaltationHistory, queue, &Queue::sendOpenExaltationHistory));

    using bossbestiary::TBossBestiaryProtocolMessageHandler;
    TBossBestiaryProtocolMessageHandler* bossBestiary = bossBestiaryProtocolMessageHandler().get();
    link(connect(bossBestiary, &TBossBestiaryProtocolMessageHandler::sendOpenBosstiary, queue, &Queue::sendOpenBosstiary));
    link(connect(bossBestiary, &TBossBestiaryProtocolMessageHandler::sendOpenBossSlots, queue, &Queue::sendOpenBossSlots));
    link(connect(bossBestiary, &TBossBestiaryProtocolMessageHandler::sendEditBossSlot, queue, &Queue::sendEditBossSlot));

    link(connect(gatherAllProtocolMessageHandler().get(), &input::TGatherAllProtocolMessageHandler::sendGatherAll, queue,
                 &Queue::sendGatherAll));

    using skillwheel::TSkillWheelProtocolMessageHandler;
    TSkillWheelProtocolMessageHandler* skillWheel = skillWheelProtocolMessageHandler().get();
    link(connect(skillWheel, &TSkillWheelProtocolMessageHandler::sendRequestSkillWheel, queue, &Queue::sendRequestSkillWheel));
    link(connect(skillWheel, &TSkillWheelProtocolMessageHandler::sendApplySkillWheel, queue, &Queue::sendApplySkillWheel));
    link(connect(skillWheel, &TSkillWheelProtocolMessageHandler::sendRequestSkillWheelViaCyclopedia, queue,
                 &Queue::sendOpenCyclopediaCharacterInfo));
    link(connect(skillWheel, &TSkillWheelProtocolMessageHandler::sendGemAtelierAction, queue, &Queue::sendGemAtelier));

    using proficiency::TProficiencyProtocolMessageHandler;
    TProficiencyProtocolMessageHandler* proficiency = proficiencyProtocolMessageHandler().get();
    link(connect(proficiency, &TProficiencyProtocolMessageHandler::sendWeaponProficiencyCommand, queue,
                 &Queue::sendWeaponProficiencyCommandMessage));
    link(connect(proficiency, &TProficiencyProtocolMessageHandler::sendInspectObject, queue, &Queue::sendInspectObject));

    using taskboard::TTaskboardProtocolMessageHandler;
    TTaskboardProtocolMessageHandler* taskboard = taskboardProtocolMessageHandler();
    link(connect(taskboard, &TTaskboardProtocolMessageHandler::sendTaskboardCommand, queue, &Queue::sendTaskboardCommandMessage));
    link(connect(taskboard, &TTaskboardProtocolMessageHandler::sendFightMonsterInSoulPitCommand, queue,
                 &Queue::sendSoulSealsFightMonsterMessage));
    link(connect(bossDifficultySelectionProtocolMessageHandler(),
                 &TBossDifficultySelectionProtocolMessageHandler::sendDifficultySelectionDataChanged, queue,
                 &Queue::sendBossDifficultySelectionChangedMessage));
}

void TGameserverGameSession::connectGameActionHandlers()
{
    TGameSessionBase::connectGameActionHandlers();
    TInternalGameActionRouter* router = gameActionRouter()->internalRouter();
    using input::TPlayerMovementGameActionHandler;
    TPlayerMovementGameActionHandler* movement = m_playerMovementGameActionHandler.get();
    connect(router, &TInternalGameActionRouter::publishGameActionInternal, movement,
            &TPlayerMovementGameActionHandler::handleGameAction);
    connect(movement, &TPlayerMovementGameActionHandler::publishGameAction, router,
            &TInternalGameActionRouter::handleGameActionInternal);
    connect(router, &TInternalGameActionRouter::publishGameActionInternal, m_playerMovementIntentHandler.get(),
            &input::TPlayerMovementIntentHandler::handleGameAction);
    connect(m_playerMovementIntentHandler.get(), &input::TPlayerMovementIntentHandler::publishGameAction, router,
            &TInternalGameActionRouter::handleGameActionInternal);
}

void TGameserverGameSession::startSession()
{
}

void TGameserverGameSession::connectToGameserver()
{
    // qtclient: the session's game state logs in (see isOnline).
    try {
        loginWorld(m_loginData.worldName.toStdString(), m_loginData.characterName.toStdString());
    } catch (const std::exception& e) {
        Q_EMIT connectionError(QString::fromUtf8(e.what()));
        return;
    }
    // qtclient (Mod surface): a Mod that listens for extended opcodes asks for the
    // Mod transport in the login's RSA padding (the CIP client leaves the
    // padding zero); the server opens it, and the Mod's frames go out on this
    // login's connection.
    m_modTransport = std::make_shared<network::TModTransport>(
        [this](const QByteArray& frame) { writeModFrame(frame); });
    tibia::protocol::ExtendedOpcodeReader::instance().setSender(
        [transport = std::weak_ptr<network::TModTransport>(m_modTransport)](const uint8_t opcode,
                                                                                    const std::string& buffer) {
            const std::shared_ptr<network::TModTransport> live = transport.lock();
            return live && live->send(opcode, buffer);
        });
    if (tibia::protocol::ExtendedOpcodeReader::instance().hasListeners())
        m_clientMessageTranslator->setModTransport("ExtendedOpcodes");

    gameserverLoginProcessController()->login(m_loginData);
}

void TGameserverGameSession::requestLogout()
{
    if (isOnline())
        sendQuitGame();
}

void TGameserverGameSession::disconnectNow()
{
    // qtclient: the session logs out (when online) and lets go of its game connection.
    disconnectGame();
    if (const std::shared_ptr<config::TCharacterConfigurationManager>& manager = characterConfigurationManager())
        manager->saveConfiguration();
    closeConnection();
    // Packets that still arrive are not processed any more.
    if (m_serverPacketProcessor)
        m_serverPacketProcessor->setStopped(true);
    m_connectionManager.disconnectAll();
}

std::shared_ptr<shared::IClockService> TGameserverGameSession::clockService() const
{
    return clientClockService();
}

void TGameserverGameSession::processNetwork()
{
    if (!m_dualConnection)
        return;
    // The dual connection may end the session's connection from inside the tick.
    const auto dualConnection = m_dualConnection;
    dualConnection->processAvailablePackets();
    dualConnection->checkForStateChange();
    if (m_loginProtocolMessageHandler && m_loginProtocolMessageHandler->isLoggedIn())
        m_networkQualityProtocolMessageHandler->update();
}

network::EConnectionsUsed TGameserverGameSession::connectionsUsed() const
{
    return m_dualConnection ? m_dualConnection->connectionsUsed() : network::EConnectionsUsed::None;
}

network::TNetworkLatency TGameserverGameSession::latency() const
{
    return m_networkQualityProtocolMessageHandler ? m_networkQualityProtocolMessageHandler->latency()
                                                  : network::TNetworkLatency{};
}

void TGameserverGameSession::onCharacterConfigurationLoaded() const
{
    TGameSessionBase::onCharacterConfigurationLoaded();
    // A character without a sidebar configuration of its own shows its
    // special conditions in the HUD.
    if (!characterConfigurationManager()->hasDefaultSidebarConfiguration())
        return;
    config::TClientOptions* clientOptions = config::TClientOptions::instance();
    config::SpecialConditionsOptions options =
        config::SpecialConditionsOptions::fromJson(clientOptions->specialConditionsOptions());
    options.showInHUD = true;
    clientOptions->setSpecialConditionsOptions(options.toJson());
}

void TGameserverGameSession::onGameReadyForSecondaryConnection()
{
    m_dualConnection->allowSecondaryConnection();
}

void TGameserverGameSession::onPacketReady(network::TGameserverNetworkPacket packet)
{
    // qtclient: the session's game ended; what still arrives is not processed.
    if (!hasGameConnection() || !m_rawDataProcessor)
        return;
    m_rawDataProcessor->decodePacket(packet);
    // qtclient: the connection check (connectionFailing) counts the packet.
    noteGamePacketRead();
    m_serverPacketProcessor->processPacket(packet);
}

void TGameserverGameSession::sendClientFrame(std::shared_ptr<::tibia::protobuf::protocol::GameclientMessage> pGameclientMessage)
{
    // CipSoft's: nothing goes out while the dual connection uses no connection.
    // A message made before the login is out (XTEA, its connection not logged
    // in yet) takes its sequence number and goes to no connection.
    if (!pGameclientMessage || !m_dualConnection || m_dualConnection->connectionsUsed() == network::EConnectionsUsed::None)
        return;
    network::TGameserverNetworkPacket packet = m_clientMessageProcessor->processClientMessage(*pGameclientMessage);
    sendNetworkPacket(packet);
}

void TGameserverGameSession::writeModFrame(const QByteArray& frame)
{
    if (frame.isEmpty() || !m_dualConnection || m_dualConnection->connectionsUsed() == network::EConnectionsUsed::None)
        return;
    using network::TGameserverNetworkPacket;
    TGameserverNetworkPacket packet(TGameserverNetworkPacket::Gameclient, frame);
    packet.setEncryptionType(TGameserverNetworkPacket::Xtea);
    packet.setConnectionsUsed(network::EConnectionsUsed::PrimaryAndSecondary);
    sendNetworkPacket(packet);
}

void TGameserverGameSession::sendNetworkPacket(network::TGameserverNetworkPacket& packet)
{
    m_rawDataProcessor->encodePacket(packet);
    m_dualConnection->preparePacket(packet);
    m_dualConnection->sendPacket(packet);
}

void TGameserverGameSession::announceDisconnected()
{
    if (std::exchange(m_disconnectedAnnounced, true))
        return;
    Q_EMIT disconnected();
}

void TGameserverGameSession::closeConnection()
{
    if (m_dualConnection)
        m_dualConnection->disconnectFromGameserver();
}

void TGameserverGameSession::onConnectionLost(const QString& message, const bool clean)
{
    // The session reports the error itself (IGameSession::connectionError); its
    // game ends here, once, and the connections close.
    (void)message;
    (void)clean;
    if (hasGameConnection())
        processDisconnect();
    else
        closeConnection();
}

void TGameserverGameSession::closeGameConnection()
{
    if (m_modTransport)
        m_modTransport->setOpen(false);
    closeConnection();
    writeRecording();
}

void TGameserverGameSession::writeRecording()
{
    const std::shared_ptr<sessiondump::TClientSessiondumpRecorder> recorder = std::exchange(m_sessionRecorder, nullptr);
    if (!recorder || m_recordTo.isEmpty())
        return;
    QFile file(m_recordTo);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        file.write(recorder->sessiondump());
}

void TGameserverGameSession::updatePlayerMovementIntentHandler()
{
    m_playerMovementIntentHandler->tick();
}

void TGameserverGameSession::setMinimapStorages(std::shared_ptr<minimap::TMinimapTileStorage> tileStorage,
                                                std::shared_ptr<minimap::TMinimapMarkerStorage> markerStorage,
                                                std::shared_ptr<cyclopedia::TCyclopediaMapStaticDataStorage> cyclopediaMapStaticDataStorage)
{
    TGameSessionBase::setMinimapStorages(tileStorage, std::move(markerStorage), std::move(cyclopediaMapStaticDataStorage));
    m_playerMovementIntentHandler->setMinimapTileStorage(std::move(tileStorage));
}

void TGameserverGameSession::connectPlayerMovementIntentHandler()
{
    using H = TPlayerProtocolMessageHandler;
    using I = input::TPlayerMovementIntentHandler;
    H* player = playerProtocolMessageHandler().get();
    I* Handler = m_playerMovementIntentHandler.get();
    // qtclient: the game window relinks the protocol queue (connectProtocolMessageHandlers
    // runs again); these links stay single.
    const auto connect = [](auto* sender, auto signal, auto* receiver, auto slot) {
        QObject::connect(sender, signal, receiver, slot, Qt::UniqueConnection);
    };
    connect(Handler, &I::sendGoNorth, player, &H::goNorth);
    connect(Handler, &I::sendGoEast, player, &H::goEast);
    connect(Handler, &I::sendGoSouth, player, &H::goSouth);
    connect(Handler, &I::sendGoWest, player, &H::goWest);
    connect(Handler, &I::sendGoNorthEast, player, &H::goNorthEast);
    connect(Handler, &I::sendGoSouthEast, player, &H::goSouthEast);
    connect(Handler, &I::sendGoSouthWest, player, &H::goSouthWest);
    connect(Handler, &I::sendGoNorthWest, player, &H::goNorthWest);
    connect(Handler, &I::sendStop, player, &H::stop);
    connect(Handler, &I::sendCancel, player, &H::cancel);
    connect(Handler, &I::sendGoPath, player, &H::goPath);
    connect(Handler, &I::sendRotateNorth, player, &H::rotateNorth);
    connect(Handler, &I::sendRotateEast, player, &H::rotateEast);
    connect(Handler, &I::sendRotateSouth, player, &H::rotateSouth);
    connect(Handler, &I::sendRotateWest, player, &H::rotateWest);
    player->setPlayerMovementIntentHandler(Handler);
}

}
