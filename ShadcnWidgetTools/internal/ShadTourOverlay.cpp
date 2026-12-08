#include "ShadTourOverlay.h"

#include <QColor>
#include <QContextMenuEvent>
#include <QEasingCurve>
#include <QEvent>
#include <QMetaObject>
#include <QMouseEvent>
#include <QObject>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPoint>
#include <QPointF>
#include <QResizeEvent>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QWheelEvent>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include <utility>

#include "ShadFrameAnimation.h"
#include "ShadPlacement.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"
#include "ShadTourCard.h"
#include "ShadWindowCorner.h"

namespace
{
    constexpr qreal kOverlayAlpha = 0.5;
    constexpr int kMoveDurationMs = 200;
    constexpr int kCardOffset = 12;
    constexpr int kEdgeMargin = 8;

    qreal interpolate(qreal from, qreal to, qreal progress)
    {
        return from + (to - from) * progress;
    }
} // namespace

ShadTourOverlay::ShadTourOverlay(QWidget* window)
    : QWidget(window), _window(window)
{
    setAttribute(Qt::WA_NoSystemBackground);
    setFocusPolicy(Qt::NoFocus);
    _card = new ShadTourCard(this);
    _card->installEventFilter(this);
    _animation = new ShadFrameAnimation(this);
    _animation->setDuration(kMoveDurationMs);
    _animation->setStartValue(0.0);
    _animation->setEndValue(1.0);
    _animation->setEasingCurve(QEasingCurve::OutCubic);
    connect(_animation, &ShadFrameAnimation::valueChanged, this, [this](qreal progress)
    {
        _progress = progress;
        update();
    });
    connect(shadTheme, &ShadTheme::themeChanged, this, [this]() { update(); });
    setGeometry(window->rect());
    window->installEventFilter(this);
}

ShadTourOverlay::~ShadTourOverlay()
{
    unwatchTarget();
}

ShadTourCard* ShadTourOverlay::card() const
{
    return _card;
}

void ShadTourOverlay::setMaskVisible(bool visible)
{
    _isMaskVisible = visible;
    update();
}

void ShadTourOverlay::setSpotlightPadding(int padding)
{
    _padding = padding;
    updateTarget(false);
}

void ShadTourOverlay::setTarget(QWidget* target, ShadPlacementType::Side side, ShadPlacementType::Align align, bool animated)
{
    _target = target;
    _side = side;
    _align = align;
    watchTarget();
    updateTarget(animated);
}

void ShadTourOverlay::bringToFront()
{
    raise();
    for (ShadWindowCorner* corner : _window->findChildren<ShadWindowCorner*>(QString(), Qt::FindDirectChildrenOnly))
    {
        corner->raise();
    }
}

void ShadTourOverlay::setCurrent(bool current)
{
    if (_isCurrent == current)
    {
        return;
    }
    _isCurrent = current;
    if (current)
    {
        _card->show();
        return;
    }
    ShadStyleHelper::clearFocusWithin(this);
    _card->hide();
    _animation->stop();
    unwatchTarget();
    _target = nullptr;
    _hasTarget = false;
    _anchorRect = QRect();
    _fromRect = QRectF();
    _toRect = QRectF();
    _progress = 1.0;
    update();
}

bool ShadTourOverlay::eventFilter(QObject* watched, QEvent* event)
{
    const QEvent::Type type = event->type();
    if (watched == _window)
    {
        if (type == QEvent::Resize)
        {
            setGeometry(_window->rect());
        }
        else if (type == QEvent::Hide && !event->spontaneous())
        {
            Q_EMIT windowHidden();
        }
        else if (type == QEvent::Move)
        {
            layoutCard();
        }
        else if (type == QEvent::ChildAdded)
        {
            QMetaObject::invokeMethod(this, [this]() { bringToFront(); }, Qt::QueuedConnection);
        }
    }
    else if (watched == _card)
    {
        if (type == QEvent::LayoutRequest)
        {
            QMetaObject::invokeMethod(this, [this]() { layoutCard(); }, Qt::QueuedConnection);
        }
    }
    else if (type == QEvent::Move || type == QEvent::Resize || type == QEvent::Show || type == QEvent::Hide)
    {
        updateTarget(false);
    }
    return QWidget::eventFilter(watched, event);
}

bool ShadTourOverlay::event(QEvent* event)
{
    if (event->type() == QEvent::LayoutDirectionChange)
    {
        layoutCard();
    }
    return QWidget::event(event);
}

void ShadTourOverlay::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    layoutCard();
}

void ShadTourOverlay::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    if (!_isMaskVisible)
    {
        return;
    }
    QPainterPath path;
    path.addRect(QRectF(rect()));
    const QRectF hole = spotlightRect();
    if (!hole.isEmpty())
    {
        path.addPath(ShadStyleHelper::roundedRectPath(hole, shadTheme->getRadius(ShadThemeType::Medium)));
    }
    path.setFillRule(Qt::OddEvenFill);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillPath(path, QColor(0, 0, 0, qRound(255 * kOverlayAlpha)));
}

void ShadTourOverlay::mousePressEvent(QMouseEvent* event)
{
    event->accept();
    const QRect cardRect = _card->cardRect().translated(_card->pos());
    if (!_isCurrent || !cardRect.contains(event->position().toPoint()))
    {
        Q_EMIT maskPressed();
    }
}

void ShadTourOverlay::mouseReleaseEvent(QMouseEvent* event)
{
    event->accept();
}

void ShadTourOverlay::mouseDoubleClickEvent(QMouseEvent* event)
{
    event->accept();
}

void ShadTourOverlay::mouseMoveEvent(QMouseEvent* event)
{
    event->accept();
}

void ShadTourOverlay::wheelEvent(QWheelEvent* event)
{
    event->accept();
}

void ShadTourOverlay::contextMenuEvent(QContextMenuEvent* event)
{
    event->accept();
}

void ShadTourOverlay::watchTarget()
{
    unwatchTarget();
    if (_target.isNull() || _target->window() != _window)
    {
        return;
    }
    for (QWidget* widget = _target.data(); widget != nullptr && widget != _window; widget = widget->parentWidget())
    {
        widget->installEventFilter(this);
        _watchedWidgets.append(widget);
    }
    _targetConnection = connect(_target.data(), &QObject::destroyed, this, [this]() { updateTarget(false); }, Qt::QueuedConnection);
}

void ShadTourOverlay::unwatchTarget()
{
    for (const QPointer<QWidget>& widget : std::as_const(_watchedWidgets))
    {
        if (!widget.isNull())
        {
            widget->removeEventFilter(this);
        }
    }
    _watchedWidgets.clear();
    disconnect(_targetConnection);
}

void ShadTourOverlay::updateTarget(bool animated)
{
    QWidget* target = _target.data();
    _hasTarget = target != nullptr && target->isVisible() && target->window() == _window;
    const QRectF current = spotlightRect();
    QRectF next;
    if (_hasTarget)
    {
        const QRect targetRect(target->mapTo(_window, QPoint(0, 0)), target->size());
        _anchorRect = targetRect.adjusted(-_padding, -_padding, _padding, _padding);
        next = QRectF(_anchorRect);
    }
    else
    {
        _anchorRect = QRect();
        next = QRectF(current.center(), QSizeF(0.0, 0.0));
    }
    _toRect = next;
    if (animated)
    {
        _fromRect = current.isEmpty() ? QRectF(next.center(), QSizeF(0.0, 0.0)) : current;
        _progress = 0.0;
        _animation->start();
    }
    else if (!_animation->isRunning())
    {
        _fromRect = next;
        _progress = 1.0;
    }
    layoutCard();
    update();
}

void ShadTourOverlay::layoutCard()
{
    const QSize size = _card->cardSize();
    QRect cardRect(QPoint(0, 0), size);
    if (_hasTarget)
    {
        const QRect anchor(mapToGlobal(_anchorRect.topLeft()), _anchorRect.size());
        const ShadPlacement::Result placement = ShadPlacement::place(anchor, size, _side, _align, kCardOffset, layoutDirection());
        cardRect.moveTopLeft(mapFromGlobal(placement.rect.topLeft()));
    }
    else
    {
        cardRect.moveCenter(rect().center());
    }
    cardRect.moveLeft(qBound(kEdgeMargin, cardRect.left(), qMax(kEdgeMargin, width() - kEdgeMargin - size.width())));
    cardRect.moveTop(qBound(kEdgeMargin, cardRect.top(), qMax(kEdgeMargin, height() - kEdgeMargin - size.height())));
    const int margin = ShadTourCard::kShadowMargin;
    _card->setGeometry(cardRect.adjusted(-margin, -margin, margin, margin));
}

QRectF ShadTourOverlay::spotlightRect() const
{
    if (_progress >= 1.0)
    {
        return _toRect;
    }
    const qreal left = interpolate(_fromRect.left(), _toRect.left(), _progress);
    const qreal top = interpolate(_fromRect.top(), _toRect.top(), _progress);
    const qreal holeWidth = interpolate(_fromRect.width(), _toRect.width(), _progress);
    const qreal holeHeight = interpolate(_fromRect.height(), _toRect.height(), _progress);
    return QRectF(left, top, holeWidth, holeHeight);
}
