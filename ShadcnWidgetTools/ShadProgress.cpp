#include "ShadProgress.h"

#include <QColor>
#include <QEasingCurve>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QHideEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRectF>
#include <QShowEvent>
#include <QSizePolicy>
#include <QtGlobal>

#include "ShadProgressPrivate.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"
#include "ShadTransition.h"

namespace
{
    // 轨道粗细，对应 h-2 rounded-full
    constexpr int kTrackThickness = 8;
    constexpr int kDefaultLength = 200;
    constexpr int kRapidChangeIntervalMs = 100;
    // 对应 gap-2
    constexpr int kTextGap = 8;
    constexpr qreal kBusySegment = 0.4;
} // namespace

ShadProgress::ShadProgress(QWidget* parent)
    : QWidget(parent), d_ptr(new ShadProgressPrivate())
{
    Q_D(ShadProgress);
    d->q_ptr = this;
    d->_valueTransition = new ShadTransition(this);
    d->_valueTransition->setScaledByDistance(false);
    d->_valueTransition->setEasingCurve(QEasingCurve(QEasingCurve::OutCubic));
    d->_valueTransition->setRapidChangeInterval(kRapidChangeIntervalMs);
    ShadStyleHelper::applyFont(this, 14, QFont::Normal);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    // 切换方向时据此判断能否自动调换尺寸策略
    setAttribute(Qt::WA_WState_OwnSizePolicy, false);
    connect(shadTheme, &ShadTheme::themeChanged, this, [this]() { update(); });
}

ShadProgress::~ShadProgress()
{
}

void ShadProgress::setValue(int value)
{
    Q_D(ShadProgress);
    value = qBound(d->_minimum, value, d->_maximum);
    if (d->_value == value)
    {
        return;
    }
    d->_value = value;
    d->_valueTransition->animateTo(d->ratio());
    update();
    Q_EMIT valueChanged(value);
}

int ShadProgress::getValue() const
{
    Q_D(const ShadProgress);
    return d->_value;
}

void ShadProgress::setRange(int minimum, int maximum)
{
    Q_D(ShadProgress);
    maximum = qMax(minimum, maximum);
    if (d->_minimum == minimum && d->_maximum == maximum)
    {
        return;
    }
    d->_minimum = minimum;
    d->_maximum = maximum;
    const int value = qBound(minimum, d->_value, maximum);
    const bool isValueChanged = value != d->_value;
    d->_value = value;
    d->_valueTransition->animateTo(d->ratio());
    d->updateBusyAnimation(isVisible());
    updateGeometry();
    update();
    if (isValueChanged)
    {
        Q_EMIT valueChanged(value);
    }
}

void ShadProgress::setMinimum(int minimum)
{
    Q_D(ShadProgress);
    setRange(minimum, qMax(minimum, d->_maximum));
}

int ShadProgress::getMinimum() const
{
    Q_D(const ShadProgress);
    return d->_minimum;
}

void ShadProgress::setMaximum(int maximum)
{
    Q_D(ShadProgress);
    setRange(qMin(d->_minimum, maximum), maximum);
}

int ShadProgress::getMaximum() const
{
    Q_D(const ShadProgress);
    return d->_maximum;
}

void ShadProgress::setIndeterminate(bool indeterminate)
{
    Q_D(ShadProgress);
    if (d->_isIndeterminate == indeterminate)
    {
        return;
    }
    d->_isIndeterminate = indeterminate;
    d->updateBusyAnimation(isVisible());
    update();
}

bool ShadProgress::isIndeterminate() const
{
    Q_D(const ShadProgress);
    return d->_isIndeterminate;
}

void ShadProgress::setTextVisible(bool visible)
{
    Q_D(ShadProgress);
    if (d->_isTextVisible == visible)
    {
        return;
    }
    d->_isTextVisible = visible;
    updateGeometry();
    update();
}

bool ShadProgress::isTextVisible() const
{
    Q_D(const ShadProgress);
    return d->_isTextVisible;
}

void ShadProgress::setFormat(const QString& format)
{
    Q_D(ShadProgress);
    if (d->_format == format)
    {
        return;
    }
    d->_format = format;
    updateGeometry();
    update();
}

QString ShadProgress::getFormat() const
{
    Q_D(const ShadProgress);
    return d->_format;
}

QString ShadProgress::getText() const
{
    Q_D(const ShadProgress);
    return d->isBusy() ? QString() : d->formatText(d->_value);
}

void ShadProgress::setOrientation(Qt::Orientation orientation)
{
    Q_D(ShadProgress);
    if (d->_orientation == orientation)
    {
        return;
    }
    d->_orientation = orientation;
    if (!testAttribute(Qt::WA_WState_OwnSizePolicy))
    {
        const bool isHorizontal = orientation == Qt::Horizontal;
        setSizePolicy(isHorizontal ? QSizePolicy::Expanding : QSizePolicy::Fixed, isHorizontal ? QSizePolicy::Fixed : QSizePolicy::Expanding);
        setAttribute(Qt::WA_WState_OwnSizePolicy, false);
    }
    updateGeometry();
    update();
}

Qt::Orientation ShadProgress::getOrientation() const
{
    Q_D(const ShadProgress);
    return d->_orientation;
}

void ShadProgress::setInvertedAppearance(bool inverted)
{
    Q_D(ShadProgress);
    if (d->_isInvertedAppearance == inverted)
    {
        return;
    }
    d->_isInvertedAppearance = inverted;
    update();
}

bool ShadProgress::isInvertedAppearance() const
{
    Q_D(const ShadProgress);
    return d->_isInvertedAppearance;
}

QSize ShadProgress::sizeHint() const
{
    Q_D(const ShadProgress);
    if (d->_orientation == Qt::Horizontal)
    {
        return QSize(kDefaultLength, d->_isTextVisible ? qMax(kTrackThickness, QFontMetrics(font()).height()) : kTrackThickness);
    }
    return QSize(d->_isTextVisible ? qMax(kTrackThickness, d->reservedTextWidth()) : kTrackThickness, kDefaultLength);
}

QSize ShadProgress::minimumSizeHint() const
{
    Q_D(const ShadProgress);
    if (d->_orientation == Qt::Horizontal)
    {
        const int textWidth = d->_isTextVisible ? d->reservedTextWidth() + kTextGap : 0;
        return QSize(kTrackThickness + textWidth, sizeHint().height());
    }
    const int textHeight = d->_isTextVisible ? QFontMetrics(font()).height() + kTextGap : 0;
    return QSize(sizeHint().width(), kTrackThickness + textHeight);
}

void ShadProgress::showEvent(QShowEvent* event)
{
    Q_D(ShadProgress);
    QWidget::showEvent(event);
    d->updateBusyAnimation(true);
}

void ShadProgress::hideEvent(QHideEvent* event)
{
    Q_D(ShadProgress);
    QWidget::hideEvent(event);
    d->updateBusyAnimation(false);
}

void ShadProgress::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::FontChange)
    {
        updateGeometry();
    }
    QWidget::changeEvent(event);
}

void ShadProgress::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    Q_D(ShadProgress);
    using namespace ShadStyleHelper;
    const bool isHorizontal = d->_orientation == Qt::Horizontal;
    const bool isBusy = d->isBusy();
    const QRectF bounds(rect());
    const qreal radius = kTrackThickness / 2.0;
    const QColor primary = shadTheme->getColor(ShadThemeType::Primary);

    QRectF trackRect;
    QRectF textRect;
    if (isHorizontal)
    {
        const int textWidth = d->_isTextVisible ? d->reservedTextWidth() + kTextGap : 0;
        trackRect = QRectF(0, (height() - kTrackThickness) / 2, qMax(0, width() - textWidth), kTrackThickness);
        textRect = QRectF(trackRect.right() + kTextGap, 0, qMax(0, textWidth - kTextGap), height());
    }
    else
    {
        const int textHeight = d->_isTextVisible ? QFontMetrics(font()).height() + kTextGap : 0;
        trackRect = QRectF((width() - kTrackThickness) / 2, 0, kTrackThickness, qMax(0, height() - textHeight));
        textRect = QRectF(0, trackRect.bottom() + kTextGap, width(), qMax(0, textHeight - kTextGap));
    }
    const QRectF visualTrackRect = visualRect(layoutDirection(), bounds, trackRect);

    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    painter.setOpacity(isEnabled() ? 1.0 : kDisabledOpacity);

    // bg-primary/20 轨道，指示条 bg-primary，被圆角轨道裁剪（overflow-hidden）
    fillRoundedRect(&painter, visualTrackRect, radius, withAlpha(primary, 0.2));
    if (d->_isTextVisible && !isBusy)
    {
        const Qt::Alignment alignment = isHorizontal ? visualAlignment(layoutDirection(), Qt::AlignRight | Qt::AlignVCenter) : Qt::Alignment(Qt::AlignHCenter | Qt::AlignTop);
        painter.setFont(font());
        painter.setPen(shadTheme->getColor(ShadThemeType::Foreground));
        painter.drawText(visualRect(layoutDirection(), bounds, textRect), alignment, d->formatText(d->_value));
    }

    qreal from = 0.0;
    qreal to = qBound<qreal>(0.0, d->_valueTransition->value(), 1.0);
    if (isBusy)
    {
        const qreal start = -kBusySegment + (1.0 + kBusySegment) * d->_busyProgress;
        from = qMax<qreal>(0.0, start);
        to = qMin<qreal>(1.0, start + kBusySegment);
    }
    if (to <= from)
    {
        return;
    }
    if (d->_isInvertedAppearance)
    {
        const qreal invertedFrom = 1.0 - to;
        to = 1.0 - from;
        from = invertedFrom;
    }
    QPainterPath trackPath;
    trackPath.addRoundedRect(visualTrackRect, radius, radius);
    painter.setClipPath(trackPath);
    if (isHorizontal)
    {
        // RTL 时从右侧开始填充
        const QRectF indicatorRect(trackRect.left() + trackRect.width() * from, trackRect.top(), trackRect.width() * (to - from), trackRect.height());
        painter.fillRect(visualRect(layoutDirection(), bounds, indicatorRect), primary);
    }
    else
    {
        painter.fillRect(QRectF(visualTrackRect.left(), visualTrackRect.bottom() - visualTrackRect.height() * to, visualTrackRect.width(), visualTrackRect.height() * (to - from)), primary);
    }
}
