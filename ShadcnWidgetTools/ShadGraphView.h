#ifndef SHADGRAPHVIEW_H
#define SHADGRAPHVIEW_H

#include <QList>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <QtGlobal>

#include "ShadDef.h"
#include "ShadProperty.h"

class QEvent;
class QFocusEvent;
class QHideEvent;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QResizeEvent;
class QShowEvent;
class QWheelEvent;
class ShadGraphEdge;
class ShadGraphNode;
class ShadGraphViewPrivate;

// 节点连线图，自动布局在组件显示之后进行
class SHADCN_EXPORT ShadGraphView : public QWidget
{
    Q_OBJECT
    SHAD_Q_CREATE(ShadGraphView)
    Q_PROPERTY(ShadGraphType::Layout layoutMode READ getLayoutMode WRITE setLayoutMode)
    Q_PROPERTY(QString centerNode READ getCenterNode WRITE setCenterNode)
    Q_PROPERTY(QString selectedNode READ getSelectedNode WRITE setSelectedNode NOTIFY selectedNodeChanged)
    Q_PROPERTY(QStringList highlightedPath READ getHighlightedPath WRITE setHighlightedPath)
    Q_PROPERTY(bool pathAnimated READ isPathAnimated WRITE setPathAnimated)
    Q_PROPERTY(qreal zoom READ getZoom WRITE setZoom)
    Q_PROPERTY(bool edgeLabelsVisible READ isEdgeLabelsVisible WRITE setEdgeLabelsVisible)
    Q_PROPERTY(bool controlsVisible READ isControlsVisible WRITE setControlsVisible)

    public:
        explicit ShadGraphView(QWidget* parent = nullptr);
        ~ShadGraphView() override;

        // id 已存在时返回已有节点
        ShadGraphNode* addNode(const QString& id, const QString& label = QString());
        // 每对节点只有一条连线，两端相同时返回 nullptr
        ShadGraphEdge* addEdge(const QString& sourceId, const QString& targetId);
        // 同时移除相连的连线
        void removeNode(const QString& id);
        void removeEdge(const QString& sourceId, const QString& targetId);
        void clear();
        ShadGraphNode* node(const QString& id) const;
        // 不区分方向
        ShadGraphEdge* edge(const QString& sourceId, const QString& targetId) const;
        QList<ShadGraphNode*> nodes() const;
        QList<ShadGraphEdge*> edges() const;

        // 期间的修改合并成一次布局，已有节点保持位置
        void beginUpdate();
        void endUpdate();

        void setLayoutMode(ShadGraphType::Layout mode);
        ShadGraphType::Layout getLayoutMode() const;

        // Radial 的圆心、Circular 的起点，空字符串取第一个节点
        void setCenterNode(const QString& id);
        QString getCenterNode() const;

        // 空列表取消高亮
        void setHighlightedPath(const QStringList& nodeIds);
        QStringList getHighlightedPath() const;

        // 高亮路径显示为流动的虚线
        void setPathAnimated(bool animated);
        bool isPathAnimated() const;

        // 空字符串取消选中
        void setSelectedNode(const QString& id);
        QString getSelectedNode() const;

        // 范围 0.2 到 4
        void setZoom(qreal zoom);
        qreal getZoom() const;

        void setEdgeLabelsVisible(bool visible);
        bool isEdgeLabelsVisible() const;

        // 右下角的按钮
        void setControlsVisible(bool visible);
        bool isControlsVisible() const;

        QSize sizeHint() const override;
        QSize minimumSizeHint() const override;

    public Q_SLOTS:
        // 重新计算全部未固定节点的位置
        void relayout();
        // 之后保持适应，直到用户平移或缩放
        void fitToView();
        void zoomIn();
        void zoomOut();

    Q_SIGNALS:
        void nodeClicked(const QString& id);
        void nodeDoubleClicked(const QString& id);
        void edgeClicked(const QString& sourceId, const QString& targetId);
        void backgroundClicked();
        void selectedNodeChanged(const QString& id);

    protected:
        bool event(QEvent* event) override;
        bool focusNextPrevChild(bool next) override;
        void changeEvent(QEvent* event) override;
        void resizeEvent(QResizeEvent* event) override;
        void showEvent(QShowEvent* event) override;
        void hideEvent(QHideEvent* event) override;
        void focusInEvent(QFocusEvent* event) override;
        void focusOutEvent(QFocusEvent* event) override;
        void keyPressEvent(QKeyEvent* event) override;
        void mousePressEvent(QMouseEvent* event) override;
        void mouseMoveEvent(QMouseEvent* event) override;
        void mouseReleaseEvent(QMouseEvent* event) override;
        void mouseDoubleClickEvent(QMouseEvent* event) override;
        void leaveEvent(QEvent* event) override;
        void wheelEvent(QWheelEvent* event) override;
        void paintEvent(QPaintEvent* event) override;
};

#endif // SHADGRAPHVIEW_H
