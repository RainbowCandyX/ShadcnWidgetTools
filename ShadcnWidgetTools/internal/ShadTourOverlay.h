#ifndef SHADTOUROVERLAY_H
#define SHADTOUROVERLAY_H

#include <QList>
#include <QMetaObject>
#include <QPointer>
#include <QRect>
#include <QRectF>
#include <QWidget>
#include <QtGlobal>

#include "ShadDef.h"

class QContextMenuEvent;
class QEvent;
class QMouseEvent;
class QObject;
class QPaintEvent;
class QResizeEvent;
class QWheelEvent;
class ShadFrameAnimation;
class ShadTourCard;

// ShadTour 盖在窗口上的遮罩：在目标处镂空，拦截全部鼠标事件，并负责摆放步骤卡片
class ShadTourOverlay : public QWidget
{
    Q_OBJECT

    public:
        explicit ShadTourOverlay(QWidget* window);
        ~ShadTourOverlay() override;

        ShadTourCard* card() const;
        void setMaskVisible(bool visible);
        void setSpotlightPadding(int padding);
        // target 为空、不可见或不在本窗口时卡片居中且不镂空；之后跟踪目标的位置与尺寸变化
        void setTarget(QWidget* target, ShadPlacementType::Side side, ShadPlacementType::Align align, bool animated);
        // 窗口圆角除外
        void bringToFront();
        // 非当前遮罩只有蒙层：隐藏卡片、不镂空、不跟踪目标；默认为当前遮罩
        void setCurrent(bool current);

    Q_SIGNALS:
        // 按下卡片之外的区域
        void maskPressed();
        // 所在窗口被隐藏或关闭，不含最小化等由系统发起的隐藏
        void windowHidden();

    protected:
        bool event(QEvent* event) override;
        bool eventFilter(QObject* watched, QEvent* event) override;
        void resizeEvent(QResizeEvent* event) override;
        void paintEvent(QPaintEvent* event) override;
        void mousePressEvent(QMouseEvent* event) override;
        void mouseReleaseEvent(QMouseEvent* event) override;
        void mouseDoubleClickEvent(QMouseEvent* event) override;
        void mouseMoveEvent(QMouseEvent* event) override;
        void wheelEvent(QWheelEvent* event) override;
        void contextMenuEvent(QContextMenuEvent* event) override;

    private:
        void watchTarget();
        void unwatchTarget();
        void updateTarget(bool animated);
        void layoutCard();
        QRectF spotlightRect() const;

        QWidget* _window{nullptr};
        ShadTourCard* _card{nullptr};
        ShadFrameAnimation* _animation{nullptr};
        QPointer<QWidget> _target;
        QList<QPointer<QWidget>> _watchedWidgets;
        QMetaObject::Connection _targetConnection;
        ShadPlacementType::Side _side{ShadPlacementType::Bottom};
        ShadPlacementType::Align _align{ShadPlacementType::Center};
        // 目标外扩后的矩形，窗口坐标
        QRect _anchorRect;
        QRectF _fromRect;
        QRectF _toRect;
        qreal _progress{1.0};
        int _padding{4};
        bool _hasTarget{false};
        bool _isMaskVisible{true};
        bool _isCurrent{true};
};

#endif // SHADTOUROVERLAY_H
