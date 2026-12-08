#include "ShadHexViewPrivate.h"

#include <QAction>
#include <QChar>
#include <QClipboard>
#include <QColor>
#include <QCursor>
#include <QFileDevice>
#include <QFont>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QKeySequence>
#include <QObject>
#include <QPainter>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QScrollBar>
#include <QSize>
#include <QTimer>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtMath>

#include <algorithm>
#include <iterator>
#include <utility>

#include "ShadDef.h"
#include "ShadDropdownMenu.h"
#include "ShadHexFindBar.h"
#include "ShadHexView.h"
#include "ShadIconType.h"
#include "ShadKbd.h"
#include "ShadTheme.h"

namespace
{
    constexpr int kByteValueCount = 256;
    constexpr int kMaxOffsetDigits = 16;

    QStaticText createStaticText(const QString& text)
    {
        QStaticText staticText(text);
        staticText.setTextFormat(Qt::PlainText);
        staticText.setPerformanceHint(QStaticText::AggressiveCaching);
        return staticText;
    }
} // namespace

ShadHexViewPrivate::ShadHexViewPrivate()
{
    _hexTexts.reserve(kByteValueCount);
    _asciiTexts.reserve(kByteValueCount);
    for (int value = 0; value < kByteValueCount; ++value)
    {
        _hexTexts.append(createStaticText(QStringLiteral("%1").arg(value, 2, 16, QLatin1Char('0')).toUpper()));
        _asciiTexts.append(createStaticText(value >= 0x20 && value < 0x7F ? QString(QChar(value)) : QStringLiteral(".")));
    }
    _unknownHexText = createStaticText(QStringLiteral("??"));
    _unknownAsciiText = createStaticText(QStringLiteral("?"));
}

ShadHexViewPrivate::~ShadHexViewPrivate()
{
}

void ShadHexViewPrivate::applyFont()
{
    Q_Q(ShadHexView);
    QFont font = q->font();
    font.setFamilies(ShadStyleHelper::monospaceFontFamilies());
    font.setStyleHint(QFont::Monospace);
    font.setFixedPitch(true);
    font.setPixelSize(kFontPixelSize);
    font.setWeight(QFont::Normal);
    q->setFont(font);
}

void ShadHexViewPrivate::updateMetrics()
{
    Q_Q(ShadHexView);
    const QFontMetricsF metrics(q->font());
    _charWidth = metrics.horizontalAdvance(QLatin1Char('0'));
    _rowHeight = qCeil(metrics.height()) + 2 * kRowPaddingY;
}

void ShadHexViewPrivate::updateLayout()
{
    _offsetDigits = kMinOffsetDigits;
    while (_offsetDigits < kMaxOffsetDigits && (maxCursor() >> (_offsetDigits * 4)) > 0)
    {
        _offsetDigits += 4;
    }
    const qreal hexWidth = (_bytesPerRow * 3 - 1 + (_bytesPerRow - 1) / kGroupSize) * _charWidth;
    _hexLeft = (_offsetDigits + 2) * _charWidth;
    _asciiLeft = _hexLeft + hexWidth + 2 * _charWidth;
    _contentWidth = qCeil(_isAsciiVisible ? _asciiLeft + _bytesPerRow * _charWidth : _hexLeft + hexWidth);
    updateScrollBars();
}

void ShadHexViewPrivate::updateScrollBars()
{
    Q_Q(ShadHexView);
    const QSize viewportSize = q->viewport()->size();
    const qint64 maxTop = maxTopRow();
    _scrollScale = maxTop / kMaxScrollValue + 1;
    _topRow = qMin(_topRow, maxTop);
    QScrollBar* verticalBar = q->verticalScrollBar();
    _isSyncingScroll = true;
    verticalBar->setRange(0, int((maxTop + _scrollScale - 1) / _scrollScale));
    verticalBar->setPageStep(int(qMax<qint64>(1, visibleRows() / _scrollScale)));
    verticalBar->setSingleStep(1);
    verticalBar->setValue(int(_topRow / _scrollScale));
    _isSyncingScroll = false;
    QScrollBar* horizontalBar = q->horizontalScrollBar();
    horizontalBar->setRange(0, qMax(0, _contentWidth - viewportSize.width()));
    horizontalBar->setPageStep(viewportSize.width());
    horizontalBar->setSingleStep(qCeil(3 * _charWidth));
}

void ShadHexViewPrivate::paintFrame()
{
    Q_Q(ShadHexView);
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

void ShadHexViewPrivate::paintRows(QPainter* painter)
{
    Q_Q(ShadHexView);
    const QWidget* viewport = q->viewport();
    const QColor mutedColor = shadTheme->getColor(ShadThemeType::MutedForeground);
    painter->setFont(q->font());
    painter->setOpacity(q->isEnabled() ? 1.0 : ShadStyleHelper::kDisabledOpacity);
    const qint64 totalRows = rowCount();
    if (totalRows <= 0)
    {
        painter->setPen(mutedColor);
        painter->drawText(viewport->rect(), Qt::AlignCenter | Qt::TextWordWrap, _placeholderText);
        return;
    }
    const QColor textColor = shadTheme->getColor(ShadThemeType::Foreground);
    const QColor errorColor = shadTheme->getColor(ShadThemeType::Destructive);
    const QColor modifiedColor = shadTheme->getColor(ShadThemeType::Chart2);
    const QColor activeColor = shadTheme->getColor(ShadThemeType::Primary);
    const QColor activeTextColor = shadTheme->getColor(ShadThemeType::PrimaryForeground);
    const QColor passiveColor = shadTheme->getColor(ShadThemeType::Accent);
    const QColor borderColor = shadTheme->getColor(ShadThemeType::Border);
    const QFontMetricsF metrics(q->font());
    const qreal textTop = (_rowHeight - metrics.height()) / 2.0;
    const int offsetX = q->horizontalScrollBar()->value();
    const int paintRowCount = viewport->height() / _rowHeight + 1;
    const qint64 selectionFirst = selectionStart();
    const qint64 selectionLast = selectionFirst + selectionLength() - 1;
    const QByteArray bytes = fetch(_topRow * _bytesPerRow, qint64(paintRowCount) * _bytesPerRow);
    painter->fillRect(QRectF(qRound(_hexLeft - _charWidth) - offsetX, 0.0, 1.0, viewport->height()), borderColor);
    const bool isSeparatorActive = _isSeparatorHovered || _isResizing;
    if (_isAsciiVisible || isSeparatorActive)
    {
        painter->fillRect(QRectF(qRound(separatorX(_bytesPerRow)) - offsetX, 0.0, isSeparatorActive ? kActiveSeparatorWidth : 1.0, viewport->height()), isSeparatorActive ? shadTheme->getColor(ShadThemeType::Ring) : borderColor);
    }
    for (int paintRow = 0; paintRow < paintRowCount && _topRow + paintRow < totalRows; ++paintRow)
    {
        const qint64 rowOffset = (_topRow + paintRow) * _bytesPerRow;
        const qreal top = qreal(paintRow) * _rowHeight;
        painter->setPen(mutedColor);
        painter->drawText(QPointF(-offsetX, top + textTop + metrics.ascent()), QStringLiteral("%1").arg(rowOffset, _offsetDigits, 16, QLatin1Char('0')).toUpper());
        const int byteCount = int(qBound(qint64(0), _size - rowOffset, qint64(_bytesPerRow)));
        for (int index = 0; index < byteCount; ++index)
        {
            const qint64 byteOffset = rowOffset + index;
            const qsizetype dataIndex = qsizetype(paintRow) * _bytesPerRow + index;
            const bool hasByte = dataIndex < bytes.size();
            const int value = hasByte ? uchar(bytes.at(dataIndex)) : 0;
            const bool isSelected = byteOffset >= selectionFirst && byteOffset <= selectionLast;
            const bool isLowNibbleCell = _isLowNibble && byteOffset == _cursor && _activeColumn == Column::Hex;
            const QColor byteColor = !hasByte ? errorColor : (isByteModified(byteOffset) ? modifiedColor : (value == 0 ? mutedColor : textColor));
            const QStaticText& hexText = hasByte ? _hexTexts.at(value) : _unknownHexText;
            const qreal hexLeft = hexX(index) - offsetX;
            if (isSelected)
            {
                const qreal nextLeft = (index + 1 < _bytesPerRow ? hexX(index + 1) : hexX(index) + 3 * _charWidth) - offsetX;
                painter->fillRect(QRectF(hexLeft - _charWidth / 2.0, top, nextLeft - hexLeft, _rowHeight), _activeColumn == Column::Hex && !isLowNibbleCell ? activeColor : passiveColor);
            }
            if (isLowNibbleCell)
            {
                const QRectF nibbleRect(hexLeft + _charWidth, top, _charWidth, _rowHeight);
                painter->fillRect(nibbleRect, activeColor);
                painter->setPen(byteColor);
                painter->drawStaticText(QPointF(hexLeft, top + textTop), hexText);
                painter->save();
                painter->setClipRect(nibbleRect);
                painter->setPen(activeTextColor);
                painter->drawStaticText(QPointF(hexLeft, top + textTop), hexText);
                painter->restore();
            }
            else
            {
                painter->setPen(isSelected && _activeColumn == Column::Hex ? activeTextColor : byteColor);
                painter->drawStaticText(QPointF(hexLeft, top + textTop), hexText);
            }
            if (!_isAsciiVisible)
            {
                continue;
            }
            const qreal asciiLeft = asciiX(index) - offsetX;
            if (isSelected)
            {
                painter->fillRect(QRectF(asciiLeft, top, _charWidth, _rowHeight), _activeColumn == Column::Ascii ? activeColor : passiveColor);
            }
            painter->setPen(isSelected && _activeColumn == Column::Ascii ? activeTextColor : byteColor);
            painter->drawStaticText(QPointF(asciiLeft, top + textTop), hasByte ? _asciiTexts.at(value) : _unknownAsciiText);
        }
        if (_cursor >= _size && _cursor >= rowOffset && _cursor < rowOffset + _bytesPerRow)
        {
            const int index = int(_cursor - rowOffset);
            painter->fillRect(QRectF(hexX(index) - offsetX - _charWidth / 2.0, top, 3 * _charWidth, _rowHeight), _activeColumn == Column::Hex ? activeColor : passiveColor);
            if (_isAsciiVisible)
            {
                painter->fillRect(QRectF(asciiX(index) - offsetX, top, _charWidth, _rowHeight), _activeColumn == Column::Ascii ? activeColor : passiveColor);
            }
        }
    }
}

void ShadHexViewPrivate::setSource(const QByteArray& data, QIODevice* device)
{
    Q_Q(ShadHexView);
    cancelFind();
    const bool wasModified = isModified();
    QObject::disconnect(_deviceConnection);
    _device = device;
    _data = data;
    _cache.clear();
    _cacheOffset = 0;
    _changes.clear();
    _marks.clear();
    _undoStack.clear();
    _redoStack.clear();
    _cleanDepth = 0;
    _size = device != nullptr ? device->size() : qint64(data.size());
    if (device != nullptr)
    {
        _deviceConnection = QObject::connect(device, &QObject::destroyed, q, [this]() { setSource(QByteArray(), nullptr); });
    }
    _topRow = 0;
    _wheelRemainder = 0.0;
    setRange(-1, -1);
    updateLayout();
    q->horizontalScrollBar()->setValue(0);
    q->viewport()->update();
    Q_EMIT q->dataChanged();
    if (wasModified)
    {
        Q_EMIT q->modifiedChanged(false);
    }
}

QByteArray ShadHexViewPrivate::fetch(qint64 offset, qint64 length) const
{
    if (offset < 0 || length <= 0 || offset >= _size)
    {
        return QByteArray();
    }
    length = qMin(length, _size - offset);
    if (_device.isNull())
    {
        return _data.mid(qsizetype(offset), qsizetype(length));
    }
    QByteArray bytes;
    if (offset >= _cacheOffset && offset + length <= _cacheOffset + _cache.size())
    {
        bytes = _cache.mid(qsizetype(offset - _cacheOffset), qsizetype(length));
    }
    else
    {
        if (!_device->seek(offset))
        {
            return QByteArray();
        }
        _cache = _device->read(length);
        _cacheOffset = offset;
        bytes = _cache;
    }
    applyChanges(bytes, offset);
    return bytes;
}

QByteArray ShadHexViewPrivate::readDevice(qint64 offset, qint64 length) const
{
    if (_device.isNull() || offset < 0 || length <= 0 || !_device->seek(offset))
    {
        return QByteArray();
    }
    return _device->read(length);
}

void ShadHexViewPrivate::applyChanges(QByteArray& bytes, qint64 offset) const
{
    const qint64 end = offset + bytes.size();
    for (QMap<qint64, char>::const_iterator it = _changes.lowerBound(offset); it != _changes.cend() && it.key() < end; ++it)
    {
        bytes[qsizetype(it.key() - offset)] = it.value();
    }
}

bool ShadHexViewPrivate::isMemorySource() const
{
    return _device.isNull();
}

bool ShadHexViewPrivate::canAppend() const
{
    return !_isReadOnly && isMemorySource();
}

qint64 ShadHexViewPrivate::maxCursor() const
{
    return canAppend() ? _size : _size - 1;
}

qint64 ShadHexViewPrivate::editOffset() const
{
    return selectionLength() > 1 ? selectionStart() : qMax(qint64(0), _cursor);
}

bool ShadHexViewPrivate::isModified() const
{
    return isMemorySource() ? _cleanDepth != _undoStack.size() : !_changes.isEmpty();
}

bool ShadHexViewPrivate::isByteModified(qint64 offset) const
{
    if (!isMemorySource())
    {
        return _changes.contains(offset);
    }
    const QList<MarkRange>::const_iterator it = std::upper_bound(_marks.cbegin(), _marks.cend(), offset, [](qint64 value, const MarkRange& range) { return value < range.start; });
    return it != _marks.cbegin() && std::prev(it)->end > offset;
}

bool ShadHexViewPrivate::replace(qint64 offset, qint64 removeLength, const QByteArray& bytes, qint64 cursor)
{
    if (offset < 0 || removeLength < 0 || offset + removeLength > _size || (removeLength == 0 && bytes.isEmpty()))
    {
        return false;
    }
    if (!isMemorySource() && removeLength != bytes.size())
    {
        return false;
    }
    EditCommand command;
    command.offset = offset;
    command.before = fetch(offset, removeLength);
    command.after = bytes;
    if (command.before.size() != removeLength)
    {
        return false;
    }
    if (isMemorySource())
    {
        command.marks = marksIn(offset, offset + removeLength);
    }
    const bool wasModified = isModified();
    applyCommand(command, false);
    pushCommand(command);
    finishEdit(wasModified, cursor);
    return true;
}

void ShadHexViewPrivate::applyCommand(const EditCommand& command, bool isUndo)
{
    const QByteArray& removed = isUndo ? command.after : command.before;
    const QByteArray& inserted = isUndo ? command.before : command.after;
    if (!isMemorySource())
    {
        writeDeviceBytes(command.offset, inserted);
        return;
    }
    _data.replace(qsizetype(command.offset), removed.size(), inserted);
    _size = _data.size();
    shiftMarks(command.offset, removed.size(), inserted.size());
    if (!isUndo)
    {
        addMark(command.offset, command.offset + inserted.size());
        return;
    }
    for (const MarkRange& range : command.marks)
    {
        addMark(range.start, range.end);
    }
}

void ShadHexViewPrivate::pushCommand(const EditCommand& command)
{
    if (_cleanDepth > _undoStack.size())
    {
        _cleanDepth = -1;
    }
    _redoStack.clear();
    _undoStack.append(command);
    if (_undoStack.size() > kMaxUndoSteps)
    {
        _undoStack.removeFirst();
        if (_cleanDepth >= 0)
        {
            --_cleanDepth;
        }
    }
}

void ShadHexViewPrivate::finishEdit(bool wasModified, qint64 cursor)
{
    Q_Q(ShadHexView);
    const int contentWidth = _contentWidth;
    updateLayout();
    if (contentWidth != _contentWidth)
    {
        q->updateGeometry();
    }
    setRange(cursor, cursor);
    if (_cursor >= 0)
    {
        ensureVisible(_cursor);
    }
    q->viewport()->update();
    Q_EMIT q->dataChanged();
    const bool isModifiedNow = isModified();
    if (wasModified != isModifiedNow)
    {
        Q_EMIT q->modifiedChanged(isModifiedNow);
    }
}

void ShadHexViewPrivate::writeDeviceBytes(qint64 offset, const QByteArray& bytes)
{
    const qint64 length = qMin(qint64(bytes.size()), _size - offset);
    if (offset < 0 || length <= 0)
    {
        return;
    }
    const QByteArray original = readDevice(offset, length);
    for (qint64 index = 0; index < length; ++index)
    {
        const char value = bytes.at(qsizetype(index));
        if (index < original.size() && original.at(qsizetype(index)) == value)
        {
            _changes.remove(offset + index);
        }
        else
        {
            _changes.insert(offset + index, value);
        }
    }
}

void ShadHexViewPrivate::shiftMarks(qint64 offset, qint64 removeLength, qint64 insertLength)
{
    const qint64 removeEnd = offset + removeLength;
    const qint64 delta = insertLength - removeLength;
    QList<MarkRange> result;
    result.reserve(_marks.size() + 1);
    for (const MarkRange& range : std::as_const(_marks))
    {
        if (range.start < offset)
        {
            result.append(MarkRange{range.start, qMin(range.end, offset)});
        }
        if (range.end > removeEnd)
        {
            result.append(MarkRange{qMax(range.start, removeEnd) + delta, range.end + delta});
        }
    }
    _marks = result;
}

void ShadHexViewPrivate::addMark(qint64 start, qint64 end)
{
    if (start >= end)
    {
        return;
    }
    QList<MarkRange> result;
    result.reserve(_marks.size() + 1);
    MarkRange merged{start, end};
    bool isInserted = false;
    for (const MarkRange& range : std::as_const(_marks))
    {
        if (range.end < merged.start)
        {
            result.append(range);
        }
        else if (range.start > merged.end)
        {
            if (!isInserted)
            {
                result.append(merged);
                isInserted = true;
            }
            result.append(range);
        }
        else
        {
            merged.start = qMin(merged.start, range.start);
            merged.end = qMax(merged.end, range.end);
        }
    }
    if (!isInserted)
    {
        result.append(merged);
    }
    _marks = result;
}

QList<ShadHexViewPrivate::MarkRange> ShadHexViewPrivate::marksIn(qint64 start, qint64 end) const
{
    QList<MarkRange> result;
    for (const MarkRange& range : _marks)
    {
        const qint64 first = qMax(range.start, start);
        const qint64 last = qMin(range.end, end);
        if (first < last)
        {
            result.append(MarkRange{first, last});
        }
    }
    return result;
}

void ShadHexViewPrivate::inputNibble(int nibble)
{
    Q_Q(ShadHexView);
    if (_isLowNibble && _cursor >= 0 && _cursor < _size)
    {
        const qint64 offset = _cursor;
        const QByteArray current = fetch(offset, 1);
        if (current.isEmpty())
        {
            return;
        }
        const QByteArray bytes(1, char((uchar(current.at(0)) & 0xF0) | nibble));
        const bool canMerge = !_undoStack.isEmpty() && _undoStack.last().offset == offset && _undoStack.last().after.size() == 1;
        if (!canMerge)
        {
            replace(offset, 1, bytes, offset + 1);
            return;
        }
        const bool wasModified = isModified();
        if (isMemorySource())
        {
            _data[qsizetype(offset)] = bytes.at(0);
        }
        else
        {
            writeDeviceBytes(offset, bytes);
        }
        _undoStack.last().after = bytes;
        finishEdit(wasModified, offset + 1);
        return;
    }
    const qint64 offset = editOffset();
    if (offset > maxCursor())
    {
        return;
    }
    const bool isInsert = isMemorySource() && !_isOverwriteMode;
    bool isDone = false;
    if (isInsert || offset >= _size)
    {
        const qint64 removeLength = isInsert && selectionLength() > 1 ? selectionLength() : 0;
        isDone = replace(offset, removeLength, QByteArray(1, char(nibble << 4)), offset);
    }
    else
    {
        const QByteArray current = fetch(offset, 1);
        if (current.isEmpty())
        {
            return;
        }
        isDone = replace(offset, 1, QByteArray(1, char((uchar(current.at(0)) & 0x0F) | (nibble << 4))), offset);
    }
    if (isDone)
    {
        _isLowNibble = true;
        q->viewport()->update();
    }
}

void ShadHexViewPrivate::inputAscii(char value)
{
    const qint64 offset = editOffset();
    if (offset > maxCursor())
    {
        return;
    }
    qint64 removeLength = offset < _size ? 1 : 0;
    if (isMemorySource() && !_isOverwriteMode)
    {
        removeLength = selectionLength() > 1 ? selectionLength() : 0;
    }
    replace(offset, removeLength, QByteArray(1, value), offset + 1);
}

void ShadHexViewPrivate::deleteBytes(bool backward)
{
    if (_isReadOnly || !isMemorySource())
    {
        return;
    }
    const qint64 length = selectionLength();
    if (length > 1)
    {
        const qint64 start = selectionStart();
        replace(start, length, QByteArray(), start);
        return;
    }
    if (backward)
    {
        if (_cursor > 0)
        {
            replace(_cursor - 1, 1, QByteArray(), _cursor - 1);
        }
        return;
    }
    if (_cursor >= 0 && _cursor < _size)
    {
        replace(_cursor, 1, QByteArray(), _cursor);
    }
}

bool ShadHexViewPrivate::handleEditKey(QKeyEvent* event)
{
    Q_Q(ShadHexView);
    if (event->matches(QKeySequence::Undo))
    {
        undo();
        return true;
    }
    if (event->matches(QKeySequence::Redo))
    {
        redo();
        return true;
    }
    if (event->matches(QKeySequence::Cut))
    {
        cut();
        return true;
    }
    if (event->matches(QKeySequence::Paste))
    {
        paste();
        return true;
    }
    switch (event->key())
    {
        case Qt::Key_Insert:
            if (isMemorySource())
            {
                q->setOverwriteMode(!_isOverwriteMode);
            }
            return true;
        case Qt::Key_Delete:
            deleteBytes(false);
            return true;
        case Qt::Key_Backspace:
            deleteBytes(true);
            return true;
        default:
            break;
    }
    const Qt::KeyboardModifiers modifiers = event->modifiers();
    const QString text = event->text();
    if (text.size() != 1 || modifiers.testFlag(Qt::ControlModifier) || modifiers.testFlag(Qt::MetaModifier))
    {
        return false;
    }
    const QChar character = text.at(0);
    if (_activeColumn == Column::Hex)
    {
        const int nibble = ShadHexFindBar::hexValue(character);
        if (nibble < 0)
        {
            return false;
        }
        inputNibble(nibble);
        return true;
    }
    const char16_t code = character.unicode();
    if (code < 0x20 || code > 0x7E)
    {
        return false;
    }
    inputAscii(char(code));
    return true;
}

bool ShadHexViewPrivate::isOverrideKey(const QKeyEvent* event) const
{
    if (event->matches(QKeySequence::Find) || event->matches(QKeySequence::FindNext) || event->matches(QKeySequence::FindPrevious))
    {
        return true;
    }
    if (event->key() == Qt::Key_Escape && _findBar != nullptr && !_findBar->isHidden())
    {
        return true;
    }
    if (_isReadOnly)
    {
        return false;
    }
    if (event->matches(QKeySequence::Undo) || event->matches(QKeySequence::Redo) || event->matches(QKeySequence::Cut) || event->matches(QKeySequence::Paste))
    {
        return true;
    }
    if (event->key() == Qt::Key_Insert || event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace)
    {
        return true;
    }
    const Qt::KeyboardModifiers modifiers = event->modifiers();
    const QString text = event->text();
    if (text.size() != 1 || modifiers.testFlag(Qt::ControlModifier) || modifiers.testFlag(Qt::MetaModifier))
    {
        return false;
    }
    const char16_t code = text.at(0).unicode();
    return code >= 0x20 && code <= 0x7E;
}

void ShadHexViewPrivate::undo()
{
    if (_isReadOnly || _undoStack.isEmpty())
    {
        return;
    }
    const bool wasModified = isModified();
    const EditCommand command = _undoStack.takeLast();
    applyCommand(command, true);
    _redoStack.append(command);
    if (isMemorySource() && _cleanDepth == _undoStack.size())
    {
        _marks.clear();
    }
    finishEdit(wasModified, command.offset);
}

void ShadHexViewPrivate::redo()
{
    if (_isReadOnly || _redoStack.isEmpty())
    {
        return;
    }
    const bool wasModified = isModified();
    const EditCommand command = _redoStack.takeLast();
    applyCommand(command, false);
    _undoStack.append(command);
    if (isMemorySource() && _cleanDepth == _undoStack.size())
    {
        _marks.clear();
    }
    finishEdit(wasModified, command.offset + command.after.size());
}

void ShadHexViewPrivate::cut()
{
    Q_Q(ShadHexView);
    if (_isReadOnly || !isMemorySource())
    {
        return;
    }
    const qint64 length = qMin(selectionLength(), kMaxCopyBytes);
    if (length <= 0)
    {
        return;
    }
    const qint64 start = selectionStart();
    q->copyHex();
    replace(start, length, QByteArray(), start);
}

void ShadHexViewPrivate::paste()
{
    if (_isReadOnly || maxCursor() < 0)
    {
        return;
    }
    const QString text = QGuiApplication::clipboard()->text();
    QByteArray bytes;
    if (_activeColumn == Column::Hex)
    {
        if (!ShadHexFindBar::parseHex(text, &bytes))
        {
            return;
        }
    }
    else
    {
        bytes = text.toUtf8();
    }
    if (bytes.isEmpty())
    {
        return;
    }
    const qint64 offset = editOffset();
    if (isMemorySource() && !_isOverwriteMode)
    {
        const qint64 removeLength = selectionLength() > 1 ? selectionLength() : 0;
        replace(offset, removeLength, bytes, offset + bytes.size());
        return;
    }
    if (!isMemorySource())
    {
        bytes.truncate(qsizetype(qMax(qint64(0), _size - offset)));
    }
    replace(offset, qMin(qint64(bytes.size()), _size - offset), bytes, offset + bytes.size());
}

bool ShadHexViewPrivate::writeChanges()
{
    Q_Q(ShadHexView);
    const bool wasModified = isModified();
    if (_isLowNibble)
    {
        _isLowNibble = false;
        q->viewport()->update();
    }
    if (isMemorySource())
    {
        _cleanDepth = _undoStack.size();
        _marks.clear();
    }
    else if (!_changes.isEmpty())
    {
        if (!_device->isWritable())
        {
            return false;
        }
        _cache.clear();
        _cacheOffset = 0;
        QMap<qint64, char>::const_iterator it = _changes.cbegin();
        while (it != _changes.cend())
        {
            const qint64 start = it.key();
            qint64 next = start;
            QByteArray run;
            while (it != _changes.cend() && it.key() == next)
            {
                run.append(it.value());
                ++next;
                ++it;
            }
            if (!_device->seek(start) || _device->write(run) != run.size())
            {
                return false;
            }
        }
        QFileDevice* file = qobject_cast<QFileDevice*>(_device.data());
        if (file != nullptr && !file->flush())
        {
            return false;
        }
        _changes.clear();
    }
    q->viewport()->update();
    const bool isModifiedNow = isModified();
    if (wasModified != isModifiedNow)
    {
        Q_EMIT q->modifiedChanged(isModifiedNow);
    }
    return true;
}

void ShadHexViewPrivate::ensureFindBar()
{
    Q_Q(ShadHexView);
    if (_findBar != nullptr)
    {
        return;
    }
    _findBar = new ShadHexFindBar(q);
    _findBar->hide();
    QObject::connect(_findBar, &ShadHexFindBar::findRequested, q, [this](bool backward)
    {
        QByteArray pattern;
        if (_findBar->pattern(&pattern))
        {
            startFind(pattern, backward);
        }
    });
    QObject::connect(_findBar, &ShadHexFindBar::closeRequested, q, [q]()
    {
        q->setFocus(Qt::OtherFocusReason);
        q->setFindBarVisible(false);
    });
}

void ShadHexViewPrivate::updateFindBarGeometry()
{
    Q_Q(ShadHexView);
    if (_findBar == nullptr)
    {
        return;
    }
    const QRect area = q->viewport()->geometry();
    const QSize hint = _findBar->sizeHint();
    const int cardRight = area.x() + area.width() + kPaddingX - kFindBarGap;
    const int cardTop = area.y() - kPaddingY + kFindBarGap;
    const int maxWidth = area.width() + 2 * (kPaddingX - kFindBarGap + ShadHexFindBar::kShadowMarginX);
    const int width = qMin(hint.width(), maxWidth);
    _findBar->setGeometry(cardRight + ShadHexFindBar::kShadowMarginX - width, cardTop - ShadHexFindBar::kShadowMarginTop, width, hint.height());
}

void ShadHexViewPrivate::openFindBar()
{
    Q_Q(ShadHexView);
    ensureFindBar();
    const qint64 length = selectionLength();
    if (length > 1 && length <= kMaxFindFillBytes)
    {
        _findBar->setPattern(fetch(selectionStart(), length));
    }
    q->setFindBarVisible(true);
}

void ShadHexViewPrivate::findAgain(bool backward)
{
    if (_lastFindPattern.isEmpty())
    {
        openFindBar();
        return;
    }
    startFind(_lastFindPattern, backward);
}

void ShadHexViewPrivate::startFind(const QByteArray& pattern, bool backward)
{
    Q_Q(ShadHexView);
    cancelFind();
    _lastFindPattern = pattern;
    const qint64 length = pattern.size();
    if (length == 0 || length > _size)
    {
        finishFind(-1, 0);
        return;
    }
    const qint64 last = _size - length;
    qint64 start = _cursor < 0 ? (backward ? last : 0) : _cursor;
    const qint64 selectedStart = selectionStart();
    if (selectionLength() == length && fetch(selectedStart, length) == pattern)
    {
        start = backward ? selectedStart - 1 : selectedStart + 1;
    }
    if (isMemorySource())
    {
        qsizetype index = -1;
        if (backward)
        {
            if (start >= 0)
            {
                index = _data.lastIndexOf(pattern, qsizetype(qMin(start, last)));
            }
            if (index < 0)
            {
                index = _data.lastIndexOf(pattern);
            }
        }
        else
        {
            index = _data.indexOf(pattern, qsizetype(start));
            if (index < 0)
            {
                index = _data.indexOf(pattern);
            }
        }
        finishFind(index, length);
        return;
    }
    _searchPattern = pattern;
    _isSearchBackward = backward;
    _isSearchWrapped = false;
    if (backward)
    {
        _searchPosition = qMin(start, last);
        _searchLimit = 0;
        _searchWrapPosition = last;
        _searchWrapLimit = qMax(_searchPosition + 1, qint64(0));
    }
    else
    {
        _searchPosition = start;
        _searchLimit = last;
        _searchWrapPosition = 0;
        _searchWrapLimit = qMin(start - 1, last);
    }
    if (_findTimer == nullptr)
    {
        _findTimer = new QTimer(q);
        _findTimer->setInterval(0);
        QObject::connect(_findTimer, &QTimer::timeout, q, [this]() { stepFind(); });
    }
    _findTimer->start();
}

void ShadHexViewPrivate::stepFind()
{
    const qint64 length = _searchPattern.size();
    const auto remainingCount = [this]() { return _isSearchBackward ? _searchPosition - _searchLimit + 1 : _searchLimit - _searchPosition + 1; };
    qint64 remaining = remainingCount();
    if (remaining <= 0 && !_isSearchWrapped)
    {
        _isSearchWrapped = true;
        _searchPosition = _searchWrapPosition;
        _searchLimit = _searchWrapLimit;
        remaining = remainingCount();
    }
    if (remaining <= 0 || length == 0)
    {
        finishFind(-1, length);
        return;
    }
    const qint64 count = qMin(remaining, kFindChunkSize);
    const qint64 first = _isSearchBackward ? _searchPosition - count + 1 : _searchPosition;
    QByteArray block = readDevice(first, count + length - 1);
    if (block.size() < count + length - 1)
    {
        finishFind(-1, length);
        return;
    }
    applyChanges(block, first);
    const qsizetype index = _isSearchBackward ? block.lastIndexOf(_searchPattern) : block.indexOf(_searchPattern);
    if (index >= 0)
    {
        finishFind(first + index, length);
        return;
    }
    _searchPosition = _isSearchBackward ? first - 1 : first + count;
}

void ShadHexViewPrivate::finishFind(qint64 offset, qint64 length)
{
    Q_Q(ShadHexView);
    cancelFind();
    if (offset >= 0)
    {
        setRange(offset, offset + length - 1);
        ensureVisible(offset + length - 1);
        ensureVisible(offset);
    }
    if (_findBar != nullptr)
    {
        _findBar->setNotFound(offset < 0);
    }
    Q_EMIT q->findFinished(offset);
}

void ShadHexViewPrivate::cancelFind()
{
    if (_findTimer != nullptr)
    {
        _findTimer->stop();
    }
    _searchPattern.clear();
}

qint64 ShadHexViewPrivate::rowCount() const
{
    const qint64 count = maxCursor() + 1;
    return count <= 0 ? 0 : (count + _bytesPerRow - 1) / _bytesPerRow;
}

int ShadHexViewPrivate::visibleRows() const
{
    Q_Q(const ShadHexView);
    return qMax(1, q->viewport()->height() / _rowHeight);
}

qint64 ShadHexViewPrivate::maxTopRow() const
{
    return qMax<qint64>(0, rowCount() - visibleRows());
}

void ShadHexViewPrivate::setTopRow(qint64 row)
{
    Q_Q(ShadHexView);
    row = qBound<qint64>(0, row, maxTopRow());
    if (row == _topRow)
    {
        return;
    }
    _topRow = row;
    _isSyncingScroll = true;
    q->verticalScrollBar()->setValue(int(row / _scrollScale));
    _isSyncingScroll = false;
    q->viewport()->update();
}

void ShadHexViewPrivate::ensureVisible(qint64 offset)
{
    const qint64 row = offset / _bytesPerRow;
    if (row < _topRow)
    {
        setTopRow(row);
    }
    else if (row >= _topRow + visibleRows())
    {
        setTopRow(row - visibleRows() + 1);
    }
}

qreal ShadHexViewPrivate::hexX(int index) const
{
    return _hexLeft + (index * 3 + index / kGroupSize) * _charWidth;
}

qreal ShadHexViewPrivate::asciiX(int index) const
{
    return _asciiLeft + index * _charWidth;
}

ShadHexViewPrivate::Hit ShadHexViewPrivate::hitTest(const QPoint& viewportPos, bool lockColumn) const
{
    Q_Q(const ShadHexView);
    Hit hit;
    if (rowCount() <= 0)
    {
        return hit;
    }
    const qreal x = viewportPos.x() + q->horizontalScrollBar()->value();
    const qint64 row = qBound<qint64>(0, _topRow + qFloor(qreal(viewportPos.y()) / _rowHeight), rowCount() - 1);
    const bool isAscii = lockColumn ? _activeColumn == Column::Ascii : (_isAsciiVisible && x >= _asciiLeft - _charWidth);
    int index = 0;
    if (isAscii)
    {
        index = qBound(0, qFloor((x - _asciiLeft) / _charWidth), _bytesPerRow - 1);
    }
    else
    {
        for (int candidate = 1; candidate < _bytesPerRow && x >= hexX(candidate) - _charWidth / 2.0; ++candidate)
        {
            index = candidate;
        }
    }
    hit.column = isAscii ? Column::Ascii : Column::Hex;
    hit.offset = qMin(row * _bytesPerRow + index, maxCursor());
    return hit;
}

qreal ShadHexViewPrivate::separatorX(int bytesPerRow) const
{
    return _hexLeft + (bytesPerRow * 3 + (bytesPerRow - 1) / kGroupSize) * _charWidth;
}

bool ShadHexViewPrivate::isOverSeparator(const QPoint& viewportPos) const
{
    Q_Q(const ShadHexView);
    if (rowCount() <= 0)
    {
        return false;
    }
    const qreal x = viewportPos.x() + q->horizontalScrollBar()->value();
    return qAbs(x - separatorX(_bytesPerRow)) <= kSeparatorGrabWidth;
}

int ShadHexViewPrivate::bytesPerRowAt(qreal contentX) const
{
    int count = 1;
    for (int candidate = 2; candidate <= kMaxBytesPerRow && qAbs(separatorX(candidate) - contentX) < qAbs(separatorX(count) - contentX); ++candidate)
    {
        count = candidate;
    }
    return count;
}

void ShadHexViewPrivate::setSeparatorHovered(bool hovered)
{
    Q_Q(ShadHexView);
    if (_isSeparatorHovered == hovered)
    {
        return;
    }
    _isSeparatorHovered = hovered;
    if (hovered)
    {
        q->viewport()->setCursor(Qt::SplitHCursor);
    }
    else
    {
        q->viewport()->unsetCursor();
    }
    q->viewport()->update();
}

void ShadHexViewPrivate::setRange(qint64 anchor, qint64 cursor)
{
    Q_Q(ShadHexView);
    if (_isLowNibble)
    {
        _isLowNibble = false;
        q->viewport()->update();
    }
    const qint64 last = maxCursor();
    if (last < 0 || cursor < 0)
    {
        anchor = -1;
        cursor = -1;
    }
    else
    {
        cursor = qMin(cursor, last);
        anchor = anchor < 0 ? cursor : qMin(anchor, last);
    }
    if (anchor == _anchor && cursor == _cursor)
    {
        return;
    }
    const qint64 previousStart = selectionStart();
    const qint64 previousLength = selectionLength();
    const qint64 previousCursor = _cursor;
    _anchor = anchor;
    _cursor = cursor;
    q->viewport()->update();
    if (previousCursor != _cursor)
    {
        Q_EMIT q->cursorOffsetChanged(_cursor);
    }
    if (previousStart != selectionStart() || previousLength != selectionLength())
    {
        Q_EMIT q->selectionChanged(selectionStart(), selectionLength());
    }
}

void ShadHexViewPrivate::moveCursor(qint64 offset, bool keepAnchor)
{
    const qint64 last = maxCursor();
    if (last < 0)
    {
        return;
    }
    offset = qBound(qint64(0), offset, last);
    setRange(keepAnchor && _anchor >= 0 ? _anchor : offset, offset);
    ensureVisible(offset);
}

qint64 ShadHexViewPrivate::selectionStart() const
{
    return selectionLength() <= 0 ? -1 : qMin(_anchor, _cursor);
}

qint64 ShadHexViewPrivate::selectionLength() const
{
    if (_cursor < 0)
    {
        return 0;
    }
    const qint64 first = qMin(_anchor, _cursor);
    const qint64 last = qMin(qMax(_anchor, _cursor), _size - 1);
    return last < first ? 0 : last - first + 1;
}

void ShadHexViewPrivate::showContextMenu(const QPoint& globalPos)
{
    Q_Q(ShadHexView);
    if (_contextMenu == nullptr)
    {
        _contextMenu = new ShadDropdownMenu(q);
        if (!_isReadOnly)
        {
            _undoAction = _contextMenu->addItem(ShadHexView::tr("撤销"), ShadIconType::Undo2, ShadKbdGroup::shortcutText(QKeySequence(QKeySequence::Undo)));
            _redoAction = _contextMenu->addItem(ShadHexView::tr("重做"), ShadIconType::Redo2, ShadKbdGroup::shortcutText(QKeySequence(QKeySequence::Redo)));
            _contextMenu->addSeparator();
            _cutAction = _contextMenu->addItem(ShadHexView::tr("剪切"), ShadIconType::Scissors, ShadKbdGroup::shortcutText(QKeySequence(QKeySequence::Cut)));
            QObject::connect(_undoAction, &QAction::triggered, q, &ShadHexView::undo);
            QObject::connect(_redoAction, &QAction::triggered, q, &ShadHexView::redo);
            QObject::connect(_cutAction, &QAction::triggered, q, &ShadHexView::cut);
        }
        _copyHexAction = _contextMenu->addItem(ShadHexView::tr("复制十六进制"), ShadIconType::Binary);
        _copyTextAction = _contextMenu->addItem(ShadHexView::tr("复制文本"), ShadIconType::Type);
        if (!_isReadOnly)
        {
            _pasteAction = _contextMenu->addItem(ShadHexView::tr("粘贴"), ShadIconType::ClipboardPaste, ShadKbdGroup::shortcutText(QKeySequence(QKeySequence::Paste)));
            QObject::connect(_pasteAction, &QAction::triggered, q, &ShadHexView::paste);
        }
        _contextMenu->addSeparator();
        _selectAllAction = _contextMenu->addItem(ShadHexView::tr("全选"), ShadIconType::TextSelect, ShadKbdGroup::shortcutText(QKeySequence(QKeySequence::SelectAll)));
        _findAction = _contextMenu->addItem(ShadHexView::tr("查找"), ShadIconType::Search, ShadKbdGroup::shortcutText(QKeySequence(QKeySequence::Find)));
        QObject::connect(_copyHexAction, &QAction::triggered, q, &ShadHexView::copyHex);
        QObject::connect(_copyTextAction, &QAction::triggered, q, &ShadHexView::copyText);
        QObject::connect(_selectAllAction, &QAction::triggered, q, &ShadHexView::selectAll);
        QObject::connect(_findAction, &QAction::triggered, q, [this]() { openFindBar(); });
    }
    if (_undoAction != nullptr)
    {
        _undoAction->setEnabled(q->canUndo());
        _redoAction->setEnabled(q->canRedo());
        _cutAction->setEnabled(isMemorySource() && selectionLength() > 0);
        _pasteAction->setEnabled(maxCursor() >= 0 && !QGuiApplication::clipboard()->text().isEmpty());
    }
    _copyHexAction->setEnabled(selectionLength() > 0);
    _copyTextAction->setEnabled(selectionLength() > 0);
    _selectAllAction->setEnabled(_size > 0);
    _contextMenu->popupAt(globalPos);
}

void ShadHexViewPrivate::resetContextMenu()
{
    if (_contextMenu == nullptr)
    {
        return;
    }
    _contextMenu->deleteLater();
    _contextMenu = nullptr;
    _undoAction = nullptr;
    _redoAction = nullptr;
    _cutAction = nullptr;
    _copyHexAction = nullptr;
    _copyTextAction = nullptr;
    _pasteAction = nullptr;
    _selectAllAction = nullptr;
    _findAction = nullptr;
}
