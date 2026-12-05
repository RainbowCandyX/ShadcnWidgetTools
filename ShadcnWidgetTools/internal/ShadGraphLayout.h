#ifndef SHADGRAPHLAYOUT_H
#define SHADGRAPHLAYOUT_H

#include <QList>
#include <QPointF>
#include <QtGlobal>

// 节点连线图的布局算法
namespace ShadGraphLayout
{
    struct Node
    {
        QPointF position;
        bool isFixed{false};
        bool isPlaced{false};
    };

    struct Edge
    {
        int source{0};
        int target{0};
        // 理想长度的比例
        qreal weight{1.0};
    };

    constexpr qreal kIdealLength = 140.0;

    // 未放置的节点放到已有邻居附近
    void placeNear(QList<Node>& nodes, const QList<Edge>& edges);
    // temperature 为第一轮的最大位移
    void forceDirected(QList<Node>& nodes, const QList<Edge>& edges, int iterations, qreal temperature);
    // 旋转并拉伸到接近 aspect 的宽高比，有固定节点时不处理
    void fitAspect(QList<Node>& nodes, qreal aspect, qreal marginX, qreal marginY);
    // center 无效时取第一个节点
    void radial(QList<Node>& nodes, const QList<Edge>& edges, int center);
    void circular(QList<Node>& nodes, int center);
} // namespace ShadGraphLayout

#endif // SHADGRAPHLAYOUT_H
