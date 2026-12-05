#ifndef SHADGRAPHVIEWPRIVATE_H
#define SHADGRAPHVIEWPRIVATE_H

#include <QHash>
#include <QList>
#include <QPointF>
#include <QPointer>
#include <QRectF>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QtGlobal>

#include "ShadDef.h"
#include "ShadProperty.h"

class QFontMetricsF;
class QPainter;
class QTimer;
class QVariantAnimation;
class ShadButton;
class ShadButtonGroup;
class ShadGraphEdge;
class ShadGraphNode;
class ShadGraphView;

class ShadGraphViewPrivate
{
    SHAD_D_CREATE(ShadGraphView)

    public:
        ShadGraphViewPrivate();
        ~ShadGraphViewPrivate();

        static constexpr qreal kMinimumZoom = 0.2;
        static constexpr qreal kMaximumZoom = 4.0;
        static constexpr qreal kMaximumFitZoom = 1.0;
        static constexpr qreal kZoomStep = 1.25;
        static constexpr qreal kLabelZoom = 0.6;
        static constexpr qreal kNodeRadius = 18.0;
        static constexpr qreal kEdgeGap = 3.0;
        static constexpr qreal kRingOffset = 3.0;
        static constexpr qreal kRingWidth = 2.0;
        static constexpr qreal kBorderWidth = 1.5;
        static constexpr qreal kEmphasisWidth = 1.0;
        static constexpr qreal kArrowLength = 9.0;
        static constexpr qreal kArrowHalfWidth = 4.0;
        static constexpr qreal kDimOpacity = 0.25;
        static constexpr qreal kNodeHitMargin = 3.0;
        static constexpr qreal kEdgeHitDistance = 5.0;
        static constexpr qreal kLabelGap = 6.0;
        static constexpr qreal kLabelWidth = 150.0;
        static constexpr qreal kEdgeLabelPaddingX = 6.0;
        static constexpr qreal kEdgeLabelPaddingY = 2.0;
        static constexpr qreal kTextPaddingX = 4.0;
        static constexpr qreal kTextRadius = 4.0;
        static constexpr qreal kTextHaloOpacity = 0.85;
        static constexpr qreal kObstacleMargin = 2.0;
        static constexpr qreal kFullTemperature = 0.25;
        static constexpr qreal kIncrementalTemperature = 0.5;
        static constexpr qreal kMinimumAspect = 0.4;
        static constexpr qreal kMaximumAspect = 2.5;
        static constexpr int kMaximumAvoidEdges = 200;
        static constexpr qreal kBadgePaddingX = 5.0;
        static constexpr qreal kBadgePaddingY = 1.0;
        static constexpr qreal kFitMarginX = 72.0;
        static constexpr qreal kFitMarginTop = 32.0;
        static constexpr qreal kFitMarginBottom = 60.0;
        static constexpr qreal kFlowDash = 4.0;
        static constexpr qreal kFlowGap = 3.0;
        static constexpr qreal kFlowStep = 0.5;
        static constexpr int kViewPadding = 16;
        static constexpr int kIconSize = 18;
        static constexpr int kLetterFontSize = 14;
        static constexpr int kLabelFontSize = 12;
        static constexpr int kDescriptionFontSize = 11;
        static constexpr int kEdgeLabelFontSize = 11;
        static constexpr int kBadgeFontSize = 10;
        static constexpr int kTransitionMs = 300;
        static constexpr int kFlowIntervalMs = 40;
        static constexpr int kFullIterations = 300;
        static constexpr int kIncrementalIterations = 120;
        static constexpr int kControlInset = 12;
        static constexpr int kControlFocusMargin = 3;
        static constexpr int kToolTipSize = 8;

        struct Emphasis
        {
            QSet<const ShadGraphNode*> nodes;
            QSet<const ShadGraphEdge*> edges;
            QSet<const ShadGraphNode*> pathNodes;
            // 值为路径方向是否与连线方向一致
            QHash<const ShadGraphEdge*, bool> pathEdges;
            bool isActive{false};
        };

        static QString edgeKey(const QString& first, const QString& second);
        QPointF toScreen(const QPointF& logical) const;
        QPointF toLogical(const QPointF& screen) const;
        ShadGraphNode* nodeAt(const QPointF& screen) const;
        ShadGraphEdge* edgeAt(const QPointF& screen) const;
        bool edgeLine(const ShadGraphEdge* edge, QPointF& from, QPointF& to) const;
        QRectF nodeTextRect(const ShadGraphNode* node, const QFontMetricsF& labelMetrics, const QFontMetricsF& descriptionMetrics) const;
        void placeEdgeLabels() const;
        Emphasis emphasis() const;

        void refresh();
        void requestLayout();
        void relayoutAll();
        void flushLayout();
        void runLayout(bool isFull);
        void applyFit();
        void startTransition(const QHash<ShadGraphNode*, QPointF>& targets, bool isAnimated);
        void applyAnimation(qreal progress);
        void finishAnimation();
        bool fitTransform(const QList<QPointF>& positions, qreal& zoom, QPointF& offset) const;
        void zoomAround(const QPointF& screen, qreal zoom);
        void setHovered(ShadGraphNode* node, ShadGraphEdge* edge);
        void forgetNode(ShadGraphNode* node);
        void forgetEdge(ShadGraphEdge* edge);
        void destroyEdge(ShadGraphEdge* edge);
        void updateControls();
        void updateFlowTimer();
        void retranslate();

        void paint(QPainter& painter) const;
        void paintEdges(QPainter& painter, const Emphasis& state) const;
        void paintEdgeLabels(QPainter& painter, const Emphasis& state) const;
        void paintNodes(QPainter& painter, const Emphasis& state) const;

        QList<ShadGraphNode*> _nodes;
        QList<ShadGraphEdge*> _edges;
        QHash<QString, ShadGraphNode*> _nodeIndex;
        QHash<QString, ShadGraphEdge*> _edgeIndex;
        // 最近一次绘制的结果，命中测试共用
        mutable QHash<const ShadGraphEdge*, QRectF> _edgeLabelRects;

        ShadGraphType::Layout _layoutMode{ShadGraphType::ForceDirected};
        QString _centerNode;
        QString _selectedNode;
        QString _focusNode;
        QStringList _highlightedPath;
        QPointer<ShadGraphNode> _hoveredNode;
        QPointer<ShadGraphEdge> _hoveredEdge;

        qreal _zoom{1.0};
        QPointF _offset;
        bool _isAutoFit{true};

        int _updateDepth{0};
        bool _isLayoutNeeded{false};
        bool _isFullLayoutNeeded{false};
        bool _isLayoutQueued{false};
        bool _isLaidOut{false};

        QVariantAnimation* _animation{nullptr};
        QHash<ShadGraphNode*, QPointF> _fromPositions;
        QHash<ShadGraphNode*, QPointF> _toPositions;
        qreal _fromZoom{1.0};
        qreal _toZoom{1.0};
        QPointF _fromOffset;
        QPointF _toOffset;

        QTimer* _flowTimer{nullptr};
        qreal _dashOffset{0.0};

        ShadButtonGroup* _controls{nullptr};
        ShadButton* _fitButton{nullptr};
        ShadButton* _relayoutButton{nullptr};
        ShadButton* _zoomOutButton{nullptr};
        ShadButton* _zoomInButton{nullptr};

        QPointer<ShadGraphNode> _pressedNode;
        QPointer<ShadGraphEdge> _pressedEdge;
        QPointF _pressPosition;
        QPointF _lastPosition;
        bool _isPressed{false};
        bool _isDragging{false};
        bool _isDoubleClick{false};

        bool _isEdgeLabelsVisible{true};
        bool _isControlsVisible{true};
        bool _isPathAnimated{false};
        bool _isFocusVisible{false};
};

#endif // SHADGRAPHVIEWPRIVATE_H
