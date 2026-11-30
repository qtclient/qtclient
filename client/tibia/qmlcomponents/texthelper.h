#pragma once

#include <cip_gen.h>

#include <QDateTime>

namespace tibia {
namespace qmlcomponents {

/// The number grouped, then its " k"/"k", " kk"/"kk" and " kkk"/"kkk" forms
/// from 1,000 / 1,000,000 / 1,000,000,000 on, joined with U+009C; a "+" before
/// positive numbers when `withPlus`.
QString thousandShortcutsMultiString(qlonglong number, bool withPlus = false);
/// CIP: minutes and seconds up to an hour (inclusive), else hours and minutes, days from a day on.
QString shortDurationString(qint64 seconds);
/// CIP: "10d" / "1d300" (minutes into the day) / "12h" / "1h05" / "12m" / "1m05" / "5s".
QString ultraShortDurationString(qint64 seconds);
/// "HH:MM:SS" (hours not wrapped).
QString hoursMinutesSecondsString(qint64 seconds);

/// `Time` in the game world's time zone, Europe/Berlin.
QDateTime toServerTime(const QDateTime& Time);
/// Whether a time from toServerTime falls in Berlin's summer time (CEST).
bool isServerDaylightTime(const QDateTime& ServerTime);
/// "yyyy-MM-dd, HH:mm" in Berlin time, then " CET" or " CEST".
QString formatServerDateTime(const QDateTime& Time);
/// "yyyy-MM-dd, HH:mm", ":ss" when `WithSeconds`, ",zzz" when `WithMilliseconds`, in Berlin
/// time, then " CET" or " CEST".
QString formatServerDateTime(const QDateTime& Time, bool WithSeconds, bool WithMilliseconds);

/// QML singleton TextHelper (CIP: TTextHelperQmlService, metacall).
/// Multi strings join their longest-to-shortest variants with U+009C so QML
/// Text elides to the first one that fits.
class TTextHelperQmlService : public cip::tibia::qmlcomponents::TTextHelperQmlService
{
    Q_OBJECT
public:
    using cip::tibia::qmlcomponents::TTextHelperQmlService::TTextHelperQmlService;

    QString formatNumberWithThousandSeparators(qlonglong Number) override;
    QString formatNumberWithThousandSeparatorsAndThousandShortcutsAsMultiString(qlonglong Number) override;
    QString formatNumberWithThousandSeparatorsAndThousandShortcutsAsMultiString(qlonglong Number, bool WithPlusForPositiveValues) override;
    QString formatTwoNumbersWithThousandSeparatorsAndThousandShortcutsAsMultiString(const QString& FormatString, qlonglong FirstNumber,
                                                                                   qlonglong SecondNumber, bool WithPlusForPositiveValues) override;
    QString formatNumberWithThousandShortcutsAsMultiString(qlonglong Number) override;
    QString formatNumberWithThousandSeparatorsShortestShortcut(qlonglong Number) override;
    QString formatNumberToShortStringWithMax999k(qlonglong Number) override;
    QString formatSecondsToShortDaysHoursMinOrHoursMinOrMinSecondsOrSecondsTimeString(int Seconds) override;
    QString formatSecondsToShortHoursMinutesSecondsTimeString(qlonglong Seconds) override;
    QString formatSecondsToUltraShortDaysOrHoursOrMinsOrSecondsTimeString(qlonglong Seconds) override;
    QString formatSecondsToCompactHoursMinutesTimeString(qlonglong Seconds) override;
    QString formatSecondsToMinutesTimeString(qlonglong Seconds) override;
    QString formatSecondsToShortHoursMinutesTimeString(qlonglong Seconds) override;
    QString capitalizeEachWordInString(const QString& Text) override;
    QString replaceColorCodingsWithHtmlTags(const QString& TextWithColorCodings) override;
    QString formatDateTime(int Timestamp, bool WithSeconds) override;
    QString formatDateTime(int Timestamp) override;
    QString formatDateTimeWithTimeZoneBerlin(int Timestamp, bool WithSeconds) override;
    QString formatDateTimeWithTimeZoneBerlin(int Timestamp) override;
    QString createQmlMultiString(const QString& LongString, const QString& ShortString) override;
    /// The text in a font tag of `Color` (its #rrggbb name).
    QString wrapTextWithHtmlFontColor(const QString& HtmlText, const QColor& Color) override;
};

}
}
