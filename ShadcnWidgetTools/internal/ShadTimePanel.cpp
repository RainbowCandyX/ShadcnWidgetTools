#include "ShadTimePanel.h"

#include <QColor>
#include <QEvent>
#include <QHBoxLayout>
#include <QList>
#include <QLocale>
#include <QPaintEvent>
#include <QPainter>
#include <QPoint>
#include <QRect>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVBoxLayout>
#include <QtCore/qnamespace.h>
#include <QtGlobal>
#include <initializer_list>
#include <utility>

#include "ShadButton.h"
#include "ShadDef.h"
#include "ShadTheme.h"
#include "ShadTimeColumn.h"

namespace
{
    constexpr int kHourCount = 24;
    constexpr int kHalfDayHours = 12;
    constexpr int kMinuteCount = 60;
    constexpr int kSecondCount = 60;
    constexpr int kPeriodCount = 2;
    constexpr int kLastMillisecond = 999;
    // 列区上下 p-1，页脚 p-2
    constexpr int kColumnsPaddingY = 4;
    constexpr int kFooterPadding = 8;
    // 列之间的分隔线宽度
    constexpr int kSeparatorWidth = 1;

    QList<int> steppedValues(int count, int step)
    {
        QList<int> values;
        for (int value = 0; value < count; value += step)
        {
            values.append(value);
        }
        return values;
    }
} // namespace

ShadTimePanel::ShadTimePanel(QWidget* parent)
    : QWidget(parent)
{
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // 列区固定从左到右：时 分 秒 上午下午
    _columnsArea = new QWidget(this);
    _columnsArea->setLayoutDirection(Qt::LeftToRight);
    QHBoxLayout* columnsLayout = new QHBoxLayout(_columnsArea);
    columnsLayout->setContentsMargins(0, kColumnsPaddingY, 0, kColumnsPaddingY);
    columnsLayout->setSpacing(kSeparatorWidth);
    _hourColumn = new ShadTimeColumn(kHourCount, _columnsArea);
    _minuteColumn = new ShadTimeColumn(kMinuteCount, _columnsArea);
    _secondColumn = new ShadTimeColumn(kSecondCount, _columnsArea);
    _periodColumn = new ShadTimeColumn(kPeriodCount, _columnsArea);
    _periodColumn->hide();
    updatePeriodTexts();
    for (ShadTimeColumn* column : {_hourColumn, _minuteColumn, _secondColumn, _periodColumn})
    {
        columnsLayout->addWidget(column);
        connect(column, &ShadTimeColumn::valueSelected, this, [this]() { onValueSelected(); });
        connect(column, &ShadTimeColumn::moveFocusRequested, this, [this, column](int direction) { moveFocus(column, direction); });
        connect(column, &ShadTimeColumn::confirmRequested, this, [this]() { confirm(); });
    }
    mainLayout->addWidget(_columnsArea);

    // 页脚：顶部分隔线，结束侧为确定按钮
    _footer = new QWidget(this);
    QHBoxLayout* footerLayout = new QHBoxLayout(_footer);
    footerLayout->setContentsMargins(kFooterPadding, kFooterPadding, kFooterPadding, kFooterPadding);
    footerLayout->addStretch(1);
    _confirmButton = new ShadButton(QString(), _footer);
    retranslate();
    _confirmButton->setButtonSize(ShadButtonType::Small);
    _confirmButton->setAutoDefault(false);
    footerLayout->addWidget(_confirmButton);
    connect(_confirmButton, &ShadButton::clicked, this, [this]() { confirm(); });
    mainLayout->addWidget(_footer);

    connect(shadTheme, &ShadTheme::themeChanged, this, [this]() { update(); });
    updateConfirmButton();
}

ShadTimePanel::~ShadTimePanel()
{
}

void ShadTimePanel::setSecondsVisible(bool visible)
{
    _secondColumn->setVisible(visible);
    updateConfirmButton();
    update();
}

bool ShadTimePanel::isSecondsVisible() const
{
    return !_secondColumn->isHidden();
}

void ShadTimePanel::setFooterVisible(bool visible)
{
    _footer->setVisible(visible);
    update();
}

void ShadTimePanel::setMinuteStep(int step)
{
    const int boundedStep = qBound(1, step, kMinuteCount);
    if (_minuteStep == boundedStep)
    {
        return;
    }
    _minuteStep = boundedStep;
    const int selected = _minuteColumn->selectedValue();
    _minuteColumn->setValues(steppedValues(kMinuteCount, boundedStep));
    _minuteColumn->setSelectedValue(selected < 0 ? -1 : selected - selected % boundedStep);
    updateDisabledValues();
    updateConfirmButton();
}

int ShadTimePanel::minuteStep() const
{
    return _minuteStep;
}

void ShadTimePanel::setSecondStep(int step)
{
    const int boundedStep = qBound(1, step, kSecondCount);
    if (_secondStep == boundedStep)
    {
        return;
    }
    _secondStep = boundedStep;
    const int selected = _secondColumn->selectedValue();
    _secondColumn->setValues(steppedValues(kSecondCount, boundedStep));
    _secondColumn->setSelectedValue(selected < 0 ? -1 : selected - selected % boundedStep);
    updateDisabledValues();
    updateConfirmButton();
}

int ShadTimePanel::secondStep() const
{
    return _secondStep;
}

void ShadTimePanel::setHour12(bool hour12)
{
    if (_isHour12 == hour12)
    {
        return;
    }
    const int hour = selectedHour();
    _isHour12 = hour12;
    QList<int> values = steppedValues(hour12 ? kHalfDayHours : kHourCount, 1);
    if (hour12)
    {
        values[0] = kHalfDayHours;
    }
    _hourColumn->setValues(values);
    _periodColumn->setVisible(hour12);
    selectHour(hour);
    updateDisabledValues();
    updateConfirmButton();
    update();
}

bool ShadTimePanel::isHour12() const
{
    return _isHour12;
}

void ShadTimePanel::setTimeRange(const QTime& minimum, const QTime& maximum)
{
    QTime first = minimum.isValid() ? minimum : QTime(0, 0, 0);
    QTime last = maximum.isValid() ? maximum : QTime(kHourCount - 1, kMinuteCount - 1, kSecondCount - 1, kLastMillisecond);
    if (last < first)
    {
        std::swap(first, last);
    }
    _minimumTime = first;
    _maximumTime = last;
    updateDisabledValues();
    updateConfirmButton();
}

QTime ShadTimePanel::minimumTime() const
{
    return _minimumTime;
}

QTime ShadTimePanel::maximumTime() const
{
    return _maximumTime;
}

bool ShadTimePanel::isTimeAllowed(const QTime& time) const
{
    return time.isValid() && time >= _minimumTime && time <= _maximumTime;
}

void ShadTimePanel::setTime(const QTime& time)
{
    const bool isValid = time.isValid();
    selectHour(isValid ? time.hour() : -1);
    _minuteColumn->setSelectedValue(isValid ? time.minute() - time.minute() % _minuteStep : -1);
    _secondColumn->setSelectedValue(isValid ? time.second() - time.second() % _secondStep : -1);
    updateDisabledValues();
    updateConfirmButton();
}

QTime ShadTimePanel::time() const
{
    const int hour = selectedHour();
    const int minute = _minuteColumn->selectedValue();
    const int second = isSecondsVisible() ? _secondColumn->selectedValue() : 0;
    if (hour < 0 || minute < 0 || second < 0)
    {
        return QTime();
    }
    return QTime(hour, minute, second);
}

void ShadTimePanel::scrollToSelection()
{
    for (ShadTimeColumn* column : {_hourColumn, _minuteColumn, _secondColumn, _periodColumn})
    {
        column->scrollToValue(column->selectedValue(), false);
    }
}

void ShadTimePanel::focusFirstColumn()
{
    _hourColumn->setFocus(Qt::PopupFocusReason);
}

void ShadTimePanel::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange)
    {
        retranslate();
    }
    else if (event->type() == QEvent::LocaleChange)
    {
        updatePeriodTexts();
    }
    QWidget::changeEvent(event);
}

void ShadTimePanel::retranslate()
{
    _hourColumn->setAccessibleName(tr("时"));
    _minuteColumn->setAccessibleName(tr("分"));
    _secondColumn->setAccessibleName(tr("秒"));
    _confirmButton->setText(tr("确定"));
}

void ShadTimePanel::updatePeriodTexts()
{
    const QLocale currentLocale = locale();
    const QStringList texts{currentLocale.amText(), currentLocale.pmText()};
    _periodColumn->setValues(steppedValues(kPeriodCount, 1), texts);
    _periodColumn->setAccessibleName(texts.join(QStringLiteral(" / ")));
}

void ShadTimePanel::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    const QColor borderColor = shadTheme->getColor(ShadThemeType::Border);
    // 列之间的分隔线，位于布局留出的 1px 间隙中
    const QList<ShadTimeColumn*> columns = visibleColumns();
    const QRect areaRect = _columnsArea->geometry();
    for (int index = 0; index + 1 < columns.size(); ++index)
    {
        const QPoint right = _columnsArea->mapTo(this, QPoint(columns.at(index)->geometry().right() + 1, 0));
        painter.fillRect(QRect(right.x(), areaRect.top(), kSeparatorWidth, areaRect.height()), borderColor);
    }
    // 页脚顶部的分隔线
    if (!_footer->isHidden())
    {
        painter.fillRect(QRect(0, _footer->y(), width(), kSeparatorWidth), borderColor);
    }
}

QList<ShadTimeColumn*> ShadTimePanel::visibleColumns() const
{
    QList<ShadTimeColumn*> columns{_hourColumn, _minuteColumn};
    if (isSecondsVisible())
    {
        columns.append(_secondColumn);
    }
    if (_isHour12)
    {
        columns.append(_periodColumn);
    }
    return columns;
}

int ShadTimePanel::selectedHour() const
{
    const int hour = _hourColumn->selectedValue();
    if (hour < 0 || !_isHour12)
    {
        return hour;
    }
    const int period = _periodColumn->selectedValue();
    return period < 0 ? -1 : hour % kHalfDayHours + period * kHalfDayHours;
}

void ShadTimePanel::selectHour(int hour)
{
    if (!_isHour12)
    {
        _hourColumn->setSelectedValue(hour);
        return;
    }
    _hourColumn->setSelectedValue(hour < 0 ? -1 : (hour % kHalfDayHours == 0 ? kHalfDayHours : hour % kHalfDayHours));
    _periodColumn->setSelectedValue(hour < 0 ? -1 : hour / kHalfDayHours);
}

bool ShadTimePanel::isRangeAllowed(const QTime& first, const QTime& last) const
{
    return last >= _minimumTime && first <= _maximumTime;
}

void ShadTimePanel::updateDisabledValues()
{
    QSet<int> disabledPeriods;
    for (int period = 0; period < kPeriodCount; ++period)
    {
        const int firstHour = period * kHalfDayHours;
        if (!isRangeAllowed(QTime(firstHour, 0, 0), QTime(firstHour + kHalfDayHours - 1, kMinuteCount - 1, kSecondCount - 1, kLastMillisecond)))
        {
            disabledPeriods.insert(period);
        }
    }
    _periodColumn->setDisabledValues(disabledPeriods);

    // 12 小时制且未选择上午 / 下午时，任一半天在范围内即可用
    const int period = _periodColumn->selectedValue();
    QSet<int> disabledHours;
    const QList<int> hourValues = _hourColumn->values();
    for (const int value : hourValues)
    {
        bool isAllowed = false;
        for (int half = 0; half < kPeriodCount; ++half)
        {
            if (!_isHour12 && half > 0)
            {
                break;
            }
            if (_isHour12 && period >= 0 && period != half)
            {
                continue;
            }
            const int hour = _isHour12 ? value % kHalfDayHours + half * kHalfDayHours : value;
            isAllowed = isAllowed || isRangeAllowed(QTime(hour, 0, 0), QTime(hour, kMinuteCount - 1, kSecondCount - 1, kLastMillisecond));
        }
        if (!isAllowed)
        {
            disabledHours.insert(value);
        }
    }
    _hourColumn->setDisabledValues(disabledHours);

    // 高位列未选择时分与秒全部可用
    const int hour = selectedHour();
    QSet<int> disabledMinutes;
    const QList<int> minuteValues = _minuteColumn->values();
    for (const int value : minuteValues)
    {
        if (hour >= 0 && !isRangeAllowed(QTime(hour, value, 0), QTime(hour, value, kSecondCount - 1, kLastMillisecond)))
        {
            disabledMinutes.insert(value);
        }
    }
    _minuteColumn->setDisabledValues(disabledMinutes);
    const int minute = _minuteColumn->selectedValue();
    QSet<int> disabledSeconds;
    const QList<int> secondValues = _secondColumn->values();
    for (const int value : secondValues)
    {
        if (hour >= 0 && minute >= 0 && !isRangeAllowed(QTime(hour, minute, value), QTime(hour, minute, value, kLastMillisecond)))
        {
            disabledSeconds.insert(value);
        }
    }
    _secondColumn->setDisabledValues(disabledSeconds);
}

void ShadTimePanel::onValueSelected()
{
    // 选择任一列后，尚未选择的列自动选择第一个可用的值，使确定按钮可用
    for (ShadTimeColumn* column : visibleColumns())
    {
        updateDisabledValues();
        if (column->selectedValue() < 0)
        {
            column->setSelectedValue(column->firstEnabledValue());
        }
    }
    updateDisabledValues();
    updateConfirmButton();
    Q_EMIT timeEdited();
}

void ShadTimePanel::moveFocus(ShadTimeColumn* column, int direction)
{
    const QList<ShadTimeColumn*> columns = visibleColumns();
    const int index = columns.indexOf(column);
    const int target = qBound(0, index + direction, static_cast<int>(columns.size()) - 1);
    if (target != index)
    {
        columns.at(target)->setFocus(Qt::TabFocusReason);
    }
}

void ShadTimePanel::confirm()
{
    const QTime value = time();
    if (isTimeAllowed(value))
    {
        Q_EMIT confirmed(value);
    }
}

void ShadTimePanel::updateConfirmButton()
{
    _confirmButton->setEnabled(isTimeAllowed(time()));
}
