#include "ShadJsonView.h"

#include <QByteArray>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QEvent>
#include <QFocusEvent>
#include <QFrame>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPoint>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSizePolicy>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include "ShadDef.h"
#include "ShadDropdownMenu.h"
#include "ShadJsonViewPrivate.h"
#include "ShadScrollBar.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"

ShadJsonView::ShadJsonView(QWidget* parent)
    : QAbstractScrollArea(parent), d_ptr(new ShadJsonViewPrivate())
{
    Q_D(ShadJsonView);
    d->q_ptr = this;
    setFrameStyle(QFrame::Box | QFrame::Plain);
    setLineWidth(ShadJsonViewPrivate::kFrameInset);
    setViewportMargins(ShadJsonViewPrivate::kPaddingX, ShadJsonViewPrivate::kPaddingY, ShadJsonViewPrivate::kPaddingX, ShadJsonViewPrivate::kPaddingY);
    viewport()->setAutoFillBackground(false);
    viewport()->setMouseTracking(true);
    ShadScrollBar* verticalBar = new ShadScrollBar(Qt::Vertical, this);
    verticalBar->setTrackInset(shadTheme->getRadius(ShadThemeType::Medium) - ShadJsonViewPrivate::kFrameInset);
    setVerticalScrollBar(verticalBar);
    ShadScrollBar* horizontalBar = new ShadScrollBar(Qt::Horizontal, this);
    horizontalBar->setTrackInset(shadTheme->getRadius(ShadThemeType::Medium) - ShadJsonViewPrivate::kFrameInset);
    setHorizontalScrollBar(horizontalBar);
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    d->applyFont();
    d->updateMetrics();
    d->updateScrollBars();
    connect(shadTheme, &ShadTheme::themeChanged, this, [this]()
    {
        update();
        viewport()->update();
    });
}

ShadJsonView::~ShadJsonView()
{
}

bool ShadJsonView::setJson(const QString& json)
{
    Q_D(ShadJsonView);
    if (json.trimmed().isEmpty())
    {
        clear();
        return true;
    }
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError)
    {
        Q_EMIT parseFailed(error.errorString(), int(error.offset));
        return false;
    }
    d->load(document.isArray() ? QJsonValue(document.array()) : QJsonValue(document.object()));
    return true;
}

QString ShadJsonView::getJson() const
{
    Q_D(const ShadJsonView);
    if (d->_nodes.isEmpty())
    {
        return QString();
    }
    const QJsonValue& value = d->_nodes.first().value;
    if (value.isObject() || value.isArray())
    {
        return d->valueText(0);
    }
    const QByteArray wrapped = QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact);
    return QString::fromUtf8(wrapped.mid(1, wrapped.size() - 2));
}

void ShadJsonView::setValue(const QJsonValue& value)
{
    Q_D(ShadJsonView);
    d->load(value);
}

QJsonValue ShadJsonView::getValue() const
{
    Q_D(const ShadJsonView);
    return d->_nodes.isEmpty() ? QJsonValue(QJsonValue::Undefined) : d->_nodes.first().value;
}

bool ShadJsonView::isEmpty() const
{
    Q_D(const ShadJsonView);
    return d->_nodes.isEmpty();
}

void ShadJsonView::setPlaceholderText(const QString& text)
{
    Q_D(ShadJsonView);
    if (d->_placeholderText == text)
    {
        return;
    }
    d->_placeholderText = text;
    viewport()->update();
}

QString ShadJsonView::getPlaceholderText() const
{
    Q_D(const ShadJsonView);
    return d->_placeholderText;
}

void ShadJsonView::setIndentWidth(int width)
{
    Q_D(ShadJsonView);
    width = qMax(0, width);
    if (d->_indentWidth == width)
    {
        return;
    }
    d->_indentWidth = width;
    d->refresh();
}

int ShadJsonView::getIndentWidth() const
{
    Q_D(const ShadJsonView);
    return d->_indentWidth;
}

void ShadJsonView::setInitialExpandDepth(int depth)
{
    Q_D(ShadJsonView);
    d->_initialExpandDepth = depth;
}

int ShadJsonView::getInitialExpandDepth() const
{
    Q_D(const ShadJsonView);
    return d->_initialExpandDepth;
}

QString ShadJsonView::getCurrentPath() const
{
    Q_D(const ShadJsonView);
    return d->pathOf(d->_currentNode);
}

QJsonValue ShadJsonView::currentValue() const
{
    Q_D(const ShadJsonView);
    return d->_currentNode >= 0 ? d->_nodes.at(d->_currentNode).value : QJsonValue(QJsonValue::Undefined);
}

QSize ShadJsonView::sizeHint() const
{
    return QSize(ShadJsonViewPrivate::kDefaultWidth, ShadJsonViewPrivate::kDefaultHeight + 2 * ShadStyleHelper::kFocusRingWidth);
}

QSize ShadJsonView::minimumSizeHint() const
{
    return QSize(QAbstractScrollArea::minimumSizeHint().width(), ShadJsonViewPrivate::kMinHeight + 2 * ShadStyleHelper::kFocusRingWidth);
}

void ShadJsonView::expandAll()
{
    expandToDepth(-1);
}

void ShadJsonView::collapseAll()
{
    expandToDepth(0);
}

void ShadJsonView::expandToDepth(int depth)
{
    Q_D(ShadJsonView);
    d->applyExpandDepth(depth);
    d->refresh();
    if (d->_currentRow >= 0)
    {
        d->ensureRowVisible(d->_currentRow);
    }
}

void ShadJsonView::clear()
{
    Q_D(ShadJsonView);
    d->load(QJsonValue(QJsonValue::Undefined));
}

void ShadJsonView::copyValue()
{
    Q_D(ShadJsonView);
    if (d->_currentNode >= 0)
    {
        QGuiApplication::clipboard()->setText(d->valueText(d->_currentNode));
    }
}

void ShadJsonView::copyPath()
{
    Q_D(ShadJsonView);
    if (d->_currentNode >= 0)
    {
        QGuiApplication::clipboard()->setText(d->pathOf(d->_currentNode));
    }
}

bool ShadJsonView::event(QEvent* event)
{
    Q_D(ShadJsonView);
    switch (event->type())
    {
        case QEvent::Paint:
            d->paintFrame();
            return true;
        case QEvent::FontChange:
            d->updateMetrics();
            d->refresh();
            break;
        case QEvent::LanguageChange:
            if (d->_contextMenu != nullptr)
            {
                d->_contextMenu->deleteLater();
                d->_contextMenu = nullptr;
                d->_copyValueAction = nullptr;
                d->_copyPathAction = nullptr;
                d->_expandAllAction = nullptr;
                d->_collapseAllAction = nullptr;
            }
            d->refresh();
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

bool ShadJsonView::viewportEvent(QEvent* event)
{
    Q_D(ShadJsonView);
    if (event->type() == QEvent::Leave && d->_hoveredRow >= 0)
    {
        d->_hoveredRow = -1;
        viewport()->update();
    }
    return QAbstractScrollArea::viewportEvent(event);
}

void ShadJsonView::paintEvent(QPaintEvent* event)
{
    Q_D(ShadJsonView);
    QPainter painter(viewport());
    d->paintRows(&painter, event->rect());
}

void ShadJsonView::resizeEvent(QResizeEvent* event)
{
    Q_D(ShadJsonView);
    QAbstractScrollArea::resizeEvent(event);
    d->updateScrollBars();
}

void ShadJsonView::scrollContentsBy(int dx, int dy)
{
    Q_D(ShadJsonView);
    Q_UNUSED(dx)
    Q_UNUSED(dy)
    d->updateHoveredRow();
    viewport()->update();
}

void ShadJsonView::mousePressEvent(QMouseEvent* event)
{
    Q_D(ShadJsonView);
    if (event->button() != Qt::LeftButton)
    {
        QAbstractScrollArea::mousePressEvent(event);
        return;
    }
    const QPoint pos = event->position().toPoint();
    const int row = d->rowAt(pos);
    if (row < 0)
    {
        return;
    }
    const bool isChevron = d->isChevronHit(row, pos);
    const int node = d->_rows.at(row).node;
    d->setCurrentRow(d->openingRow(row));
    if (isChevron)
    {
        d->toggle(node);
    }
}

void ShadJsonView::mouseMoveEvent(QMouseEvent* event)
{
    Q_D(ShadJsonView);
    const int row = d->rowAt(event->position().toPoint());
    if (row != d->_hoveredRow)
    {
        d->_hoveredRow = row;
        viewport()->update();
    }
}

void ShadJsonView::mouseDoubleClickEvent(QMouseEvent* event)
{
    Q_D(ShadJsonView);
    if (event->button() != Qt::LeftButton)
    {
        QAbstractScrollArea::mouseDoubleClickEvent(event);
        return;
    }
    const int row = d->rowAt(event->position().toPoint());
    if (row >= 0)
    {
        d->toggle(d->_rows.at(row).node);
    }
}

void ShadJsonView::keyPressEvent(QKeyEvent* event)
{
    Q_D(ShadJsonView);
    if (event->matches(QKeySequence::Copy))
    {
        copyValue();
        return;
    }
    const int rowCount = int(d->_rows.size());
    const int pageRows = qMax(1, viewport()->height() / d->_rowHeight);
    switch (event->key())
    {
        case Qt::Key_Up:
            d->moveCurrent(-1);
            return;
        case Qt::Key_Down:
            d->moveCurrent(1);
            return;
        case Qt::Key_PageUp:
            d->moveCurrent(-pageRows);
            return;
        case Qt::Key_PageDown:
            d->moveCurrent(pageRows);
            return;
        case Qt::Key_Home:
            d->moveCurrent(-rowCount);
            return;
        case Qt::Key_End:
            d->moveCurrent(rowCount);
            return;
        case Qt::Key_Left:
            if (d->_currentNode < 0)
            {
                return;
            }
            if (d->isOpen(d->_nodes.at(d->_currentNode)))
            {
                d->toggle(d->_currentNode);
            }
            else if (d->_nodes.at(d->_currentNode).parent >= 0)
            {
                const int parent = d->_nodes.at(d->_currentNode).parent;
                int row = d->_currentRow - 1;
                while (row > 0 && d->_rows.at(row).node != parent)
                {
                    --row;
                }
                d->setCurrentRow(row);
                d->ensureRowVisible(row);
            }
            return;
        case Qt::Key_Right:
            if (d->isExpandable(d->_currentNode) && !d->_nodes.at(d->_currentNode).isExpanded)
            {
                d->toggle(d->_currentNode);
            }
            else
            {
                d->moveCurrent(1);
            }
            return;
        case Qt::Key_Return:
        case Qt::Key_Enter:
        case Qt::Key_Space:
            d->toggle(d->_currentNode);
            return;
        default:
            break;
    }
    QAbstractScrollArea::keyPressEvent(event);
}

void ShadJsonView::focusInEvent(QFocusEvent* event)
{
    Q_D(ShadJsonView);
    QAbstractScrollArea::focusInEvent(event);
    d->_isFocusVisible = ShadStyleHelper::resolveFocusVisible(d->_isFocusVisible, event);
    update();
}

void ShadJsonView::focusOutEvent(QFocusEvent* event)
{
    Q_D(ShadJsonView);
    QAbstractScrollArea::focusOutEvent(event);
    d->_isFocusVisible = false;
    update();
}

void ShadJsonView::contextMenuEvent(QContextMenuEvent* event)
{
    Q_D(ShadJsonView);
    if (event->reason() == QContextMenuEvent::Mouse)
    {
        const int row = d->rowAt(viewport()->mapFromGlobal(event->globalPos()));
        if (row >= 0)
        {
            d->setCurrentRow(d->openingRow(row));
        }
    }
    d->showContextMenu(event->globalPos());
    event->accept();
}
