#include "ShadJsonView.h"

#include <QAction>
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
#include <QObject>
#include <QPaintEvent>
#include <QPainter>
#include <QPoint>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSizePolicy>
#include <QString>
#include <QTimer>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include "ShadButton.h"
#include "ShadDef.h"
#include "ShadDropdownMenu.h"
#include "ShadJsonEditor.h"
#include "ShadJsonViewPrivate.h"
#include "ShadScrollBar.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"
#include "ShadTouchScroller.h"

ShadJsonView::ShadJsonView(QWidget* parent)
    : QAbstractScrollArea(parent), d_ptr(new ShadJsonViewPrivate())
{
    Q_D(ShadJsonView);
    d->q_ptr = this;
    d->_copyButton = new ShadButton(QString(), ShadButtonType::Ghost, this);
    d->_copyButton->setButtonSize(ShadButtonType::IconExtraSmall);
    d->_copyButton->setFocusPolicy(Qt::TabFocus);
    d->_copyButton->hide();
    d->setCopyFeedback(false);
    d->_copyResetTimer = new QTimer(this);
    d->_copyResetTimer->setSingleShot(true);
    d->_copyResetTimer->setInterval(ShadJsonViewPrivate::kCopiedResetMs);
    connect(d->_copyButton, &ShadButton::clicked, this, [this]()
    {
        Q_D(ShadJsonView);
        copyJson();
        d->setCopyFeedback(true);
        d->_copyResetTimer->start();
    });
    connect(d->_copyResetTimer, &QTimer::timeout, this, [this]()
    {
        Q_D(ShadJsonView);
        d->setCopyFeedback(false);
    });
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
        Q_D(ShadJsonView);
        d->applyEditorStyle();
        update();
        viewport()->update();
    });
    ShadTouchScroller::install(this);
}

ShadJsonView::~ShadJsonView()
{
    Q_D(ShadJsonView);
    if (d->_editor != nullptr)
    {
        QObject::disconnect(d->_editor, nullptr, this, nullptr);
    }
    if (d->_addAction != nullptr)
    {
        QObject::disconnect(d->_addAction, nullptr, this, nullptr);
        QObject::disconnect(d->_addObjectAction, nullptr, this, nullptr);
        QObject::disconnect(d->_addArrayAction, nullptr, this, nullptr);
        QObject::disconnect(d->_deleteAction, nullptr, this, nullptr);
    }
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
    d->_sourceText = json;
    d->_sourceValue = d->_nodes.first().value;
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

void ShadJsonView::setReadOnly(bool readOnly)
{
    Q_D(ShadJsonView);
    if (d->_isReadOnly == readOnly)
    {
        return;
    }
    d->_isReadOnly = readOnly;
    if (readOnly)
    {
        d->closeEditor();
    }
    d->resetContextMenu();
}

bool ShadJsonView::isReadOnly() const
{
    Q_D(const ShadJsonView);
    return d->_isReadOnly;
}

bool ShadJsonView::canUndo() const
{
    Q_D(const ShadJsonView);
    return !d->_isReadOnly && !d->_undoStack.isEmpty();
}

bool ShadJsonView::canRedo() const
{
    Q_D(const ShadJsonView);
    return !d->_isReadOnly && !d->_redoStack.isEmpty();
}

void ShadJsonView::setCopyButtonVisible(bool visible)
{
    Q_D(ShadJsonView);
    if (d->_isCopyButtonVisible == visible)
    {
        return;
    }
    d->_isCopyButtonVisible = visible;
    d->updateCopyButton();
}

bool ShadJsonView::isCopyButtonVisible() const
{
    Q_D(const ShadJsonView);
    return d->_isCopyButtonVisible;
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

void ShadJsonView::copyJson()
{
    Q_D(ShadJsonView);
    if (d->_nodes.isEmpty())
    {
        return;
    }
    const bool isSource = !d->_sourceText.isEmpty() && d->_nodes.first().value == d->_sourceValue;
    QGuiApplication::clipboard()->setText(isSource ? d->_sourceText : getJson());
}

void ShadJsonView::undo()
{
    Q_D(ShadJsonView);
    d->restoreHistory(true);
}

void ShadJsonView::redo()
{
    Q_D(ShadJsonView);
    d->restoreHistory(false);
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
            if (d->_editor != nullptr)
            {
                d->_editor->setFont(font());
            }
            d->refresh();
            break;
        case QEvent::LanguageChange:
            d->resetContextMenu();
            d->setCopyFeedback(d->_copyResetTimer->isActive());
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
    d->updateEditorGeometry();
    d->updateCopyButton();
}

void ShadJsonView::scrollContentsBy(int dx, int dy)
{
    Q_D(ShadJsonView);
    Q_UNUSED(dx)
    Q_UNUSED(dy)
    d->updateHoveredRow();
    viewport()->update();
    d->updateEditorGeometry();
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
    const QPoint pos = event->position().toPoint();
    const int row = d->rowAt(pos);
    if (row < 0)
    {
        return;
    }
    const ShadJsonViewPrivate::EditField field = d->_isReadOnly ? ShadJsonViewPrivate::EditField::None : d->editFieldAt(row, pos);
    if (field != ShadJsonViewPrivate::EditField::None)
    {
        d->beginEdit(d->_rows.at(row).node, field);
        return;
    }
    d->toggle(d->_rows.at(row).node);
}

void ShadJsonView::keyPressEvent(QKeyEvent* event)
{
    Q_D(ShadJsonView);
    if (event->matches(QKeySequence::Copy))
    {
        copyValue();
        return;
    }
    if (!d->_isReadOnly)
    {
        if (event->matches(QKeySequence::Undo))
        {
            undo();
            return;
        }
        if (event->matches(QKeySequence::Redo))
        {
            redo();
            return;
        }
        if (event->matches(QKeySequence::Delete) || event->key() == Qt::Key_Backspace)
        {
            d->removeNode(d->_currentNode);
            return;
        }
        const bool isScalar = d->_currentNode >= 0 && !d->isContainerNode(d->_currentNode);
        if (event->key() == Qt::Key_F2 && d->_currentNode >= 0)
        {
            d->beginEdit(d->_currentNode, isScalar ? ShadJsonViewPrivate::EditField::Value : ShadJsonViewPrivate::EditField::Key);
            return;
        }
        if (isScalar && (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter))
        {
            d->beginEdit(d->_currentNode, ShadJsonViewPrivate::EditField::Value);
            return;
        }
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
