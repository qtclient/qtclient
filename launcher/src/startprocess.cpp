#include "startprocess.h"

#include <QDebug>
#include <QFileInfo>

#ifdef Q_OS_WASM
#include "browser/page_handoff.h"
#else
#include <QProcess>
#include <QProcessEnvironment>
#endif

namespace launcher::process {

#ifdef Q_OS_WASM

bool startDetached(const QString& program, const QStringList& arguments, const QString& workingDirectory,
                   const QHash<QString, QString>& environment)
{
    Q_UNUSED(workingDirectory);
    Q_UNUSED(environment);
    const QString name = QFileInfo(program).fileName();
    const bool client = name == QStringLiteral("tibia.js");
    if (!client && name != QStringLiteral("launcher.js")) {
        return false;
    }
    qtclientReloadInto(client ? QFileInfo(program).absoluteFilePath() : QString(), arguments);
    return true;
}

QStringList handoffArguments()
{
    return qtclientHandoffArguments();
}

#else

bool startDetached(const QString& program, const QStringList& arguments, const QString& workingDirectory,
                   const QHash<QString, QString>& environment)
{
    QProcessEnvironment processEnvironment = QProcessEnvironment::systemEnvironment();
    for (auto it = environment.cbegin(); it != environment.cend(); ++it)
        processEnvironment.insert(it.key(), it.value());
    // Launcher may carry QTCLIENT_MODS_DIR for brand.json only (e.g. mymod/launcher/).
    // The game client must load installed mods/<id> next to the binary (loginBase /
    // identity); an exclusive brand-only env would skip that and fall back to
    // CipSoft login hosts while still showing the Mod's chrome.
    const QString name = QFileInfo(program).fileName();
    if (name == QStringLiteral("client") || name == QStringLiteral("tibia")
        || name == QStringLiteral("tibia.js") || name.startsWith(QStringLiteral("client."))) {
        processEnvironment.remove(QStringLiteral("QTCLIENT_MODS_DIR"));
    }
    QProcess process;
    process.setProgram(program);
    process.setArguments(arguments);
    process.setWorkingDirectory(workingDirectory);
    process.setProcessEnvironment(processEnvironment);
    return process.startDetached();
}

QStringList handoffArguments()
{
    return {};
}

#endif

} // namespace launcher::process
