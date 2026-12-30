#include "randomhints.h"

#include "producttext.h"

#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>

namespace tibia::shared {

namespace {

/// CIP: an ISO date, else `fallback`.
QDateTime hintDateTime(const QJsonValue& value, const QDateTime& fallback)
{
    const QDateTime parsed = QDateTime::fromString(value.toString(), Qt::ISODate);
    return parsed.isValid() ? parsed : fallback;
}

/// CIP: link colour for the hint area's rich text.
void styleHintLinks(Hint& hint)
{
    if (!hint.richText.isEmpty())
        hint.richText = QStringLiteral("<style>a { color: #c0c0c0; }</style>") + hint.richText;
}

Hint parseHint(const QJsonObject& object)
{
    Hint hint;
    hint.title = object[QStringLiteral("title")].toString();
    hint.richText = object[QStringLiteral("richText")].toString();
    hint.displayAfter = hintDateTime(object[QStringLiteral("displayAfter")], QDateTime());
    hint.displayUntil = hintDateTime(object[QStringLiteral("displayUntil")], QDateTime());
    hint.hasEmergency = object.contains(QStringLiteral("emergency"));
    if (hint.hasEmergency)
        hint.emergency = object[QStringLiteral("emergency")].toBool();
    styleHintLinks(hint);
    return hint;
}

}

QVector<Hint> parseHints(const QByteArray& body)
{
    QJsonParseError error;
    const QJsonDocument json = QJsonDocument::fromJson(body, &error);
    if (error.error != QJsonParseError::NoError) {
        qWarning() << "Could not parse hints file at offset" << error.offset << ":" << error.errorString();
        return {};
    }
    QVector<Hint> hints;
    const QJsonArray list = json.array();
    for (const QJsonValue& value : list) {
        Hint hint = parseHint(value.toObject());
        if (!hint.richText.isEmpty())
            hints.push_back(std::move(hint));
    }
    return hints;
}

std::optional<Hint> selectHint(const QVector<Hint>& hints, const QDateTime& now)
{
    for (const Hint& hint : hints) {
        if (hint.hasEmergency && hint.emergency)
            return hint;
    }
    QVector<Hint> candidates;
    for (const Hint& hint : hints) {
        const bool started = !hint.displayAfter.isValid() || hint.displayAfter <= now;
        const bool notEnded = !hint.displayUntil.isValid() || now <= hint.displayUntil;
        if (started && notEnded && !hint.hasEmergency)
            candidates.push_back(hint);
    }
    for (const Hint& hint : candidates) {
        if (hint.displayAfter.isValid() || hint.displayUntil.isValid())
            return hint;
    }
    if (candidates.isEmpty())
        return std::nullopt;
    const quint64 msecs = static_cast<quint64>(now.toMSecsSinceEpoch());
    return candidates.at(static_cast<qsizetype>(msecs % static_cast<quint64>(candidates.size())));
}

Hint withDeployment(Hint hint, const QString& productName, const QString& companyName, const QUrl& website)
{
    hint.title = withVendorNames(hint.title, productName, companyName);
    hint.richText = withVendorNames(hint.richText, productName.toHtmlEscaped(), companyName.toHtmlEscaped());
    if (website.host().isEmpty())
        return hint;
    const QString host = website.host() + (website.port() > 0 ? QStringLiteral(":%1").arg(website.port()) : QString());
    static const QRegularExpression address(QStringLiteral("\\bhttps?://www\\.tibia\\.com\\b"));
    static const QRegularExpression name(QStringLiteral("\\bwww\\.tibia\\.com\\b"));
    hint.richText.replace(address, website.scheme() + QStringLiteral("://") + host);
    hint.richText.replace(name, host);
    return hint;
}

QString hintHtml(const Hint& hint, const QString& cdnBase)
{
    QString base = cdnBase;
    while (base.endsWith(u'/'))
        base.chop(1);
    QString html = hint.richText;
    // CIP richText uses both quote styles on <img src=…>; rewrite both so Qt
    // does not resolve a bare /images/… path as file:///images/….
    html.replace(QStringLiteral("\"/images/"), QStringLiteral("\"") + base + QStringLiteral("/images/"));
    html.replace(QStringLiteral("'/images/"), QStringLiteral("'") + base + QStringLiteral("/images/"));
    html.replace(QStringLiteral("https://static.tibia.com"), base);
    html.replace(QStringLiteral("http://static.tibia.com"), base);
    return html;
}

}
