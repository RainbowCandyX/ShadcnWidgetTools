#ifndef SHADTERMINALPRIVATE_H
#define SHADTERMINALPRIVATE_H

#include <QByteArray>
#include <QColor>
#include <QElapsedTimer>
#include <QFont>
#include <QPoint>
#include <QRect>
#include <QRectF>
#include <QString>
#include <QtGlobal>

#include <array>

#include "ShadDef.h"
#include "ShadProperty.h"
#include "ShadStyleHelper.h"
#include "ShadTerminalParser.h"
#include "ShadTerminalScreen.h"

class QAction;
class QKeyEvent;
class QKeySequence;
class QPainter;
class QTimer;
class ShadDropdownMenu;
class ShadTerminal;
class ShadTerminalBackend;

class ShadTerminalPrivate
{
    SHAD_D_CREATE(ShadTerminal)

    public:
        ShadTerminalPrivate();
        ~ShadTerminalPrivate();

        static constexpr int kFrameInset = 1 + ShadStyleHelper::kFocusRingWidth;
        static constexpr int kPaddingX = 12;
        static constexpr int kPaddingY = 8;
        static constexpr int kDefaultColumns = 80;
        static constexpr int kDefaultRows = 24;
        static constexpr int kMinimumColumns = 20;
        static constexpr int kMinimumRows = 4;
        static constexpr int kDefaultScrollbackLines = 5000;
        static constexpr int kDefaultFontPixelSize = 13;
        static constexpr int kMinimumFontPixelSize = 6;
        static constexpr int kCursorBlinkIntervalMs = 530;
        static constexpr int kCursorLineWidth = 2;

        enum class SelectionMode
        {
            Character,
            Word,
            Line,
        };

        // line 为绝对行号，不随回滚行被丢弃而变化
        struct CellPosition
        {
            qint64 line{0};
            int column{0};
        };

        struct CellColors
        {
            QColor foreground;
            QColor background;
            bool hasBackground{false};
        };

        void applyFont();
        void applyThemeColors();
        void paintFrame();
        void paintContent(QPainter* painter, const QRect& exposedRect);
        void drawTextRun(QPainter* painter, const QString& text, qreal x, qreal y, int cellCount, const QColor& color, quint8 flags) const;

        void handleOutput(const QByteArray& data);
        void sendInput(const QByteArray& data);
        void updateGridSize();
        void syncScrollBar(qint64 oldFirstLine);
        void syncFollowing();
        void restartCursorBlink();
        void handleBackendFinished(ShadTerminalBackend* backend, int exitCode);

        QByteArray encodeKey(const QKeyEvent* event) const;
        static QKeySequence copySequence();
        static QKeySequence pasteSequence();
        static bool matchesSequence(const QKeyEvent* event, const QKeySequence& sequence);

        CellColors cellColors(const ShadTerminalCell& cell, bool isSelected, bool isCursor) const;
        QColor resolveColor(quint32 color, bool isForeground) const;
        const QFont& fontFor(quint8 flags) const;
        // 视口坐标，光标不在可见区域时为空
        QRectF cursorRect() const;
        int cursorViewRow() const;

        // isBoundary 为 true 时返回最近的格子边界，否则返回所在格子
        CellPosition positionAt(const QPoint& point, bool isBoundary) const;
        void wordRange(const CellPosition& position, CellPosition* start, CellPosition* end) const;
        void updateSelection(const CellPosition& current);
        void clearSelection();
        void selectAll();
        bool isSelected(qint64 line, int column) const;
        bool hasSelection() const;
        QString selectedText() const;

        ShadTerminalScreen _screen{kDefaultColumns, kDefaultRows, kDefaultScrollbackLines};
        ShadTerminalParser _parser{&_screen};
        std::array<QColor, 16> _ansiColors;
        QFont _font;
        QFont _boldFont;
        QFont _italicFont;
        QFont _boldItalicFont;
        QColor _foreground;
        QColor _background;
        QColor _cursorColor;
        QColor _selectionBackground;
        QColor _selectionForeground;
        QString _title;
        QString _preeditText;
        QElapsedTimer _doubleClickTimer;
        QPoint _doubleClickPosition;
        CellPosition _selectionStart;
        CellPosition _selectionEnd;
        CellPosition _anchorStart;
        CellPosition _anchorEnd;
        ShadTerminalBackend* _backend{nullptr};
        ShadDropdownMenu* _contextMenu{nullptr};
        QAction* _copyAction{nullptr};
        QAction* _pasteAction{nullptr};
        QTimer* _blinkTimer{nullptr};
        qreal _cellWidth{8.0};
        qreal _ascent{12.0};
        qreal _underlinePosition{1.0};
        qreal _strikeOutPosition{4.0};
        qreal _lineWidth{1.0};
        int _cellHeight{16};
        int _fontPixelSize{kDefaultFontPixelSize};
        ShadTerminalType::CursorShape _cursorShape{ShadTerminalType::Block};
        SelectionMode _selectionMode{SelectionMode::Character};
        bool _isSelecting{false};
        bool _isCursorBlink{true};
        bool _isCursorBlinkOn{true};
        bool _isFollowing{true};
        bool _isUpdating{false};
        bool _isFocusVisible{false};
};

#endif // SHADTERMINALPRIVATE_H
