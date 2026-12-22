#include "ShadHexView.h"

#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QEvent>
#include <QFocusEvent>
#include <QFrame>
#include <QGuiApplication>
#include <QIODevice>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMouseEvent>
#include <QObject>
#include <QPaintEvent>
#include <QPainter>
#include <QPoint>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSizePolicy>
#include <QStyleHints>
#include <QTimer>
#include <QWheelEvent>
#include <QWidget>
#include <QtCore/qnamespace.h>

#include "ShadDef.h"
#include "ShadDropdownMenu.h"
#include "ShadHexFindBar.h"
#include "ShadHexViewPrivate.h"
#include "ShadScrollBar.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"
#include "ShadTouchScroller.h"

ShadHexView::ShadHexView(QWidget* parent)
    : QAbstractScrollArea(parent), d_ptr(new ShadHexViewPrivate())
{
    Q_D(ShadHexView);
    d->q_ptr = this;
    setFrameStyle(QFrame::Box | QFrame::Plain);
    setLineWidth(ShadHexViewPrivate::kFrameInset);
    setViewportMargins(ShadHexViewPrivate::kPaddingX, ShadHexViewPrivate::kPaddingY, ShadHexViewPrivate::kPaddingX, ShadHexViewPrivate::kPaddingY);
    viewport()->setAutoFillBackground(false);
    viewport()->setMouseTracking(true);
    ShadScrollBar* verticalBar = new ShadScrollBar(Qt::Vertical, this);
    verticalBar->setTrackInset(shadTheme->getRadius(ShadThemeType::Medium) - ShadHexViewPrivate::kFrameInset);
    setVerticalScrollBar(verticalBar);
    ShadScrollBar* horizontalBar = new ShadScrollBar(Qt::Horizontal, this);
    horizontalBar->setTrackInset(shadTheme->getRadius(ShadThemeType::Medium) - ShadHexViewPrivate::kFrameInset);
    setHorizontalScrollBar(horizontalBar);
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    d->applyFont();
    d->updateMetrics();
    d->updateLayout();
    connect(shadTheme, &ShadTheme::themeChanged, this, [this]()
    {
        update();
        viewport()->update();
    });
    ShadTouchScroller::install(this, [d]() { return qreal(d->_rowHeight) * d->_scrollScale; });
}

ShadHexView::~ShadHexView()
{
    Q_D(ShadHexView);
    QObject::disconnect(d->_deviceConnection);
    d->cancelFind();
    delete d->_findTimer;
    d->_findTimer = nullptr;
    delete d->_findBar;
    d->_findBar = nullptr;
}

void ShadHexView::setData(const QByteArray& data)
{
    Q_D(ShadHexView);
    d->setSource(data, nullptr);
}

QByteArray ShadHexView::getData() const
{
    Q_D(const ShadHexView);
    return d->_data;
}

bool ShadHexView::setDevice(QIODevice* device)
{
    Q_D(ShadHexView);
    if (device == nullptr)
    {
        clear();
        return true;
    }
    if (!device->isOpen() || !device->isReadable() || device->isSequential())
    {
        return false;
    }
    d->setSource(QByteArray(), device);
    return true;
}

QIODevice* ShadHexView::getDevice() const
{
    Q_D(const ShadHexView);
    return d->_device.data();
}

qint64 ShadHexView::size() const
{
    Q_D(const ShadHexView);
    return d->_size;
}

void ShadHexView::setBytesPerRow(int count)
{
    Q_D(ShadHexView);
    count = qBound(1, count, ShadHexViewPrivate::kMaxBytesPerRow);
    if (d->_bytesPerRow == count)
    {
        return;
    }
    const qint64 topOffset = d->_topRow * d->_bytesPerRow;
    d->_bytesPerRow = count;
    d->_topRow = topOffset / count;
    d->updateLayout();
    updateGeometry();
    viewport()->update();
    Q_EMIT bytesPerRowChanged(count);
}

int ShadHexView::getBytesPerRow() const
{
    Q_D(const ShadHexView);
    return d->_bytesPerRow;
}

void ShadHexView::setAsciiVisible(bool visible)
{
    Q_D(ShadHexView);
    if (d->_isAsciiVisible == visible)
    {
        return;
    }
    d->_isAsciiVisible = visible;
    if (!visible)
    {
        d->_activeColumn = ShadHexViewPrivate::Column::Hex;
    }
    d->updateLayout();
    updateGeometry();
    viewport()->update();
}

bool ShadHexView::isAsciiVisible() const
{
    Q_D(const ShadHexView);
    return d->_isAsciiVisible;
}

void ShadHexView::setPlaceholderText(const QString& text)
{
    Q_D(ShadHexView);
    if (d->_placeholderText == text)
    {
        return;
    }
    d->_placeholderText = text;
    viewport()->update();
}

QString ShadHexView::getPlaceholderText() const
{
    Q_D(const ShadHexView);
    return d->_placeholderText;
}

void ShadHexView::setCursorOffset(qint64 offset)
{
    if (offset < 0)
    {
        clearSelection();
        return;
    }
    goTo(offset);
}

qint64 ShadHexView::getCursorOffset() const
{
    Q_D(const ShadHexView);
    return d->_cursor;
}

void ShadHexView::setSelection(qint64 start, qint64 length)
{
    Q_D(ShadHexView);
    if (length <= 0 || start < 0 || start >= d->_size)
    {
        clearSelection();
        return;
    }
    d->setRange(start, qMin(start + length - 1, d->_size - 1));
    d->ensureVisible(d->_cursor);
}

qint64 ShadHexView::selectionStart() const
{
    Q_D(const ShadHexView);
    return d->selectionStart();
}

qint64 ShadHexView::selectionLength() const
{
    Q_D(const ShadHexView);
    return d->selectionLength();
}

bool ShadHexView::hasSelection() const
{
    Q_D(const ShadHexView);
    return d->selectionLength() > 0;
}

QByteArray ShadHexView::selectedData() const
{
    Q_D(const ShadHexView);
    return d->fetch(d->selectionStart(), qMin(d->selectionLength(), ShadHexViewPrivate::kMaxCopyBytes));
}

void ShadHexView::setReadOnly(bool readOnly)
{
    Q_D(ShadHexView);
    if (d->_isReadOnly == readOnly)
    {
        return;
    }
    d->_isReadOnly = readOnly;
    d->resetContextMenu();
    d->setRange(d->_anchor, d->_cursor);
    d->updateLayout();
    updateGeometry();
    viewport()->update();
}

bool ShadHexView::isReadOnly() const
{
    Q_D(const ShadHexView);
    return d->_isReadOnly;
}

void ShadHexView::setOverwriteMode(bool overwriteMode)
{
    Q_D(ShadHexView);
    if (d->_isOverwriteMode == overwriteMode)
    {
        return;
    }
    d->_isOverwriteMode = overwriteMode;
    d->setRange(d->_anchor, d->_cursor);
    Q_EMIT overwriteModeChanged(overwriteMode);
}

bool ShadHexView::isOverwriteMode() const
{
    Q_D(const ShadHexView);
    return d->_isOverwriteMode;
}

bool ShadHexView::isModified() const
{
    Q_D(const ShadHexView);
    return d->isModified();
}

bool ShadHexView::canUndo() const
{
    Q_D(const ShadHexView);
    return !d->_isReadOnly && !d->_undoStack.isEmpty();
}

bool ShadHexView::canRedo() const
{
    Q_D(const ShadHexView);
    return !d->_isReadOnly && !d->_redoStack.isEmpty();
}

bool ShadHexView::writeChanges()
{
    Q_D(ShadHexView);
    return d->writeChanges();
}

void ShadHexView::find(const QByteArray& pattern, bool backward)
{
    Q_D(ShadHexView);
    d->startFind(pattern, backward);
}

void ShadHexView::setFindBarVisible(bool visible)
{
    Q_D(ShadHexView);
    if (visible)
    {
        d->ensureFindBar();
        d->updateFindBarGeometry();
        d->_findBar->show();
        d->_findBar->raise();
        d->_findBar->focusInput();
        return;
    }
    if (d->_findBar == nullptr || d->_findBar->isHidden())
    {
        return;
    }
    QWidget* focused = QApplication::focusWidget();
    if (focused != nullptr && d->_findBar->isAncestorOf(focused))
    {
        setFocus(Qt::OtherFocusReason);
    }
    d->_findBar->hide();
}

bool ShadHexView::isFindBarVisible() const
{
    Q_D(const ShadHexView);
    return d->_findBar != nullptr && !d->_findBar->isHidden();
}

QSize ShadHexView::sizeHint() const
{
    Q_D(const ShadHexView);
    const int width = 2 * ShadHexViewPrivate::kFrameInset + 2 * ShadHexViewPrivate::kPaddingX + d->_contentWidth + verticalScrollBar()->sizeHint().width();
    return QSize(width, ShadHexViewPrivate::kDefaultHeight + 2 * ShadStyleHelper::kFocusRingWidth);
}

QSize ShadHexView::minimumSizeHint() const
{
    return QSize(QAbstractScrollArea::minimumSizeHint().width(), ShadHexViewPrivate::kMinHeight + 2 * ShadStyleHelper::kFocusRingWidth);
}

void ShadHexView::goTo(qint64 offset)
{
    Q_D(ShadHexView);
    d->moveCursor(offset, false);
}

void ShadHexView::selectAll()
{
    Q_D(ShadHexView);
    if (d->_size > 0)
    {
        d->setRange(0, d->_size - 1);
    }
}

void ShadHexView::clearSelection()
{
    Q_D(ShadHexView);
    d->setRange(-1, -1);
}

void ShadHexView::copyHex()
{
    const QByteArray bytes = selectedData();
    if (!bytes.isEmpty())
    {
        QGuiApplication::clipboard()->setText(QString::fromLatin1(bytes.toHex(' ').toUpper()));
    }
}

void ShadHexView::copyText()
{
    QByteArray bytes = selectedData();
    if (bytes.isEmpty())
    {
        return;
    }
    for (char& byte : bytes)
    {
        if (byte < 0x20 || byte >= 0x7F)
        {
            byte = '.';
        }
    }
    QGuiApplication::clipboard()->setText(QString::fromLatin1(bytes));
}

void ShadHexView::clear()
{
    Q_D(ShadHexView);
    d->setSource(QByteArray(), nullptr);
}

void ShadHexView::refresh()
{
    Q_D(ShadHexView);
    d->cancelFind();
    const bool wasModified = d->isModified();
    d->_cache.clear();
    d->_cacheOffset = 0;
    if (!d->_device.isNull())
    {
        d->_size = d->_device->size();
        while (!d->_changes.isEmpty() && d->_changes.lastKey() >= d->_size)
        {
            d->_changes.remove(d->_changes.lastKey());
        }
    }
    d->setRange(d->_anchor, d->_cursor);
    d->updateLayout();
    viewport()->update();
    Q_EMIT dataChanged();
    const bool isModifiedNow = d->isModified();
    if (wasModified != isModifiedNow)
    {
        Q_EMIT modifiedChanged(isModifiedNow);
    }
}

void ShadHexView::undo()
{
    Q_D(ShadHexView);
    d->undo();
}

void ShadHexView::redo()
{
    Q_D(ShadHexView);
    d->redo();
}

void ShadHexView::cut()
{
    Q_D(ShadHexView);
    d->cut();
}

void ShadHexView::paste()
{
    Q_D(ShadHexView);
    d->paste();
}

bool ShadHexView::event(QEvent* event)
{
    Q_D(ShadHexView);
    switch (event->type())
    {
        case QEvent::Paint:
            d->paintFrame();
            return true;
        case QEvent::FontChange:
            d->updateMetrics();
            d->updateLayout();
            updateGeometry();
            viewport()->update();
            break;
        case QEvent::LanguageChange:
            d->resetContextMenu();
            break;
        case QEvent::LayoutRequest:
            d->updateFindBarGeometry();
            break;
        case QEvent::ShortcutOverride:
            if (d->isOverrideKey(static_cast<QKeyEvent*>(event)))
            {
                event->accept();
                return true;
            }
            break;
        case QEvent::EnabledChange:
            update();
            viewport()->update();
            break;
        default:
            break;
    }
    return QAbstractScrollArea::event(event);
}

bool ShadHexView::viewportEvent(QEvent* event)
{
    Q_D(ShadHexView);
    if (event->type() == QEvent::Leave && !d->_isResizing)
    {
        d->setSeparatorHovered(false);
    }
    return QAbstractScrollArea::viewportEvent(event);
}

void ShadHexView::paintEvent(QPaintEvent* event)
{
    Q_D(ShadHexView);
    Q_UNUSED(event)
    QPainter painter(viewport());
    d->paintRows(&painter);
}

void ShadHexView::resizeEvent(QResizeEvent* event)
{
    Q_D(ShadHexView);
    QAbstractScrollArea::resizeEvent(event);
    d->updateScrollBars();
    d->updateFindBarGeometry();
}

void ShadHexView::scrollContentsBy(int dx, int dy)
{
    Q_D(ShadHexView);
    Q_UNUSED(dx)
    if (!d->_isSyncingScroll && dy != 0)
    {
        const QScrollBar* verticalBar = verticalScrollBar();
        const qint64 maxTop = d->maxTopRow();
        d->_topRow = verticalBar->value() >= verticalBar->maximum() ? maxTop : qMin(maxTop, qint64(verticalBar->value()) * d->_scrollScale);
    }
    viewport()->update();
}

void ShadHexView::mousePressEvent(QMouseEvent* event)
{
    Q_D(ShadHexView);
    if (event->button() != Qt::LeftButton)
    {
        QAbstractScrollArea::mousePressEvent(event);
        return;
    }
    const QPoint pos = event->position().toPoint();
    if (d->isOverSeparator(pos))
    {
        d->_isResizing = true;
        d->_resizeTopOffset = d->_topRow * d->_bytesPerRow;
        viewport()->update();
        return;
    }
    const ShadHexViewPrivate::Hit hit = d->hitTest(pos, false);
    if (hit.offset < 0)
    {
        return;
    }
    d->_activeColumn = hit.column;
    d->_isDragging = true;
    d->setRange(event->modifiers().testFlag(Qt::ShiftModifier) ? d->_anchor : hit.offset, hit.offset);
    viewport()->update();
}

void ShadHexView::mouseMoveEvent(QMouseEvent* event)
{
    Q_D(ShadHexView);
    const QPoint pos = event->position().toPoint();
    if (d->_isResizing)
    {
        setBytesPerRow(d->bytesPerRowAt(pos.x() + horizontalScrollBar()->value()));
        d->setTopRow(d->_resizeTopOffset / d->_bytesPerRow);
        return;
    }
    if (!d->_isDragging)
    {
        d->setSeparatorHovered(d->isOverSeparator(pos));
        return;
    }
    if (pos.y() < 0)
    {
        d->setTopRow(d->_topRow - 1);
    }
    else if (pos.y() >= viewport()->height())
    {
        d->setTopRow(d->_topRow + 1);
    }
    d->setRange(d->_anchor, d->hitTest(pos, true).offset);
}

void ShadHexView::mouseReleaseEvent(QMouseEvent* event)
{
    Q_D(ShadHexView);
    if (event->button() != Qt::LeftButton)
    {
        return;
    }
    d->_isDragging = false;
    if (d->_isResizing)
    {
        d->_isResizing = false;
        d->setSeparatorHovered(d->isOverSeparator(event->position().toPoint()));
        viewport()->update();
    }
}

void ShadHexView::wheelEvent(QWheelEvent* event)
{
    Q_D(ShadHexView);
    const QPoint pixelDelta = event->pixelDelta();
    const QPoint angleDelta = event->angleDelta();
    if (qAbs(angleDelta.x()) > qAbs(angleDelta.y()))
    {
        QAbstractScrollArea::wheelEvent(event);
        return;
    }
    d->_wheelRemainder += pixelDelta.isNull() ? qreal(angleDelta.y()) / 120.0 * QGuiApplication::styleHints()->wheelScrollLines() : qreal(pixelDelta.y()) / d->_rowHeight;
    const int rows = int(d->_wheelRemainder);
    d->_wheelRemainder -= rows;
    if (rows != 0)
    {
        d->setTopRow(d->_topRow - rows);
    }
    event->accept();
}

void ShadHexView::keyPressEvent(QKeyEvent* event)
{
    Q_D(ShadHexView);
    if (event->matches(QKeySequence::Copy))
    {
        if (d->_activeColumn == ShadHexViewPrivate::Column::Ascii)
        {
            copyText();
        }
        else
        {
            copyHex();
        }
        return;
    }
    if (event->matches(QKeySequence::SelectAll))
    {
        selectAll();
        return;
    }
    if (event->matches(QKeySequence::Find))
    {
        d->openFindBar();
        return;
    }
    if (event->matches(QKeySequence::FindNext) || event->matches(QKeySequence::FindPrevious))
    {
        d->findAgain(event->matches(QKeySequence::FindPrevious));
        return;
    }
    if (event->key() == Qt::Key_Escape && isFindBarVisible())
    {
        setFindBarVisible(false);
        return;
    }
    if (!d->_isReadOnly && d->handleEditKey(event))
    {
        return;
    }
    if (d->maxCursor() < 0)
    {
        QAbstractScrollArea::keyPressEvent(event);
        return;
    }
    const bool isControl = event->modifiers().testFlag(Qt::ControlModifier);
    const qint64 current = qMax<qint64>(0, d->_cursor);
    const qint64 rowStart = current - current % d->_bytesPerRow;
    const qint64 pageBytes = qint64(d->visibleRows()) * d->_bytesPerRow;
    qint64 target = current;
    switch (event->key())
    {
        case Qt::Key_Left:
            target = current - 1;
            break;
        case Qt::Key_Right:
            target = current + 1;
            break;
        case Qt::Key_Up:
            target = current - d->_bytesPerRow;
            break;
        case Qt::Key_Down:
            target = current + d->_bytesPerRow;
            break;
        case Qt::Key_PageUp:
            target = current - pageBytes;
            break;
        case Qt::Key_PageDown:
            target = current + pageBytes;
            break;
        case Qt::Key_Home:
            target = isControl ? 0 : rowStart;
            break;
        case Qt::Key_End:
            target = isControl ? d->maxCursor() : rowStart + d->_bytesPerRow - 1;
            break;
        default:
            QAbstractScrollArea::keyPressEvent(event);
            return;
    }
    d->moveCursor(target, event->modifiers().testFlag(Qt::ShiftModifier));
}

void ShadHexView::focusInEvent(QFocusEvent* event)
{
    Q_D(ShadHexView);
    QAbstractScrollArea::focusInEvent(event);
    d->_isFocusVisible = ShadStyleHelper::resolveFocusVisible(d->_isFocusVisible, event);
    update();
}

void ShadHexView::focusOutEvent(QFocusEvent* event)
{
    Q_D(ShadHexView);
    QAbstractScrollArea::focusOutEvent(event);
    d->_isFocusVisible = false;
    update();
}

void ShadHexView::contextMenuEvent(QContextMenuEvent* event)
{
    Q_D(ShadHexView);
    if (event->reason() == QContextMenuEvent::Mouse)
    {
        const ShadHexViewPrivate::Hit hit = d->hitTest(viewport()->mapFromGlobal(event->globalPos()), false);
        const qint64 start = d->selectionStart();
        if (hit.offset >= 0 && (hit.offset < start || hit.offset >= start + d->selectionLength()))
        {
            d->_activeColumn = hit.column;
            d->setRange(hit.offset, hit.offset);
            viewport()->update();
        }
    }
    d->showContextMenu(event->globalPos());
    event->accept();
}
