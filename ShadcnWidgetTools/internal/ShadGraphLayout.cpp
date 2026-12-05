#include "ShadGraphLayout.h"

#include <QtMath>

#include <cmath>
#include <utility>

namespace
{
    constexpr qreal kMinimumDistance = 1.0;
    constexpr qreal kMinimumWeight = 0.1;
    constexpr qreal kGravity = 0.25;
    constexpr qreal kNodeSpacing = 96.0;
    constexpr qreal kRingGap = 0.75;
    constexpr qreal kNearRadius = 0.6;
    constexpr qreal kEdgeClearance = 60.0;
    constexpr qreal kMaximumStretch = 1.5;
    constexpr qreal kScoreEpsilon = 1e-9;
    constexpr int kRotationSteps = 12;
    constexpr qreal kGoldenAngle = 2.39996322972865332;
    constexpr qreal kTopAngle = -M_PI / 2.0;

    bool isValidEdge(const ShadGraphLayout::Edge& edge, qsizetype count)
    {
        return edge.source >= 0 && edge.target >= 0 && edge.source < count && edge.target < count && edge.source != edge.target;
    }

    QList<QList<int>> adjacencyOf(qsizetype count, const QList<ShadGraphLayout::Edge>& edges)
    {
        QList<QList<int>> adjacency(count);
        for (const ShadGraphLayout::Edge& edge : edges)
        {
            if (isValidEdge(edge, count))
            {
                adjacency[edge.source].append(edge.target);
                adjacency[edge.target].append(edge.source);
            }
        }
        return adjacency;
    }

    QPointF polar(qreal radius, qreal angle)
    {
        return QPointF(radius * std::cos(angle), radius * std::sin(angle));
    }

    qreal lengthOf(const QPointF& vector)
    {
        return std::hypot(vector.x(), vector.y());
    }

    QPointF nearestOnSegment(const QPointF& point, const QPointF& from, const QPointF& to)
    {
        const QPointF segment = to - from;
        const qreal squared = segment.x() * segment.x() + segment.y() * segment.y();
        const qreal ratio = squared > 0.0 ? qBound(0.0, ((point.x() - from.x()) * segment.x() + (point.y() - from.y()) * segment.y()) / squared, 1.0) : 0.0;
        return from + segment * ratio;
    }

    QPointF centroidOfPlaced(const QList<ShadGraphLayout::Node>& nodes)
    {
        QPointF sum;
        int count = 0;
        for (const ShadGraphLayout::Node& node : nodes)
        {
            if (node.isPlaced)
            {
                sum += node.position;
                ++count;
            }
        }
        return count > 0 ? sum / count : QPointF();
    }

    bool placeNextToNeighbors(QList<ShadGraphLayout::Node>& nodes, const QList<QList<int>>& adjacency)
    {
        bool isProgressed = false;
        for (qsizetype index = 0; index < nodes.size(); ++index)
        {
            if (nodes.at(index).isPlaced)
            {
                continue;
            }
            QPointF sum;
            int count = 0;
            for (const int neighbor : adjacency.at(index))
            {
                if (nodes.at(neighbor).isPlaced)
                {
                    sum += nodes.at(neighbor).position;
                    ++count;
                }
            }
            if (count == 0)
            {
                continue;
            }
            nodes[index].position = sum / count + polar(ShadGraphLayout::kIdealLength * kNearRadius, kGoldenAngle * index);
            nodes[index].isPlaced = true;
            isProgressed = true;
        }
        return isProgressed;
    }
} // namespace

namespace ShadGraphLayout
{
    void placeNear(QList<Node>& nodes, const QList<Edge>& edges)
    {
        const QList<QList<int>> adjacency = adjacencyOf(nodes.size(), edges);
        while (true)
        {
            while (placeNextToNeighbors(nodes, adjacency))
            {
            }
            qsizetype next = -1;
            for (qsizetype index = 0; index < nodes.size() && next < 0; ++index)
            {
                next = nodes.at(index).isPlaced ? -1 : index;
            }
            if (next < 0)
            {
                return;
            }
            const QPointF centroid = centroidOfPlaced(nodes);
            qreal radius = 0.0;
            bool hasPlaced = false;
            for (const Node& node : std::as_const(nodes))
            {
                if (node.isPlaced)
                {
                    radius = qMax(radius, lengthOf(node.position - centroid));
                    hasPlaced = true;
                }
            }
            nodes[next].position = hasPlaced ? centroid + polar(radius + kIdealLength, kGoldenAngle * next) : QPointF();
            nodes[next].isPlaced = true;
        }
    }

    void forceDirected(QList<Node>& nodes, const QList<Edge>& edges, int iterations, qreal temperature)
    {
        const qsizetype count = nodes.size();
        if (count < 2 || iterations <= 0)
        {
            return;
        }
        QList<QPointF> displacement(count);
        for (int iteration = 0; iteration < iterations; ++iteration)
        {
            displacement.fill(QPointF());
            QPointF centroid;
            for (const Node& node : std::as_const(nodes))
            {
                centroid += node.position;
            }
            centroid /= count;
            for (qsizetype first = 0; first < count; ++first)
            {
                for (qsizetype second = first + 1; second < count; ++second)
                {
                    QPointF delta = nodes.at(first).position - nodes.at(second).position;
                    qreal distance = lengthOf(delta);
                    if (distance < kMinimumDistance)
                    {
                        delta = polar(kMinimumDistance, kGoldenAngle * (first * count + second));
                        distance = kMinimumDistance;
                    }
                    const QPointF force = delta / distance * (kIdealLength * kIdealLength / distance);
                    displacement[first] += force;
                    displacement[second] -= force;
                }
            }
            for (const Edge& edge : edges)
            {
                if (!isValidEdge(edge, count))
                {
                    continue;
                }
                const QPointF source = nodes.at(edge.source).position;
                const QPointF target = nodes.at(edge.target).position;
                const QPointF delta = source - target;
                const qreal distance = lengthOf(delta);
                if (distance >= kMinimumDistance)
                {
                    const QPointF force = delta / distance * (distance * distance / (kIdealLength * qMax(kMinimumWeight, edge.weight)));
                    displacement[edge.source] -= force;
                    displacement[edge.target] += force;
                }
                for (qsizetype index = 0; index < count; ++index)
                {
                    if (index == edge.source || index == edge.target)
                    {
                        continue;
                    }
                    QPointF away = nodes.at(index).position - nearestOnSegment(nodes.at(index).position, source, target);
                    qreal gap = lengthOf(away);
                    if (gap >= kEdgeClearance)
                    {
                        continue;
                    }
                    if (gap < kMinimumDistance)
                    {
                        away = QPointF(delta.y(), -delta.x());
                        gap = lengthOf(away);
                        if (gap < kMinimumDistance)
                        {
                            continue;
                        }
                        away /= gap;
                        gap = kMinimumDistance;
                    }
                    else
                    {
                        away /= gap;
                    }
                    const QPointF push = away * (kIdealLength * (kEdgeClearance / gap - 1.0));
                    displacement[index] += push;
                    displacement[edge.source] -= push / 2.0;
                    displacement[edge.target] -= push / 2.0;
                }
            }
            const qreal limit = temperature * (1.0 - qreal(iteration) / iterations);
            for (qsizetype index = 0; index < count; ++index)
            {
                if (nodes.at(index).isFixed)
                {
                    continue;
                }
                const QPointF move = displacement.at(index) - (nodes.at(index).position - centroid) * kGravity;
                const qreal length = lengthOf(move);
                if (length > 0.0)
                {
                    nodes[index].position += move / length * qMin(length, limit);
                }
            }
        }
    }

    void fitAspect(QList<Node>& nodes, qreal aspect, qreal marginX, qreal marginY)
    {
        const qsizetype count = nodes.size();
        if (count < 2 || aspect <= 0.0)
        {
            return;
        }
        QPointF centroid;
        for (const Node& node : std::as_const(nodes))
        {
            if (node.isFixed)
            {
                return;
            }
            centroid += node.position;
        }
        centroid /= count;
        qreal bestScore = -1.0;
        qreal bestCosine = 1.0;
        qreal bestSine = 0.0;
        qreal bestRatio = 1.0;
        for (int step = 0; step < kRotationSteps; ++step)
        {
            const qreal cosine = std::cos(M_PI * step / kRotationSteps);
            const qreal sine = std::sin(M_PI * step / kRotationSteps);
            qreal left = 0.0;
            qreal right = 0.0;
            qreal top = 0.0;
            qreal bottom = 0.0;
            for (const Node& node : std::as_const(nodes))
            {
                const QPointF offset = node.position - centroid;
                const qreal x = offset.x() * cosine - offset.y() * sine;
                const qreal y = offset.x() * sine + offset.y() * cosine;
                left = qMin(left, x);
                right = qMax(right, x);
                top = qMin(top, y);
                bottom = qMax(bottom, y);
            }
            const qreal width = right - left + marginX;
            const qreal height = bottom - top + marginY;
            const qreal score = qMin(aspect / width, 1.0 / height);
            if (score > bestScore + kScoreEpsilon)
            {
                bestScore = score;
                bestCosine = cosine;
                bestSine = sine;
                bestRatio = width / height;
            }
        }
        const qreal stretchX = qBound(1.0, aspect / bestRatio, kMaximumStretch);
        const qreal stretchY = qBound(1.0, bestRatio / aspect, kMaximumStretch);
        for (Node& node : nodes)
        {
            const QPointF offset = node.position - centroid;
            node.position = centroid + QPointF((offset.x() * bestCosine - offset.y() * bestSine) * stretchX, (offset.x() * bestSine + offset.y() * bestCosine) * stretchY);
        }
    }

    void radial(QList<Node>& nodes, const QList<Edge>& edges, int center)
    {
        const qsizetype count = nodes.size();
        if (count == 0)
        {
            return;
        }
        const int root = center >= 0 && center < count ? center : 0;
        const QList<QList<int>> adjacency = adjacencyOf(count, edges);
        QList<int> depth(count, -1);
        QList<QList<int>> children(count);
        QList<int> order;
        order.reserve(count);
        order.append(root);
        depth[root] = 0;
        for (qsizetype head = 0; head < order.size(); ++head)
        {
            const int current = order.at(head);
            for (const int neighbor : adjacency.at(current))
            {
                if (depth.at(neighbor) < 0)
                {
                    depth[neighbor] = depth.at(current) + 1;
                    children[current].append(neighbor);
                    order.append(neighbor);
                }
            }
        }
        QList<int> leaves(count, 1);
        for (qsizetype position = order.size() - 1; position >= 0; --position)
        {
            const int current = order.at(position);
            int sum = 0;
            for (const int child : children.at(current))
            {
                sum += leaves.at(child);
            }
            leaves[current] = qMax(1, sum);
        }
        QList<qreal> start(count, 0.0);
        QList<qreal> span(count, 0.0);
        span[root] = 2.0 * M_PI;
        int maximumDepth = 0;
        for (const int current : std::as_const(order))
        {
            maximumDepth = qMax(maximumDepth, depth.at(current));
            qreal cursor = start.at(current);
            for (const int child : children.at(current))
            {
                span[child] = span.at(current) * leaves.at(child) / leaves.at(current);
                start[child] = cursor;
                cursor += span.at(child);
            }
        }
        QList<qreal> minimumSpan(maximumDepth + 1, 2.0 * M_PI);
        for (const int current : std::as_const(order))
        {
            minimumSpan[depth.at(current)] = qMin(minimumSpan.at(depth.at(current)), span.at(current));
        }
        QList<qreal> ring(maximumDepth + 2, 0.0);
        for (int level = 1; level <= maximumDepth; ++level)
        {
            ring[level] = qMax(qMax(level * kIdealLength, ring.at(level - 1) + kIdealLength * kRingGap), kNodeSpacing / minimumSpan.at(level));
        }
        const QPointF origin = nodes.at(root).isFixed ? nodes.at(root).position : QPointF();
        for (const int current : std::as_const(order))
        {
            if (!nodes.at(current).isFixed)
            {
                nodes[current].position = origin + polar(ring.at(depth.at(current)), kTopAngle + start.at(current) + span.at(current) / 2.0);
            }
            nodes[current].isPlaced = true;
        }
        const qsizetype outsideCount = count - order.size();
        if (outsideCount == 0)
        {
            return;
        }
        ring[maximumDepth + 1] = qMax(ring.at(maximumDepth) + kIdealLength, outsideCount * kNodeSpacing / (2.0 * M_PI));
        qsizetype slot = 0;
        for (qsizetype index = 0; index < count; ++index)
        {
            if (depth.at(index) >= 0)
            {
                continue;
            }
            if (!nodes.at(index).isFixed)
            {
                nodes[index].position = origin + polar(ring.at(maximumDepth + 1), kTopAngle + 2.0 * M_PI * slot / outsideCount);
            }
            nodes[index].isPlaced = true;
            ++slot;
        }
    }

    void circular(QList<Node>& nodes, int center)
    {
        const qsizetype count = nodes.size();
        if (count == 0)
        {
            return;
        }
        const int first = center >= 0 && center < count ? center : 0;
        const qreal radius = count == 1 ? 0.0 : qMax(kIdealLength, count * kNodeSpacing / (2.0 * M_PI));
        for (qsizetype slot = 0; slot < count; ++slot)
        {
            const qsizetype index = (first + slot) % count;
            if (!nodes.at(index).isFixed)
            {
                nodes[index].position = polar(radius, kTopAngle + 2.0 * M_PI * slot / count);
            }
            nodes[index].isPlaced = true;
        }
    }
} // namespace ShadGraphLayout
