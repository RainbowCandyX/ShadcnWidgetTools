#ifndef SHADHEXVIEWPRIVATE_H
#define SHADHEXVIEWPRIVATE_H

#include <QByteArray>
#include <QIODevice>
#include <QList>
#include <QMap>
#include <QMetaObject>
#include <QPoint>
#include <QPointer>
#include <QStaticText>
#include <QString>
#include <QtGlobal>

#include "ShadProperty.h"
#include "ShadStyleHelper.h"

class QAction;
class QKeyEvent;
class QPainter;
class QTimer;
class ShadDropdownMenu;
class ShadHexFindBar;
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
        static constexpr int kMaxUndoSteps = 1000;
        static constexpr qint64 kFindChunkSize = 1024 * 1024;
        static constexpr qint64 kMaxFindFillBytes = 64;
        static constexpr int kFindBarGap = 4;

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

        // 修改标记区间 [start, end)
        struct MarkRange
        {
            qint64 start{0};
            qint64 end{0};
        };

        // 把 [offset, offset + before.size()) 替换为 after；marks 为替换前该区间内的修改标记，仅内存数据源使用
        struct EditCommand
        {
            qint64 offset{0};
            QByteArray before;
            QByteArray after;
            QList<MarkRange> marks;
        };

        void applyFont();
        void updateMetrics();
        void updateLayout();
        void updateScrollBars();
        void paintFrame();
        void paintRows(QPainter* painter);

        void setSource(const QByteArray& data, QIODevice* device);
        // 设备数据源的结果已叠加未写回的修改
        QByteArray fetch(qint64 offset, qint64 length) const;
        // 直接读取设备，不经过缓存也不叠加修改
        QByteArray readDevice(qint64 offset, qint64 length) const;
        void applyChanges(QByteArray& bytes, qint64 offset) const;

        bool isMemorySource() const;
        bool canAppend() const;
        // 光标可到达的最大偏移，没有可放置光标的位置时为 -1
        qint64 maxCursor() const;
        qint64 editOffset() const;
        bool isModified() const;
        bool isByteModified(qint64 offset) const;

        bool replace(qint64 offset, qint64 removeLength, const QByteArray& bytes, qint64 cursor);
        void applyCommand(const EditCommand& command, bool isUndo);
        void pushCommand(const EditCommand& command);
        void finishEdit(bool wasModified, qint64 cursor);
        void writeDeviceBytes(qint64 offset, const QByteArray& bytes);
        void shiftMarks(qint64 offset, qint64 removeLength, qint64 insertLength);
        void addMark(qint64 start, qint64 end);
        QList<MarkRange> marksIn(qint64 start, qint64 end) const;
        void inputNibble(int nibble);
        void inputAscii(char value);
        void deleteBytes(bool backward);
        bool handleEditKey(QKeyEvent* event);
        bool isOverrideKey(const QKeyEvent* event) const;
        void undo();
        void redo();
        void cut();
        void paste();
        bool writeChanges();

        void ensureFindBar();
        void updateFindBarGeometry();
        void openFindBar();
        void findAgain(bool backward);
        void startFind(const QByteArray& pattern, bool backward);
        void stepFind();
        void finishFind(qint64 offset, qint64 length);
        void cancelFind();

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
        void resetContextMenu();

        QList<QStaticText> _hexTexts;
        QList<QStaticText> _asciiTexts;
        QStaticText _unknownHexText;
        QStaticText _unknownAsciiText;
        QByteArray _data;
        mutable QByteArray _cache;
        QPointer<QIODevice> _device;
        QMetaObject::Connection _deviceConnection;
        QString _placeholderText;
        QMap<qint64, char> _changes;
        QList<MarkRange> _marks;
        QList<EditCommand> _undoStack;
        QList<EditCommand> _redoStack;
        QByteArray _lastFindPattern;
        QByteArray _searchPattern;
        ShadHexFindBar* _findBar{nullptr};
        QTimer* _findTimer{nullptr};
        ShadDropdownMenu* _contextMenu{nullptr};
        QAction* _undoAction{nullptr};
        QAction* _redoAction{nullptr};
        QAction* _cutAction{nullptr};
        QAction* _copyHexAction{nullptr};
        QAction* _copyTextAction{nullptr};
        QAction* _pasteAction{nullptr};
        QAction* _selectAllAction{nullptr};
        QAction* _findAction{nullptr};
        qint64 _searchPosition{0};
        qint64 _searchLimit{0};
        qint64 _searchWrapPosition{0};
        qint64 _searchWrapLimit{0};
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
        // 内存数据源回到未修改状态时撤销栈的深度，-1 表示无法回到
        qsizetype _cleanDepth{0};
        Column _activeColumn{Column::Hex};
        bool _isReadOnly{true};
        bool _isOverwriteMode{true};
        bool _isLowNibble{false};
        bool _isSearchBackward{false};
        bool _isSearchWrapped{false};
        bool _isAsciiVisible{true};
        bool _isDragging{false};
        bool _isResizing{false};
        bool _isSeparatorHovered{false};
        bool _isSyncingScroll{false};
        bool _isFocusVisible{false};
};

#endif // SHADHEXVIEWPRIVATE_H
