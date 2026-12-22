#ifndef SHADTOUCHSCROLLER_H
#define SHADTOUCHSCROLLER_H

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QtGlobal>

#include <functional>

class QAbstractScrollArea;
class QEvent;
class QMouseEvent;
class QScrollEvent;
class QScrollPrepareEvent;
class QScroller;
class QWidget;

// 触摸屏单指拖动滚动，用触摸合成的鼠标事件驱动 QScroller
// 嵌套的滚动区域按拖动方向选择最内层可滚动的一个
class ShadTouchScroller : public QObject
{
    Q_OBJECT

    public:
        using UnitFunction = std::function<qreal()>;
        using StateFunction = std::function<void(bool isScrolling)>;

        // verticalUnit 返回竖向滚动条每个单位对应的像素数，默认 QPlainTextEdit 为行高，其余为 1
        static void install(QAbstractScrollArea* area, const UnitFunction& verticalUnit = UnitFunction(), const StateFunction& stateChanged = StateFunction());
        // 在标记的组件上拖动时不滚动外层，滑块与分隔条不需要标记
        static void setDragConsumer(QWidget* widget, bool isConsumer = true);

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override;

    private:
        struct Entry
        {
            UnitFunction verticalUnit;
            StateFunction stateChanged;
            QPointer<QScroller> scroller;
        };

        explicit ShadTouchScroller(QObject* parent);
        ~ShadTouchScroller() override;

        static ShadTouchScroller* instance();
        static bool isDragConsumer(const QWidget* widget);
        // 横向滚动条数值从右侧算起
        static bool isMirrored(const QAbstractScrollArea* area);

        bool handlePress(QWidget* widget, const QMouseEvent* event);
        bool handleMove(const QMouseEvent* event);
        bool handleRelease(const QMouseEvent* event);
        bool handlePrepare(QObject* watched, QScrollPrepareEvent* event);
        bool handleScroll(QObject* watched, const QScrollEvent* event);

        void findAreas(QWidget* widget);
        QAbstractScrollArea* areaOfViewport(QObject* watched) const;
        QScroller* scrollerOf(QAbstractScrollArea* area);
        void sendInput(QAbstractScrollArea* area, int input, const QPointF& globalPos);
        void stopScroller(QAbstractScrollArea* area);
        // 在组件之外松开，使按下的组件取消点击
        void cancelPress();
        void reset();
        qreal verticalUnit(const QAbstractScrollArea* area) const;

        QHash<const QObject*, Entry> _entries;
        QElapsedTimer _clock;
        QPointer<QWidget> _pressWidget;
        QPointer<QAbstractScrollArea> _verticalArea;
        QPointer<QAbstractScrollArea> _horizontalArea;
        QPointer<QAbstractScrollArea> _activeArea;
        QPointF _pressPos;
        QPointF _startOffset;
        quint64 _pressTimestamp{0};
        bool _isPressed{false};
        bool _isDecided{false};
        // 本次按下只用于停止惯性滚动
        bool _isCaught{false};
        bool _isForwarding{false};
};

#endif // SHADTOUCHSCROLLER_H
