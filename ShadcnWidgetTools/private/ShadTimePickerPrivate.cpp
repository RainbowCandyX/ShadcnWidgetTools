#include "ShadTimePickerPrivate.h"

#include <QObject>

#include "ShadPickerEditor.h"
#include "ShadTimePanel.h"
#include "ShadTimePicker.h"

ShadTimePickerPrivate::ShadTimePickerPrivate()
{
}

ShadTimePickerPrivate::~ShadTimePickerPrivate()
{
}

QString ShadTimePickerPrivate::effectiveFormat() const
{
    if (!_displayFormat.isEmpty())
    {
        return _displayFormat;
    }
    if (_isHour12)
    {
        return _isSecondsVisible ? QStringLiteral("hh:mm:ss AP") : QStringLiteral("hh:mm AP");
    }
    return _isSecondsVisible ? QStringLiteral("HH:mm:ss") : QStringLiteral("HH:mm");
}

QString ShadTimePickerPrivate::displayText() const
{
    return _time.isValid() ? _time.toString(effectiveFormat()) : QString();
}

void ShadTimePickerPrivate::updateEditor()
{
    Q_Q(ShadTimePicker);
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
    _editor->sync(_isEditable, _isClockIconVisible, displayText(), _placeholderText);
}

void ShadTimePickerPrivate::commitText(const QString& text)
{
    Q_Q(ShadTimePicker);
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty())
    {
        q->setTime(QTime());
    }
    else
    {
        const QTime parsed = QTime::fromString(trimmed, effectiveFormat());
        const QTime time = parsed.isValid() ? QTime(parsed.hour(), parsed.minute() - parsed.minute() % _panel->minuteStep(), parsed.second() - parsed.second() % _panel->secondStep()) : QTime();
        if (_panel->isTimeAllowed(time))
        {
            q->setTime(time);
        }
    }
    updateEditor();
}
