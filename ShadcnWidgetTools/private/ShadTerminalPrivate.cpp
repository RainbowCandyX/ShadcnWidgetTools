#include "ShadTerminalPrivate.h"

#include <QChar>
#include <QCoreApplication>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QInputMethod>
#include <QKeyCombination>
#include <QKeyEvent>
#include <QKeySequence>
#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QScrollBar>
#include <QSize>
#include <QTimer>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtGlobal>
#include <QtMath>

#include <utility>

#include "ShadTerminal.h"
#include "ShadTerminalBackend.h"
#include "ShadTheme.h"

namespace
{
    constexpr quint32 kLightAnsiColors[16] = {
        0x18181b, 0xdc2626, 0x16a34a, 0xca8a04, 0x2563eb, 0x9333ea, 0x0891b2, 0xa1a1aa,
        0x52525b, 0xef4444, 0x22c55e, 0xeab308, 0x3b82f6, 0xa855f7, 0x06b6d4, 0xd4d4d8,
    };
    constexpr quint32 kDarkAnsiColors[16] = {
        0x3f3f46, 0xf87171, 0x4ade80, 0xfacc15, 0x60a5fa, 0xc084fc, 0x22d3ee, 0xd4d4d8,
        0x71717a, 0xfca5a5, 0x86efac, 0xfde047, 0x93c5fd, 0xd8b4fe, 0x67e8f9, 0xfafafa,
    };
    constexpr qreal kDimOpacity = 0.5;

    bool isWordCharacter(char32_t codePoint)
    {
        if (QChar::isLetterOrNumber(codePoint))
        {
            return true;
        }
        switch (codePoint)
        {
            case U'_':
            case U'-':
            case U'.':
            case U'/':
            case U'~':
            case U':':
            case U'@':
            case U'+':
            case U'%':
            case U'#':
                return true;
            default:
                return false;
        }
    }

    // 0 为空白，1 为单词字符，2 为其他符号
    int characterClass(const ShadTerminalLine& line, int column)
    {
        const ShadTerminalCell* cell = &line.cells.at(column);
        if (cell->width == 0 && column > 0)
        {
            cell = &line.cells.at(column - 1);
        }
        if (cell->codePoint == 0 || cell->codePoint == U' ')
        {
            return 0;
        }
        return isWordCharacter(cell->codePoint) ? 1 : 2;
    }

    bool isBlankLine(const ShadTerminalLine& line)
    {
        for (const ShadTerminalCell& cell : line.cells)
        {
            if (cell.codePoint != U' ' && cell.codePoint != 0)
            {
                return false;
            }
        }
        return true;
    }

    bool isBefore(const ShadTerminalPrivate::CellPosition& first, const ShadTerminalPrivate::CellPosition& second)
    {
        return first.line < second.line || (first.line == second.line && first.column < second.column);
    }

    int cubeLevel(int value)
    {
        return value == 0 ? 0 : 55 + value * 40;
    }
} // namespace

ShadTerminalPrivate::ShadTerminalPrivate()
{
}

ShadTerminalPrivate::~ShadTerminalPrivate()
{
}

void ShadTerminalPrivate::applyFont()
{
    Q_Q(ShadTerminal);
    QFont font = q->font();
    font.setFamilies(ShadStyleHelper::monospaceFontFamilies());
    font.setStyleHint(QFont::Monospace);
    font.setStyleStrategy(QFont::PreferNoShaping);
    font.setFixedPitch(true);
    font.setKerning(false);
    font.setPixelSize(_fontPixelSize);
    font.setWeight(QFont::Normal);
    font.setItalic(false);
    _font = font;
    _boldFont = font;
    _boldFont.setWeight(QFont::Bold);
    _italicFont = font;
    _italicFont.setItalic(true);
    _boldItalicFont = _boldFont;
    _boldItalicFont.setItalic(true);

    const QFontMetricsF metrics(_font);
    _cellWidth = qMax(1.0, metrics.horizontalAdvance(QLatin1Char('M')));
    _cellHeight = qMax(1, qCeil(metrics.lineSpacing()));
    _ascent = metrics.ascent() + (_cellHeight - metrics.height()) / 2.0;
    _underlinePosition = qMax(1.0, metrics.underlinePos());
    _strikeOutPosition = metrics.strikeOutPos();
    _lineWidth = qMax(1.0, metrics.lineWidth());
    q->setFont(_font);
}

void ShadTerminalPrivate::applyThemeColors()
{
    Q_Q(ShadTerminal);
    const quint32* palette = shadTheme->isDark() ? kDarkAnsiColors : kLightAnsiColors;
    for (int index = 0; index < 16; ++index)
    {
        _ansiColors[size_t(index)] = QColor(QRgb(palette[index]));
    }
    _foreground = shadTheme->getColor(ShadThemeType::Foreground);
    _background = shadTheme->getColor(ShadThemeType::Background);
    _cursorColor = _foreground;
    _selectionBackground = shadTheme->getColor(ShadThemeType::Primary);
    _selectionForeground = shadTheme->getColor(ShadThemeType::PrimaryForeground);
    q->update();
    q->viewport()->update();
}

void ShadTerminalPrivate::paintFrame()
{
    Q_Q(ShadTerminal);
    using namespace ShadStyleHelper;
    const QRectF bodyRect = insetRect(q->rect(), kFocusRingWidth);
    const qreal radius = shadTheme->getRadius(ShadThemeType::Medium);
    QPainter painter(q);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setOpacity(q->isEnabled() ? 1.0 : kDisabledOpacity);
    if (shadTheme->isDark())
    {
        fillRoundedRect(&painter, bodyRect, radius, withAlpha(shadTheme->getColor(ShadThemeType::Input), 0.3));
    }
    strokeRoundedRect(&painter, bodyRect, radius, shadTheme->getColor(_isFocusVisible ? ShadThemeType::Ring : ShadThemeType::Input));
    if (_isFocusVisible)
    {
        drawFocusRing(&painter, bodyRect, radius, focusRingColor(false));
    }
}

void ShadTerminalPrivate::paintContent(QPainter* painter, const QRect& exposedRect)
{
    Q_Q(ShadTerminal);
    const int top = q->verticalScrollBar()->value();
    const int columns = _screen.columns();
    const int lineCount = _screen.lineCount();
    const qint64 firstLineNumber = _screen.firstLineNumber();
    const bool hasFocus = q->hasFocus();
    const int cursorRow = _screen.isCursorVisible() && _preeditText.isEmpty() ? cursorViewRow() : -1;
    const bool isCursorShown = cursorRow >= 0 && (!hasFocus || _isCursorBlinkOn);
    const bool isBlockCursor = isCursorShown && hasFocus && _cursorShape == ShadTerminalType::Block;
    const QRectF cursorArea = isCursorShown ? cursorRect() : QRectF();
    const int cursorColumn = _screen.cursorX();
    const int cursorWidth = cursorArea.isEmpty() ? 1 : qMax(1, qRound(cursorArea.width() / _cellWidth));
    const int firstRow = qMax(0, exposedRect.top() / _cellHeight);
    const int lastRow = qMin(_screen.rows() - 1, exposedRect.bottom() / _cellHeight);

    for (int row = firstRow; row <= lastRow; ++row)
    {
        const int index = top + row;
        if (index >= lineCount)
        {
            break;
        }
        const ShadTerminalLine& line = _screen.line(index);
        const qint64 lineNumber = firstLineNumber + index;
        const int cellCount = qMin(columns, int(line.cells.size()));
        const qreal y = qreal(row * _cellHeight);
        const bool isCursorLine = isBlockCursor && row == cursorRow;
        const auto isCursorCell = [&](int column) { return isCursorLine && column >= cursorColumn && column < cursorColumn + cursorWidth; };

        int backgroundStart = 0;
        QColor backgroundColor;
        bool hasBackgroundRun = false;
        for (int column = 0; column <= cellCount; ++column)
        {
            CellColors colors;
            if (column < cellCount)
            {
                colors = cellColors(line.cells.at(column), isSelected(lineNumber, column), isCursorCell(column));
            }
            if (hasBackgroundRun && !(colors.hasBackground && colors.background == backgroundColor))
            {
                painter->fillRect(QRectF(backgroundStart * _cellWidth, y, (column - backgroundStart) * _cellWidth, _cellHeight), backgroundColor);
                hasBackgroundRun = false;
            }
            if (colors.hasBackground && !hasBackgroundRun)
            {
                backgroundStart = column;
                backgroundColor = colors.background;
                hasBackgroundRun = true;
            }
        }

        QString runText;
        QColor runColor;
        int runStart = 0;
        int runCells = 0;
        quint8 runFlags = 0;
        const auto flushRun = [&]()
        {
            if (runCells > 0)
            {
                drawTextRun(painter, runText, runStart * _cellWidth, y, runCells, runColor, runFlags);
            }
            runText.clear();
            runCells = 0;
        };
        for (int column = 0; column < cellCount; ++column)
        {
            const ShadTerminalCell& cell = line.cells.at(column);
            if (cell.width == 0)
            {
                continue;
            }
            const CellColors colors = cellColors(cell, isSelected(lineNumber, column), isCursorCell(column));
            const quint8 flags = cell.flags & (ShadTerminalScreen::Bold | ShadTerminalScreen::Italic | ShadTerminalScreen::Underline | ShadTerminalScreen::Strikethrough);
            const bool isSimple = cell.codePoint < 0x7F && cell.width == 1;
            if (isSimple && runCells > 0 && colors.foreground == runColor && flags == runFlags)
            {
                runText.append(QChar(char16_t(cell.codePoint)));
                ++runCells;
                continue;
            }
            flushRun();
            if (isSimple)
            {
                runStart = column;
                runColor = colors.foreground;
                runFlags = flags;
                runText.append(QChar(char16_t(cell.codePoint)));
                runCells = 1;
                continue;
            }
            QString glyph;
            ShadTerminalScreen::appendCodePoint(glyph, cell.codePoint);
            drawTextRun(painter, glyph, column * _cellWidth, y, cell.width, colors.foreground, flags);
        }
        flushRun();
    }

    if (isCursorShown && !isBlockCursor)
    {
        if (!hasFocus)
        {
            painter->setPen(QPen(_cursorColor, 1.0));
            painter->setBrush(Qt::NoBrush);
            painter->drawRect(cursorArea.adjusted(0.5, 0.5, -0.5, -0.5));
        }
        else if (_cursorShape == ShadTerminalType::Underline)
        {
            painter->fillRect(QRectF(cursorArea.left(), cursorArea.bottom() - kCursorLineWidth, cursorArea.width(), kCursorLineWidth), _cursorColor);
        }
        else
        {
            painter->fillRect(QRectF(cursorArea.left(), cursorArea.top(), kCursorLineWidth, cursorArea.height()), _cursorColor);
        }
    }

    const int preeditRow = _preeditText.isEmpty() ? -1 : cursorViewRow();
    if (preeditRow >= 0)
    {
        const QFontMetricsF metrics(_font);
        const qreal x = _screen.cursorX() * _cellWidth;
        const qreal y = qreal(preeditRow * _cellHeight);
        const qreal width = metrics.horizontalAdvance(_preeditText);
        painter->fillRect(QRectF(x, y, width, _cellHeight), _background);
        painter->setFont(_font);
        painter->setPen(_foreground);
        painter->drawText(QPointF(x, y + _ascent), _preeditText);
        painter->fillRect(QRectF(x, y + _ascent + _underlinePosition, width, _lineWidth), _foreground);
    }
}

void ShadTerminalPrivate::drawTextRun(QPainter* painter, const QString& text, qreal x, qreal y, int cellCount, const QColor& color, quint8 flags) const
{
    bool hasGlyph = false;
    for (const QChar character : text)
    {
        if (character != u' ')
        {
            hasGlyph = true;
            break;
        }
    }
    if (hasGlyph)
    {
        painter->setFont(fontFor(flags));
        painter->setPen(color);
        painter->drawText(QPointF(x, y + _ascent), text);
    }
    const qreal width = cellCount * _cellWidth;
    if (flags & ShadTerminalScreen::Underline)
    {
        painter->fillRect(QRectF(x, y + _ascent + _underlinePosition, width, _lineWidth), color);
    }
    if (flags & ShadTerminalScreen::Strikethrough)
    {
        painter->fillRect(QRectF(x, y + _ascent - _strikeOutPosition, width, _lineWidth), color);
    }
}

void ShadTerminalPrivate::handleOutput(const QByteArray& data)
{
    Q_Q(ShadTerminal);
    if (data.isEmpty())
    {
        return;
    }
    const qint64 oldFirstLine = _screen.firstLineNumber();
    const bool wasAlternate = _screen.isAlternateScreen();
    _parser.feed(data);
    if (wasAlternate != _screen.isAlternateScreen())
    {
        clearSelection();
        _isFollowing = true;
    }
    else if (hasSelection() && _selectionEnd.line < _screen.firstLineNumber())
    {
        clearSelection();
    }
    syncScrollBar(oldFirstLine);
    restartCursorBlink();
    if (q->hasFocus())
    {
        QGuiApplication::inputMethod()->update(Qt::ImCursorRectangle);
    }

    const QByteArray responses = _parser.takeResponses();
    const bool hasBell = _parser.takeBell();
    QString title;
    const bool hasTitle = _parser.takeTitle(&title);
    if (hasTitle && title != _title)
    {
        _title = title;
        Q_EMIT q->titleChanged(_title);
    }
    if (hasBell)
    {
        Q_EMIT q->bell();
    }
    if (!responses.isEmpty())
    {
        sendInput(responses);
    }
}

void ShadTerminalPrivate::sendInput(const QByteArray& data)
{
    Q_Q(ShadTerminal);
    if (data.isEmpty())
    {
        return;
    }
    Q_EMIT q->dataInput(data);
    if (_backend != nullptr && _backend->isRunning())
    {
        _backend->write(data);
    }
}

void ShadTerminalPrivate::updateGridSize()
{
    Q_Q(ShadTerminal);
    const QSize area = q->viewport()->size();
    const int columns = qMax(1, int(area.width() / _cellWidth));
    const int rows = qMax(1, area.height() / _cellHeight);
    if (columns == _screen.columns() && rows == _screen.rows())
    {
        return;
    }
    const qint64 oldFirstLine = _screen.firstLineNumber();
    _screen.resize(columns, rows);
    clearSelection();
    syncScrollBar(oldFirstLine);
    q->viewport()->update();
    if (_backend != nullptr && _backend->isRunning())
    {
        _backend->resize(columns, rows);
    }
    Q_EMIT q->sizeChanged(columns, rows);
}

void ShadTerminalPrivate::syncScrollBar(qint64 oldFirstLine)
{
    Q_Q(ShadTerminal);
    QScrollBar* scrollBar = q->verticalScrollBar();
    const int droppedLines = int(qBound(qint64(0), _screen.firstLineNumber() - oldFirstLine, qint64(_screen.lineCount())));
    const int oldValue = scrollBar->value();
    _isUpdating = true;
    scrollBar->setRange(0, _screen.historySize());
    scrollBar->setPageStep(_screen.rows());
    scrollBar->setSingleStep(1);
    scrollBar->setValue(_isFollowing ? scrollBar->maximum() : oldValue - droppedLines);
    _isUpdating = false;
    syncFollowing();
    q->viewport()->update();
}

void ShadTerminalPrivate::syncFollowing()
{
    Q_Q(ShadTerminal);
    const QScrollBar* scrollBar = q->verticalScrollBar();
    _isFollowing = scrollBar->value() >= scrollBar->maximum();
}

void ShadTerminalPrivate::restartCursorBlink()
{
    Q_Q(ShadTerminal);
    _isCursorBlinkOn = true;
    if (_isCursorBlink && q->hasFocus())
    {
        _blinkTimer->start();
    }
    else
    {
        _blinkTimer->stop();
    }
    q->viewport()->update();
}

void ShadTerminalPrivate::handleBackendFinished(ShadTerminalBackend* backend, int exitCode)
{
    Q_Q(ShadTerminal);
    if (backend == _backend)
    {
        _backend = nullptr;
    }
    backend->deleteLater();
    Q_EMIT q->shellFinished(exitCode);
}

QByteArray ShadTerminalPrivate::encodeKey(const QKeyEvent* event) const
{
    const Qt::KeyboardModifiers modifiers = event->modifiers();
#ifdef Q_OS_MACOS
    // macOS 上 Qt 默认把 Command 映射为 ControlModifier，把 Control 映射为 MetaModifier
    const bool isSwapped = !QCoreApplication::testAttribute(Qt::AA_MacDontSwapCtrlAndMeta);
    const bool isControl = modifiers.testFlag(isSwapped ? Qt::MetaModifier : Qt::ControlModifier);
    const bool isCommand = modifiers.testFlag(isSwapped ? Qt::ControlModifier : Qt::MetaModifier);
#else
    const bool isControl = modifiers.testFlag(Qt::ControlModifier);
    const bool isCommand = false;
#endif
    if (isCommand)
    {
        return QByteArray();
    }
    const bool isAlt = modifiers.testFlag(Qt::AltModifier);
    const bool isShift = modifiers.testFlag(Qt::ShiftModifier);
    const int modifierCode = 1 + (isShift ? 1 : 0) + (isAlt ? 2 : 0) + (isControl ? 4 : 0);
    const QByteArray prefix = isAlt ? QByteArray(1, '\x1b') : QByteArray();
    const bool isApplication = _screen.isApplicationCursorKeys();
    const int key = event->key();
    const QString text = event->text();

    const auto cursorKey = [&](char finalChar) -> QByteArray
    {
        if (modifierCode > 1)
        {
            return QByteArray("\x1b[1;") + QByteArray::number(modifierCode) + finalChar;
        }
        return QByteArray(isApplication ? "\x1bO" : "\x1b[") + finalChar;
    };
    const auto functionKey = [&](char finalChar) -> QByteArray
    {
        if (modifierCode > 1)
        {
            return QByteArray("\x1b[1;") + QByteArray::number(modifierCode) + finalChar;
        }
        return QByteArray("\x1bO") + finalChar;
    };
    const auto tildeKey = [&](int number) -> QByteArray
    {
        QByteArray sequence = QByteArray("\x1b[") + QByteArray::number(number);
        if (modifierCode > 1)
        {
            sequence += ';';
            sequence += QByteArray::number(modifierCode);
        }
        sequence += '~';
        return sequence;
    };

    switch (key)
    {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            return prefix + '\r';
        case Qt::Key_Backspace:
            return prefix + (isControl ? '\x08' : '\x7f');
        case Qt::Key_Tab:
            if (isShift)
            {
                return QByteArrayLiteral("\x1b[Z");
            }
            return prefix + '\t';
        case Qt::Key_Backtab:
            return QByteArrayLiteral("\x1b[Z");
        case Qt::Key_Escape:
            return prefix + '\x1b';
        case Qt::Key_Up:
            return cursorKey('A');
        case Qt::Key_Down:
            return cursorKey('B');
        case Qt::Key_Right:
            return cursorKey('C');
        case Qt::Key_Left:
            return cursorKey('D');
        case Qt::Key_Home:
            return cursorKey('H');
        case Qt::Key_End:
            return cursorKey('F');
        case Qt::Key_Insert:
            return tildeKey(2);
        case Qt::Key_Delete:
            return tildeKey(3);
        case Qt::Key_PageUp:
            return tildeKey(5);
        case Qt::Key_PageDown:
            return tildeKey(6);
        case Qt::Key_F1:
            return functionKey('P');
        case Qt::Key_F2:
            return functionKey('Q');
        case Qt::Key_F3:
            return functionKey('R');
        case Qt::Key_F4:
            return functionKey('S');
        case Qt::Key_F5:
            return tildeKey(15);
        case Qt::Key_F6:
            return tildeKey(17);
        case Qt::Key_F7:
            return tildeKey(18);
        case Qt::Key_F8:
            return tildeKey(19);
        case Qt::Key_F9:
            return tildeKey(20);
        case Qt::Key_F10:
            return tildeKey(21);
        case Qt::Key_F11:
            return tildeKey(23);
        case Qt::Key_F12:
            return tildeKey(24);
        default:
            break;
    }

#ifdef Q_OS_WIN
    // Windows 的 AltGr 表现为 Ctrl+Alt，产生的可打印字符按原文发送
    if (isControl && isAlt && !text.isEmpty() && text.at(0).isPrint())
    {
        return text.toUtf8();
    }
#endif

    if (isControl)
    {
        if (key >= Qt::Key_A && key <= Qt::Key_Z)
        {
            return prefix + char(key - Qt::Key_A + 1);
        }
        switch (key)
        {
            case Qt::Key_Space:
            case Qt::Key_At:
            case Qt::Key_2:
                return prefix + '\0';
            case Qt::Key_BracketLeft:
            case Qt::Key_3:
                return prefix + '\x1b';
            case Qt::Key_Backslash:
            case Qt::Key_4:
                return prefix + '\x1c';
            case Qt::Key_BracketRight:
            case Qt::Key_5:
                return prefix + '\x1d';
            case Qt::Key_AsciiCircum:
            case Qt::Key_6:
                return prefix + '\x1e';
            case Qt::Key_Underscore:
            case Qt::Key_Minus:
            case Qt::Key_Slash:
            case Qt::Key_7:
                return prefix + '\x1f';
            case Qt::Key_Question:
            case Qt::Key_8:
                return prefix + '\x7f';
            default:
                break;
        }
    }

    if (isAlt)
    {
        const bool isAsciiText = text.size() == 1 && text.at(0).unicode() >= 0x20 && text.at(0).unicode() < 0x7F;
#ifdef Q_OS_MACOS
        // Option 产生的 ASCII 字符（如德语布局 Option+L 输入 @）按原文发送，其余组合视为 Meta 键
        if (isAsciiText)
        {
            return text.toUtf8();
        }
#else
        if (isAsciiText)
        {
            return prefix + text.toUtf8();
        }
#endif
        if (key >= Qt::Key_A && key <= Qt::Key_Z)
        {
            return prefix + char((isShift ? 'A' : 'a') + (key - Qt::Key_A));
        }
        if (key >= Qt::Key_Space && key <= Qt::Key_AsciiTilde)
        {
            return prefix + char(key);
        }
    }

    if (text.isEmpty())
    {
        return QByteArray();
    }
    return prefix + text.toUtf8();
}

QKeySequence ShadTerminalPrivate::copySequence()
{
#ifdef Q_OS_MACOS
    const Qt::Modifier command = QCoreApplication::testAttribute(Qt::AA_MacDontSwapCtrlAndMeta) ? Qt::META : Qt::CTRL;
    return QKeySequence(command | Qt::Key_C);
#else
    return QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C);
#endif
}

QKeySequence ShadTerminalPrivate::pasteSequence()
{
#ifdef Q_OS_MACOS
    const Qt::Modifier command = QCoreApplication::testAttribute(Qt::AA_MacDontSwapCtrlAndMeta) ? Qt::META : Qt::CTRL;
    return QKeySequence(command | Qt::Key_V);
#else
    return QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_V);
#endif
}

bool ShadTerminalPrivate::matchesSequence(const QKeyEvent* event, const QKeySequence& sequence)
{
    Qt::KeyboardModifiers modifiers = event->modifiers();
    modifiers.setFlag(Qt::KeypadModifier, false);
    return sequence.count() == 1 && sequence[0] == QKeyCombination(modifiers, Qt::Key(event->key()));
}

ShadTerminalPrivate::CellColors ShadTerminalPrivate::cellColors(const ShadTerminalCell& cell, bool isSelected, bool isCursor) const
{
    CellColors colors;
    colors.foreground = resolveColor(cell.foreground, true);
    colors.background = resolveColor(cell.background, false);
    colors.hasBackground = cell.background != ShadTerminalScreen::kDefaultColor;
    if (cell.flags & ShadTerminalScreen::Inverse)
    {
        std::swap(colors.foreground, colors.background);
        colors.hasBackground = true;
    }
    if (cell.flags & ShadTerminalScreen::Dim)
    {
        colors.foreground = ShadStyleHelper::withAlpha(colors.foreground, kDimOpacity);
    }
    if (isSelected)
    {
        colors.foreground = _selectionForeground;
        colors.background = _selectionBackground;
        colors.hasBackground = true;
    }
    if (isCursor)
    {
        colors.foreground = _background;
        colors.background = _cursorColor;
        colors.hasBackground = true;
    }
    return colors;
}

QColor ShadTerminalPrivate::resolveColor(quint32 color, bool isForeground) const
{
    const quint32 type = color & ShadTerminalScreen::kColorTypeMask;
    const quint32 value = color & ShadTerminalScreen::kColorValueMask;
    if (type == ShadTerminalScreen::kIndexedColor)
    {
        if (value < 16)
        {
            return _ansiColors[value];
        }
        if (value < 232)
        {
            const int cube = int(value) - 16;
            return QColor(cubeLevel(cube / 36), cubeLevel((cube / 6) % 6), cubeLevel(cube % 6));
        }
        const int gray = 8 + (int(value) - 232) * 10;
        return QColor(gray, gray, gray);
    }
    if (type == ShadTerminalScreen::kRgbColor)
    {
        return QColor(QRgb(value));
    }
    return isForeground ? _foreground : _background;
}

const QFont& ShadTerminalPrivate::fontFor(quint8 flags) const
{
    const bool isBold = flags & ShadTerminalScreen::Bold;
    const bool isItalic = flags & ShadTerminalScreen::Italic;
    if (isBold && isItalic)
    {
        return _boldItalicFont;
    }
    if (isBold)
    {
        return _boldFont;
    }
    return isItalic ? _italicFont : _font;
}

QRectF ShadTerminalPrivate::cursorRect() const
{
    const int row = cursorViewRow();
    if (row < 0)
    {
        return QRectF();
    }
    const ShadTerminalLine& line = _screen.line(_screen.historySize() + _screen.cursorY());
    const int column = _screen.cursorX();
    const int width = column < line.cells.size() && line.cells.at(column).width == 2 ? 2 : 1;
    return QRectF(column * _cellWidth, row * _cellHeight, width * _cellWidth, _cellHeight);
}

int ShadTerminalPrivate::cursorViewRow() const
{
    Q_Q(const ShadTerminal);
    const int row = _screen.historySize() + _screen.cursorY() - q->verticalScrollBar()->value();
    return row >= 0 && row < _screen.rows() ? row : -1;
}

ShadTerminalPrivate::CellPosition ShadTerminalPrivate::positionAt(const QPoint& point, bool isBoundary) const
{
    Q_Q(const ShadTerminal);
    const int columns = _screen.columns();
    const int lineCount = _screen.lineCount();
    const int row = point.y() < 0 ? -1 : point.y() / _cellHeight;
    int index = q->verticalScrollBar()->value() + row;
    int column = isBoundary ? qRound(point.x() / _cellWidth) : int(point.x() / _cellWidth);
    column = qBound(0, column, isBoundary ? columns : columns - 1);
    if (index < 0)
    {
        index = 0;
        column = 0;
    }
    else if (index >= lineCount)
    {
        index = lineCount - 1;
        column = isBoundary ? columns : columns - 1;
    }
    CellPosition position;
    position.line = _screen.firstLineNumber() + index;
    position.column = column;
    return position;
}

void ShadTerminalPrivate::wordRange(const CellPosition& position, CellPosition* start, CellPosition* end) const
{
    *start = position;
    *end = position;
    const qint64 index = position.line - _screen.firstLineNumber();
    if (index < 0 || index >= _screen.lineCount())
    {
        return;
    }
    const ShadTerminalLine& line = _screen.line(int(index));
    const int size = qMin(_screen.columns(), int(line.cells.size()));
    if (size <= 0)
    {
        return;
    }
    int column = qBound(0, position.column, size - 1);
    if (line.cells.at(column).width == 0 && column > 0)
    {
        --column;
    }
    const int targetClass = characterClass(line, column);
    int left = column;
    while (left > 0 && characterClass(line, left - 1) == targetClass)
    {
        --left;
    }
    int right = column;
    while (right + 1 < size && characterClass(line, right + 1) == targetClass)
    {
        ++right;
    }
    start->column = left;
    end->column = right + 1;
}

void ShadTerminalPrivate::updateSelection(const CellPosition& current)
{
    Q_Q(ShadTerminal);
    switch (_selectionMode)
    {
        case SelectionMode::Character:
            _selectionStart = isBefore(current, _anchorStart) ? current : _anchorStart;
            _selectionEnd = isBefore(current, _anchorStart) ? _anchorStart : current;
            break;
        case SelectionMode::Word:
        {
            CellPosition wordStart;
            CellPosition wordEnd;
            wordRange(current, &wordStart, &wordEnd);
            _selectionStart = isBefore(wordStart, _anchorStart) ? wordStart : _anchorStart;
            _selectionEnd = isBefore(_anchorEnd, wordEnd) ? wordEnd : _anchorEnd;
            break;
        }
        case SelectionMode::Line:
            _selectionStart.line = qMin(current.line, _anchorStart.line);
            _selectionStart.column = 0;
            _selectionEnd.line = qMax(current.line, _anchorStart.line);
            _selectionEnd.column = _screen.columns();
            break;
    }
    q->viewport()->update();
}

void ShadTerminalPrivate::clearSelection()
{
    Q_Q(ShadTerminal);
    if (!hasSelection())
    {
        return;
    }
    _selectionStart = CellPosition();
    _selectionEnd = CellPosition();
    q->viewport()->update();
}

void ShadTerminalPrivate::selectAll()
{
    Q_Q(ShadTerminal);
    int last = _screen.lineCount() - 1;
    while (last > 0 && isBlankLine(_screen.line(last)))
    {
        --last;
    }
    const qint64 firstLineNumber = _screen.firstLineNumber();
    _selectionMode = SelectionMode::Character;
    _selectionStart.line = firstLineNumber;
    _selectionStart.column = 0;
    _selectionEnd.line = firstLineNumber + last;
    _selectionEnd.column = _screen.columns();
    q->viewport()->update();
}

bool ShadTerminalPrivate::isSelected(qint64 line, int column) const
{
    if (line < _selectionStart.line || line > _selectionEnd.line)
    {
        return false;
    }
    if (line == _selectionStart.line && column < _selectionStart.column)
    {
        return false;
    }
    return line != _selectionEnd.line || column < _selectionEnd.column;
}

bool ShadTerminalPrivate::hasSelection() const
{
    return isBefore(_selectionStart, _selectionEnd);
}

QString ShadTerminalPrivate::selectedText() const
{
    if (!hasSelection())
    {
        return QString();
    }
    QString text;
    const qint64 firstLineNumber = _screen.firstLineNumber();
    const int lineCount = _screen.lineCount();
    for (qint64 lineNumber = _selectionStart.line; lineNumber <= _selectionEnd.line; ++lineNumber)
    {
        const qint64 index = lineNumber - firstLineNumber;
        if (index < 0)
        {
            continue;
        }
        if (index >= lineCount)
        {
            break;
        }
        const ShadTerminalLine& line = _screen.line(int(index));
        const int size = int(line.cells.size());
        const bool isLastLine = lineNumber == _selectionEnd.line;
        const int from = lineNumber == _selectionStart.line ? _selectionStart.column : 0;
        const int to = isLastLine ? qMin(size, _selectionEnd.column) : size;
        QString segment;
        for (int column = qMax(0, from); column < to; ++column)
        {
            const ShadTerminalCell& cell = line.cells.at(column);
            if (cell.width == 0)
            {
                continue;
            }
            ShadTerminalScreen::appendCodePoint(segment, cell.codePoint == 0 ? U' ' : cell.codePoint);
        }
        const bool isWrapped = line.isWrapped && !isLastLine;
        if (!isWrapped)
        {
            while (!segment.isEmpty() && segment.back() == u' ')
            {
                segment.chop(1);
            }
        }
        text += segment;
        if (!isLastLine && !isWrapped)
        {
            text += u'\n';
        }
    }
    return text;
}
