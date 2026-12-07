#include "ShadTerminalScreen.h"

#include <QChar>
#include <QList>
#include <QString>
#include <QtGlobal>

#include <algorithm>
#include <iterator>
#include <utility>

namespace
{
    struct WideRange
    {
        char32_t first;
        char32_t last;
    };

    // 按 first 升序排列，供二分查找
    constexpr WideRange kWideRanges[] = {
        {0x1100, 0x115F}, {0x231A, 0x231B}, {0x2329, 0x232A}, {0x23E9, 0x23EC}, {0x23F0, 0x23F0}, {0x23F3, 0x23F3},
        {0x25FD, 0x25FE}, {0x2614, 0x2615}, {0x2648, 0x2653}, {0x267F, 0x267F}, {0x2693, 0x2693}, {0x26A1, 0x26A1},
        {0x26AA, 0x26AB}, {0x26BD, 0x26BE}, {0x26C4, 0x26C5}, {0x26CE, 0x26CE}, {0x26D4, 0x26D4}, {0x26EA, 0x26EA},
        {0x26F2, 0x26F3}, {0x26F5, 0x26F5}, {0x26FA, 0x26FA}, {0x26FD, 0x26FD}, {0x2705, 0x2705}, {0x270A, 0x270B},
        {0x2728, 0x2728}, {0x274C, 0x274C}, {0x274E, 0x274E}, {0x2753, 0x2755}, {0x2757, 0x2757}, {0x2795, 0x2797},
        {0x27B0, 0x27B0}, {0x27BF, 0x27BF}, {0x2B1B, 0x2B1C}, {0x2B50, 0x2B50}, {0x2B55, 0x2B55}, {0x2E80, 0x303E},
        {0x3041, 0x33FF}, {0x3400, 0x4DBF}, {0x4E00, 0x9FFF}, {0xA000, 0xA4CF}, {0xA960, 0xA97F}, {0xAC00, 0xD7A3},
        {0xF900, 0xFAFF}, {0xFE10, 0xFE19}, {0xFE30, 0xFE6F}, {0xFF00, 0xFF60}, {0xFFE0, 0xFFE6}, {0x16FE0, 0x16FE4},
        {0x17000, 0x18CFF}, {0x1B000, 0x1B2FF}, {0x1F004, 0x1F004}, {0x1F0CF, 0x1F0CF}, {0x1F18E, 0x1F18E}, {0x1F191, 0x1F19A},
        {0x1F200, 0x1F202}, {0x1F210, 0x1F23B}, {0x1F240, 0x1F248}, {0x1F250, 0x1F251}, {0x1F260, 0x1F265}, {0x1F300, 0x1F64F},
        {0x1F680, 0x1F6FF}, {0x1F7E0, 0x1F7EB}, {0x1F90C, 0x1F9FF}, {0x1FA70, 0x1FAFF}, {0x20000, 0x2FFFD}, {0x30000, 0x3FFFD},
    };

    void clearCell(ShadTerminalCell& cell)
    {
        cell.codePoint = U' ';
        cell.width = 1;
    }

    // 覆盖 [from, to) 后修复被拆开的宽字符
    void repairNeighbors(ShadTerminalLine& line, int from, int to)
    {
        const int size = int(line.cells.size());
        if (from > 0 && from <= size && line.cells.at(from - 1).width == 2)
        {
            clearCell(line.cells[from - 1]);
        }
        if (to >= 0 && to < size && line.cells.at(to).width == 0)
        {
            clearCell(line.cells[to]);
        }
    }
} // namespace

ShadTerminalScreen::ShadTerminalScreen(int columns, int rows, int scrollbackLimit)
    : _columns(qMax(1, columns)), _rows(qMax(1, rows)), _scrollbackLimit(qMax(0, scrollbackLimit))
{
    _scrollBottom = _rows - 1;
    for (int row = 0; row < _rows; ++row)
    {
        _primary.append(defaultLine(_columns));
        _alternate.append(defaultLine(_columns));
    }
}

int ShadTerminalScreen::columns() const
{
    return _columns;
}

int ShadTerminalScreen::rows() const
{
    return _rows;
}

void ShadTerminalScreen::resize(int columns, int rows)
{
    columns = qMax(1, columns);
    rows = qMax(1, rows);
    if (columns == _columns && rows == _rows)
    {
        return;
    }
    if (columns != _columns)
    {
        _columns = columns;
        for (ShadTerminalLine& line : _primary)
        {
            resizeLine(line, _columns);
        }
        for (ShadTerminalLine& line : _alternate)
        {
            resizeLine(line, _columns);
        }
    }
    if (_isAlternate)
    {
        SavedCursor& primaryCursor = _savedCursors[0];
        const int primaryRow = resizeRows(_primary, rows, primaryCursor.isValid ? primaryCursor.y : int(_primary.size()) - 1, true);
        if (primaryCursor.isValid)
        {
            primaryCursor.y = primaryRow;
        }
        _cursorY = resizeRows(_alternate, rows, _cursorY, false);
    }
    else
    {
        _cursorY = resizeRows(_primary, rows, _cursorY, true);
        resizeRows(_alternate, rows, 0, false);
    }
    _rows = rows;
    _cursorX = qBound(0, _cursorX, _columns - 1);
    _cursorY = qBound(0, _cursorY, _rows - 1);
    for (SavedCursor& saved : _savedCursors)
    {
        saved.x = qBound(0, saved.x, _columns - 1);
        saved.y = qBound(0, saved.y, _rows - 1);
    }
    _scrollTop = 0;
    _scrollBottom = _rows - 1;
    _isPendingWrap = false;
}

void ShadTerminalScreen::setScrollbackLimit(int lines)
{
    _scrollbackLimit = qMax(0, lines);
    trimHistory();
}

int ShadTerminalScreen::scrollbackLimit() const
{
    return _scrollbackLimit;
}

int ShadTerminalScreen::historySize() const
{
    return _isAlternate ? 0 : int(_history.size());
}

int ShadTerminalScreen::lineCount() const
{
    return historySize() + _rows;
}

const ShadTerminalLine& ShadTerminalScreen::line(int index) const
{
    const int historyCount = historySize();
    if (index >= 0 && index < historyCount)
    {
        return _history.at(index);
    }
    return activeLines().at(qBound(0, index - historyCount, _rows - 1));
}

qint64 ShadTerminalScreen::firstLineNumber() const
{
    return _isAlternate ? 0 : _droppedLines;
}

int ShadTerminalScreen::cursorX() const
{
    return _cursorX;
}

int ShadTerminalScreen::cursorY() const
{
    return _cursorY;
}

bool ShadTerminalScreen::isAlternateScreen() const
{
    return _isAlternate;
}

void ShadTerminalScreen::setCursorVisible(bool visible)
{
    _isCursorVisible = visible;
}

bool ShadTerminalScreen::isCursorVisible() const
{
    return _isCursorVisible;
}

void ShadTerminalScreen::setApplicationCursorKeys(bool enabled)
{
    _isApplicationCursorKeys = enabled;
}

bool ShadTerminalScreen::isApplicationCursorKeys() const
{
    return _isApplicationCursorKeys;
}

void ShadTerminalScreen::setBracketedPaste(bool enabled)
{
    _isBracketedPaste = enabled;
}

bool ShadTerminalScreen::isBracketedPaste() const
{
    return _isBracketedPaste;
}

void ShadTerminalScreen::setAutoWrap(bool enabled)
{
    _isAutoWrap = enabled;
    if (!enabled)
    {
        _isPendingWrap = false;
    }
}

void ShadTerminalScreen::setInsertMode(bool enabled)
{
    _isInsertMode = enabled;
}

ShadTerminalScreen::Pen& ShadTerminalScreen::pen()
{
    return _pen;
}

void ShadTerminalScreen::resetPen()
{
    _pen = Pen();
}

void ShadTerminalScreen::print(char32_t codePoint)
{
    const int width = characterWidth(codePoint);
    if (width <= 0 || width > _columns)
    {
        return;
    }
    if (_isPendingWrap)
    {
        _isPendingWrap = false;
        if (_isAutoWrap)
        {
            activeLines()[_cursorY].isWrapped = true;
            index();
            _cursorX = 0;
        }
    }
    if (width == 2 && _cursorX == _columns - 1)
    {
        if (!_isAutoWrap)
        {
            return;
        }
        ShadTerminalLine& lastLine = activeLines()[_cursorY];
        lastLine.cells[_cursorX] = blankCell();
        repairNeighbors(lastLine, _cursorX, _cursorX + 1);
        lastLine.isWrapped = true;
        index();
        _cursorX = 0;
    }
    ShadTerminalLine& line = activeLines()[_cursorY];
    if (_isInsertMode)
    {
        line.cells.insert(_cursorX, width, blankCell());
        line.cells.resize(_columns);
        sanitizeLine(line);
    }
    ShadTerminalCell cell;
    cell.codePoint = codePoint;
    cell.foreground = _pen.foreground;
    cell.background = _pen.background;
    cell.flags = _pen.flags;
    cell.width = quint8(width);
    line.cells[_cursorX] = cell;
    if (width == 2)
    {
        cell.codePoint = 0;
        cell.width = 0;
        line.cells[_cursorX + 1] = cell;
    }
    repairNeighbors(line, _cursorX, _cursorX + width);
    _cursorX += width;
    if (_cursorX >= _columns)
    {
        _cursorX = _columns - 1;
        _isPendingWrap = _isAutoWrap;
    }
}

void ShadTerminalScreen::carriageReturn()
{
    _cursorX = 0;
    _isPendingWrap = false;
}

void ShadTerminalScreen::lineFeed()
{
    _isPendingWrap = false;
    index();
}

void ShadTerminalScreen::reverseIndex()
{
    _isPendingWrap = false;
    if (_cursorY == _scrollTop)
    {
        scrollDown(1);
    }
    else if (_cursorY > 0)
    {
        --_cursorY;
    }
}

void ShadTerminalScreen::nextLine()
{
    carriageReturn();
    lineFeed();
}

void ShadTerminalScreen::backspace()
{
    _isPendingWrap = false;
    if (_cursorX > 0)
    {
        --_cursorX;
    }
}

void ShadTerminalScreen::horizontalTab()
{
    _isPendingWrap = false;
    _cursorX = qMin(_columns - 1, (_cursorX / kTabWidth + 1) * kTabWidth);
}

void ShadTerminalScreen::cursorUp(int count)
{
    const int top = _cursorY >= _scrollTop ? _scrollTop : 0;
    _cursorY = qMax(top, _cursorY - qMax(1, count));
    _isPendingWrap = false;
}

void ShadTerminalScreen::cursorDown(int count)
{
    const int bottom = _cursorY <= _scrollBottom ? _scrollBottom : _rows - 1;
    _cursorY = qMin(bottom, _cursorY + qMax(1, count));
    _isPendingWrap = false;
}

void ShadTerminalScreen::cursorForward(int count)
{
    _cursorX = qMin(_columns - 1, _cursorX + qMax(1, count));
    _isPendingWrap = false;
}

void ShadTerminalScreen::cursorBackward(int count)
{
    _cursorX = qMax(0, _cursorX - qMax(1, count));
    _isPendingWrap = false;
}

void ShadTerminalScreen::setCursorColumn(int column)
{
    _cursorX = qBound(0, column, _columns - 1);
    _isPendingWrap = false;
}

void ShadTerminalScreen::setCursorRow(int row)
{
    _cursorY = qBound(0, row, _rows - 1);
    _isPendingWrap = false;
}

void ShadTerminalScreen::setCursorPosition(int row, int column)
{
    setCursorRow(row);
    setCursorColumn(column);
}

void ShadTerminalScreen::eraseInDisplay(int mode)
{
    QList<ShadTerminalLine>& lines = activeLines();
    switch (mode)
    {
        case 0:
            eraseInLine(0);
            for (int row = _cursorY + 1; row < _rows; ++row)
            {
                lines[row] = blankLine();
            }
            break;
        case 1:
            for (int row = 0; row < _cursorY; ++row)
            {
                lines[row] = blankLine();
            }
            eraseInLine(1);
            break;
        case 2:
            for (int row = 0; row < _rows; ++row)
            {
                lines[row] = blankLine();
            }
            _isPendingWrap = false;
            break;
        case 3:
            clearHistory();
            break;
        default:
            break;
    }
}

void ShadTerminalScreen::eraseInLine(int mode)
{
    ShadTerminalLine& line = activeLines()[_cursorY];
    switch (mode)
    {
        case 0:
            fillCells(line, _cursorX, _columns);
            line.isWrapped = false;
            break;
        case 1:
            fillCells(line, 0, _cursorX + 1);
            break;
        case 2:
            fillCells(line, 0, _columns);
            line.isWrapped = false;
            break;
        default:
            return;
    }
    _isPendingWrap = false;
}

void ShadTerminalScreen::eraseCharacters(int count)
{
    fillCells(activeLines()[_cursorY], _cursorX, _cursorX + qMax(1, count));
    _isPendingWrap = false;
}

void ShadTerminalScreen::insertLines(int count)
{
    if (_cursorY < _scrollTop || _cursorY > _scrollBottom)
    {
        return;
    }
    QList<ShadTerminalLine>& lines = activeLines();
    const int total = qMin(qMax(1, count), _scrollBottom - _cursorY + 1);
    for (int index = 0; index < total; ++index)
    {
        lines.removeAt(_scrollBottom);
        lines.insert(_cursorY, blankLine());
    }
    _cursorX = 0;
    _isPendingWrap = false;
}

void ShadTerminalScreen::deleteLines(int count)
{
    if (_cursorY < _scrollTop || _cursorY > _scrollBottom)
    {
        return;
    }
    QList<ShadTerminalLine>& lines = activeLines();
    const int total = qMin(qMax(1, count), _scrollBottom - _cursorY + 1);
    for (int index = 0; index < total; ++index)
    {
        lines.removeAt(_cursorY);
        lines.insert(_scrollBottom, blankLine());
    }
    _cursorX = 0;
    _isPendingWrap = false;
}

void ShadTerminalScreen::insertCharacters(int count)
{
    ShadTerminalLine& line = activeLines()[_cursorY];
    const int total = qMin(qMax(1, count), _columns - _cursorX);
    line.cells.insert(_cursorX, total, blankCell());
    line.cells.resize(_columns);
    sanitizeLine(line);
    _isPendingWrap = false;
}

void ShadTerminalScreen::deleteCharacters(int count)
{
    ShadTerminalLine& line = activeLines()[_cursorY];
    const int total = qMin(qMax(1, count), _columns - _cursorX);
    line.cells.remove(_cursorX, total);
    line.cells.resize(_columns, blankCell());
    sanitizeLine(line);
    _isPendingWrap = false;
}

void ShadTerminalScreen::scrollUp(int count)
{
    QList<ShadTerminalLine>& lines = activeLines();
    const int total = qBound(1, count, _scrollBottom - _scrollTop + 1);
    for (int index = 0; index < total; ++index)
    {
        ShadTerminalLine removed = lines.takeAt(_scrollTop);
        if (!_isAlternate && _scrollTop == 0)
        {
            pushHistory(std::move(removed));
        }
        lines.insert(_scrollBottom, blankLine());
    }
}

void ShadTerminalScreen::scrollDown(int count)
{
    QList<ShadTerminalLine>& lines = activeLines();
    const int total = qBound(1, count, _scrollBottom - _scrollTop + 1);
    for (int index = 0; index < total; ++index)
    {
        lines.removeAt(_scrollBottom);
        lines.insert(_scrollTop, blankLine());
    }
}

void ShadTerminalScreen::setScrollRegion(int top, int bottom)
{
    if (bottom < 0)
    {
        bottom = _rows - 1;
    }
    if (top < 0 || top >= bottom || bottom >= _rows)
    {
        return;
    }
    _scrollTop = top;
    _scrollBottom = bottom;
    _cursorX = 0;
    _cursorY = 0;
    _isPendingWrap = false;
}

void ShadTerminalScreen::saveCursor()
{
    SavedCursor& saved = _savedCursors[_isAlternate ? 1 : 0];
    saved.pen = _pen;
    saved.x = _cursorX;
    saved.y = _cursorY;
    saved.isPendingWrap = _isPendingWrap;
    saved.isValid = true;
}

void ShadTerminalScreen::restoreCursor()
{
    const SavedCursor& saved = _savedCursors[_isAlternate ? 1 : 0];
    if (!saved.isValid)
    {
        resetPen();
        _cursorX = 0;
        _cursorY = 0;
        _isPendingWrap = false;
        return;
    }
    _pen = saved.pen;
    _cursorX = qBound(0, saved.x, _columns - 1);
    _cursorY = qBound(0, saved.y, _rows - 1);
    _isPendingWrap = saved.isPendingWrap && _isAutoWrap;
}

void ShadTerminalScreen::setAlternateScreen(bool enabled, bool clear)
{
    if (enabled && clear)
    {
        for (int row = 0; row < _rows; ++row)
        {
            _alternate[row] = defaultLine(_columns);
        }
    }
    _isAlternate = enabled;
    _scrollTop = 0;
    _scrollBottom = _rows - 1;
    _isPendingWrap = false;
}

void ShadTerminalScreen::reset()
{
    for (int row = 0; row < _rows; ++row)
    {
        _primary[row] = defaultLine(_columns);
        _alternate[row] = defaultLine(_columns);
    }
    for (SavedCursor& saved : _savedCursors)
    {
        saved = SavedCursor();
    }
    resetPen();
    _cursorX = 0;
    _cursorY = 0;
    _scrollTop = 0;
    _scrollBottom = _rows - 1;
    _isAlternate = false;
    _isPendingWrap = false;
    _isAutoWrap = true;
    _isInsertMode = false;
    _isCursorVisible = true;
    _isApplicationCursorKeys = false;
    _isBracketedPaste = false;
}

void ShadTerminalScreen::clearHistory()
{
    _droppedLines += _history.size();
    _history.clear();
}

void ShadTerminalScreen::clearAll()
{
    clearHistory();
    QList<ShadTerminalLine>& lines = activeLines();
    ShadTerminalLine cursorLine = lines.at(_cursorY);
    cursorLine.isWrapped = false;
    for (int row = 0; row < _rows; ++row)
    {
        lines[row] = defaultLine(_columns);
    }
    lines[0] = std::move(cursorLine);
    _cursorY = 0;
}

int ShadTerminalScreen::characterWidth(char32_t codePoint)
{
    if (codePoint < 0x20 || (codePoint >= 0x7F && codePoint < 0xA0))
    {
        return 0;
    }
    if (codePoint < 0x300)
    {
        return 1;
    }
    const QChar::Category category = QChar::category(codePoint);
    if (category == QChar::Mark_NonSpacing || category == QChar::Mark_Enclosing || category == QChar::Other_Format)
    {
        return 0;
    }
    if (codePoint < 0x1100)
    {
        return 1;
    }
    const WideRange* range = std::lower_bound(std::begin(kWideRanges), std::end(kWideRanges), codePoint, [](const WideRange& item, char32_t value) { return item.last < value; });
    return range != std::end(kWideRanges) && range->first <= codePoint ? 2 : 1;
}

void ShadTerminalScreen::appendCodePoint(QString& text, char32_t codePoint)
{
    if (QChar::requiresSurrogates(codePoint))
    {
        text.append(QChar(QChar::highSurrogate(codePoint)));
        text.append(QChar(QChar::lowSurrogate(codePoint)));
        return;
    }
    text.append(QChar(char16_t(codePoint)));
}

QList<ShadTerminalLine>& ShadTerminalScreen::activeLines()
{
    return _isAlternate ? _alternate : _primary;
}

const QList<ShadTerminalLine>& ShadTerminalScreen::activeLines() const
{
    return _isAlternate ? _alternate : _primary;
}

ShadTerminalCell ShadTerminalScreen::blankCell() const
{
    ShadTerminalCell cell;
    cell.background = _pen.background;
    return cell;
}

ShadTerminalLine ShadTerminalScreen::blankLine() const
{
    ShadTerminalLine line;
    line.cells = QList<ShadTerminalCell>(_columns, blankCell());
    return line;
}

ShadTerminalLine ShadTerminalScreen::defaultLine(int columns)
{
    ShadTerminalLine line;
    line.cells = QList<ShadTerminalCell>(columns, ShadTerminalCell());
    return line;
}

void ShadTerminalScreen::resizeLine(ShadTerminalLine& line, int columns)
{
    line.cells.resize(columns, ShadTerminalCell());
    sanitizeLine(line);
}

void ShadTerminalScreen::sanitizeLine(ShadTerminalLine& line)
{
    const int size = int(line.cells.size());
    for (int column = 0; column < size; ++column)
    {
        ShadTerminalCell& cell = line.cells[column];
        if (cell.width == 0 && (column == 0 || line.cells.at(column - 1).width != 2))
        {
            clearCell(cell);
        }
        else if (cell.width == 2 && (column + 1 >= size || line.cells.at(column + 1).width != 0))
        {
            clearCell(cell);
        }
    }
}

void ShadTerminalScreen::fillCells(ShadTerminalLine& line, int from, int to)
{
    const int begin = qMax(0, from);
    const int end = qMin(int(line.cells.size()), to);
    if (begin >= end)
    {
        return;
    }
    const ShadTerminalCell blank = blankCell();
    for (int column = begin; column < end; ++column)
    {
        line.cells[column] = blank;
    }
    repairNeighbors(line, begin, end);
}

void ShadTerminalScreen::index()
{
    if (_cursorY == _scrollBottom)
    {
        scrollUp(1);
    }
    else if (_cursorY < _rows - 1)
    {
        ++_cursorY;
    }
}

void ShadTerminalScreen::pushHistory(ShadTerminalLine&& line)
{
    if (_scrollbackLimit <= 0)
    {
        ++_droppedLines;
        return;
    }
    _history.append(std::move(line));
    trimHistory();
}

void ShadTerminalScreen::trimHistory()
{
    const int excess = int(_history.size()) - _scrollbackLimit;
    if (excess <= 0)
    {
        return;
    }
    _history.remove(0, excess);
    _droppedLines += excess;
}

int ShadTerminalScreen::resizeRows(QList<ShadTerminalLine>& lines, int rows, int cursorRow, bool keepsHistory)
{
    int excess = int(lines.size()) - rows;
    while (excess > 0 && int(lines.size()) - 1 > cursorRow)
    {
        lines.removeLast();
        --excess;
    }
    while (excess > 0)
    {
        ShadTerminalLine removed = lines.takeFirst();
        if (keepsHistory)
        {
            pushHistory(std::move(removed));
        }
        --cursorRow;
        --excess;
    }
    int added = rows - int(lines.size());
    while (added > 0 && keepsHistory && !_history.isEmpty())
    {
        ShadTerminalLine restored = _history.takeLast();
        resizeLine(restored, _columns);
        lines.prepend(std::move(restored));
        ++cursorRow;
        --added;
    }
    while (added > 0)
    {
        lines.append(defaultLine(_columns));
        --added;
    }
    return qMax(0, cursorRow);
}
