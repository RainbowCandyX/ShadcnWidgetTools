#include "ShadDatePicker.h"

#include <QEnterEvent>
#include <QEvent>
#include <QFocusEvent>
#include <QFont>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QObject>
#include <QPaintEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QSizePolicy>
#include <QString>
#include <QStringList>
#include <QVBoxLayout>
#include <QtGlobal>
#include <functional>
#include <utility>

#include "ShadButton.h"
#include "ShadCalendar.h"
#include "ShadDatePickerPrivate.h"
#include "ShadIconType.h"
#include "ShadPickerEditor.h"
#include "ShadPickerTrigger.h"
#include "ShadPopover.h"
#include "ShadPopoverPrivate.h"
#include "ShadSeparator.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"
#include "ShadTransition.h"

namespace
{
    constexpr int kPresetPadding = 12 - ShadStyleHelper::kFocusRingWidth;
} // namespace

ShadDatePicker::ShadDatePicker(QWidget* parent)
    : QWidget(parent), d_ptr(new ShadDatePickerPrivate())
{
    Q_D(ShadDatePicker);
    d->q_ptr = this;
    ShadStyleHelper::applyDefaultText(this, "placeholderText", d->_placeholderText, tr("选择日期"), [this](const QString& text) { setPlaceholderText(text); });
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_Hover);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    ShadStyleHelper::applyFont(this, 14, QFont::Normal);
    d->_hoverTransition = new ShadTransition(this);

    // PopoverContent：内边距由日历自身提供
    d->_popover = new ShadPopover(this);
    d->_popover->setContentPadding(0);
    d->_calendar = new ShadCalendar(d->_popover);
    d->_presetPanel = new QWidget(d->_popover);
    d->_presetLayout = new QVBoxLayout(d->_presetPanel);
    d->_presetLayout->setContentsMargins(kPresetPadding, kPresetPadding, kPresetPadding, kPresetPadding);
    d->_presetLayout->setSpacing(0);
    d->_presetLayout->addStretch(1);
    d->_presetPanel->hide();
    d->_presetSeparator = new ShadSeparator(Qt::Vertical, d->_popover);
    d->_presetSeparator->hide();
    QHBoxLayout* bodyLayout = new QHBoxLayout();
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);
    bodyLayout->addWidget(d->_presetPanel);
    bodyLayout->addWidget(d->_presetSeparator);
    bodyLayout->addWidget(d->_calendar, 1, Qt::AlignTop);
    d->_popover->contentLayout()->addLayout(bodyLayout);
    connect(d->_calendar, &ShadCalendar::dateClicked, this, [d]() { d->onCalendarDateClicked(); });
    connect(shadTheme, &ShadTheme::themeChanged, this, [this]() { update(); });
    d->syncCalendar();
}

ShadDatePicker::ShadDatePicker(ShadDatePickerType::Mode mode, QWidget* parent)
    : ShadDatePicker(parent)
{
    setMode(mode);
}

ShadDatePicker::~ShadDatePicker()
{
    Q_D(ShadDatePicker);
    // 私有数据先于子组件释放，断开捕获 d 的连接
    QObject::disconnect(d->_calendar, nullptr, this, nullptr);
    for (const ShadDatePickerPrivate::Preset& preset : std::as_const(d->_presets))
    {
        QObject::disconnect(preset.button, nullptr, this, nullptr);
    }
    if (d->_editor != nullptr)
    {
        QObject::disconnect(d->_editor, nullptr, this, nullptr);
    }
}

void ShadDatePicker::setMode(ShadDatePickerType::Mode mode)
{
    Q_D(ShadDatePicker);
    if (d->_mode == mode)
    {
        return;
    }
    d->_mode = mode;
    d->_date = QDate();
    d->_rangeStart = QDate();
    d->_rangeEnd = QDate();
    d->syncCalendar();
    d->updateEditor();
    updateGeometry();
    update();
}

ShadDatePickerType::Mode ShadDatePicker::getMode() const
{
    Q_D(const ShadDatePicker);
    return d->_mode;
}

void ShadDatePicker::setDate(const QDate& date)
{
    Q_D(ShadDatePicker);
    const QDate value = date.isValid() ? date : QDate();
    if (d->_mode != ShadDatePickerType::SingleDate || d->_date == value)
    {
        return;
    }
    d->_date = value;
    d->syncCalendar();
    d->updateEditor();
    updateGeometry();
    update();
    Q_EMIT dateChanged(value);
}

QDate ShadDatePicker::getDate() const
{
    Q_D(const ShadDatePicker);
    return d->_date;
}

void ShadDatePicker::setDateRange(const QDate& start, const QDate& end)
{
    Q_D(ShadDatePicker);
    if (d->_mode != ShadDatePickerType::DateRange)
    {
        return;
    }
    QDate rangeStart = start.isValid() ? start : QDate();
    QDate rangeEnd = rangeStart.isValid() && end.isValid() ? end : QDate();
    if (rangeEnd.isValid() && rangeEnd < rangeStart)
    {
        std::swap(rangeStart, rangeEnd);
    }
    if (d->_rangeStart == rangeStart && d->_rangeEnd == rangeEnd)
    {
        return;
    }
    d->_rangeStart = rangeStart;
    d->_rangeEnd = rangeEnd;
    d->syncCalendar();
    updateGeometry();
    update();
    Q_EMIT rangeChanged(rangeStart, rangeEnd);
}

QDate ShadDatePicker::getRangeStart() const
{
    Q_D(const ShadDatePicker);
    return d->_rangeStart;
}

QDate ShadDatePicker::getRangeEnd() const
{
    Q_D(const ShadDatePicker);
    return d->_rangeEnd;
}

void ShadDatePicker::clear()
{
    Q_D(ShadDatePicker);
    if (d->_mode == ShadDatePickerType::SingleDate)
    {
        setDate(QDate());
    }
    else
    {
        setDateRange(QDate(), QDate());
    }
}

void ShadDatePicker::setPlaceholderText(const QString& text)
{
    Q_D(ShadDatePicker);
    d->_placeholderText = text;
    d->updateEditor();
    updateGeometry();
    update();
}

QString ShadDatePicker::getPlaceholderText() const
{
    Q_D(const ShadDatePicker);
    return d->_placeholderText;
}

void ShadDatePicker::setDisplayFormat(const QString& format)
{
    Q_D(ShadDatePicker);
    d->_displayFormat = format;
    d->updateEditor();
    updateGeometry();
    update();
}

QString ShadDatePicker::getDisplayFormat() const
{
    Q_D(const ShadDatePicker);
    return d->_displayFormat;
}

QString ShadDatePicker::getDisplayText() const
{
    Q_D(const ShadDatePicker);
    return d->displayText();
}

void ShadDatePicker::setCalendarIconVisible(bool visible)
{
    Q_D(ShadDatePicker);
    d->_isCalendarIconVisible = visible;
    d->updateEditor();
    updateGeometry();
    update();
}

bool ShadDatePicker::isCalendarIconVisible() const
{
    Q_D(const ShadDatePicker);
    return d->_isCalendarIconVisible;
}

void ShadDatePicker::setChevronVisible(bool visible)
{
    Q_D(ShadDatePicker);
    d->_isChevronVisible = visible;
    updateGeometry();
    update();
}

bool ShadDatePicker::isChevronVisible() const
{
    Q_D(const ShadDatePicker);
    return d->_isChevronVisible;
}

void ShadDatePicker::setCloseOnSelect(bool closeOnSelect)
{
    Q_D(ShadDatePicker);
    d->_isCloseOnSelect = closeOnSelect;
}

bool ShadDatePicker::isCloseOnSelect() const
{
    Q_D(const ShadDatePicker);
    return d->_isCloseOnSelect;
}

void ShadDatePicker::setEditable(bool editable)
{
    Q_D(ShadDatePicker);
    if (d->_isEditable == editable)
    {
        return;
    }
    d->_isEditable = editable;
    d->updateEditor();
    updateGeometry();
    update();
}

bool ShadDatePicker::isEditable() const
{
    Q_D(const ShadDatePicker);
    return d->_isEditable;
}

void ShadDatePicker::setMinimumDate(const QDate& date)
{
    Q_D(ShadDatePicker);
    d->_calendar->setMinimumDate(date);
}

QDate ShadDatePicker::getMinimumDate() const
{
    Q_D(const ShadDatePicker);
    return d->_calendar->getMinimumDate();
}

void ShadDatePicker::setMaximumDate(const QDate& date)
{
    Q_D(ShadDatePicker);
    d->_calendar->setMaximumDate(date);
}

QDate ShadDatePicker::getMaximumDate() const
{
    Q_D(const ShadDatePicker);
    return d->_calendar->getMaximumDate();
}

void ShadDatePicker::addPreset(ShadDatePickerType::Preset preset)
{
    Q_D(ShadDatePicker);
    d->appendPreset(static_cast<int>(preset), ShadDatePickerPrivate::presetText(preset), [d, preset]() { return d->builtinPresetRange(preset); });
}

void ShadDatePicker::addPreset(const QString& text, const QDate& start, const QDate& end)
{
    Q_D(ShadDatePicker);
    d->appendPreset(-1, text, [start, end]() { return std::pair<QDate, QDate>(start, end); });
}

void ShadDatePicker::addPreset(const QString& text, std::function<std::pair<QDate, QDate>()> resolver)
{
    Q_D(ShadDatePicker);
    if (!resolver)
    {
        return;
    }
    d->appendPreset(-1, text, std::move(resolver));
}

void ShadDatePicker::clearPresets()
{
    Q_D(ShadDatePicker);
    for (const ShadDatePickerPrivate::Preset& preset : std::as_const(d->_presets))
    {
        d->_presetLayout->removeWidget(preset.button);
        QObject::disconnect(preset.button, nullptr, this, nullptr);
        preset.button->hide();
        preset.button->deleteLater();
    }
    d->_presets.clear();
    d->_presetPanel->hide();
    d->_presetSeparator->hide();
}

int ShadDatePicker::getPresetCount() const
{
    Q_D(const ShadDatePicker);
    return int(d->_presets.size());
}

ShadCalendar* ShadDatePicker::calendar() const
{
    Q_D(const ShadDatePicker);
    return d->_calendar;
}

void ShadDatePicker::showPopup()
{
    Q_D(ShadDatePicker);
    if (d->_popover->isVisible())
    {
        return;
    }
    if (d->_editor != nullptr && d->_editor->isActive() && d->_editor->hasPendingText())
    {
        d->commitText(d->_editor->text());
    }
    // 浮层是独立窗口，不继承触发框的 locale，这里同步；布局方向由 popup 按锚点同步
    d->_popover->setLocale(locale());
    // 对应 defaultMonth={date}：打开时显示已选日期所在的月份，没有选择时显示今天所在的月份
    const QDate selected = d->_mode == ShadDatePickerType::SingleDate ? d->_date : d->_rangeStart;
    d->_calendar->setCurrentMonth(selected.isValid() ? selected : QDate::currentDate());
    d->updatePresets();
    d->_popover->setContentWidth(d->popupContentWidth() + 2 * ShadPopoverPrivate::kBorderWidth);
    d->_popover->popup(this, ShadPlacementType::Bottom, ShadPlacementType::Start);
    d->_calendar->setFocus(Qt::PopupFocusReason);
}

void ShadDatePicker::hidePopup()
{
    Q_D(ShadDatePicker);
    d->_popover->hide();
}

bool ShadDatePicker::isPopupVisible() const
{
    Q_D(const ShadDatePicker);
    return d->_popover->isVisible();
}

QSize ShadDatePicker::sizeHint() const
{
    Q_D(const ShadDatePicker);
    // 文字宽度取占位文字、当前文字与示例日期中最宽的一个，选择日期后宽度不跳动
    const QDate sample(ShadDatePickerPrivate::kSampleYear, ShadDatePickerPrivate::kSampleMonth, ShadDatePickerPrivate::kSampleDay);
    const QString sampleText = d->_mode == ShadDatePickerType::SingleDate ? d->formatDate(sample) : QStringLiteral("%1 - %2").arg(d->formatDate(sample), d->formatDate(sample));
    return ShadPickerTrigger::sizeHint(font(), {d->_placeholderText, sampleText, d->displayText()}, d->_isCalendarIconVisible, d->_isChevronVisible || d->isEditorActive());
}

QSize ShadDatePicker::minimumSizeHint() const
{
    return ShadPickerTrigger::minimumSizeHint();
}

bool ShadDatePicker::event(QEvent* event)
{
    Q_D(ShadDatePicker);
    switch (event->type())
    {
        case QEvent::LocaleChange:
        case QEvent::FontChange:
        case QEvent::LayoutDirectionChange:
        case QEvent::EnabledChange:
            d->updateEditor();
            updateGeometry();
            update();
            break;
        case QEvent::LanguageChange:
            ShadStyleHelper::applyDefaultText(this, "placeholderText", getPlaceholderText(), tr("选择日期"), [this](const QString& text) { setPlaceholderText(text); });
            d->retranslatePresets();
            break;
        default:
            break;
    }
    return QWidget::event(event);
}

void ShadDatePicker::enterEvent(QEnterEvent* event)
{
    Q_D(ShadDatePicker);
    d->_hoverTransition->animateTo(1.0);
    QWidget::enterEvent(event);
}

void ShadDatePicker::leaveEvent(QEvent* event)
{
    Q_D(ShadDatePicker);
    d->_hoverTransition->animateTo(0.0);
    QWidget::leaveEvent(event);
}

void ShadDatePicker::focusInEvent(QFocusEvent* event)
{
    Q_D(ShadDatePicker);
    d->_isFocusVisible = ShadStyleHelper::resolveFocusVisible(d->_isFocusVisible, event);
    update();
    QWidget::focusInEvent(event);
}

void ShadDatePicker::focusOutEvent(QFocusEvent* event)
{
    update();
    QWidget::focusOutEvent(event);
}

void ShadDatePicker::keyPressEvent(QKeyEvent* event)
{
    switch (event->key())
    {
        case Qt::Key_Space:
        case Qt::Key_Return:
        case Qt::Key_Enter:
        case Qt::Key_Down:
            showPopup();
            event->accept();
            return;
        default:
            QWidget::keyPressEvent(event);
            return;
    }
}

void ShadDatePicker::mousePressEvent(QMouseEvent* event)
{
    Q_D(ShadDatePicker);
    if (event->button() != Qt::LeftButton)
    {
        QWidget::mousePressEvent(event);
        return;
    }
    // 浮层打开时点击触发框由浮层自身关闭，并且这次按下不会传到这里
    d->_isFocusVisible = false;
    setFocus(Qt::MouseFocusReason);
    showPopup();
    event->accept();
}

void ShadDatePicker::resizeEvent(QResizeEvent* event)
{
    Q_D(ShadDatePicker);
    QWidget::resizeEvent(event);
    d->updateEditor();
}

void ShadDatePicker::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    Q_D(ShadDatePicker);
    const bool isEditing = d->isEditorActive() && d->_editor != nullptr;
    ShadPickerTrigger::Options options;
    options.text = isEditing ? QString() : d->displayText();
    options.placeholderText = isEditing ? QString() : d->_placeholderText;
    options.leadingIcon = d->_isCalendarIconVisible ? ShadIconType::Calendar : ShadIconType::None;
    options.hasChevron = d->_isChevronVisible || isEditing;
    options.trailingIcon = isEditing && !d->_isChevronVisible && !d->_isCalendarIconVisible ? ShadIconType::Calendar : ShadIconType::ChevronDown;
    options.hoverProgress = isEditing ? 0.0 : d->_hoverTransition->value();
    options.showFocusRing = isEditing ? d->_editor->hasFocus() : hasFocus() && d->_isFocusVisible;
    QPainter painter(this);
    ShadPickerTrigger::paint(&painter, this, options);
}
