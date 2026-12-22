#include "ShadGraphViewPrivate.h"

#include <QAbstractAnimation>
#include <QColor>
#include <QFont>
#include <QFontMetricsF>
#include <QLatin1Char>
#include <QLineF>
#include <QMetaObject>
#include <QObject>
#include <QPainter>
#include <QPen>
#include <QPolygonF>
#include <QSize>
#include <QTimer>
#include <QVariantAnimation>
#include <QWidget>
#include <QtCore/qnamespace.h>

#include <cmath>
#include <utility>

#include "ShadButton.h"
#include "ShadButtonGroup.h"
#include "ShadGraphEdge.h"
#include "ShadGraphLayout.h"
#include "ShadGraphNode.h"
#include "ShadGraphView.h"
#include "ShadIcon.h"
#include "ShadIconType.h"
#include "ShadMotion.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"

namespace
{
    constexpr qreal kDashedDash = 4.0;
    constexpr qreal kDashedGap = 3.0;
    constexpr qreal kDottedDash = 0.5;
    constexpr qreal kDottedGap = 3.0;
    constexpr qreal kLabelRatios[] = {0.5, 0.4, 0.6, 0.3, 0.7};

    QFont scaledFont(const QWidget* widget, int pixelSize, QFont::Weight weight)
    {
        QFont font = widget->font();
        font.setPixelSize(pixelSize);
        font.setWeight(weight);
        return font;
    }

    QColor solidColor(ShadThemeType::ThemeColor color)
    {
        return shadTheme->getColor(shadTheme->isDark() ? ShadThemeType::Dark : ShadThemeType::Light, color);
    }

    QColor contrastColor(const QColor& fill)
    {
        const QColor background = solidColor(ShadThemeType::Background);
        const QColor foreground = solidColor(ShadThemeType::Foreground);
        return qAbs(qGray(fill.rgb()) - qGray(background.rgb())) >= qAbs(qGray(fill.rgb()) - qGray(foreground.rgb())) ? background : foreground;
    }

    qreal distanceToSegment(const QPointF& point, const QPointF& from, const QPointF& to)
    {
        const QPointF segment = to - from;
        const qreal squared = segment.x() * segment.x() + segment.y() * segment.y();
        const qreal ratio = squared > 0.0 ? qBound(0.0, ((point.x() - from.x()) * segment.x() + (point.y() - from.y()) * segment.y()) / squared, 1.0) : 0.0;
        const QPointF nearest = from + segment * ratio;
        return std::hypot(point.x() - nearest.x(), point.y() - nearest.y());
    }

    void applyStyle(QPen& pen, ShadGraphType::EdgeStyle style)
    {
        if (style == ShadGraphType::Dashed)
        {
            pen.setCapStyle(Qt::FlatCap);
            pen.setDashPattern({kDashedDash, kDashedGap});
        }
        else if (style == ShadGraphType::Dotted)
        {
            pen.setCapStyle(Qt::RoundCap);
            pen.setDashPattern({kDottedDash, kDottedGap});
        }
    }

    QRectF circleRect(const QPointF& center, qreal radius)
    {
        return QRectF(center.x() - radius, center.y() - radius, 2.0 * radius, 2.0 * radius);
    }
} // namespace

ShadGraphViewPrivate::ShadGraphViewPrivate()
{
}

ShadGraphViewPrivate::~ShadGraphViewPrivate()
{
}

QString ShadGraphViewPrivate::edgeKey(const QString& first, const QString& second)
{
    return first < second ? first + QLatin1Char('\n') + second : second + QLatin1Char('\n') + first;
}

QPointF ShadGraphViewPrivate::toScreen(const QPointF& logical) const
{
    Q_Q(const ShadGraphView);
    return (logical - _offset) * _zoom + QPointF(q->width() / 2.0, q->height() / 2.0);
}

QPointF ShadGraphViewPrivate::toLogical(const QPointF& screen) const
{
    Q_Q(const ShadGraphView);
    return (screen - QPointF(q->width() / 2.0, q->height() / 2.0)) / _zoom + _offset;
}

ShadGraphNode* ShadGraphViewPrivate::nodeAt(const QPointF& screen) const
{
    const QPointF logical = toLogical(screen);
    const qreal limit = kNodeRadius + kNodeHitMargin / _zoom;
    for (qsizetype index = _nodes.size() - 1; index >= 0; --index)
    {
        const QPointF delta = _nodes.at(index)->_position - logical;
        if (std::hypot(delta.x(), delta.y()) <= limit)
        {
            return _nodes.at(index);
        }
    }
    return nullptr;
}

ShadGraphEdge* ShadGraphViewPrivate::edgeAt(const QPointF& screen) const
{
    const QPointF logical = toLogical(screen);
    const qreal limit = kEdgeHitDistance / _zoom;
    for (qsizetype index = _edges.size() - 1; index >= 0; --index)
    {
        ShadGraphEdge* edge = _edges.at(index);
        QPointF from;
        QPointF to;
        if (!edgeLine(edge, from, to))
        {
            continue;
        }
        if (_edgeLabelRects.value(edge).contains(logical) || distanceToSegment(logical, from, to) <= limit)
        {
            return edge;
        }
    }
    return nullptr;
}

bool ShadGraphViewPrivate::edgeLine(const ShadGraphEdge* edge, QPointF& from, QPointF& to) const
{
    const ShadGraphNode* source = _nodeIndex.value(edge->_sourceId);
    const ShadGraphNode* target = _nodeIndex.value(edge->_targetId);
    if (source == nullptr || target == nullptr)
    {
        return false;
    }
    from = source->_position;
    to = target->_position;
    return true;
}

QRectF ShadGraphViewPrivate::nodeTextRect(const ShadGraphNode* node, const QFontMetricsF& labelMetrics, const QFontMetricsF& descriptionMetrics) const
{
    const bool hasLabel = !node->_label.isEmpty();
    const bool hasDescription = !node->_description.isEmpty() && _zoom >= kLabelZoom;
    if (!hasLabel && !hasDescription)
    {
        return QRectF();
    }
    const qreal labelWidth = hasLabel ? qMin(kLabelWidth, labelMetrics.horizontalAdvance(node->_label)) : 0.0;
    const qreal descriptionWidth = hasDescription ? qMin(kLabelWidth, descriptionMetrics.horizontalAdvance(node->_description)) : 0.0;
    const qreal width = qMax(labelWidth, descriptionWidth) + 2.0 * kTextPaddingX;
    const qreal height = (hasLabel ? labelMetrics.height() : 0.0) + (hasDescription ? descriptionMetrics.height() : 0.0);
    return QRectF(node->_position.x() - width / 2.0, node->_position.y() + kNodeRadius + kLabelGap, width, height);
}

void ShadGraphViewPrivate::placeEdgeLabels() const
{
    Q_Q(const ShadGraphView);
    _edgeLabelRects.clear();
    if (!_isEdgeLabelsVisible || _zoom < kLabelZoom)
    {
        return;
    }
    const QFontMetricsF metrics(scaledFont(q, kEdgeLabelFontSize, QFont::Medium));
    const QFontMetricsF labelMetrics(scaledFont(q, kLabelFontSize, QFont::Medium));
    const QFontMetricsF descriptionMetrics(scaledFont(q, kDescriptionFontSize, QFont::Normal));
    const bool isAvoiding = _edges.size() <= kMaximumAvoidEdges;
    QList<QRectF> obstacles;
    if (isAvoiding)
    {
        obstacles.reserve(2 * _nodes.size() + _edges.size());
        for (const ShadGraphNode* node : std::as_const(_nodes))
        {
            obstacles.append(circleRect(node->_position, kNodeRadius + kObstacleMargin));
            const QRectF text = nodeTextRect(node, labelMetrics, descriptionMetrics);
            if (!text.isEmpty())
            {
                obstacles.append(text);
            }
        }
    }
    const qreal height = metrics.height() + 2.0 * kEdgeLabelPaddingY;
    for (const ShadGraphEdge* edge : std::as_const(_edges))
    {
        QPointF from;
        QPointF to;
        if (edge->_label.isEmpty() || !edgeLine(edge, from, to))
        {
            continue;
        }
        const qreal width = metrics.horizontalAdvance(edge->_label) + 2.0 * kEdgeLabelPaddingX;
        QRectF chosen;
        for (const qreal ratio : kLabelRatios)
        {
            const QPointF center = from + (to - from) * ratio;
            const QRectF rect(center.x() - width / 2.0, center.y() - height / 2.0, width, height);
            bool isFree = true;
            for (qsizetype index = 0; index < obstacles.size() && isFree; ++index)
            {
                isFree = !obstacles.at(index).intersects(rect);
            }
            if (isFree || chosen.isNull())
            {
                chosen = rect;
            }
            if (isFree)
            {
                break;
            }
        }
        _edgeLabelRects.insert(edge, chosen);
        if (isAvoiding)
        {
            obstacles.append(chosen);
        }
    }
}

ShadGraphViewPrivate::Emphasis ShadGraphViewPrivate::emphasis() const
{
    Emphasis result;
    for (qsizetype index = 0; index < _highlightedPath.size(); ++index)
    {
        if (const ShadGraphNode* node = _nodeIndex.value(_highlightedPath.at(index)))
        {
            result.pathNodes.insert(node);
        }
        if (index + 1 >= _highlightedPath.size())
        {
            continue;
        }
        if (const ShadGraphEdge* edge = _edgeIndex.value(edgeKey(_highlightedPath.at(index), _highlightedPath.at(index + 1))))
        {
            result.pathEdges.insert(edge, edge->_sourceId == _highlightedPath.at(index));
        }
    }
    const ShadGraphNode* selected = result.pathNodes.isEmpty() ? _nodeIndex.value(_selectedNode) : nullptr;
    const ShadGraphNode* focus = !_hoveredNode.isNull() ? _hoveredNode.data() : selected;
    if (!_hoveredEdge.isNull())
    {
        result.edges.insert(_hoveredEdge.data());
        result.nodes.insert(_nodeIndex.value(_hoveredEdge->_sourceId));
        result.nodes.insert(_nodeIndex.value(_hoveredEdge->_targetId));
        result.isActive = true;
    }
    else if (focus != nullptr)
    {
        result.nodes.insert(focus);
        for (const ShadGraphEdge* edge : std::as_const(_edges))
        {
            if (edge->_sourceId == focus->_id || edge->_targetId == focus->_id)
            {
                result.edges.insert(edge);
                result.nodes.insert(_nodeIndex.value(edge->_sourceId == focus->_id ? edge->_targetId : edge->_sourceId));
            }
        }
        result.isActive = true;
    }
    else if (!result.pathNodes.isEmpty())
    {
        result.nodes = result.pathNodes;
        for (auto it = result.pathEdges.constBegin(); it != result.pathEdges.constEnd(); ++it)
        {
            result.edges.insert(it.key());
        }
        result.isActive = true;
    }
    return result;
}

void ShadGraphViewPrivate::refresh()
{
    Q_Q(ShadGraphView);
    if (_updateDepth == 0)
    {
        q->update();
    }
}

void ShadGraphViewPrivate::requestLayout()
{
    Q_Q(ShadGraphView);
    _isLayoutNeeded = true;
    if (_updateDepth > 0 || _isLayoutQueued)
    {
        return;
    }
    _isLayoutQueued = true;
    QMetaObject::invokeMethod(q, [this]()
    {
        _isLayoutQueued = false;
        if (_updateDepth == 0)
        {
            flushLayout();
        }
    }, Qt::QueuedConnection);
}

void ShadGraphViewPrivate::relayoutAll()
{
    _isLayoutNeeded = true;
    _isFullLayoutNeeded = true;
    if (_updateDepth == 0)
    {
        flushLayout();
    }
}

void ShadGraphViewPrivate::flushLayout()
{
    Q_Q(ShadGraphView);
    if (!_isLayoutNeeded)
    {
        q->update();
        return;
    }
    if (!q->isVisible())
    {
        return;
    }
    const bool isFull = _isFullLayoutNeeded;
    _isLayoutNeeded = false;
    _isFullLayoutNeeded = false;
    runLayout(isFull);
}

void ShadGraphViewPrivate::runLayout(bool isFull)
{
    Q_Q(ShadGraphView);
    finishAnimation();
    if (_nodes.isEmpty())
    {
        q->update();
        return;
    }
    QHash<QString, int> indexes;
    QList<ShadGraphLayout::Node> items;
    items.reserve(_nodes.size());
    bool hasPlaced = false;
    bool hasUnplaced = false;
    for (const ShadGraphNode* node : std::as_const(_nodes))
    {
        ShadGraphLayout::Node item;
        item.position = node->_position;
        item.isFixed = node->_isPinned;
        item.isPlaced = node->_isPlaced || node->_isPinned;
        hasPlaced = hasPlaced || item.isPlaced;
        hasUnplaced = hasUnplaced || !item.isPlaced;
        indexes.insert(node->_id, int(items.size()));
        items.append(item);
    }
    QList<ShadGraphLayout::Edge> links;
    links.reserve(_edges.size());
    for (const ShadGraphEdge* edge : std::as_const(_edges))
    {
        const auto source = indexes.constFind(edge->_sourceId);
        const auto target = indexes.constFind(edge->_targetId);
        if (source == indexes.constEnd() || target == indexes.constEnd())
        {
            continue;
        }
        ShadGraphLayout::Edge link;
        link.source = source.value();
        link.target = target.value();
        link.weight = edge->_weight;
        links.append(link);
    }
    const int center = indexes.value(_centerNode, -1);
    const qreal viewWidth = q->width() - 2 * kViewPadding;
    const qreal viewHeight = q->height() - 2 * kViewPadding;
    switch (_layoutMode)
    {
        case ShadGraphType::Manual:
            break;
        case ShadGraphType::Circular:
            ShadGraphLayout::circular(items, center);
            break;
        case ShadGraphType::Radial:
            ShadGraphLayout::radial(items, links, center);
            break;
        case ShadGraphType::ForceDirected:
            if (isFull || !hasPlaced)
            {
                ShadGraphLayout::radial(items, links, center);
                ShadGraphLayout::forceDirected(items, links, kFullIterations, ShadGraphLayout::kIdealLength * kFullTemperature);
                if (viewWidth > 0.0 && viewHeight > 0.0)
                {
                    ShadGraphLayout::fitAspect(items, qBound(kMinimumAspect, viewWidth / viewHeight, kMaximumAspect), 2.0 * kFitMarginX, kFitMarginTop + kFitMarginBottom);
                }
            }
            else if (hasUnplaced)
            {
                for (ShadGraphLayout::Node& item : items)
                {
                    item.isFixed = item.isFixed || item.isPlaced;
                }
                ShadGraphLayout::placeNear(items, links);
                ShadGraphLayout::forceDirected(items, links, kIncrementalIterations, ShadGraphLayout::kIdealLength * kIncrementalTemperature);
            }
            break;
    }
    QHash<ShadGraphNode*, QPointF> targets;
    for (qsizetype index = 0; index < _nodes.size(); ++index)
    {
        ShadGraphNode* node = _nodes.at(index);
        if (!node->_isPlaced)
        {
            node->_position = items.at(index).position;
            node->_isPlaced = true;
        }
        targets.insert(node, items.at(index).position);
    }
    const bool isAnimated = _isLaidOut && q->isVisible();
    _isLaidOut = true;
    startTransition(targets, isAnimated);
}

void ShadGraphViewPrivate::applyFit()
{
    QList<QPointF> positions;
    positions.reserve(_nodes.size());
    for (const ShadGraphNode* node : std::as_const(_nodes))
    {
        positions.append(node->_position);
    }
    fitTransform(positions, _zoom, _offset);
}

void ShadGraphViewPrivate::startTransition(const QHash<ShadGraphNode*, QPointF>& targets, bool isAnimated)
{
    _animation->stop();
    _fromPositions.clear();
    _toPositions = targets;
    QList<QPointF> positions;
    positions.reserve(_nodes.size());
    for (ShadGraphNode* node : std::as_const(_nodes))
    {
        _fromPositions.insert(node, node->_position);
        positions.append(targets.value(node, node->_position));
    }
    _fromZoom = _zoom;
    _fromOffset = _offset;
    _toZoom = _zoom;
    _toOffset = _offset;
    if (_isAutoFit)
    {
        fitTransform(positions, _toZoom, _toOffset);
    }
    if (!isAnimated)
    {
        applyAnimation(1.0);
        return;
    }
    ShadMotion::start(_animation);
}

void ShadGraphViewPrivate::applyAnimation(qreal progress)
{
    Q_Q(ShadGraphView);
    for (auto it = _toPositions.constBegin(); it != _toPositions.constEnd(); ++it)
    {
        const QPointF from = _fromPositions.value(it.key(), it.value());
        it.key()->_position = from + (it.value() - from) * progress;
    }
    _zoom = _fromZoom + (_toZoom - _fromZoom) * progress;
    _offset = _fromOffset + (_toOffset - _fromOffset) * progress;
    if (progress >= 1.0)
    {
        updateControls();
    }
    q->update();
}

void ShadGraphViewPrivate::finishAnimation()
{
    if (_animation->state() == QAbstractAnimation::Running)
    {
        _animation->stop();
        applyAnimation(1.0);
    }
}

bool ShadGraphViewPrivate::fitTransform(const QList<QPointF>& positions, qreal& zoom, QPointF& offset) const
{
    Q_Q(const ShadGraphView);
    if (positions.isEmpty() || q->width() <= 0 || q->height() <= 0)
    {
        return false;
    }
    qreal left = positions.first().x();
    qreal right = left;
    qreal top = positions.first().y();
    qreal bottom = top;
    for (const QPointF& position : positions)
    {
        left = qMin(left, position.x());
        right = qMax(right, position.x());
        top = qMin(top, position.y());
        bottom = qMax(bottom, position.y());
    }
    const QRectF bounds(left - kFitMarginX, top - kFitMarginTop, right - left + 2.0 * kFitMarginX, bottom - top + kFitMarginTop + kFitMarginBottom);
    const qreal availableWidth = qMax(1, q->width() - 2 * kViewPadding);
    const qreal availableHeight = qMax(1, q->height() - 2 * kViewPadding);
    zoom = qBound(kMinimumZoom, qMin(availableWidth / bounds.width(), availableHeight / bounds.height()), kMaximumFitZoom);
    offset = bounds.center();
    return true;
}

void ShadGraphViewPrivate::zoomAround(const QPointF& screen, qreal zoom)
{
    Q_Q(ShadGraphView);
    const QPointF anchor = toLogical(screen);
    _zoom = qBound(kMinimumZoom, zoom, kMaximumZoom);
    _offset = anchor - (screen - QPointF(q->width() / 2.0, q->height() / 2.0)) / _zoom;
    updateControls();
    q->update();
}

void ShadGraphViewPrivate::setHovered(ShadGraphNode* node, ShadGraphEdge* edge)
{
    Q_Q(ShadGraphView);
    if (_hoveredNode.data() == node && _hoveredEdge.data() == edge)
    {
        return;
    }
    _hoveredNode = node;
    _hoveredEdge = edge;
    if (node != nullptr || edge != nullptr)
    {
        q->setCursor(Qt::PointingHandCursor);
    }
    else
    {
        q->unsetCursor();
    }
    q->update();
}

void ShadGraphViewPrivate::forgetNode(ShadGraphNode* node)
{
    _nodes.removeOne(node);
    _nodeIndex.remove(_nodeIndex.key(node));
    _fromPositions.remove(node);
    _toPositions.remove(node);
}

void ShadGraphViewPrivate::forgetEdge(ShadGraphEdge* edge)
{
    _edges.removeOne(edge);
    _edgeIndex.remove(_edgeIndex.key(edge));
}

void ShadGraphViewPrivate::destroyEdge(ShadGraphEdge* edge)
{
    Q_Q(ShadGraphView);
    QObject::disconnect(edge, nullptr, q, nullptr);
    forgetEdge(edge);
    edge->deleteLater();
}

void ShadGraphViewPrivate::updateControls()
{
    Q_Q(ShadGraphView);
    _zoomInButton->setEnabled(_zoom < kMaximumZoom);
    _zoomOutButton->setEnabled(_zoom > kMinimumZoom);
    _controls->setVisible(_isControlsVisible);
    const QSize size = _controls->sizeHint();
    const int offset = kControlInset - kControlFocusMargin;
    const int x = q->layoutDirection() == Qt::RightToLeft ? offset : q->width() - size.width() - offset;
    _controls->setGeometry(x, q->height() - size.height() - offset, size.width(), size.height());
}

void ShadGraphViewPrivate::updateFlowTimer()
{
    Q_Q(ShadGraphView);
    const bool isActive = _isPathAnimated && _highlightedPath.size() > 1 && q->isVisible() && !shadTheme->isReducedMotion();
    if (isActive == _flowTimer->isActive())
    {
        return;
    }
    if (isActive)
    {
        _flowTimer->start();
    }
    else
    {
        _flowTimer->stop();
    }
}

void ShadGraphViewPrivate::retranslate()
{
    _fitButton->setToolTip(ShadGraphView::tr("适应窗口"));
    _fitButton->setAccessibleName(ShadGraphView::tr("适应窗口"));
    _relayoutButton->setToolTip(ShadGraphView::tr("重新布局"));
    _relayoutButton->setAccessibleName(ShadGraphView::tr("重新布局"));
    _zoomOutButton->setToolTip(ShadGraphView::tr("缩小"));
    _zoomOutButton->setAccessibleName(ShadGraphView::tr("缩小"));
    _zoomInButton->setToolTip(ShadGraphView::tr("放大"));
    _zoomInButton->setAccessibleName(ShadGraphView::tr("放大"));
}

void ShadGraphViewPrivate::paint(QPainter& painter) const
{
    Q_Q(const ShadGraphView);
    const Emphasis state = emphasis();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.save();
    painter.translate(q->width() / 2.0, q->height() / 2.0);
    painter.scale(_zoom, _zoom);
    painter.translate(-_offset);
    paintEdges(painter, state);
    paintEdgeLabels(painter, state);
    paintNodes(painter, state);
    painter.restore();
}

void ShadGraphViewPrivate::paintEdges(QPainter& painter, const Emphasis& state) const
{
    const qreal inset = kNodeRadius + kEdgeGap;
    for (const ShadGraphEdge* edge : std::as_const(_edges))
    {
        QPointF from;
        QPointF to;
        if (!edgeLine(edge, from, to))
        {
            continue;
        }
        const auto pathIt = state.pathEdges.constFind(edge);
        const bool isPath = pathIt != state.pathEdges.constEnd();
        const bool isForward = !isPath || pathIt.value();
        if (!isForward)
        {
            std::swap(from, to);
        }
        const QPointF delta = to - from;
        const qreal length = std::hypot(delta.x(), delta.y());
        if (length <= 2.0 * inset)
        {
            continue;
        }
        const QPointF unit = delta / length;
        QPointF start = from + unit * inset;
        QPointF end = to - unit * inset;
        const QColor color = shadTheme->getColor(isPath ? ShadThemeType::Primary : edge->_color);
        painter.setOpacity(state.isActive && !state.edges.contains(edge) ? kDimOpacity : 1.0);
        if (edge->_isDirected)
        {
            const QPointF tip = isForward ? end : start;
            const QPointF direction = isForward ? unit : -unit;
            const QPointF base = tip - direction * kArrowLength;
            const QPointF normal(-direction.y(), direction.x());
            painter.setPen(Qt::NoPen);
            painter.setBrush(color);
            painter.drawPolygon(QPolygonF(QList<QPointF>{tip, base + normal * kArrowHalfWidth, base - normal * kArrowHalfWidth}));
            (isForward ? end : start) = base;
        }
        QPen pen(color, edge->_width + (isPath || _hoveredEdge.data() == edge ? kEmphasisWidth : 0.0), Qt::SolidLine, Qt::RoundCap);
        if (isPath && _isPathAnimated)
        {
            pen.setCapStyle(Qt::FlatCap);
            pen.setDashPattern({kFlowDash, kFlowGap});
            pen.setDashOffset(_dashOffset);
        }
        else
        {
            applyStyle(pen, edge->_style);
        }
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawLine(QLineF(start, end));
    }
    painter.setOpacity(1.0);
}

void ShadGraphViewPrivate::paintEdgeLabels(QPainter& painter, const Emphasis& state) const
{
    Q_Q(const ShadGraphView);
    placeEdgeLabels();
    painter.setFont(scaledFont(q, kEdgeLabelFontSize, QFont::Medium));
    const QColor background = solidColor(ShadThemeType::Background);
    const QColor border = shadTheme->getColor(ShadThemeType::Border);
    for (const ShadGraphEdge* edge : std::as_const(_edges))
    {
        const QRectF rect = _edgeLabelRects.value(edge);
        if (rect.isEmpty())
        {
            continue;
        }
        const bool isPath = state.pathEdges.contains(edge);
        painter.setOpacity(state.isActive && !state.edges.contains(edge) ? kDimOpacity : 1.0);
        ShadStyleHelper::fillRoundedRect(&painter, rect, rect.height() / 2.0, background);
        ShadStyleHelper::strokeRoundedRect(&painter, rect, rect.height() / 2.0, isPath ? shadTheme->getColor(ShadThemeType::Primary) : border);
        painter.setPen(shadTheme->getColor(isPath ? ShadThemeType::Primary : ShadThemeType::Foreground));
        painter.drawText(rect, Qt::AlignCenter, edge->_label);
    }
    painter.setOpacity(1.0);
}

void ShadGraphViewPrivate::paintNodes(QPainter& painter, const Emphasis& state) const
{
    Q_Q(const ShadGraphView);
    const QFont letterFont = scaledFont(q, kLetterFontSize, QFont::DemiBold);
    const QFont labelFont = scaledFont(q, kLabelFontSize, QFont::Medium);
    const QFont descriptionFont = scaledFont(q, kDescriptionFontSize, QFont::Normal);
    const QFont badgeFont = scaledFont(q, kBadgeFontSize, QFont::DemiBold);
    const QFontMetricsF labelMetrics(labelFont);
    const QFontMetricsF descriptionMetrics(descriptionFont);
    const QFontMetricsF badgeMetrics(badgeFont);
    const QColor primary = shadTheme->getColor(ShadThemeType::Primary);
    const QColor foreground = shadTheme->getColor(ShadThemeType::Foreground);
    const QColor mutedForeground = shadTheme->getColor(ShadThemeType::MutedForeground);
    for (const ShadGraphNode* node : std::as_const(_nodes))
    {
        const QPointF center = node->_position;
        const QRectF circle = circleRect(center, kNodeRadius);
        const QRectF ring = circleRect(center, kNodeRadius + kRingOffset);
        const QColor fill = shadTheme->getColor(node->_color);
        painter.setOpacity(state.isActive && !state.nodes.contains(node) ? kDimOpacity : 1.0);
        painter.setPen(Qt::NoPen);
        painter.setBrush(fill);
        painter.drawEllipse(circle);
        painter.setBrush(Qt::NoBrush);
        if (state.pathNodes.contains(node) || node->_id == _selectedNode)
        {
            painter.setPen(QPen(primary, kRingWidth));
            painter.drawEllipse(ring);
        }
        else if (node->_borderStyle != ShadGraphType::Solid)
        {
            QPen pen(fill, kBorderWidth);
            applyStyle(pen, node->_borderStyle);
            painter.setPen(pen);
            painter.drawEllipse(ring);
        }
        if (_isFocusVisible && node->_id == _focusNode)
        {
            ShadStyleHelper::drawFocusRing(&painter, ring, kNodeRadius + kRingOffset, ShadStyleHelper::focusRingColor(false));
        }
        const QColor content = contrastColor(fill);
        if (node->_icon != ShadIconType::None)
        {
            ShadIcon::paint(&painter, circle, node->_icon, content, kIconSize);
        }
        else
        {
            const QString source = node->_label.isEmpty() ? node->_id : node->_label;
            painter.setFont(letterFont);
            painter.setPen(content);
            painter.drawText(circle, Qt::AlignCenter, source.left(1).toUpper());
        }
        const QRectF textRect = nodeTextRect(node, labelMetrics, descriptionMetrics);
        if (!textRect.isEmpty())
        {
            ShadStyleHelper::fillRoundedRect(&painter, textRect, kTextRadius, ShadStyleHelper::withAlpha(solidColor(ShadThemeType::Background), kTextHaloOpacity));
        }
        qreal top = circle.bottom() + kLabelGap;
        if (!node->_label.isEmpty())
        {
            painter.setFont(labelFont);
            painter.setPen(foreground);
            painter.drawText(QRectF(center.x() - kLabelWidth / 2.0, top, kLabelWidth, labelMetrics.height()), Qt::AlignCenter, labelMetrics.elidedText(node->_label, Qt::ElideRight, kLabelWidth));
            top += labelMetrics.height();
        }
        if (!node->_description.isEmpty() && _zoom >= kLabelZoom)
        {
            painter.setFont(descriptionFont);
            painter.setPen(mutedForeground);
            painter.drawText(QRectF(center.x() - kLabelWidth / 2.0, top, kLabelWidth, descriptionMetrics.height()), Qt::AlignCenter, descriptionMetrics.elidedText(node->_description, Qt::ElideRight, kLabelWidth));
        }
        if (!node->_badgeText.isEmpty())
        {
            const qreal width = badgeMetrics.horizontalAdvance(node->_badgeText) + 2.0 * kBadgePaddingX;
            const qreal height = badgeMetrics.height() + 2.0 * kBadgePaddingY;
            const QRectF badge(center.x() + kNodeRadius / 2.0, center.y() - kNodeRadius - height / 2.0, width, height);
            ShadStyleHelper::fillRoundedRect(&painter, badge, height / 2.0, solidColor(ShadThemeType::Background));
            ShadStyleHelper::strokeRoundedRect(&painter, badge, height / 2.0, shadTheme->getColor(ShadThemeType::Border));
            painter.setFont(badgeFont);
            painter.setPen(foreground);
            painter.drawText(badge, Qt::AlignCenter, node->_badgeText);
        }
    }
    painter.setOpacity(1.0);
}
