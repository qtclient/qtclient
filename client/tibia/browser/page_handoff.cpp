#if defined(__EMSCRIPTEN__)

#include "page_handoff.h"

#include <QJsonArray>
#include <QJsonDocument>

#include <cstdlib>
#include <emscripten.h>

// Canvases and the Module are dropped before the reload so the next engine has
// the memory.
EM_JS(void, qtclientReloadPage, (const char* clientProgram, const char* argumentsJson), {
    try {
        if (clientProgram)
            sessionStorage.setItem("tibia.play", UTF8ToString(clientProgram));
        else
            sessionStorage.removeItem("tibia.play");
        sessionStorage.setItem("tibia.play.arguments", UTF8ToString(argumentsJson));
        sessionStorage.setItem("tibia.play.transition", "1");
    } catch (e) {}
    // Keep the branded cover up through canvas teardown and the document gap
    // before location.reload() — otherwise /play flashes white/empty.
    try {
        document.documentElement.style.background = "#0b0e12";
        if (document.body)
            document.body.style.background = "#0b0e12";
        var transition = document.getElementById("play-transition");
        if (transition) {
            transition.style.opacity = "1";
            transition.style.pointerEvents = "auto";
        }
    } catch (e) {}
    try {
        document.querySelectorAll("canvas").forEach(function(canvas) {
            canvas.width = 0;
            canvas.height = 0;
            canvas.remove();
        });
    } catch (e) {}
    try { window.Module = undefined; } catch (e) {}
    setTimeout(function() { location.reload(); }, 50);
});

EM_JS(char*, qtclientTakeArguments, (), {
    try {
        var json = sessionStorage.getItem("tibia.play.arguments");
        sessionStorage.removeItem("tibia.play.arguments");
        return json ? stringToNewUTF8(json) : 0;
    } catch (e) {
        return 0;
    }
});

void qtclientReloadInto(const QString& clientProgram, const QStringList& arguments)
{
    const QByteArray program = clientProgram.toUtf8();
    const QByteArray json = QJsonDocument(QJsonArray::fromStringList(arguments)).toJson(QJsonDocument::Compact);
    qtclientReloadPage(program.isEmpty() ? nullptr : program.constData(), json.constData());
}

const QStringList& qtclientHandoffArguments()
{
    static const QStringList arguments = [] {
        QStringList taken;
        if (char* json = qtclientTakeArguments()) {
            for (const QJsonValue& value : QJsonDocument::fromJson(json).array())
                taken << value.toString();
            std::free(json);
        }
        return taken;
    }();
    return arguments;
}

#endif
