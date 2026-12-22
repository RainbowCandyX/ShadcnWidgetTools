#include "ShadDatePickerPrivate.h"

#include <QChar>
#include <QObject>
#include <QVBoxLayout>
#include <QWidget>
#include <QtCore/qnamespace.h>

#include <functional>
#include <utility>

#include "ShadButton.h"
#include "ShadCalendar.h"
#include "ShadDatePicker.h"
#include "ShadPickerEditor.h"
#include "ShadPopover.h"
#include "ShadSeparator.h"

namespace
{
    constexpr int kDaysPerWeek = 7;

    // 去掉星期后两端残留的分隔符：空白、逗号、阿拉伯逗号、全角逗号
    bool isFormatSeparator(QChar character)
    {
        return character.isSpace() || character == QLatin1Char(',') || character == QChar(0x060C) || character == QChar(0xFF0C);
    }
} // namespace

ShadDatePickerPrivate::ShadDatePickerPrivate()
{
}

ShadDatePickerPrivate::~ShadDatePickerPrivate()
{
}

QString ShadDatePickerPrivate::defaultFormat(const QLocale& locale)
{
    QString format = locale.dateFormat(QLocale::LongFormat);
    format.remove(QStringLiteral("dddd"));
    format.remove(QStringLiteral("ddd"));
    while (!format.isEmpty() && isFormatSeparator(format.front()))
    {
        format.remove(0, 1);
    }
    while (!format.isEmpty() && isFormatSeparator(format.back()))
    {
        format.chop(1);
    }
    return format;
}

QString ShadDatePickerPrivate::formatDate(const QDate& date) const
{
    Q_Q(const ShadDatePicker);
    if (!date.isValid())
    {
        return QString();
    }
    const QLocale locale = q->locale();
    return locale.toString(date, _displayFormat.isEmpty() ? defaultFormat(locale) : _displayFormat);
}

QString ShadDatePickerPrivate::displayText() const
{
    if (_mode == ShadDatePickerType::SingleDate)
    {
        return formatDate(_date);
    }
    if (!_rangeStart.isValid())
    {
        return QString();
    }
    if (!_rangeEnd.isValid())
    {
        return formatDate(_rangeStart);
    }
    return QStringLiteral("%1 - %2").arg(formatDate(_rangeStart), formatDate(_rangeEnd));
}

void ShadDatePickerPrivate::onCalendarDateClicked()
{
    Q_Q(ShadDatePicker);
    if (_mode == ShadDatePickerType::SingleDate)
    {
        const QDate date = _calendar->getSelectedDate();
        if (_date != date)
        {
            _date = date;
            updateEditor();
            updatePresets();
            q->updateGeometry();
            q->update();
            Q_EMIT q->dateChanged(date);
        }
        if (_isCloseOnSelect)
        {
            q->hidePopup();
        }
        return;
    }
    _rangeStart = _calendar->getRangeStart();
    _rangeEnd = _calendar->getRangeEnd();
    updatePresets();
    q->updateGeometry();
    q->update();
    Q_EMIT q->rangeChanged(_rangeStart, _rangeEnd);
    if (_isCloseOnSelect && _rangeEnd.isValid())
    {
        q->hidePopup();
    }
}

bool ShadDatePickerPrivate::isEditorActive() const
{
    return _isEditable && _mode == ShadDatePickerType::SingleDate;
}

void ShadDatePickerPrivate::updateEditor()
{
    Q_Q(ShadDatePicker);
    if (_editor == nullptr)
    {
        if (!isEditorActive())
        {
            return;
        }
        _editor = new ShadPickerEditor(q);
        QObject::connect(_editor, &ShadPickerEditor::committed, q, [this](const QString& text) { commitText(text); });
        QObject::connect(_editor, &ShadPickerEditor::popupRequested, q, [q]() { q->showPopup(); });
    }
    _editor->sync(isEditorActive(), _isCalendarIconVisible, displayText(), _placeholderText);
}

void ShadDatePickerPrivate::commitText(const QString& text)
{
    Q_Q(ShadDatePicker);
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty())
    {
        q->setDate(QDate());
    }
    else
    {
        const QLocale locale = q->locale();
        const QDate date = locale.toDate(trimmed, _displayFormat.isEmpty() ? defaultFormat(locale) : _displayFormat);
        if (_calendar->isDateSelectable(date))
        {
            q->setDate(date);
        }
    }
    updateEditor();
}

void ShadDatePickerPrivate::syncCalendar()
{
    const ShadCalendarType::SelectionMode mode = _mode == ShadDatePickerType::DateRange ? ShadCalendarType::Range : ShadCalendarType::Single;
    _calendar->setSelectionMode(mode);
    if (_mode == ShadDatePickerType::SingleDate)
    {
        _calendar->setSelectedDate(_date);
    }
    else
    {
        _calendar->setSelectedRange(_rangeStart, _rangeEnd);
    }
    updatePresets();
}

QString ShadDatePickerPrivate::presetText(ShadDatePickerType::Preset preset)
{
    switch (preset)
    {
        case ShadDatePickerType::Today:
            return ShadDatePicker::tr("今天");
        case ShadDatePickerType::Yesterday:
            return ShadDatePicker::tr("昨天");
        case ShadDatePickerType::Last7Days:
            return ShadDatePicker::tr("最近 7 天");
        case ShadDatePickerType::Last30Days:
            return ShadDatePicker::tr("最近 30 天");
        case ShadDatePickerType::ThisWeek:
            return ShadDatePicker::tr("本周");
        case ShadDatePickerType::ThisMonth:
            return ShadDatePicker::tr("本月");
        case ShadDatePickerType::LastMonth:
            return ShadDatePicker::tr("上月");
        case ShadDatePickerType::ThisYear:
            return ShadDatePicker::tr("今年");
    }
    return QString();
}

std::pair<QDate, QDate> ShadDatePickerPrivate::builtinPresetRange(ShadDatePickerType::Preset preset) const
{
    const QDate today = QDate::currentDate();
    const QDate monthStart(today.year(), today.month(), 1);
    switch (preset)
    {
        case ShadDatePickerType::Today:
            return {today, today};
        case ShadDatePickerType::Yesterday:
            return {today.addDays(-1), today.addDays(-1)};
        case ShadDatePickerType::Last7Days:
            return {today.addDays(-6), today};
        case ShadDatePickerType::Last30Days:
            return {today.addDays(-29), today};
        case ShadDatePickerType::ThisWeek:
        {
            const int offset = (today.dayOfWeek() - static_cast<int>(_calendar->getFirstDayOfWeek()) + kDaysPerWeek) % kDaysPerWeek;
            const QDate weekStart = today.addDays(-offset);
            return {weekStart, weekStart.addDays(kDaysPerWeek - 1)};
        }
        case ShadDatePickerType::ThisMonth:
            return {monthStart, monthStart.addMonths(1).addDays(-1)};
        case ShadDatePickerType::LastMonth:
            return {monthStart.addMonths(-1), monthStart.addDays(-1)};
        case ShadDatePickerType::ThisYear:
            return {QDate(today.year(), 1, 1), QDate(today.year(), 12, 31)};
    }
    return {};
}

void ShadDatePickerPrivate::appendPreset(int builtinType, const QString& text, std::function<std::pair<QDate, QDate>()> resolver)
{
    Q_Q(ShadDatePicker);
    const int index = int(_presets.size());
    Preset preset;
    preset.builtinType = builtinType;
    preset.resolver = std::move(resolver);
    preset.button = new ShadButton(text, ShadButtonType::Ghost, _presetPanel);
    preset.button->setButtonSize(ShadButtonType::Small);
    preset.button->setContentAlignment(Qt::AlignLeft);
    QObject::connect(preset.button, &ShadButton::clicked, q, [this, index]() { applyPreset(index); });
    _presetLayout->insertWidget(index, preset.button);
    _presets.append(preset);
    _presetPanel->show();
    _presetSeparator->show();
    updatePresets();
}

void ShadDatePickerPrivate::applyPreset(int index)
{
    Q_Q(ShadDatePicker);
    if (index < 0 || index >= _presets.size())
    {
        return;
    }
    const std::pair<QDate, QDate> range = _presets.at(index).resolver();
    if (!range.first.isValid())
    {
        return;
    }
    if (_mode == ShadDatePickerType::SingleDate)
    {
        q->setDate(range.first);
    }
    else
    {
        q->setDateRange(range.first, range.second.isValid() ? range.second : range.first);
    }
    _calendar->setCurrentMonth(range.first);
    if (_isCloseOnSelect)
    {
        q->hidePopup();
    }
    Q_EMIT q->presetSelected(index);
}

void ShadDatePickerPrivate::updatePresets()
{
    for (const Preset& preset : std::as_const(_presets))
    {
        std::pair<QDate, QDate> range = preset.resolver();
        if (!range.second.isValid())
        {
            range.second = range.first;
        }
        if (range.first > range.second)
        {
            std::swap(range.first, range.second);
        }
        const bool isSingle = _mode == ShadDatePickerType::SingleDate;
        const bool isCurrent = range.first.isValid() && (isSingle ? _date == range.first : _rangeStart == range.first && _rangeEnd == range.second);
        preset.button->setVariant(isCurrent ? ShadButtonType::Secondary : ShadButtonType::Ghost);
        preset.button->setEnabled(_calendar->isDateSelectable(range.first) && (isSingle || _calendar->isDateSelectable(range.second)));
    }
}

void ShadDatePickerPrivate::retranslatePresets()
{
    for (const Preset& preset : std::as_const(_presets))
    {
        if (preset.builtinType >= 0)
        {
            preset.button->setText(presetText(static_cast<ShadDatePickerType::Preset>(preset.builtinType)));
        }
    }
}

int ShadDatePickerPrivate::popupContentWidth() const
{
    const int calendarWidth = _calendar->sizeHint().width();
    return _presets.isEmpty() ? calendarWidth : calendarWidth + _presetPanel->sizeHint().width() + _presetSeparator->sizeHint().width();
}
