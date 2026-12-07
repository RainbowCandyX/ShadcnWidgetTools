#ifndef SHADTERMINALSCREEN_H
#define SHADTERMINALSCREEN_H

#include <QList>
#include <QString>
#include <QtGlobal>

struct ShadTerminalCell
{
    char32_t codePoint{U' '};
    quint32 foreground{0};
    quint32 background{0};
    quint8 flags{0};
    // 宽字符左半格为 2，右半格为 0
    quint8 width{1};
};

struct ShadTerminalLine
{
    QList<ShadTerminalCell> cells;
    // 自动换行续接到下一行
    bool isWrapped{false};
};

// 终端字符网格：主屏幕带回滚缓冲，备用屏幕不带；坐标均从 0 开始
class ShadTerminalScreen
{
    public:
        enum Flag : quint8
        {
            Bold = 0x01,
            Dim = 0x02,
            Italic = 0x04,
            Underline = 0x08,
            Inverse = 0x10,
            Strikethrough = 0x20,
        };

        // 颜色高 8 位为类型，低 24 位为索引或 RGB
        static constexpr quint32 kDefaultColor = 0;
        static constexpr quint32 kIndexedColor = 0x01000000;
        static constexpr quint32 kRgbColor = 0x02000000;
        static constexpr quint32 kColorTypeMask = 0xFF000000;
        static constexpr quint32 kColorValueMask = 0x00FFFFFF;
        static constexpr int kTabWidth = 8;

        struct Pen
        {
            quint32 foreground{kDefaultColor};
            quint32 background{kDefaultColor};
            quint8 flags{0};
        };

        ShadTerminalScreen(int columns, int rows, int scrollbackLimit);

        int columns() const;
        int rows() const;
        void resize(int columns, int rows);

        void setScrollbackLimit(int lines);
        int scrollbackLimit() const;

        // 当前屏幕的回滚行数，备用屏幕为 0
        int historySize() const;
        int lineCount() const;
        // index 范围为 [0, lineCount())，回滚行在前
        const ShadTerminalLine& line(int index) const;
        // 第 0 行的绝对行号，丢弃回滚行时增大；备用屏幕为 0
        qint64 firstLineNumber() const;

        int cursorX() const;
        int cursorY() const;
        bool isAlternateScreen() const;

        void setCursorVisible(bool visible);
        bool isCursorVisible() const;
        void setApplicationCursorKeys(bool enabled);
        bool isApplicationCursorKeys() const;
        void setBracketedPaste(bool enabled);
        bool isBracketedPaste() const;
        void setAutoWrap(bool enabled);
        void setInsertMode(bool enabled);

        Pen& pen();
        void resetPen();

        void print(char32_t codePoint);
        void carriageReturn();
        void lineFeed();
        void reverseIndex();
        void nextLine();
        void backspace();
        void horizontalTab();

        void cursorUp(int count);
        void cursorDown(int count);
        void cursorForward(int count);
        void cursorBackward(int count);
        void setCursorColumn(int column);
        void setCursorRow(int row);
        void setCursorPosition(int row, int column);

        void eraseInDisplay(int mode);
        void eraseInLine(int mode);
        void eraseCharacters(int count);
        void insertLines(int count);
        void deleteLines(int count);
        void insertCharacters(int count);
        void deleteCharacters(int count);
        void scrollUp(int count);
        void scrollDown(int count);
        // bottom 为 -1 表示最后一行；区域无效时忽略
        void setScrollRegion(int top, int bottom);

        void saveCursor();
        void restoreCursor();
        void setAlternateScreen(bool enabled, bool clear);

        void reset();
        void clearHistory();
        // 清空回滚并清屏，光标所在行移到第一行
        void clearAll();

        static int characterWidth(char32_t codePoint);
        static void appendCodePoint(QString& text, char32_t codePoint);

    private:
        struct SavedCursor
        {
            Pen pen;
            int x{0};
            int y{0};
            bool isPendingWrap{false};
            bool isValid{false};
        };

        QList<ShadTerminalLine>& activeLines();
        const QList<ShadTerminalLine>& activeLines() const;
        ShadTerminalCell blankCell() const;
        ShadTerminalLine blankLine() const;
        static ShadTerminalLine defaultLine(int columns);
        static void resizeLine(ShadTerminalLine& line, int columns);
        static void sanitizeLine(ShadTerminalLine& line);
        void fillCells(ShadTerminalLine& line, int from, int to);
        void index();
        void pushHistory(ShadTerminalLine&& line);
        void trimHistory();
        int resizeRows(QList<ShadTerminalLine>& lines, int rows, int cursorRow, bool keepsHistory);

        QList<ShadTerminalLine> _history;
        QList<ShadTerminalLine> _primary;
        QList<ShadTerminalLine> _alternate;
        SavedCursor _savedCursors[2];
        Pen _pen;
        qint64 _droppedLines{0};
        int _columns{0};
        int _rows{0};
        int _scrollbackLimit{0};
        int _cursorX{0};
        int _cursorY{0};
        int _scrollTop{0};
        int _scrollBottom{0};
        bool _isAlternate{false};
        bool _isPendingWrap{false};
        bool _isAutoWrap{true};
        bool _isInsertMode{false};
        bool _isCursorVisible{true};
        bool _isApplicationCursorKeys{false};
        bool _isBracketedPaste{false};
};

#endif // SHADTERMINALSCREEN_H
