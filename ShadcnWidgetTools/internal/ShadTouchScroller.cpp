#include "ShadTouchScroller.h"

#include <QAbstractItemView>
#include <QAbstractScrollArea>
#include <QAbstractSlider>
#include <QApplication>
#include <QCoreApplication>
#include <QEvent>
#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPoint>
#include <QRectF>
#include <QScrollArea>
#include <QScrollBar>
#include <QScrollEvent>
#include <QScrollPrepareEvent>
#include <QScroller>
#include <QScrollerProperties>
#include <QSplitterHandle>
#include <QTextEdit>
#include <QVariant>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtMath>

#include <initializer_list>

#include "ShadTheme.h"

namespace
{
    constexpr char kDragConsumerProperty[] = "shadTouchDragConsumer";
    // 两个方向位移之比低于该值时只沿主方向滚动
    constexpr qreal kAxisLockThreshold = 0.5;
} // namespace

ShadTouchScroller::ShadTouchScroller(QObject* parent)
    : QObject(parent)
{
    _clock.start();
    parent->installEventFilter(this);
}

ShadTouchScroller::~ShadTouchScroller()
{
}

ShadTouchScroller* ShadTouchScroller::instance()
{
    static QPointer<ShadTouchScroller> scroller;
    if (scroller.isNull() && QCoreApplication::instance() != nullptr)
    {
        scroller = new ShadTouchScroller(QCoreApplication::instance());
    }
    return scroller.data();
}

void ShadTouchScroller::install(QAbstractScrollArea* area, const UnitFunction& verticalUnit, const StateFunction& stateChanged)
{
#ifdef Q_OS_MACOS
    Q_UNUSED(area);
    Q_UNUSED(verticalUnit);
    Q_UNUSED(stateChanged);
#else
    ShadTouchScroller* self = instance();
    if (self == nullptr)
    {
        return;
    }
    Entry entry;
    entry.verticalUnit = verticalUnit;
    entry.stateChanged = stateChanged;
    self->_entries.insert(area, entry);
    connect(area, &QObject::destroyed, self, [self](QObject* object) { self->_entries.remove(object); });
#endif
}

void ShadTouchScroller::setDragConsumer(QWidget* widget, bool isConsumer)
{
    widget->setProperty(kDragConsumerProperty, isConsumer);
}

bool ShadTouchScroller::isDragConsumer(const QWidget* widget)
{
    return qobject_cast<const QAbstractSlider*>(widget) != nullptr || qobject_cast<const QSplitterHandle*>(widget) != nullptr || widget->property(kDragConsumerProperty).toBool();
}

bool ShadTouchScroller::isMirrored(const QAbstractScrollArea* area)
{
    if (area->layoutDirection() != Qt::RightToLeft)
    {
        return false;
    }
    return qobject_cast<const QScrollArea*>(area) != nullptr || qobject_cast<const QAbstractItemView*>(area) != nullptr || qobject_cast<const QPlainTextEdit*>(area) != nullptr || qobject_cast<const QTextEdit*>(area) != nullptr;
}

bool ShadTouchScroller::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type())
    {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick:
        case QEvent::MouseMove:
        case QEvent::MouseButtonRelease:
        {
            const QMouseEvent* mouseEvent = static_cast<QMouseEvent*>(event);
            if (!watched->isWidgetType() || mouseEvent->source() == Qt::MouseEventNotSynthesized)
            {
                return false;
            }
            if (event->type() == QEvent::MouseMove)
            {
                return handleMove(mouseEvent);
            }
            if (event->type() == QEvent::MouseButtonRelease)
            {
                return handleRelease(mouseEvent);
            }
            return handlePress(static_cast<QWidget*>(watched), mouseEvent);
        }
        case QEvent::ScrollPrepare:
            return handlePrepare(watched, static_cast<QScrollPrepareEvent*>(event));
        case QEvent::Scroll:
            return handleScroll(watched, static_cast<QScrollEvent*>(event));
        default:
            return false;
    }
}

bool ShadTouchScroller::handlePress(QWidget* widget, const QMouseEvent* event)
{
    // 同一次按下传递到了父组件
    if (_isPressed && event->timestamp() == _pressTimestamp && !_pressWidget.isNull() && widget->isAncestorOf(_pressWidget))
    {
        return false;
    }
    reset();
    if (event->button() != Qt::LeftButton || !shadTheme->isTouchScrollEnabled())
    {
        return false;
    }
    findAreas(widget);
    if (_verticalArea.isNull() && _horizontalArea.isNull())
    {
        return false;
    }
    _isPressed = true;
    _pressWidget = widget;
    _pressPos = event->globalPosition();
    _pressTimestamp = event->timestamp();
    for (QAbstractScrollArea* area : {_verticalArea.data(), _horizontalArea.data()})
    {
        if (area != nullptr && scrollerOf(area)->state() == QScroller::Scrolling)
        {
            stopScroller(area);
            _isCaught = true;
        }
    }
    sendInput(_verticalArea, QScroller::InputPress, _pressPos);
    if (_horizontalArea != _verticalArea)
    {
        sendInput(_horizontalArea, QScroller::InputPress, _pressPos);
    }
    return _isCaught;
}

bool ShadTouchScroller::handleMove(const QMouseEvent* event)
{
    if (!_isPressed)
    {
        return false;
    }
    const QPointF position = event->globalPosition();
    if (!_isDecided)
    {
        const QPointF delta = position - _pressPos;
        const bool isVertical = qAbs(delta.y()) >= qAbs(delta.x());
        const qreal distance = isVertical ? delta.y() : delta.x();
        if (qAbs(distance) < QApplication::startDragDistance())
        {
            return true;
        }
        _isDecided = true;
        _activeArea = isVertical ? _verticalArea : _horizontalArea;
        const QPointer<QAbstractScrollArea> otherArea = isVertical ? _horizontalArea : _verticalArea;
        if (otherArea != _activeArea)
        {
            stopScroller(otherArea);
        }
        if (!_activeArea.isNull())
        {
            // 扣除判定方向用掉的距离，避免内容跳动
            const qreal step = distance > 0.0 ? 1.0 : -1.0;
            _startOffset = delta - (isVertical ? QPointF(0.0, step) : QPointF(step, 0.0));
            cancelPress();
        }
    }
    if (_activeArea.isNull())
    {
        return _isCaught;
    }
    sendInput(_activeArea, QScroller::InputMove, position - _startOffset);
    return true;
}

bool ShadTouchScroller::handleRelease(const QMouseEvent* event)
{
    if (!_isPressed)
    {
        return false;
    }
    const bool isConsumed = _isCaught || !_activeArea.isNull();
    if (!_activeArea.isNull())
    {
        const QPointer<QAbstractScrollArea> area = _activeArea;
        _activeArea.clear();
        _verticalArea.clear();
        _horizontalArea.clear();
        sendInput(area, QScroller::InputRelease, event->globalPosition() - _startOffset);
    }
    reset();
    return isConsumed;
}

bool ShadTouchScroller::handlePrepare(QObject* watched, QScrollPrepareEvent* event)
{
    QAbstractScrollArea* area = _isForwarding ? nullptr : areaOfViewport(watched);
    if (area == nullptr)
    {
        return false;
    }
    _isForwarding = true;
    QCoreApplication::sendEvent(watched, event);
    _isForwarding = false;
    if (!event->isAccepted())
    {
        return true;
    }
    const QScrollBar* horizontalBar = area->horizontalScrollBar();
    const QScrollBar* verticalBar = area->verticalScrollBar();
    const qreal unit = verticalUnit(area);
    const int left = isMirrored(area) ? horizontalBar->maximum() - horizontalBar->value() : horizontalBar->value() - horizontalBar->minimum();
    event->setContentPosRange(QRectF(0.0, 0.0, horizontalBar->maximum() - horizontalBar->minimum(), (verticalBar->maximum() - verticalBar->minimum()) * unit));
    event->setContentPos(QPointF(left, (verticalBar->value() - verticalBar->minimum()) * unit));
    return true;
}

bool ShadTouchScroller::handleScroll(QObject* watched, const QScrollEvent* event)
{
    QAbstractScrollArea* area = areaOfViewport(watched);
    if (area == nullptr)
    {
        return false;
    }
    QScrollBar* horizontalBar = area->horizontalScrollBar();
    QScrollBar* verticalBar = area->verticalScrollBar();
    const QPointF position = event->contentPos();
    const int left = qRound(position.x());
    horizontalBar->setValue(isMirrored(area) ? horizontalBar->maximum() - left : horizontalBar->minimum() + left);
    verticalBar->setValue(verticalBar->minimum() + qRound(position.y() / verticalUnit(area)));
    return true;
}

void ShadTouchScroller::findAreas(QWidget* widget)
{
    const QWidget* child = nullptr;
    for (QWidget* current = widget; current != nullptr; current = current->parentWidget())
    {
        if (isDragConsumer(current))
        {
            return;
        }
        QAbstractScrollArea* area = _entries.contains(current) ? qobject_cast<QAbstractScrollArea*>(current) : nullptr;
        if (area != nullptr && child == area->viewport())
        {
            if (_verticalArea.isNull() && area->verticalScrollBar()->maximum() > area->verticalScrollBar()->minimum())
            {
                _verticalArea = area;
            }
            if (_horizontalArea.isNull() && area->horizontalScrollBar()->maximum() > area->horizontalScrollBar()->minimum())
            {
                _horizontalArea = area;
            }
        }
        if (current->isWindow())
        {
            return;
        }
        child = current;
    }
}

QAbstractScrollArea* ShadTouchScroller::areaOfViewport(QObject* watched) const
{
    QAbstractScrollArea* area = qobject_cast<QAbstractScrollArea*>(watched->parent());
    return area != nullptr && area->viewport() == watched && _entries.contains(area) ? area : nullptr;
}

QScroller* ShadTouchScroller::scrollerOf(QAbstractScrollArea* area)
{
    QScroller* scroller = QScroller::scroller(area->viewport());
    Entry& entry = _entries[area];
    if (entry.scroller == scroller)
    {
        return scroller;
    }
    entry.scroller = scroller;
    QScrollerProperties properties = scroller->scrollerProperties();
    properties.setScrollMetric(QScrollerProperties::DragStartDistance, 0.0);
    properties.setScrollMetric(QScrollerProperties::AxisLockThreshold, kAxisLockThreshold);
    properties.setScrollMetric(QScrollerProperties::HorizontalOvershootPolicy, QVariant::fromValue(QScrollerProperties::OvershootAlwaysOff));
    properties.setScrollMetric(QScrollerProperties::VerticalOvershootPolicy, QVariant::fromValue(QScrollerProperties::OvershootAlwaysOff));
    scroller->setScrollerProperties(properties);
    if (entry.stateChanged)
    {
        connect(scroller, &QScroller::stateChanged, area, [stateChanged = entry.stateChanged](QScroller::State state) { stateChanged(state == QScroller::Dragging || state == QScroller::Scrolling); });
    }
    return scroller;
}

void ShadTouchScroller::sendInput(QAbstractScrollArea* area, int input, const QPointF& globalPos)
{
    if (area != nullptr)
    {
        scrollerOf(area)->handleInput(static_cast<QScroller::Input>(input), area->viewport()->mapFromGlobal(globalPos), _clock.elapsed());
    }
}

void ShadTouchScroller::stopScroller(QAbstractScrollArea* area)
{
    if (area != nullptr)
    {
        scrollerOf(area)->stop();
    }
}

void ShadTouchScroller::cancelPress()
{
    if (_isCaught || _pressWidget.isNull())
    {
        return;
    }
    const QPointF outside(-QWIDGETSIZE_MAX, -QWIDGETSIZE_MAX);
    QMouseEvent release(QEvent::MouseButtonRelease, outside, outside, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(_pressWidget, &release);
}

void ShadTouchScroller::reset()
{
    stopScroller(_verticalArea);
    stopScroller(_horizontalArea);
    _verticalArea.clear();
    _horizontalArea.clear();
    _activeArea.clear();
    _pressWidget.clear();
    _startOffset = QPointF();
    _isPressed = false;
    _isDecided = false;
    _isCaught = false;
}

qreal ShadTouchScroller::verticalUnit(const QAbstractScrollArea* area) const
{
    const Entry entry = _entries.value(area);
    if (entry.verticalUnit)
    {
        return qMax<qreal>(1.0, entry.verticalUnit());
    }
    if (qobject_cast<const QPlainTextEdit*>(area) != nullptr)
    {
        return qMax<qreal>(1.0, QFontMetricsF(area->font()).lineSpacing());
    }
    return 1.0;
}
