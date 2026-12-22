#include "ShadTerminal.h"

#include <QAction>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QCursor>
#include <QEvent>
#include <QFocusEvent>
#include <QFont>
#include <QFrame>
#include <QGuiApplication>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPoint>
#include <QRect>
#include <QRectF>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSizePolicy>
#include <QStyleHints>
#include <QTimer>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtGlobal>
#include <QtMath>

#include "ShadDropdownMenu.h"
#include "ShadIconType.h"
#include "ShadKbd.h"
#include "ShadScrollBar.h"
#include "ShadStyleHelper.h"
#include "ShadTerminalBackend.h"
#include "ShadTerminalPrivate.h"
#include "ShadTheme.h"
#include "ShadTouchScroller.h"

ShadTerminal::ShadTerminal(QWidget* parent)
    : QAbstractScrollArea(parent), d_ptr(new ShadTerminalPrivate())
{
    Q_D(ShadTerminal);
    d->q_ptr = this;
    setFrameStyle(QFrame::Box | QFrame::Plain);
    setLineWidth(ShadTerminalPrivate::kFrameInset);
    setViewportMargins(ShadTerminalPrivate::kPaddingX, ShadTerminalPrivate::kPaddingY, ShadTerminalPrivate::kPaddingX, ShadTerminalPrivate::kPaddingY);
    viewport()->setAutoFillBackground(false);
    viewport()->setCursor(Qt::IBeamCursor);
    ShadScrollBar* verticalBar = new ShadScrollBar(Qt::Vertical, this);
    verticalBar->setTrackInset(shadTheme->getRadius(ShadThemeType::Medium) - ShadTerminalPrivate::kFrameInset);
    setVerticalScrollBar(verticalBar);
    // 滚动条常驻，避免出现或消失时列数变化
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_InputMethodEnabled, true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    d->_blinkTimer = new QTimer(this);
    d->_blinkTimer->setInterval(ShadTerminalPrivate::kCursorBlinkIntervalMs);
    d->applyFont();
    d->applyThemeColors();
    d->syncScrollBar(d->_screen.firstLineNumber());
    connect(d->_blinkTimer, &QTimer::timeout, this, [this, d]()
    {
        d->_isCursorBlinkOn = !d->_isCursorBlinkOn;
        viewport()->update(d->cursorRect().toAlignedRect().adjusted(-1, -1, 1, 1));
    });
    connect(verticalBar, &QScrollBar::valueChanged, this, [d]()
    {
        if (!d->_isUpdating)
        {
            d->syncFollowing();
        }
    });
    connect(shadTheme, &ShadTheme::themeChanged, this, [d]() { d->applyThemeColors(); });
    ShadTouchScroller::install(this, [d]() { return qreal(d->_cellHeight); });
}

ShadTerminal::~ShadTerminal()
{
    Q_D(ShadTerminal);
    if (d->_backend != nullptr)
    {
        disconnect(d->_backend, nullptr, this, nullptr);
        delete d->_backend;
        d->_backend = nullptr;
    }
}

void ShadTerminal::write(const QByteArray& data)
{
    Q_D(ShadTerminal);
    d->handleOutput(data);
}

bool ShadTerminal::startShell(const QString& program, const QStringList& arguments, const QString& workingDirectory)
{
    Q_D(ShadTerminal);
    if (!ShadTerminalBackend::isSupported())
    {
        qWarning("当前平台不支持启动本地 shell");
        return false;
    }
    if (isShellRunning())
    {
        qWarning("已有 shell 在运行，需先调用 stopShell");
        return false;
    }
    ShadTerminalBackend* backend = ShadTerminalBackend::create(this);
    if (backend == nullptr)
    {
        return false;
    }
    connect(backend, &ShadTerminalBackend::dataReceived, this, &ShadTerminal::write);
    connect(backend, &ShadTerminalBackend::finished, this, [d, backend](int exitCode) { d->handleBackendFinished(backend, exitCode); });
    const QString executable = program.isEmpty() ? ShadTerminalBackend::defaultProgram() : program;
    if (!backend->start(executable, arguments, workingDirectory, d->_screen.columns(), d->_screen.rows()))
    {
        delete backend;
        return false;
    }
    d->_backend = backend;
    return true;
}

void ShadTerminal::stopShell()
{
    Q_D(ShadTerminal);
    if (d->_backend != nullptr)
    {
        d->_backend->stop();
    }
}

bool ShadTerminal::isShellRunning() const
{
    Q_D(const ShadTerminal);
    return d->_backend != nullptr && d->_backend->isRunning();
}

bool ShadTerminal::isShellSupported()
{
    return ShadTerminalBackend::isSupported();
}

int ShadTerminal::rows() const
{
    Q_D(const ShadTerminal);
    return d->_screen.rows();
}

int ShadTerminal::columns() const
{
    Q_D(const ShadTerminal);
    return d->_screen.columns();
}

bool ShadTerminal::hasSelection() const
{
    Q_D(const ShadTerminal);
    return d->hasSelection();
}

QString ShadTerminal::selectedText() const
{
    Q_D(const ShadTerminal);
    return d->selectedText();
}

void ShadTerminal::setScrollbackLines(int lines)
{
    Q_D(ShadTerminal);
    const qint64 oldFirstLine = d->_screen.firstLineNumber();
    d->_screen.setScrollbackLimit(lines);
    d->syncScrollBar(oldFirstLine);
}

int ShadTerminal::getScrollbackLines() const
{
    Q_D(const ShadTerminal);
    return d->_screen.scrollbackLimit();
}

void ShadTerminal::setCursorShape(ShadTerminalType::CursorShape shape)
{
    Q_D(ShadTerminal);
    if (d->_cursorShape == shape)
    {
        return;
    }
    d->_cursorShape = shape;
    viewport()->update();
}

ShadTerminalType::CursorShape ShadTerminal::getCursorShape() const
{
    Q_D(const ShadTerminal);
    return d->_cursorShape;
}

void ShadTerminal::setCursorBlink(bool blink)
{
    Q_D(ShadTerminal);
    if (d->_isCursorBlink == blink)
    {
        return;
    }
    d->_isCursorBlink = blink;
    d->restartCursorBlink();
}

bool ShadTerminal::isCursorBlink() const
{
    Q_D(const ShadTerminal);
    return d->_isCursorBlink;
}

void ShadTerminal::setFontPixelSize(int pixelSize)
{
    Q_D(ShadTerminal);
    pixelSize = qMax(ShadTerminalPrivate::kMinimumFontPixelSize, pixelSize);
    if (d->_fontPixelSize == pixelSize)
    {
        return;
    }
    d->_fontPixelSize = pixelSize;
    d->applyFont();
    d->updateGridSize();
    updateGeometry();
    viewport()->update();
}

int ShadTerminal::getFontPixelSize() const
{
    Q_D(const ShadTerminal);
    return d->_fontPixelSize;
}

QString ShadTerminal::getTitle() const
{
    Q_D(const ShadTerminal);
    return d->_title;
}

QSize ShadTerminal::sizeHint() const
{
    Q_D(const ShadTerminal);
    const int extraWidth = 2 * (ShadTerminalPrivate::kFrameInset + ShadTerminalPrivate::kPaddingX) + verticalScrollBar()->sizeHint().width();
    const int extraHeight = 2 * (ShadTerminalPrivate::kFrameInset + ShadTerminalPrivate::kPaddingY);
    return QSize(qCeil(ShadTerminalPrivate::kDefaultColumns * d->_cellWidth) + extraWidth, ShadTerminalPrivate::kDefaultRows * d->_cellHeight + extraHeight);
}

QSize ShadTerminal::minimumSizeHint() const
{
    Q_D(const ShadTerminal);
    const int extraWidth = 2 * (ShadTerminalPrivate::kFrameInset + ShadTerminalPrivate::kPaddingX) + verticalScrollBar()->sizeHint().width();
    const int extraHeight = 2 * (ShadTerminalPrivate::kFrameInset + ShadTerminalPrivate::kPaddingY);
    return QSize(qCeil(ShadTerminalPrivate::kMinimumColumns * d->_cellWidth) + extraWidth, ShadTerminalPrivate::kMinimumRows * d->_cellHeight + extraHeight);
}

QVariant ShadTerminal::inputMethodQuery(Qt::InputMethodQuery query) const
{
    Q_D(const ShadTerminal);
    switch (query)
    {
        case Qt::ImEnabled:
            return QVariant(true);
        case Qt::ImCursorRectangle:
        {
            QRectF rect = d->cursorRect();
            if (rect.isEmpty())
            {
                rect = QRectF(0.0, 0.0, d->_cellWidth, d->_cellHeight);
            }
            return QVariant(rect.toAlignedRect().translated(viewport()->pos()));
        }
        case Qt::ImFont:
            return QVariant::fromValue(d->_font);
        default:
            break;
    }
    return QAbstractScrollArea::inputMethodQuery(query);
}

void ShadTerminal::clear()
{
    Q_D(ShadTerminal);
    const qint64 oldFirstLine = d->_screen.firstLineNumber();
    d->_screen.clearAll();
    d->clearSelection();
    d->_isFollowing = true;
    d->syncScrollBar(oldFirstLine);
}

void ShadTerminal::copy()
{
    Q_D(ShadTerminal);
    if (d->hasSelection())
    {
        QGuiApplication::clipboard()->setText(d->selectedText());
    }
}

void ShadTerminal::paste()
{
    Q_D(ShadTerminal);
    QString text = QGuiApplication::clipboard()->text();
    if (text.isEmpty())
    {
        return;
    }
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\r"));
    text.replace(u'\n', u'\r');
    QByteArray data = text.toUtf8();
    if (d->_screen.isBracketedPaste())
    {
        data.replace(QByteArrayLiteral("\x1b[201~"), QByteArray());
        data.prepend(QByteArrayLiteral("\x1b[200~"));
        data.append(QByteArrayLiteral("\x1b[201~"));
    }
    scrollToBottom();
    d->sendInput(data);
}

void ShadTerminal::selectAll()
{
    Q_D(ShadTerminal);
    d->selectAll();
}

void ShadTerminal::scrollToBottom()
{
    Q_D(ShadTerminal);
    QScrollBar* scrollBar = verticalScrollBar();
    scrollBar->setValue(scrollBar->maximum());
    d->_isFollowing = true;
}

bool ShadTerminal::event(QEvent* event)
{
    Q_D(ShadTerminal);
    if (event->type() == QEvent::Paint)
    {
        d->paintFrame();
        return true;
    }
    if (event->type() == QEvent::ShortcutOverride)
    {
        QKeyEvent* keyEvent = static_cast<QKeyEvent*>(event);
        if (ShadTerminalPrivate::matchesSequence(keyEvent, ShadTerminalPrivate::copySequence()) || ShadTerminalPrivate::matchesSequence(keyEvent, ShadTerminalPrivate::pasteSequence()) || !d->encodeKey(keyEvent).isEmpty())
        {
            event->accept();
            return true;
        }
    }
    // Tab 与 Shift+Tab 留在终端内，不切换焦点
    if (event->type() == QEvent::KeyPress)
    {
        QKeyEvent* keyEvent = static_cast<QKeyEvent*>(event);
        if (keyEvent->key() == Qt::Key_Tab || keyEvent->key() == Qt::Key_Backtab)
        {
            keyPressEvent(keyEvent);
            return true;
        }
    }
    if (event->type() == QEvent::LanguageChange && d->_contextMenu != nullptr)
    {
        d->_contextMenu->deleteLater();
        d->_contextMenu = nullptr;
        d->_copyAction = nullptr;
        d->_pasteAction = nullptr;
    }
    return QAbstractScrollArea::event(event);
}

void ShadTerminal::focusInEvent(QFocusEvent* event)
{
    Q_D(ShadTerminal);
    QAbstractScrollArea::focusInEvent(event);
    d->_isFocusVisible = ShadStyleHelper::resolveFocusVisible(d->_isFocusVisible, event);
    d->restartCursorBlink();
    update();
}

void ShadTerminal::focusOutEvent(QFocusEvent* event)
{
    Q_D(ShadTerminal);
    QAbstractScrollArea::focusOutEvent(event);
    d->_isFocusVisible = false;
    d->restartCursorBlink();
    update();
}

void ShadTerminal::resizeEvent(QResizeEvent* event)
{
    Q_D(ShadTerminal);
    QAbstractScrollArea::resizeEvent(event);
    d->updateGridSize();
}

void ShadTerminal::paintEvent(QPaintEvent* event)
{
    Q_D(ShadTerminal);
    QPainter painter(viewport());
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.setOpacity(isEnabled() ? 1.0 : ShadStyleHelper::kDisabledOpacity);
    d->paintContent(&painter, event->rect());
}

void ShadTerminal::keyPressEvent(QKeyEvent* event)
{
    Q_D(ShadTerminal);
    if (ShadTerminalPrivate::matchesSequence(event, ShadTerminalPrivate::copySequence()))
    {
        copy();
        event->accept();
        return;
    }
    if (ShadTerminalPrivate::matchesSequence(event, ShadTerminalPrivate::pasteSequence()))
    {
        paste();
        event->accept();
        return;
    }
    const QByteArray data = d->encodeKey(event);
    if (data.isEmpty())
    {
        event->ignore();
        return;
    }
    scrollToBottom();
    d->sendInput(data);
    d->restartCursorBlink();
    event->accept();
}

void ShadTerminal::inputMethodEvent(QInputMethodEvent* event)
{
    Q_D(ShadTerminal);
    const QString commitText = event->commitString();
    if (!commitText.isEmpty())
    {
        scrollToBottom();
        d->sendInput(commitText.toUtf8());
    }
    d->_preeditText = event->preeditString();
    d->restartCursorBlink();
    event->accept();
}

void ShadTerminal::mousePressEvent(QMouseEvent* event)
{
    Q_D(ShadTerminal);
    if (event->button() != Qt::LeftButton)
    {
        QAbstractScrollArea::mousePressEvent(event);
        return;
    }
    const QPoint point = event->position().toPoint();
    const int interval = QGuiApplication::styleHints()->mouseDoubleClickInterval();
    const int distance = QGuiApplication::styleHints()->startDragDistance();
    const bool isTripleClick = d->_doubleClickTimer.isValid() && d->_doubleClickTimer.elapsed() < interval && (point - d->_doubleClickPosition).manhattanLength() <= distance;
    d->_doubleClickTimer.invalidate();
    if (isTripleClick)
    {
        d->_selectionMode = ShadTerminalPrivate::SelectionMode::Line;
        d->_anchorStart = d->positionAt(point, false);
        d->_anchorEnd = d->_anchorStart;
        d->updateSelection(d->_anchorStart);
    }
    else
    {
        d->_selectionMode = ShadTerminalPrivate::SelectionMode::Character;
        d->_anchorStart = d->positionAt(point, true);
        d->_anchorEnd = d->_anchorStart;
        d->clearSelection();
    }
    d->_isSelecting = true;
    event->accept();
}

void ShadTerminal::mouseMoveEvent(QMouseEvent* event)
{
    Q_D(ShadTerminal);
    if (!d->_isSelecting || !(event->buttons() & Qt::LeftButton))
    {
        QAbstractScrollArea::mouseMoveEvent(event);
        return;
    }
    const QPoint point = event->position().toPoint();
    QScrollBar* scrollBar = verticalScrollBar();
    if (point.y() < 0)
    {
        scrollBar->setValue(scrollBar->value() - 1);
    }
    else if (point.y() >= viewport()->height())
    {
        scrollBar->setValue(scrollBar->value() + 1);
    }
    d->updateSelection(d->positionAt(point, d->_selectionMode == ShadTerminalPrivate::SelectionMode::Character));
    event->accept();
}

void ShadTerminal::mouseReleaseEvent(QMouseEvent* event)
{
    Q_D(ShadTerminal);
    if (event->button() != Qt::LeftButton)
    {
        QAbstractScrollArea::mouseReleaseEvent(event);
        return;
    }
    d->_isSelecting = false;
    event->accept();
}

void ShadTerminal::mouseDoubleClickEvent(QMouseEvent* event)
{
    Q_D(ShadTerminal);
    if (event->button() != Qt::LeftButton)
    {
        QAbstractScrollArea::mouseDoubleClickEvent(event);
        return;
    }
    const QPoint point = event->position().toPoint();
    d->_selectionMode = ShadTerminalPrivate::SelectionMode::Word;
    d->wordRange(d->positionAt(point, false), &d->_anchorStart, &d->_anchorEnd);
    d->_selectionStart = d->_anchorStart;
    d->_selectionEnd = d->_anchorEnd;
    d->_isSelecting = true;
    d->_doubleClickTimer.start();
    d->_doubleClickPosition = point;
    viewport()->update();
    event->accept();
}

void ShadTerminal::contextMenuEvent(QContextMenuEvent* event)
{
    Q_D(ShadTerminal);
    if (d->_contextMenu == nullptr)
    {
        d->_contextMenu = new ShadDropdownMenu(this);
        d->_copyAction = d->_contextMenu->addItem(tr("复制"), ShadIconType::Copy, ShadKbdGroup::shortcutText(ShadTerminalPrivate::copySequence()));
        d->_pasteAction = d->_contextMenu->addItem(tr("粘贴"), ShadIconType::ClipboardPaste, ShadKbdGroup::shortcutText(ShadTerminalPrivate::pasteSequence()));
        QAction* selectAllAction = d->_contextMenu->addItem(tr("全选"), ShadIconType::TextSelect);
        d->_contextMenu->addSeparator();
        QAction* clearAction = d->_contextMenu->addItem(tr("清空"), ShadIconType::Trash2);
        connect(d->_copyAction, &QAction::triggered, this, &ShadTerminal::copy);
        connect(d->_pasteAction, &QAction::triggered, this, &ShadTerminal::paste);
        connect(selectAllAction, &QAction::triggered, this, &ShadTerminal::selectAll);
        connect(clearAction, &QAction::triggered, this, &ShadTerminal::clear);
    }
    d->_copyAction->setEnabled(d->hasSelection());
    d->_pasteAction->setEnabled(!QGuiApplication::clipboard()->text().isEmpty());
    d->_contextMenu->popupAt(event->globalPos());
    event->accept();
}
