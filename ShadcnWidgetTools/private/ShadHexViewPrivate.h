#ifndef SHADHEXVIEWPRIVATE_H
#define SHADHEXVIEWPRIVATE_H

#include <QByteArray>
#include <QIODevice>
#include <QList>
#include <QMetaObject>
#include <QPoint>
#include <QPointer>
#include <QStaticText>
#include <QString>
#include <QtGlobal>

#include "ShadProperty.h"
#include "ShadStyleHelper.h"

class QAction;
class QPainter;
class ShadDropdownMenu;
class ShadHexView;

class ShadHexViewPrivate
{
    SHAD_D_CREATE(ShadHexView)

    public:
        ShadHexViewPrivate();
        ~ShadHexViewPrivate();

        static constexpr int kFrameInset = 1 + ShadStyleHelper::kFocusRingWidth;
        static constexpr int kPaddingX = 12;
        static constexpr int kPaddingY = 8;
        static constexpr int kFontPixelSize = 13;
        static constexpr int kRowPaddingY = 2;
        static constexpr int kGroupSize = 8;
        static constexpr int kMinOffsetDigits = 8;
        static constexpr int kMaxBytesPerRow = 64;
        static constexpr int kSeparatorGrabWidth = 4;
        static constexpr qreal kActiveSeparatorWidth = 2.0;
        static constexpr int kDefaultHeight = 320;
        static constexpr int kMinHeight = 80;
        static constexpr qint64 kMaxScrollValue = 1 << 30;
        static constexpr qint64 kMaxCopyBytes = 4 * 1024 * 1024;

        enum class Column
        {
            Hex = 0,
            Ascii,
        };

        struct Hit
        {
            qint64 offset{-1};
            Column column{Column::Hex};
        };

        void applyFont();
        void updateMetrics();
        void updateLayout();
        void updateScrollBars();
        void paintFrame();
        void paintRows(QPainter* painter);

        void setSource(const QByteArray& data, QIODevice* device);
        QByteArray fetch(qint64 offset, qint64 length) const;

        qint64 rowCount() const;
        int visibleRows() const;
        qint64 maxTopRow() const;
        void setTopRow(qint64 row);
        void ensureVisible(qint64 offset);

        qreal hexX(int index) const;
        qreal asciiX(int index) const;
        // lockColumn 为 true 时按当前活动栏换算，用于拖动选择
        Hit hitTest(const QPoint& viewportPos, bool lockColumn) const;
        // 十六进制栏右侧分隔线在内容坐标中的位置
        qreal separatorX(int bytesPerRow) const;
        bool isOverSeparator(const QPoint& viewportPos) const;
        int bytesPerRowAt(qreal contentX) const;
        void setSeparatorHovered(bool hovered);

        void setRange(qint64 anchor, qint64 cursor);
        void moveCursor(qint64 offset, bool keepAnchor);
        qint64 selectionStart() const;
        qint64 selectionLength() const;
        void showContextMenu(const QPoint& globalPos);

        QList<QStaticText> _hexTexts;
        QList<QStaticText> _asciiTexts;
        QStaticText _unknownHexText;
        QStaticText _unknownAsciiText;
        QByteArray _data;
        mutable QByteArray _cache;
        QPointer<QIODevice> _device;
        QMetaObject::Connection _deviceConnection;
        QString _placeholderText;
        ShadDropdownMenu* _contextMenu{nullptr};
        QAction* _copyHexAction{nullptr};
        QAction* _copyTextAction{nullptr};
        QAction* _selectAllAction{nullptr};
        qint64 _size{0};
        mutable qint64 _cacheOffset{0};
        qint64 _topRow{0};
        qint64 _scrollScale{1};
        qint64 _anchor{-1};
        qint64 _cursor{-1};
        qint64 _resizeTopOffset{0};
        qreal _charWidth{8.0};
        qreal _hexLeft{0.0};
        qreal _asciiLeft{0.0};
        qreal _wheelRemainder{0.0};
        int _rowHeight{20};
        int _contentWidth{0};
        int _offsetDigits{kMinOffsetDigits};
        int _bytesPerRow{16};
        Column _activeColumn{Column::Hex};
        bool _isAsciiVisible{true};
        bool _isDragging{false};
        bool _isResizing{false};
        bool _isSeparatorHovered{false};
        bool _isSyncingScroll{false};
        bool _isFocusVisible{false};
};

#endif // SHADHEXVIEWPRIVATE_H
