#include "calendardialogcontroller.h"

#include "gamewindow/markerevents.h"
#include "input/gameactionhandlers.h"
#include "news/eventqmlentry.h"
#include "news/eventsuploader.h"
#include "iclockservice.h"
#include "qmlcomponents/texthelper.h"

#include <QJsonObject>

#include <algorithm>
#include <map>
#include <utility>
#include <vector>

namespace tibia::gamewindow {

namespace {

using A = input::EGameAction;

QList<QObject*> entriesOf(const QVariant& value) { return value.value<QList<QObject*>>(); }

}

TCalendarDialogController::TCalendarDialogController(std::shared_ptr<shared::IClockService> ClockService,
                                                     std::shared_ptr<news::TEventsStorage> EventsStorage,
                                                     QQmlEngine* Engine, QQuickItem* DialogParentItem, QObject* parent)
    : TDialogController(QStringLiteral("CalendarDialog.qml"), Engine, DialogParentItem, parent)
    , m_pClockService(std::move(ClockService))
    , m_pEventsStorage(std::move(EventsStorage))
{
    m_gameActions.on(A::OPEN_CALENDAR_DIALOG, [this](const input::IGameAction& action) {
        handleGameAction(action);
        return true;
    });
}

TCalendarDialogController::~TCalendarDialogController()
{
    clearEvents();
}

QString TCalendarDialogController::currentTimeServer() const
{
    if (!m_pClockService)
        return {};
    return qmlcomponents::formatServerDateTime(m_pClockService->currentDateTime());
}

QDate TCalendarDialogController::todayDateServer() const
{
    if (!m_pClockService)
        return QDate::currentDate();
    return qmlcomponents::toServerTime(m_pClockService->currentDateTime()).date();
}

QDate TCalendarDialogController::minimumDate() const
{
    const QDate today = todayDateServer();
    return QDate(today.year(), today.month(), 1);
}

QDate TCalendarDialogController::maximumDate() const
{
    const QDate last = todayDateServer().addMonths(11);
    return QDate(last.year(), last.month(), last.daysInMonth());
}

/// Rebuilds the maps from the events storage, keyed "yyyy-MM-dd": every day
/// of an event without a marker type gets an entry in its list, each day's
/// list sorted by priority, then title. Events with a marker type, in that
/// order, add their tooltip to the day's marker of their type.
void TCalendarDialogController::updateEvents()
{
    clearEvents();
    if (!m_pEventsStorage)
        return;
    std::vector<std::pair<news::TEventInformation, std::unique_ptr<news::TEventQMLEntry>>> markerEvents;
    for (const news::TEventInformation& event : m_pEventsStorage->events()) {
        if (event.markerType) {
            markerEvents.emplace_back(event, std::make_unique<news::TEventQMLEntry>(event, false));
            continue;
        }
        for (QDate day = event.startDate; day <= event.endDate; day = day.addDays(1)) {
            const QString key = day.toString(QStringLiteral("yyyy-MM-dd"));
            if (!m_eventsMap.contains(key))
                m_eventsMap.insert(key, QVariant::fromValue(QList<QObject*>()));
            QList<QObject*> entries = entriesOf(m_eventsMap.value(key));
            const bool edge = day == event.startDate || day == event.endDate;
            entries.append(new news::TEventQMLEntry(event, edge));
            m_eventsMap.insert(key, QVariant::fromValue(entries));
        }
    }
    for (auto it = m_eventsMap.begin(); it != m_eventsMap.end(); ++it) {
        QList<QObject*> entries = entriesOf(it.value());
        std::sort(entries.begin(), entries.end(), [](const QObject* a, const QObject* b) {
            return news::TEventQMLEntry::lessThan(static_cast<const news::TEventQMLEntry*>(a),
                                                  static_cast<const news::TEventQMLEntry*>(b));
        });
        it.value() = QVariant::fromValue(entries);
    }

    std::stable_sort(markerEvents.begin(), markerEvents.end(), [](const auto& left, const auto& right) {
        return news::TEventQMLEntry::lessThan(left.second.get(), right.second.get());
    });
    const QString format = QStringLiteral("<u>%1:</u><br>\n%2");
    QMap<QString, std::map<int, QStringList>> markersByDay;
    for (const auto& markerEvent : markerEvents) {
        const news::TEventInformation& event = markerEvent.first;
        const QString tooltip = format.arg(event.name, event.description);
        for (QDate day = event.startDate; day <= event.endDate; day = day.addDays(1))
            markersByDay[day.toString(QStringLiteral("yyyy-MM-dd"))][*event.markerType].append(tooltip);
    }
    for (auto it = markersByDay.cbegin(); it != markersByDay.cend(); ++it)
        m_markerEventsMap.insert(it.key(), buildMarkerEvents(it.value()));
}

/// Deletes every day's entries and empties both maps.
void TCalendarDialogController::clearEvents()
{
    for (auto it = m_eventsMap.begin(); it != m_eventsMap.end(); ++it) {
        const QList<QObject*> entries = entriesOf(it.value());
        it.value() = QVariant();
        for (QObject* entry : entries)
            delete entry;
    }
    m_eventsMap.clear();
    m_markerEventsMap.clear();
}

void TCalendarDialogController::showDialog()
{
    updateEvents();
    dialog()->create();
    dialog()->show();
}

void TCalendarDialogController::closeDialog()
{
    dialog()->close();
    clearEvents();
}

void TCalendarDialogController::closeButtonClicked() { closeDialog(); }

/// "<u>title:</u><br>description" for every entry of the day, blank-line separated.
QString TCalendarDialogController::tooltipFor(const QVariantMap& events, const QString& dateString) const
{
    QString tooltip;
    for (QObject* object : entriesOf(events.value(dateString))) {
        auto* entry = qobject_cast<news::TEventQMLEntry*>(object);
        if (!entry)
            continue;
        if (!tooltip.isEmpty())
            tooltip.append(QLatin1String("<br><br>\n"));
        tooltip.append(QStringLiteral("<u>%1:</u><br>\n%2")
                           .arg(entry->title())
                           .arg(entry->description()));
    }
    return tooltip;
}

QString TCalendarDialogController::getTooltipForDay(const QString& DateString)
{
    return tooltipFor(m_eventsMap, DateString);
}

QVariantList TCalendarDialogController::getMarkerEventsForDay(const QString& DateString)
{
    return m_markerEventsMap.value(DateString);
}

void TCalendarDialogController::handleGameAction(const input::IGameAction& action)
{
    if (action.gameActionType() != A::OPEN_CALENDAR_DIALOG)
        return;
    showDialog();
}

}
