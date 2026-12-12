#include "ShadDateTimePickerPrivate.h"

#include <QDate>
#include <QLocale>
#include <QObject>
#include <QTime>

#include "ShadCalendar.h"
#include "ShadDatePickerPrivate.h"
#include "ShadDateTimePanel.h"
#include "ShadDateTimePicker.h"
#include "ShadPickerEditor.h"
#include "ShadTimePanel.h"

ShadDateTimePickerPrivate::ShadDateTimePickerPrivate()
{
}

ShadDateTimePickerPrivate::~ShadDateTimePickerPrivate()
{
}

QString ShadDateTimePickerPrivate::effectiveFormat() const
{
    Q_Q(const ShadDateTimePicker);
    if (!_displayFormat.isEmpty())
    {
        return _displayFormat;
    }
    if (_isHour12)
    {
        return ShadDatePickerPrivate::defaultFormat(q->locale()) + (_isSecondsVisible ? QStringLiteral(" hh:mm:ss AP") : QStringLiteral(" hh:mm AP"));
    }
    return ShadDatePickerPrivate::defaultFormat(q->locale()) + (_isSecondsVisible ? QStringLiteral(" HH:mm:ss") : QStringLiteral(" HH:mm"));
}

void ShadDateTimePickerPrivate::updateEditor()
{
    Q_Q(ShadDateTimePicker);
    if (_editor == nullptr)
    {
        if (!_isEditable)
        {
            return;
        }
        _editor = new ShadPickerEditor(q);
        QObject::connect(_editor, &ShadPickerEditor::committed, q, [this](const QString& text) { commitText(text); });
        QObject::connect(_editor, &ShadPickerEditor::popupRequested, q, [q]() { q->showPopup(); });
    }
    _editor->sync(_isEditable, _isCalendarIconVisible, displayText(), _placeholderText);
}

void ShadDateTimePickerPrivate::commitText(const QString& text)
{
    Q_Q(ShadDateTimePicker);
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty())
    {
        q->setDateTime(QDateTime());
    }
    else
    {
        const ShadTimePanel* timePanel = _panel->timePanel();
        const QDateTime parsed = q->locale().toDateTime(trimmed, effectiveFormat());
        const QTime parsedTime = parsed.time();
        const QTime time = parsed.isValid() ? QTime(parsedTime.hour(), parsedTime.minute() - parsedTime.minute() % timePanel->minuteStep(), parsedTime.second() - parsedTime.second() % timePanel->secondStep()) : QTime();
        if (_panel->calendar()->isDateSelectable(parsed.date()) && timePanel->isTimeAllowed(time))
        {
            q->setDateTime(QDateTime(parsed.date(), time));
        }
    }
    updateEditor();
}

QString ShadDateTimePickerPrivate::formatDateTime(const QDateTime& dateTime) const
{
    Q_Q(const ShadDateTimePicker);
    return dateTime.isValid() ? q->locale().toString(dateTime, effectiveFormat()) : QString();
}

QString ShadDateTimePickerPrivate::displayText() const
{
    return formatDateTime(_dateTime);
}

QDateTime ShadDateTimePickerPrivate::normalized(const QDateTime& dateTime) const
{
    if (!dateTime.isValid())
    {
        return QDateTime();
    }
    const QDateTime local = dateTime.toLocalTime();
    const QTime time = local.time();
    return QDateTime(local.date(), _isSecondsVisible ? QTime(time.hour(), time.minute(), time.second()) : QTime(time.hour(), time.minute()));
}
