#pragma once

#include <rhi/qshader.h>

#include <QByteArray>
#include <QFile>
#include <QLatin1String>
#include <QSet>
#include <QString>

#if defined(Q_OS_WASM) || defined(__EMSCRIPTEN__)

namespace tibia {
namespace renderer {

/// Strip packed #version / precision lines and force one WebGL2 preamble so
/// QRhi cannot pair mismatched GLSL families across stages.
inline QByteArray normalizeGlslEs300(QByteArray source)
{
    source = source.trimmed();
    while (source.startsWith("#version") || source.startsWith("precision ")) {
        const int nl = source.indexOf('\n');
        if (nl < 0)
            break;
        source = source.mid(nl + 1).trimmed();
    }
    return QByteArrayLiteral("#version 300 es\nprecision highp float;\nprecision highp int;\n") + source;
}

/// Pick GLSL that can be rewritten to ES 300 (`in`/`out`). Prefer real 300 es;
/// never take GLSL ES 100 (`attribute`/`varying`) — rewriting only the version
/// line leaves a syntax that WebGL2 rejects or pairs badly with 300 es stages.
inline bool selectGlslForEs300(const QShader& full, QShader::Variant variant, QShaderKey* keep)
{
    const QList<QShaderKey> keys = full.availableShaders();
    for (const QShaderKey& key : keys) {
        if (key.source() != QShader::GlslShader || key.sourceVariant() != variant)
            continue;
        if (key.sourceVersion().version() == 300 && (key.sourceVersion().flags() & QShaderVersion::GlslEs)) {
            *keep = key;
            return true;
        }
    }
    static const int kDesktopVersions[] = { 330, 150, 140, 130 };
    for (int version : kDesktopVersions) {
        for (const QShaderKey& key : keys) {
            if (key.source() != QShader::GlslShader || key.sourceVariant() != variant)
                continue;
            if (key.sourceVersion().flags() & QShaderVersion::GlslEs)
                continue;
            if (key.sourceVersion().version() == version) {
                *keep = key;
                return true;
            }
        }
    }
    return false;
}

/// Keep only WebGL2-ready GLSL ES 300 per variant (drop SPIR-V / GLSL 100).
/// CIP scene-graph qsbs ship 100 es without 300 es; QRhi then pairs stages
/// across families and Safari reports "Fragment shader version does not match".
inline QShader isolateGlslEs300(const QShader& full)
{
    QSet<QShader::Variant> variants;
    for (const QShaderKey& key : full.availableShaders())
        variants.insert(key.sourceVariant());
    if (variants.isEmpty())
        return full;

    QShader slim;
    slim.setStage(full.stage());
    slim.setDescription(full.description());
    bool any = false;
    for (QShader::Variant variant : variants) {
        QShaderKey keep;
        if (!selectGlslForEs300(full, variant, &keep))
            continue;
        QShaderCode code = full.shader(keep);
        code.setShader(normalizeGlslEs300(code.shader()));
        const QShaderKey outKey{ QShader::GlslShader, QShaderVersion(300, QShaderVersion::GlslEs), variant };
        slim.setShader(outKey, code);
        slim.setResourceBindingMap(outKey, full.nativeResourceBindingMap(keep));
        slim.setSeparateToCombinedImageSamplerMappingList(
            outKey, full.separateToCombinedImageSamplerMappingList(keep));
        any = true;
    }
    // WebGPU reads WGSL; WebGL never looks at it.
    for (const QShaderKey& key : full.availableShaders()) {
        if (key.source() != QShader::WgslShader)
            continue;
        slim.setShader(key, full.shader(key));
        slim.setResourceBindingMap(key, full.nativeResourceBindingMap(key));
        any = true;
    }
    return any ? slim : full;
}

inline QShader loadIsolatedQsb(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return isolateGlslEs300(QShader::fromSerialized(file.readAll()));
}

inline QShader loadClientShader(const char* name)
{
    return loadIsolatedQsb(QStringLiteral(":/tibia/shaders/%1.qsb").arg(QLatin1String(name)));
}

/// Mod-owned shaders (`:/<module>/shaders/<name>.qsb`).
inline QShader loadModShader(const char* qrcModule, const char* name)
{
    return loadIsolatedQsb(QStringLiteral(":/%1/shaders/%2.qsb")
                               .arg(QLatin1String(qrcModule), QLatin1String(name)));
}

}
}

#else

namespace tibia {
namespace renderer {

inline QShader loadIsolatedQsb(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QShader::fromSerialized(file.readAll());
}

inline QShader loadClientShader(const char* name)
{
    return loadIsolatedQsb(QStringLiteral(":/tibia/shaders/%1.qsb").arg(QLatin1String(name)));
}

/// Mod-owned shaders (`:/<module>/shaders/<name>.qsb`).
inline QShader loadModShader(const char* qrcModule, const char* name)
{
    return loadIsolatedQsb(QStringLiteral(":/%1/shaders/%2.qsb")
                               .arg(QLatin1String(qrcModule), QLatin1String(name)));
}

}
}

#endif
