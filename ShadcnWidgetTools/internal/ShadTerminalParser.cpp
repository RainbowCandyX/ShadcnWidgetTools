#include "ShadTerminalParser.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QtGlobal>

#include "ShadTerminalScreen.h"

namespace
{
    constexpr char32_t kReplacementCharacter = 0xFFFD;
    constexpr char32_t kEscape = 0x1B;

    quint32 indexedColor(int index)
    {
        return ShadTerminalScreen::kIndexedColor | quint32(qBound(0, index, 255));
    }

    quint32 rgbColor(int red, int green, int blue)
    {
        return ShadTerminalScreen::kRgbColor | (quint32(qBound(0, red, 255)) << 16) | (quint32(qBound(0, green, 255)) << 8) | quint32(qBound(0, blue, 255));
    }
} // namespace

ShadTerminalParser::ShadTerminalParser(ShadTerminalScreen* screen)
    : _screen(screen)
{
    _params.reserve(kMaxParams);
    _subParamFlags.reserve(kMaxParams);
}

void ShadTerminalParser::feed(const QByteArray& data)
{
    for (const char byte : data)
    {
        decodeByte(uchar(byte));
    }
}

QByteArray ShadTerminalParser::takeResponses()
{
    QByteArray responses;
    responses.swap(_responses);
    return responses;
}

bool ShadTerminalParser::takeBell()
{
    const bool hasBell = _hasBell;
    _hasBell = false;
    return hasBell;
}

bool ShadTerminalParser::takeTitle(QString* title)
{
    if (!_hasTitle)
    {
        return false;
    }
    _hasTitle = false;
    *title = _title;
    return true;
}

void ShadTerminalParser::decodeByte(uchar byte)
{
    if (_utf8Remaining > 0)
    {
        if ((byte & 0xC0) == 0x80)
        {
            _utf8CodePoint = (_utf8CodePoint << 6) | char32_t(byte & 0x3F);
            --_utf8Remaining;
            if (_utf8Remaining == 0)
            {
                const bool isValid = _utf8CodePoint >= _utf8Minimum && _utf8CodePoint <= 0x10FFFF && (_utf8CodePoint < 0xD800 || _utf8CodePoint > 0xDFFF);
                process(isValid ? _utf8CodePoint : kReplacementCharacter);
            }
            return;
        }
        _utf8Remaining = 0;
        process(kReplacementCharacter);
    }
    if (byte < 0x80)
    {
        process(byte);
        return;
    }
    if (byte >= 0xC2 && byte <= 0xDF)
    {
        _utf8CodePoint = byte & 0x1F;
        _utf8Minimum = 0x80;
        _utf8Remaining = 1;
        return;
    }
    if ((byte & 0xF0) == 0xE0)
    {
        _utf8CodePoint = byte & 0x0F;
        _utf8Minimum = 0x800;
        _utf8Remaining = 2;
        return;
    }
    if (byte >= 0xF0 && byte <= 0xF4)
    {
        _utf8CodePoint = byte & 0x07;
        _utf8Minimum = 0x10000;
        _utf8Remaining = 3;
        return;
    }
    process(kReplacementCharacter);
}

void ShadTerminalParser::process(char32_t codePoint)
{
    if (codePoint == 0x18 || codePoint == 0x1A)
    {
        _state = State::Ground;
        return;
    }
    if (codePoint == kEscape)
    {
        if (_state == State::OscString)
        {
            oscDispatch();
        }
        beginSequence();
        _state = State::Escape;
        return;
    }
    switch (_state)
    {
        case State::Ground:
            if (codePoint < 0x20)
            {
                execute(codePoint);
            }
            else if (codePoint < 0x7F || codePoint >= 0xA0)
            {
                _screen->print(codePoint);
            }
            break;
        case State::Escape:
            if (codePoint < 0x20)
            {
                execute(codePoint);
            }
            else if (codePoint <= 0x2F)
            {
                collectIntermediate(codePoint);
                _state = State::EscapeIntermediate;
            }
            else if (codePoint == '[')
            {
                beginSequence();
                _state = State::CsiParam;
            }
            else if (codePoint == ']')
            {
                _oscText.clear();
                _state = State::OscString;
            }
            else if (codePoint == 'P' || codePoint == 'X' || codePoint == '^' || codePoint == '_')
            {
                _state = State::StringIgnore;
            }
            else if (codePoint < 0x7F)
            {
                escapeDispatch(codePoint);
            }
            else if (codePoint > 0x7F)
            {
                _state = State::Ground;
            }
            break;
        case State::EscapeIntermediate:
            if (codePoint < 0x20)
            {
                execute(codePoint);
            }
            else if (codePoint <= 0x2F)
            {
                collectIntermediate(codePoint);
            }
            else if (codePoint != 0x7F)
            {
                _state = State::Ground;
            }
            break;
        case State::CsiParam:
            if (codePoint < 0x20)
            {
                execute(codePoint);
            }
            else if (codePoint >= '0' && codePoint <= '9')
            {
                if (_intermediate != 0)
                {
                    _state = State::CsiIgnore;
                }
                else
                {
                    if (_params.isEmpty())
                    {
                        pushParam(false);
                    }
                    if (!_isParamOverflow)
                    {
                        int& value = _params.last();
                        value = qMin(qMax(0, value) * 10 + int(codePoint - '0'), kMaxParamValue);
                    }
                }
            }
            else if (codePoint == ';' || codePoint == ':')
            {
                if (_intermediate != 0)
                {
                    _state = State::CsiIgnore;
                }
                else
                {
                    if (_params.isEmpty())
                    {
                        pushParam(false);
                    }
                    pushParam(codePoint == ':');
                }
            }
            else if (codePoint >= 0x3C && codePoint <= 0x3F)
            {
                if (_params.isEmpty() && _privateMarker == 0 && _intermediate == 0)
                {
                    _privateMarker = codePoint;
                }
                else
                {
                    _state = State::CsiIgnore;
                }
            }
            else if (codePoint >= 0x20 && codePoint <= 0x2F)
            {
                collectIntermediate(codePoint);
            }
            else if (codePoint >= 0x40 && codePoint <= 0x7E)
            {
                _state = State::Ground;
                csiDispatch(codePoint);
            }
            break;
        case State::CsiIgnore:
            if (codePoint < 0x20)
            {
                execute(codePoint);
            }
            else if (codePoint >= 0x40 && codePoint <= 0x7E)
            {
                _state = State::Ground;
            }
            break;
        case State::OscString:
            if (codePoint == 0x07)
            {
                oscDispatch();
                _state = State::Ground;
            }
            else if (codePoint >= 0x20 && _oscText.size() < kMaxOscLength)
            {
                ShadTerminalScreen::appendCodePoint(_oscText, codePoint);
            }
            break;
        case State::StringIgnore:
            break;
    }
}

void ShadTerminalParser::execute(char32_t control)
{
    switch (control)
    {
        case 0x07:
            _hasBell = true;
            break;
        case 0x08:
            _screen->backspace();
            break;
        case 0x09:
            _screen->horizontalTab();
            break;
        case 0x0A:
        case 0x0B:
        case 0x0C:
            _screen->lineFeed();
            break;
        case 0x0D:
            _screen->carriageReturn();
            break;
        default:
            break;
    }
}

void ShadTerminalParser::beginSequence()
{
    _params.clear();
    _subParamFlags.clear();
    _privateMarker = 0;
    _intermediate = 0;
    _isParamOverflow = false;
}

void ShadTerminalParser::collectIntermediate(char32_t codePoint)
{
    if (_intermediate == 0)
    {
        _intermediate = codePoint;
    }
}

void ShadTerminalParser::pushParam(bool isSubParam)
{
    if (_params.size() >= kMaxParams)
    {
        _isParamOverflow = true;
        return;
    }
    _params.append(-1);
    _subParamFlags.append(isSubParam);
}

void ShadTerminalParser::escapeDispatch(char32_t finalChar)
{
    _state = State::Ground;
    switch (finalChar)
    {
        case '7':
            _screen->saveCursor();
            break;
        case '8':
            _screen->restoreCursor();
            break;
        case 'D':
            _screen->lineFeed();
            break;
        case 'E':
            _screen->nextLine();
            break;
        case 'M':
            _screen->reverseIndex();
            break;
        case 'c':
            _screen->reset();
            break;
        default:
            break;
    }
}

void ShadTerminalParser::csiDispatch(char32_t finalChar)
{
    if (_intermediate != 0)
    {
        return;
    }
    if (_privateMarker == '?')
    {
        if (finalChar == 'h' || finalChar == 'l')
        {
            setModes(finalChar == 'h');
        }
        return;
    }
    if (_privateMarker == '>')
    {
        if (finalChar == 'c' && rawParam(0) == 0)
        {
            appendResponse(QByteArrayLiteral("\x1b[>0;0;0c"));
        }
        return;
    }
    if (_privateMarker != 0)
    {
        return;
    }
    switch (finalChar)
    {
        case '@':
            _screen->insertCharacters(param(0, 1));
            break;
        case 'A':
            _screen->cursorUp(param(0, 1));
            break;
        case 'B':
            _screen->cursorDown(param(0, 1));
            break;
        case 'C':
            _screen->cursorForward(param(0, 1));
            break;
        case 'D':
            _screen->cursorBackward(param(0, 1));
            break;
        case 'E':
            _screen->cursorDown(param(0, 1));
            _screen->carriageReturn();
            break;
        case 'F':
            _screen->cursorUp(param(0, 1));
            _screen->carriageReturn();
            break;
        case 'G':
            _screen->setCursorColumn(param(0, 1) - 1);
            break;
        case 'H':
        case 'f':
            _screen->setCursorPosition(param(0, 1) - 1, param(1, 1) - 1);
            break;
        case 'd':
            _screen->setCursorRow(param(0, 1) - 1);
            break;
        case 'J':
            _screen->eraseInDisplay(rawParam(0));
            break;
        case 'K':
            _screen->eraseInLine(rawParam(0));
            break;
        case 'L':
            _screen->insertLines(param(0, 1));
            break;
        case 'M':
            _screen->deleteLines(param(0, 1));
            break;
        case 'P':
            _screen->deleteCharacters(param(0, 1));
            break;
        case 'X':
            _screen->eraseCharacters(param(0, 1));
            break;
        case 'S':
            _screen->scrollUp(param(0, 1));
            break;
        case 'T':
            if (_params.size() <= 1)
            {
                _screen->scrollDown(param(0, 1));
            }
            break;
        case 'r':
            _screen->setScrollRegion(param(0, 1) - 1, rawParam(1) > 0 ? rawParam(1) - 1 : -1);
            break;
        case 'm':
            selectGraphicRendition();
            break;
        case 'h':
            setModes(true);
            break;
        case 'l':
            setModes(false);
            break;
        case 'n':
            if (rawParam(0) == 5)
            {
                appendResponse(QByteArrayLiteral("\x1b[0n"));
            }
            else if (rawParam(0) == 6)
            {
                appendResponse(QByteArrayLiteral("\x1b[") + QByteArray::number(_screen->cursorY() + 1) + ';' + QByteArray::number(_screen->cursorX() + 1) + 'R');
            }
            break;
        case 'c':
            if (rawParam(0) == 0)
            {
                appendResponse(QByteArrayLiteral("\x1b[?62;22c"));
            }
            break;
        case 's':
            _screen->saveCursor();
            break;
        case 'u':
            _screen->restoreCursor();
            break;
        default:
            break;
    }
}

void ShadTerminalParser::oscDispatch()
{
    const qsizetype separator = _oscText.indexOf(u';');
    if (separator > 0)
    {
        bool isNumber = false;
        const int command = _oscText.left(separator).toInt(&isNumber);
        if (isNumber && (command == 0 || command == 2))
        {
            _title = _oscText.mid(separator + 1);
            _hasTitle = true;
        }
    }
    _oscText.clear();
}

void ShadTerminalParser::selectGraphicRendition()
{
    ShadTerminalScreen::Pen& pen = _screen->pen();
    if (_params.isEmpty())
    {
        _screen->resetPen();
        return;
    }
    const int count = int(_params.size());
    int index = 0;
    while (index < count)
    {
        const int code = rawParam(index);
        int next = index + 1;
        while (next < count && _subParamFlags.at(next))
        {
            ++next;
        }
        const bool hasSubParams = next > index + 1;
        if (code == 38 || code == 48)
        {
            quint32 color = ShadTerminalScreen::kDefaultColor;
            bool isValid = false;
            const int type = rawParam(index + 1);
            if (hasSubParams)
            {
                // 冒号形式：38:5:n、38:2:r:g:b 或带色彩空间的 38:2::r:g:b
                const int subCount = next - index - 1;
                if (type == 5 && subCount >= 2)
                {
                    color = indexedColor(rawParam(index + 2));
                    isValid = true;
                }
                else if (type == 2 && subCount >= 4)
                {
                    const int offset = subCount >= 5 ? index + 3 : index + 2;
                    color = rgbColor(rawParam(offset), rawParam(offset + 1), rawParam(offset + 2));
                    isValid = true;
                }
            }
            else if (type == 5 && index + 2 < count)
            {
                color = indexedColor(rawParam(index + 2));
                isValid = true;
                next = index + 3;
            }
            else if (type == 2 && index + 4 < count)
            {
                color = rgbColor(rawParam(index + 2), rawParam(index + 3), rawParam(index + 4));
                isValid = true;
                next = index + 5;
            }
            else
            {
                next = count;
            }
            if (isValid && code == 38)
            {
                pen.foreground = color;
            }
            else if (isValid)
            {
                pen.background = color;
            }
            index = next;
            continue;
        }
        switch (code)
        {
            case 0:
                _screen->resetPen();
                break;
            case 1:
                pen.flags |= ShadTerminalScreen::Bold;
                break;
            case 2:
                pen.flags |= ShadTerminalScreen::Dim;
                break;
            case 3:
                pen.flags |= ShadTerminalScreen::Italic;
                break;
            case 4:
                if (hasSubParams && rawParam(index + 1) == 0)
                {
                    pen.flags &= quint8(~ShadTerminalScreen::Underline);
                }
                else
                {
                    pen.flags |= ShadTerminalScreen::Underline;
                }
                break;
            case 7:
                pen.flags |= ShadTerminalScreen::Inverse;
                break;
            case 9:
                pen.flags |= ShadTerminalScreen::Strikethrough;
                break;
            case 21:
                pen.flags |= ShadTerminalScreen::Underline;
                break;
            case 22:
                pen.flags &= quint8(~(ShadTerminalScreen::Bold | ShadTerminalScreen::Dim));
                break;
            case 23:
                pen.flags &= quint8(~ShadTerminalScreen::Italic);
                break;
            case 24:
                pen.flags &= quint8(~ShadTerminalScreen::Underline);
                break;
            case 27:
                pen.flags &= quint8(~ShadTerminalScreen::Inverse);
                break;
            case 29:
                pen.flags &= quint8(~ShadTerminalScreen::Strikethrough);
                break;
            case 39:
                pen.foreground = ShadTerminalScreen::kDefaultColor;
                break;
            case 49:
                pen.background = ShadTerminalScreen::kDefaultColor;
                break;
            default:
                if (code >= 30 && code <= 37)
                {
                    pen.foreground = indexedColor(code - 30);
                }
                else if (code >= 40 && code <= 47)
                {
                    pen.background = indexedColor(code - 40);
                }
                else if (code >= 90 && code <= 97)
                {
                    pen.foreground = indexedColor(code - 90 + 8);
                }
                else if (code >= 100 && code <= 107)
                {
                    pen.background = indexedColor(code - 100 + 8);
                }
                break;
        }
        index = next;
    }
}

void ShadTerminalParser::setModes(bool enabled)
{
    const int count = int(_params.size());
    for (int index = 0; index < count; ++index)
    {
        const int mode = rawParam(index);
        if (_privateMarker != '?')
        {
            if (mode == 4)
            {
                _screen->setInsertMode(enabled);
            }
            continue;
        }
        switch (mode)
        {
            case 1:
                _screen->setApplicationCursorKeys(enabled);
                break;
            case 7:
                _screen->setAutoWrap(enabled);
                break;
            case 25:
                _screen->setCursorVisible(enabled);
                break;
            case 47:
                _screen->setAlternateScreen(enabled, false);
                break;
            case 1047:
                _screen->setAlternateScreen(enabled, enabled);
                break;
            case 1049:
                if (enabled)
                {
                    _screen->saveCursor();
                    _screen->setAlternateScreen(true, true);
                }
                else
                {
                    _screen->setAlternateScreen(false, false);
                    _screen->restoreCursor();
                }
                break;
            case 2004:
                _screen->setBracketedPaste(enabled);
                break;
            default:
                break;
        }
    }
}

void ShadTerminalParser::appendResponse(const QByteArray& response)
{
    if (_responses.size() + response.size() <= kMaxResponseLength)
    {
        _responses.append(response);
    }
}

int ShadTerminalParser::param(int index, int defaultValue) const
{
    const int value = rawParam(index);
    return value > 0 ? value : defaultValue;
}

int ShadTerminalParser::rawParam(int index) const
{
    return index >= 0 && index < _params.size() ? qMax(0, _params.at(index)) : 0;
}
