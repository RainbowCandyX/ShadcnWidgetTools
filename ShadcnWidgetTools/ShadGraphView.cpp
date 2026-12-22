#include "ShadGraphView.h"

#include <QApplication>
#include <QEasingCurve>
#include <QEvent>
#include <QFocusEvent>
#include <QHash>
#include <QHelpEvent>
#include <QHideEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QNativeGestureEvent>
#include <QObject>
#include <QPaintEvent>
#include <QPainter>
#include <QPoint>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QResizeEvent>
#include <QShowEvent>
#include <QTimer>
#include <QVariant>
#include <QVariantAnimation>
#include <QWheelEvent>
#include <QtCore/qnamespace.h>

#include <cmath>
#include <initializer_list>
#include <utility>

#include "ShadButton.h"
#include "ShadButtonGroup.h"
#include "ShadGraphEdge.h"
#include "ShadGraphNode.h"
#include "ShadGraphViewPrivate.h"
#include "ShadIconType.h"
#include "ShadTheme.h"
#include "ShadTooltip.h"
#include "ShadTouchScroller.h"

namespace
{
    constexpr int kHintWidth = 480;
    constexpr int kHintHeight = 360;
    constexpr int kMinimumHintWidth = 160;
    constexpr int kMinimumHintHeight = 120;
    constexpr qreal kWheelPixelScale = 200.0;
    constexpr qreal kWheelAngleScale = 480.0;
    constexpr qreal kMinimumGestureFactor = 0.1;
} // namespace

ShadGraphView::ShadGraphView(QWidget* parent)
    : QWidget(parent), d_ptr(new ShadGraphViewPrivate())
{
    Q_D(ShadGraphView);
    d->q_ptr = this;
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    d->_animation = new QVariantAnimation(this);
    d->_animation->setDuration(ShadGraphViewPrivate::kTransitionMs);
    d->_animation->setEasingCurve(QEasingCurve::OutCubic);
    d->_animation->setStartValue(0.0);
    d->_animation->setEndValue(1.0);
    d->_flowTimer = new QTimer(this);
    d->_flowTimer->setInterval(ShadGraphViewPrivate::kFlowIntervalMs);
    d->_controls = new ShadButtonGroup(Qt::Horizontal, this);
    d->_fitButton = new ShadButton(this);
    d->_relayoutButton = new ShadButton(this);
    d->_zoomOutButton = new ShadButton(this);
    d->_zoomInButton = new ShadButton(this);
    d->_fitButton->setShadIcon(ShadIconType::Maximize);
    d->_relayoutButton->setShadIcon(ShadIconType::RefreshCw);
    d->_zoomOutButton->setShadIcon(ShadIconType::Minus);
    d->_zoomInButton->setShadIcon(ShadIconType::Plus);
    for (ShadButton* button : {d->_fitButton, d->_relayoutButton, d->_zoomOutButton, d->_zoomInButton})
    {
        button->setVariant(ShadButtonType::Outline);
        button->setButtonSize(ShadButtonType::IconSmall);
        d->_controls->addWidget(button);
        ShadTooltip::setSide(button, ShadPlacementType::Top);
    }
    connect(d->_fitButton, &ShadButton::clicked, this, &ShadGraphView::fitToView);
    connect(d->_relayoutButton, &ShadButton::clicked, this, &ShadGraphView::relayout);
    connect(d->_zoomOutButton, &ShadButton::clicked, this, &ShadGraphView::zoomOut);
    connect(d->_zoomInButton, &ShadButton::clicked, this, &ShadGraphView::zoomIn);
    connect(d->_animation, &QVariantAnimation::valueChanged, this, [d](const QVariant& value) { d->applyAnimation(value.toReal()); });
    connect(d->_flowTimer, &QTimer::timeout, this, [this, d]()
    {
        d->_dashOffset = std::fmod(d->_dashOffset - ShadGraphViewPrivate::kFlowStep, ShadGraphViewPrivate::kFlowDash + ShadGraphViewPrivate::kFlowGap);
        update();
    });
    connect(shadTheme, &ShadTheme::reducedMotionChanged, this, [d]() { d->updateFlowTimer(); });
    connect(shadTheme, &ShadTheme::themeChanged, this, [this]() { update(); });
    ShadTouchScroller::setDragConsumer(this);
    d->retranslate();
    d->updateControls();
}

ShadGraphView::~ShadGraphView()
{
    Q_D(ShadGraphView);
    d->_animation->stop();
    d->_flowTimer->stop();
    QObject::disconnect(d->_animation, nullptr, this, nullptr);
    QObject::disconnect(d->_flowTimer, nullptr, this, nullptr);
    for (ShadGraphNode* node : std::as_const(d->_nodes))
    {
        QObject::disconnect(node, nullptr, this, nullptr);
    }
    for (ShadGraphEdge* edge : std::as_const(d->_edges))
    {
        QObject::disconnect(edge, nullptr, this, nullptr);
    }
}

ShadGraphNode* ShadGraphView::addNode(const QString& id, const QString& label)
{
    Q_D(ShadGraphView);
    if (ShadGraphNode* existing = d->_nodeIndex.value(id))
    {
        if (!label.isEmpty())
        {
            existing->setLabel(label);
        }
        return existing;
    }
    ShadGraphNode* node = new ShadGraphNode(id, this);
    node->_label = label;
    d->_nodes.append(node);
    d->_nodeIndex.insert(id, node);
    connect(node, &ShadGraphNode::changed, this, [d]() { d->refresh(); });
    connect(node, &QObject::destroyed, this, [d, node]()
    {
        d->forgetNode(node);
        d->refresh();
    });
    d->requestLayout();
    return node;
}

ShadGraphEdge* ShadGraphView::addEdge(const QString& sourceId, const QString& targetId)
{
    Q_D(ShadGraphView);
    if (sourceId == targetId)
    {
        return nullptr;
    }
    const QString key = ShadGraphViewPrivate::edgeKey(sourceId, targetId);
    if (ShadGraphEdge* existing = d->_edgeIndex.value(key))
    {
        return existing;
    }
    addNode(sourceId);
    addNode(targetId);
    ShadGraphEdge* edge = new ShadGraphEdge(sourceId, targetId, this);
    d->_edges.append(edge);
    d->_edgeIndex.insert(key, edge);
    connect(edge, &ShadGraphEdge::changed, this, [d]() { d->refresh(); });
    connect(edge, &QObject::destroyed, this, [d, edge]()
    {
        d->forgetEdge(edge);
        d->refresh();
    });
    d->requestLayout();
    return edge;
}

void ShadGraphView::removeNode(const QString& id)
{
    Q_D(ShadGraphView);
    ShadGraphNode* node = d->_nodeIndex.value(id);
    if (node == nullptr)
    {
        return;
    }
    const QList<ShadGraphEdge*> edges = d->_edges;
    for (ShadGraphEdge* edge : edges)
    {
        if (edge->getSourceId() == id || edge->getTargetId() == id)
        {
            d->destroyEdge(edge);
        }
    }
    QObject::disconnect(node, nullptr, this, nullptr);
    d->forgetNode(node);
    node->deleteLater();
    if (d->_focusNode == id)
    {
        d->_focusNode.clear();
    }
    d->requestLayout();
    if (d->_selectedNode == id)
    {
        setSelectedNode(QString());
    }
}

void ShadGraphView::removeEdge(const QString& sourceId, const QString& targetId)
{
    Q_D(ShadGraphView);
    ShadGraphEdge* edge = d->_edgeIndex.value(ShadGraphViewPrivate::edgeKey(sourceId, targetId));
    if (edge == nullptr)
    {
        return;
    }
    d->destroyEdge(edge);
    d->requestLayout();
}

void ShadGraphView::clear()
{
    Q_D(ShadGraphView);
    d->_animation->stop();
    const QList<ShadGraphEdge*> edges = d->_edges;
    for (ShadGraphEdge* edge : edges)
    {
        d->destroyEdge(edge);
    }
    const QList<ShadGraphNode*> nodes = d->_nodes;
    for (ShadGraphNode* node : nodes)
    {
        QObject::disconnect(node, nullptr, this, nullptr);
        node->deleteLater();
    }
    d->_nodes.clear();
    d->_nodeIndex.clear();
    d->_fromPositions.clear();
    d->_toPositions.clear();
    d->_focusNode.clear();
    d->_isLaidOut = false;
    d->refresh();
    setSelectedNode(QString());
}

ShadGraphNode* ShadGraphView::node(const QString& id) const
{
    Q_D(const ShadGraphView);
    return d->_nodeIndex.value(id);
}

ShadGraphEdge* ShadGraphView::edge(const QString& sourceId, const QString& targetId) const
{
    Q_D(const ShadGraphView);
    return d->_edgeIndex.value(ShadGraphViewPrivate::edgeKey(sourceId, targetId));
}

QList<ShadGraphNode*> ShadGraphView::nodes() const
{
    Q_D(const ShadGraphView);
    return d->_nodes;
}

QList<ShadGraphEdge*> ShadGraphView::edges() const
{
    Q_D(const ShadGraphView);
    return d->_edges;
}

void ShadGraphView::beginUpdate()
{
    Q_D(ShadGraphView);
    ++d->_updateDepth;
}

void ShadGraphView::endUpdate()
{
    Q_D(ShadGraphView);
    if (d->_updateDepth == 0)
    {
        return;
    }
    --d->_updateDepth;
    if (d->_updateDepth == 0)
    {
        d->flushLayout();
    }
}

void ShadGraphView::setLayoutMode(ShadGraphType::Layout mode)
{
    Q_D(ShadGraphView);
    if (d->_layoutMode == mode)
    {
        return;
    }
    d->_layoutMode = mode;
    d->relayoutAll();
}

ShadGraphType::Layout ShadGraphView::getLayoutMode() const
{
    Q_D(const ShadGraphView);
    return d->_layoutMode;
}

void ShadGraphView::setCenterNode(const QString& id)
{
    Q_D(ShadGraphView);
    if (d->_centerNode == id)
    {
        return;
    }
    d->_centerNode = id;
    if (d->_layoutMode == ShadGraphType::Radial || d->_layoutMode == ShadGraphType::Circular)
    {
        d->relayoutAll();
    }
}

QString ShadGraphView::getCenterNode() const
{
    Q_D(const ShadGraphView);
    return d->_centerNode;
}

void ShadGraphView::setHighlightedPath(const QStringList& nodeIds)
{
    Q_D(ShadGraphView);
    if (d->_highlightedPath == nodeIds)
    {
        return;
    }
    d->_highlightedPath = nodeIds;
    d->updateFlowTimer();
    d->refresh();
}

QStringList ShadGraphView::getHighlightedPath() const
{
    Q_D(const ShadGraphView);
    return d->_highlightedPath;
}

void ShadGraphView::setPathAnimated(bool animated)
{
    Q_D(ShadGraphView);
    if (d->_isPathAnimated == animated)
    {
        return;
    }
    d->_isPathAnimated = animated;
    d->updateFlowTimer();
    d->refresh();
}

bool ShadGraphView::isPathAnimated() const
{
    Q_D(const ShadGraphView);
    return d->_isPathAnimated;
}

void ShadGraphView::setSelectedNode(const QString& id)
{
    Q_D(ShadGraphView);
    if (d->_selectedNode == id)
    {
        return;
    }
    d->_selectedNode = id;
    d->refresh();
    Q_EMIT selectedNodeChanged(id);
}

QString ShadGraphView::getSelectedNode() const
{
    Q_D(const ShadGraphView);
    return d->_selectedNode;
}

void ShadGraphView::setZoom(qreal zoom)
{
    Q_D(ShadGraphView);
    d->finishAnimation();
    d->_isAutoFit = false;
    d->zoomAround(QPointF(width() / 2.0, height() / 2.0), zoom);
}

qreal ShadGraphView::getZoom() const
{
    Q_D(const ShadGraphView);
    return d->_zoom;
}

void ShadGraphView::setEdgeLabelsVisible(bool visible)
{
    Q_D(ShadGraphView);
    if (d->_isEdgeLabelsVisible == visible)
    {
        return;
    }
    d->_isEdgeLabelsVisible = visible;
    d->refresh();
}

bool ShadGraphView::isEdgeLabelsVisible() const
{
    Q_D(const ShadGraphView);
    return d->_isEdgeLabelsVisible;
}

void ShadGraphView::setControlsVisible(bool visible)
{
    Q_D(ShadGraphView);
    if (d->_isControlsVisible == visible)
    {
        return;
    }
    d->_isControlsVisible = visible;
    d->updateControls();
}

bool ShadGraphView::isControlsVisible() const
{
    Q_D(const ShadGraphView);
    return d->_isControlsVisible;
}

QSize ShadGraphView::sizeHint() const
{
    return QSize(kHintWidth, kHintHeight);
}

QSize ShadGraphView::minimumSizeHint() const
{
    return QSize(kMinimumHintWidth, kMinimumHintHeight);
}

void ShadGraphView::relayout()
{
    Q_D(ShadGraphView);
    d->relayoutAll();
}

void ShadGraphView::fitToView()
{
    Q_D(ShadGraphView);
    d->finishAnimation();
    d->_isAutoFit = true;
    d->startTransition(QHash<ShadGraphNode*, QPointF>(), isVisible());
}

void ShadGraphView::zoomIn()
{
    Q_D(ShadGraphView);
    setZoom(d->_zoom * ShadGraphViewPrivate::kZoomStep);
}

void ShadGraphView::zoomOut()
{
    Q_D(ShadGraphView);
    setZoom(d->_zoom / ShadGraphViewPrivate::kZoomStep);
}

bool ShadGraphView::event(QEvent* event)
{
    Q_D(ShadGraphView);
    if (event->type() == QEvent::ToolTip)
    {
        const QHelpEvent* helpEvent = static_cast<QHelpEvent*>(event);
        const QPointF position(helpEvent->pos());
        QString text;
        QRect rect;
        if (const ShadGraphNode* node = d->nodeAt(position))
        {
            const QPointF center = d->toScreen(node->getPosition());
            const qreal radius = ShadGraphViewPrivate::kNodeRadius * d->_zoom;
            text = node->getToolTip();
            rect = QRectF(center.x() - radius, center.y() - radius, 2.0 * radius, 2.0 * radius).toAlignedRect();
        }
        else if (const ShadGraphEdge* edge = d->edgeAt(position))
        {
            const int size = ShadGraphViewPrivate::kToolTipSize;
            text = edge->getToolTip();
            rect = QRect(helpEvent->pos().x() - size / 2, helpEvent->pos().y() - size / 2, size, size);
        }
        if (text.isEmpty())
        {
            shadTooltip->hideText();
            event->ignore();
            return true;
        }
        shadTooltip->showText(this, rect, text);
        return true;
    }
#ifndef QT_NO_GESTURES
    if (event->type() == QEvent::NativeGesture)
    {
        const QNativeGestureEvent* gesture = static_cast<QNativeGestureEvent*>(event);
        if (gesture->gestureType() == Qt::ZoomNativeGesture)
        {
            d->finishAnimation();
            d->_isAutoFit = false;
            d->zoomAround(gesture->position(), d->_zoom * qMax(kMinimumGestureFactor, 1.0 + gesture->value()));
            return true;
        }
    }
#endif
    return QWidget::event(event);
}

bool ShadGraphView::focusNextPrevChild(bool next)
{
    Q_D(ShadGraphView);
    if (!hasFocus() || d->_nodes.isEmpty())
    {
        return QWidget::focusNextPrevChild(next);
    }
    ShadGraphNode* current = d->_nodeIndex.value(d->_focusNode);
    const qsizetype index = current != nullptr ? d->_nodes.indexOf(current) : -1;
    const qsizetype target = index < 0 ? (next ? 0 : d->_nodes.size() - 1) : index + (next ? 1 : -1);
    if (target < 0 || target >= d->_nodes.size())
    {
        d->_focusNode.clear();
        update();
        return QWidget::focusNextPrevChild(next);
    }
    d->_focusNode = d->_nodes.at(target)->getId();
    d->_isFocusVisible = true;
    update();
    return true;
}

void ShadGraphView::changeEvent(QEvent* event)
{
    Q_D(ShadGraphView);
    if (event->type() == QEvent::LanguageChange)
    {
        d->retranslate();
    }
    else if (event->type() == QEvent::LayoutDirectionChange)
    {
        d->updateControls();
    }
    else if (event->type() == QEvent::FontChange)
    {
        update();
    }
    QWidget::changeEvent(event);
}

void ShadGraphView::resizeEvent(QResizeEvent* event)
{
    Q_D(ShadGraphView);
    QWidget::resizeEvent(event);
    d->finishAnimation();
    if (d->_isAutoFit)
    {
        d->applyFit();
    }
    d->updateControls();
}

void ShadGraphView::showEvent(QShowEvent* event)
{
    Q_D(ShadGraphView);
    QWidget::showEvent(event);
    if (d->_isLayoutNeeded && d->_updateDepth == 0)
    {
        d->flushLayout();
    }
    d->updateFlowTimer();
}

void ShadGraphView::hideEvent(QHideEvent* event)
{
    Q_D(ShadGraphView);
    QWidget::hideEvent(event);
    d->updateFlowTimer();
}

void ShadGraphView::focusInEvent(QFocusEvent* event)
{
    Q_D(ShadGraphView);
    d->_isFocusVisible = event->reason() == Qt::TabFocusReason || event->reason() == Qt::BacktabFocusReason || event->reason() == Qt::ShortcutFocusReason;
    if (!d->_nodes.isEmpty() && (event->reason() == Qt::TabFocusReason || event->reason() == Qt::BacktabFocusReason))
    {
        d->_focusNode = (event->reason() == Qt::TabFocusReason ? d->_nodes.first() : d->_nodes.last())->getId();
    }
    update();
    QWidget::focusInEvent(event);
}

void ShadGraphView::focusOutEvent(QFocusEvent* event)
{
    Q_D(ShadGraphView);
    d->_isFocusVisible = false;
    update();
    QWidget::focusOutEvent(event);
}

void ShadGraphView::keyPressEvent(QKeyEvent* event)
{
    Q_D(ShadGraphView);
    const QString focusId = d->_nodeIndex.contains(d->_focusNode) ? d->_focusNode : QString();
    switch (event->key())
    {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            if (focusId.isEmpty())
            {
                QWidget::keyPressEvent(event);
                return;
            }
            Q_EMIT nodeDoubleClicked(focusId);
            break;
        case Qt::Key_Space:
            if (focusId.isEmpty())
            {
                QWidget::keyPressEvent(event);
                return;
            }
            setSelectedNode(focusId);
            Q_EMIT nodeClicked(focusId);
            break;
        case Qt::Key_Plus:
        case Qt::Key_Equal:
            zoomIn();
            break;
        case Qt::Key_Minus:
            zoomOut();
            break;
        case Qt::Key_0:
            fitToView();
            break;
        default:
            QWidget::keyPressEvent(event);
            return;
    }
    event->accept();
}

void ShadGraphView::mousePressEvent(QMouseEvent* event)
{
    Q_D(ShadGraphView);
    if (event->button() != Qt::LeftButton)
    {
        QWidget::mousePressEvent(event);
        return;
    }
    d->finishAnimation();
    d->_isPressed = true;
    d->_isDragging = false;
    d->_isDoubleClick = false;
    d->_pressPosition = event->position();
    d->_lastPosition = event->position();
    d->_pressedNode = d->nodeAt(event->position());
    d->_pressedEdge = d->_pressedNode.isNull() ? d->edgeAt(event->position()) : nullptr;
    event->accept();
}

void ShadGraphView::mouseMoveEvent(QMouseEvent* event)
{
    Q_D(ShadGraphView);
    if (!d->_isPressed)
    {
        ShadGraphNode* node = d->nodeAt(event->position());
        d->setHovered(node, node == nullptr ? d->edgeAt(event->position()) : nullptr);
        return;
    }
    if (!d->_isDragging && (event->position() - d->_pressPosition).manhattanLength() < QApplication::startDragDistance())
    {
        return;
    }
    const QPointF delta = (event->position() - d->_lastPosition) / d->_zoom;
    d->_isDragging = true;
    d->_lastPosition = event->position();
    if (!d->_pressedNode.isNull())
    {
        d->_pressedNode->_position += delta;
        d->_pressedNode->_isPinned = true;
        d->_pressedNode->_isPlaced = true;
    }
    else
    {
        d->_offset -= delta;
        d->_isAutoFit = false;
    }
    update();
    event->accept();
}

void ShadGraphView::mouseReleaseEvent(QMouseEvent* event)
{
    Q_D(ShadGraphView);
    if (event->button() != Qt::LeftButton || !d->_isPressed)
    {
        QWidget::mouseReleaseEvent(event);
        return;
    }
    const bool isClick = !d->_isDragging && !d->_isDoubleClick;
    d->_isPressed = false;
    d->_isDragging = false;
    d->_isDoubleClick = false;
    event->accept();
    if (!isClick)
    {
        return;
    }
    if (!d->_pressedNode.isNull())
    {
        const QString id = d->_pressedNode->getId();
        setSelectedNode(id);
        Q_EMIT nodeClicked(id);
    }
    else if (!d->_pressedEdge.isNull())
    {
        const QString sourceId = d->_pressedEdge->getSourceId();
        const QString targetId = d->_pressedEdge->getTargetId();
        Q_EMIT edgeClicked(sourceId, targetId);
    }
    else
    {
        setSelectedNode(QString());
        Q_EMIT backgroundClicked();
    }
}

void ShadGraphView::mouseDoubleClickEvent(QMouseEvent* event)
{
    Q_D(ShadGraphView);
    if (event->button() != Qt::LeftButton)
    {
        QWidget::mouseDoubleClickEvent(event);
        return;
    }
    d->_isPressed = true;
    d->_isDragging = false;
    d->_isDoubleClick = true;
    d->_pressPosition = event->position();
    d->_lastPosition = event->position();
    d->_pressedNode = d->nodeAt(event->position());
    d->_pressedEdge = nullptr;
    event->accept();
    if (!d->_pressedNode.isNull())
    {
        Q_EMIT nodeDoubleClicked(d->_pressedNode->getId());
    }
}

void ShadGraphView::leaveEvent(QEvent* event)
{
    Q_D(ShadGraphView);
    d->setHovered(nullptr, nullptr);
    QWidget::leaveEvent(event);
}

void ShadGraphView::wheelEvent(QWheelEvent* event)
{
    Q_D(ShadGraphView);
    const qreal delta = event->pixelDelta().isNull() ? event->angleDelta().y() / kWheelAngleScale : event->pixelDelta().y() / kWheelPixelScale;
    if (qFuzzyIsNull(delta))
    {
        QWidget::wheelEvent(event);
        return;
    }
    d->finishAnimation();
    d->_isAutoFit = false;
    d->zoomAround(event->position(), d->_zoom * std::pow(2.0, delta));
    event->accept();
}

void ShadGraphView::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    Q_D(ShadGraphView);
    QPainter painter(this);
    d->paint(painter);
}
