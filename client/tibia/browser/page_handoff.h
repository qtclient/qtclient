#pragma once

#if defined(__EMSCRIPTEN__)

#include <QString>
#include <QStringList>

/// qtclient: on the web the page is the process, so starting a program reloads
/// /play into it (sessionStorage "tibia.play", portal tibia-browser.ts).
///
/// Reloads into the client program at `clientProgram`, or into the launcher
/// when it is empty. `arguments` reach that program's qtclientHandoffArguments().
void qtclientReloadInto(const QString& clientProgram, const QStringList& arguments);

/// The arguments the previous program started this one with. They are taken
/// once: a page refresh starts without them.
const QStringList& qtclientHandoffArguments();

#endif
