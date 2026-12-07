#include "ShadHexViewPrivate.h"

#include <QAction>
#include <QChar>
#include <QColor>
#include <QCursor>
#include <QFont>
#include <QFontMetricsF>
#include <QKeySequence>
#include <QObject>
#include <QPainter>
#include <QPointF>
#include <QRectF>
#include <QScrollBar>
#include <QSize>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtMath>

#include "ShadDef.h"
#include "ShadDropdownMenu.h"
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
    while (_offsetDigits < kMaxOffsetDigits && ((_size - 1) >> (_offsetDigits * 4)) > 0)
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
    if (_size <= 0)
    {
        painter->setPen(mutedColor);
        painter->drawText(viewport->rect(), Qt::AlignCenter | Qt::TextWordWrap, _placeholderText);
        return;
    }
    const QColor textColor = shadTheme->getColor(ShadThemeType::Foreground);
    const QColor errorColor = shadTheme->getColor(ShadThemeType::Destructive);
    const QColor activeColor = shadTheme->getColor(ShadThemeType::Primary);
    const QColor activeTextColor = shadTheme->getColor(ShadThemeType::PrimaryForeground);
    const QColor passiveColor = shadTheme->getColor(ShadThemeType::Accent);
    const QColor borderColor = shadTheme->getColor(ShadThemeType::Border);
    const QFontMetricsF metrics(q->font());
    const qreal textTop = (_rowHeight - metrics.height()) / 2.0;
    const int offsetX = q->horizontalScrollBar()->value();
    const int paintRowCount = viewport->height() / _rowHeight + 1;
    const qint64 totalRows = rowCount();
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
        const int byteCount = int(qMin<qint64>(_bytesPerRow, _size - rowOffset));
        for (int index = 0; index < byteCount; ++index)
        {
            const qint64 byteOffset = rowOffset + index;
            const qsizetype dataIndex = qsizetype(paintRow) * _bytesPerRow + index;
            const bool hasByte = dataIndex < bytes.size();
            const int value = hasByte ? uchar(bytes.at(dataIndex)) : 0;
            const bool isSelected = byteOffset >= selectionFirst && byteOffset <= selectionLast;
            const QColor byteColor = !hasByte ? errorColor : (value == 0 ? mutedColor : textColor);
            const qreal hexLeft = hexX(index) - offsetX;
            if (isSelected)
            {
                const qreal nextLeft = (index + 1 < _bytesPerRow ? hexX(index + 1) : hexX(index) + 3 * _charWidth) - offsetX;
                painter->fillRect(QRectF(hexLeft - _charWidth / 2.0, top, nextLeft - hexLeft, _rowHeight), _activeColumn == Column::Hex ? activeColor : passiveColor);
            }
            painter->setPen(isSelected && _activeColumn == Column::Hex ? activeTextColor : byteColor);
            painter->drawStaticText(QPointF(hexLeft, top + textTop), hasByte ? _hexTexts.at(value) : _unknownHexText);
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
    }
}

void ShadHexViewPrivate::setSource(const QByteArray& data, QIODevice* device)
{
    Q_Q(ShadHexView);
    QObject::disconnect(_deviceConnection);
    _device = device;
    _data = data;
    _cache.clear();
    _cacheOffset = 0;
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
    if (offset >= _cacheOffset && offset + length <= _cacheOffset + _cache.size())
    {
        return _cache.mid(qsizetype(offset - _cacheOffset), qsizetype(length));
    }
    if (!_device->seek(offset))
    {
        return QByteArray();
    }
    _cache = _device->read(length);
    _cacheOffset = offset;
    return _cache;
}

qint64 ShadHexViewPrivate::rowCount() const
{
    return _size <= 0 ? 0 : (_size + _bytesPerRow - 1) / _bytesPerRow;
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
    if (_size <= 0)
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
    hit.offset = qMin(row * _bytesPerRow + index, _size - 1);
    return hit;
}

qreal ShadHexViewPrivate::separatorX(int bytesPerRow) const
{
    return _hexLeft + (bytesPerRow * 3 + (bytesPerRow - 1) / kGroupSize) * _charWidth;
}

bool ShadHexViewPrivate::isOverSeparator(const QPoint& viewportPos) const
{
    Q_Q(const ShadHexView);
    if (_size <= 0)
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
    if (_size <= 0 || cursor < 0)
    {
        anchor = -1;
        cursor = -1;
    }
    else
    {
        cursor = qMin(cursor, _size - 1);
        anchor = anchor < 0 ? cursor : qMin(anchor, _size - 1);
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
    if (_size <= 0)
    {
        return;
    }
    offset = qBound<qint64>(0, offset, _size - 1);
    setRange(keepAnchor && _anchor >= 0 ? _anchor : offset, offset);
    ensureVisible(offset);
}

qint64 ShadHexViewPrivate::selectionStart() const
{
    return _cursor < 0 ? -1 : qMin(_anchor, _cursor);
}

qint64 ShadHexViewPrivate::selectionLength() const
{
    return _cursor < 0 ? 0 : qAbs(_anchor - _cursor) + 1;
}

void ShadHexViewPrivate::showContextMenu(const QPoint& globalPos)
{
    Q_Q(ShadHexView);
    if (_contextMenu == nullptr)
    {
        _contextMenu = new ShadDropdownMenu(q);
        _copyHexAction = _contextMenu->addItem(ShadHexView::tr("复制十六进制"), ShadIconType::Binary);
        _copyTextAction = _contextMenu->addItem(ShadHexView::tr("复制文本"), ShadIconType::Type);
        _contextMenu->addSeparator();
        _selectAllAction = _contextMenu->addItem(ShadHexView::tr("全选"), ShadIconType::TextSelect, ShadKbdGroup::shortcutText(QKeySequence(QKeySequence::SelectAll)));
        QObject::connect(_copyHexAction, &QAction::triggered, q, &ShadHexView::copyHex);
        QObject::connect(_copyTextAction, &QAction::triggered, q, &ShadHexView::copyText);
        QObject::connect(_selectAllAction, &QAction::triggered, q, &ShadHexView::selectAll);
    }
    _copyHexAction->setEnabled(_cursor >= 0);
    _copyTextAction->setEnabled(_cursor >= 0);
    _selectAllAction->setEnabled(_size > 0);
    _contextMenu->popupAt(globalPos);
}
