#include "ShadTable.h"

#include <QAbstractButton>
#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QApplication>
#include <QClipboard>
#include <QColor>
#include <QContextMenuEvent>
#include <QEvent>
#include <QFrame>
#include <QGuiApplication>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLatin1Char>
#include <QModelIndex>
#include <QMouseEvent>
#include <QObject>
#include <QPaintEvent>
#include <QPainter>
#include <QPoint>
#include <QRect>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSizePolicy>
#include <QString>
#include <QStringList>
#include <QtGlobal>

#include <algorithm>
#include <utility>

#include "ShadModelTexts.h"
#include "ShadScrollBar.h"
#include "ShadStyleHelper.h"
#include "ShadTableDelegate.h"
#include "ShadTableHeader.h"
#include "ShadTablePrivate.h"
#include "ShadTableRowHeader.h"
#include "ShadTextContextMenu.h"
#include "ShadTheme.h"
#include "ShadTouchScroller.h"

namespace
{
    // 关闭自动高度时的默认高度
    constexpr int kDefaultScrollHeight = 320;
    // 最小宽度，内容更宽时横向滚动
    constexpr int kMinimumWidth = 120;
    constexpr int kDropLineWidth = 2;
    constexpr int kDragScrollMargin = 16;
} // namespace

ShadTable::ShadTable(QWidget* parent)
    : QTableView(parent), d_ptr(new ShadTablePrivate())
{
    Q_D(ShadTable);
    d->q_ptr = this;
    ShadStyleHelper::applyFont(this, 14, QFont::Normal);
    d->_header = new ShadTableHeader(this);
    setHorizontalHeader(d->_header);
    d->_delegate = new ShadTableDelegate(this);
    setItemDelegate(d->_delegate);

    setVerticalHeader(new ShadTableRowHeader(this));
    // 角落按钮是 QTableView 的直接子组件
    d->_cornerButton = findChild<QAbstractButton*>(QString(), Qt::FindDirectChildrenOnly);
    if (d->_cornerButton != nullptr)
    {
        d->_cornerButton->installEventFilter(this);
    }
    verticalHeader()->hide();
    verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    verticalHeader()->setMinimumSectionSize(0);
    verticalHeader()->setDefaultSectionSize(d->rowHeight());
    setCornerButtonEnabled(false);
    setShowGrid(false);
    setWordWrap(false);
    setFrameShape(QFrame::NoFrame);
    // 只用于展示：不使用视图自身的选择与编辑，行选择由行选择列的 CheckStateRole 表示
    setSelectionMode(QAbstractItemView::NoSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setTabKeyNavigation(false);
    setFocusPolicy(Qt::NoFocus);
    setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setHorizontalScrollBar(new ShadScrollBar(Qt::Horizontal, this));
    setVerticalScrollBar(new ShadScrollBar(Qt::Vertical, this));
    viewport()->setMouseTracking(true);
    viewport()->setAutoFillBackground(false);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    d->_header->setResizeEnabled(d->_isColumnsResizable);
    // 拖动中保存宽度并只重新分配列宽，不重新测量内容
    connect(d->_header, &ShadTableHeader::columnResizing, this, [d](int column, int width)
    {
        d->_userWidths.insert(column, width);
        d->applyColumnWidths();
    });
    connect(d->_header, &ShadTableHeader::columnResizeFinished, this, &ShadTable::columnResized);
    connect(d->_header, &ShadTableHeader::columnResetRequested, this, [this, d](int column)
    {
        if (d->_userWidths.remove(column) == 0)
        {
            return;
        }
        d->scheduleLayout();
        Q_EMIT columnResized(column, -1);
    });
    connect(d->_header, &ShadTableHeader::sortClicked, this, [this, d](int column)
    {
        if (isSortingEnabled())
        {
            const bool isAscending = d->_header->sortStateColumn() == column && d->_header->sortStateOrder() == Qt::AscendingOrder;
            sortByColumn(column, isAscending ? Qt::DescendingOrder : Qt::AscendingOrder);
        }
        Q_EMIT sortRequested(column);
    });
    connect(d->_header, &ShadTableHeader::selectAllClicked, this, [d]() { d->toggleAllChecked(); });
    // 是否出现横向滚动条会影响自动高度
    connect(horizontalScrollBar(), &QScrollBar::rangeChanged, this, [this]() { updateGeometry(); });
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [d]() { d->positionRowDetails(); });
    connect(horizontalScrollBar(), &QScrollBar::valueChanged, this, [d]() { d->positionRowDetails(); });
    connect(shadTheme, &ShadTheme::themeChanged, this, [this]() { viewport()->update(); });
    ShadTouchScroller::install(this);
}

ShadTable::~ShadTable()
{
    Q_D(ShadTable);
    d->detachPinnedTables();
}

void ShadTable::setModel(QAbstractItemModel* model)
{
    Q_D(ShadTable);
    d->disconnectModel();
    QTableView::setModel(model);
    d->connectModel();
    d->clearHover();
    d->scheduleLayout();
}

void ShadTable::setHeaderLabels(const QStringList& labels)
{
    Q_D(ShadTable);
    ShadModelTexts::setHeaderLabels(d->ensureModel(), labels);
}

int ShadTable::addRow(const QStringList& texts)
{
    Q_D(ShadTable);
    return ShadModelTexts::insertRow(d->ensureModel(), -1, texts);
}

void ShadTable::insertRow(int row, const QStringList& texts)
{
    Q_D(ShadTable);
    ShadModelTexts::insertRow(d->ensureModel(), row, texts);
}

void ShadTable::removeRow(int row)
{
    ShadModelTexts::removeRow(model(), row);
}

void ShadTable::clearRows()
{
    ShadModelTexts::clearRows(model());
}

int ShadTable::getRowCount() const
{
    return ShadModelTexts::rowCount(model());
}

int ShadTable::getColumnCount() const
{
    return ShadModelTexts::columnCount(model());
}

void ShadTable::setItemText(int row, int column, const QString& text)
{
    ShadModelTexts::setItemText(model(), row, column, text);
}

QString ShadTable::getItemText(int row, int column) const
{
    return ShadModelTexts::itemText(model(), row, column);
}

void ShadTable::setRowTexts(int row, const QStringList& texts)
{
    ShadModelTexts::setRowTexts(model(), row, texts);
}

QStringList ShadTable::getRowTexts(int row) const
{
    return ShadModelTexts::rowTexts(model(), row);
}

void ShadTable::setColumnFixedWidth(int column, int width)
{
    Q_D(ShadTable);
    if (width < 0)
    {
        d->_fixedWidths.remove(column);
    }
    else
    {
        d->_fixedWidths.insert(column, width);
    }
    d->scheduleLayout();
}

void ShadTable::setFooterText(int column, const QString& text, Qt::Alignment alignment, int span)
{
    Q_D(ShadTable);
    ShadTablePrivate::FooterCell cell;
    cell.column = column;
    cell.text = text;
    cell.alignment = alignment;
    cell.span = qMax(1, span);
    bool isReplaced = false;
    for (ShadTablePrivate::FooterCell& existingCell : d->_footerCells)
    {
        if (existingCell.column == column)
        {
            existingCell = cell;
            isReplaced = true;
            break;
        }
    }
    if (!isReplaced)
    {
        d->_footerCells.append(cell);
    }
    updateGeometry();
    viewport()->update();
}

void ShadTable::clearFooter()
{
    Q_D(ShadTable);
    d->_footerCells.clear();
    updateGeometry();
    viewport()->update();
}

void ShadTable::setCaption(const QString& caption)
{
    Q_D(ShadTable);
    d->_caption = caption;
    updateGeometry();
    viewport()->update();
}

QString ShadTable::getCaption() const
{
    Q_D(const ShadTable);
    return d->_caption;
}

void ShadTable::setEmptyText(const QString& text)
{
    Q_D(ShadTable);
    d->_emptyText = text;
    updateGeometry();
    viewport()->update();
}

QString ShadTable::getEmptyText() const
{
    Q_D(const ShadTable);
    return d->_emptyText;
}

void ShadTable::setAutoHeight(bool autoHeight)
{
    Q_D(ShadTable);
    if (d->_isAutoHeight == autoHeight)
    {
        return;
    }
    d->_isAutoHeight = autoHeight;
    setVerticalScrollBarPolicy(autoHeight ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
    setSizePolicy(QSizePolicy::Expanding, autoHeight ? QSizePolicy::Fixed : QSizePolicy::Expanding);
    updateGeometry();
}

bool ShadTable::isAutoHeight() const
{
    Q_D(const ShadTable);
    return d->_isAutoHeight;
}

void ShadTable::setSelectionColumn(int column)
{
    Q_D(ShadTable);
    d->_selectionColumn = column;
    d->_header->setSelectionColumn(column);
    d->_delegate->setSelectionColumn(column);
    d->scheduleLayout();
}

int ShadTable::getSelectionColumn() const
{
    Q_D(const ShadTable);
    return d->_selectionColumn;
}

void ShadTable::setActionColumn(int column)
{
    Q_D(ShadTable);
    d->_actionColumn = column;
    d->_delegate->setActionColumn(column);
    d->scheduleLayout();
}

int ShadTable::getActionColumn() const
{
    Q_D(const ShadTable);
    return d->_actionColumn;
}

void ShadTable::setColumnSortable(int column, bool sortable)
{
    Q_D(ShadTable);
    d->_header->setColumnSortable(column, sortable);
    d->scheduleLayout();
}

void ShadTable::setSortIndicator(int column, Qt::SortOrder order)
{
    Q_D(ShadTable);
    d->_header->setSortState(column, order);
}

void ShadTable::setColumnImage(int column, const QSize& size, ShadTableType::ImageShape shape)
{
    Q_D(ShadTable);
    if (column < 0 || size.isEmpty())
    {
        return;
    }
    ShadTableDelegate::ImageColumn image;
    image.size = size;
    image.shape = shape;
    d->_imageColumns.insert(column, image);
    d->_delegate->setImageColumns(d->_imageColumns);
    d->scheduleLayout();
}

void ShadTable::clearColumnImage(int column)
{
    Q_D(ShadTable);
    if (d->_imageColumns.remove(column) == 0)
    {
        return;
    }
    d->_delegate->setImageColumns(d->_imageColumns);
    d->scheduleLayout();
}

void ShadTable::setDefaultRowHeight(int height)
{
    Q_D(ShadTable);
    d->_defaultRowHeight = height > 0 ? height : -1;
    d->scheduleLayout();
}

int ShadTable::getDefaultRowHeight() const
{
    Q_D(const ShadTable);
    return d->_defaultRowHeight;
}

void ShadTable::setColumnsResizable(bool resizable)
{
    Q_D(ShadTable);
    d->_isColumnsResizable = resizable;
    d->_header->setResizeEnabled(resizable);
}

bool ShadTable::isColumnsResizable() const
{
    Q_D(const ShadTable);
    return d->_isColumnsResizable;
}

void ShadTable::setColumnUserWidth(int column, int width)
{
    Q_D(ShadTable);
    if (column < 0)
    {
        return;
    }
    if (width < 0)
    {
        if (d->_userWidths.remove(column) == 0)
        {
            return;
        }
    }
    else
    {
        d->_userWidths.insert(column, qMax(ShadTableHeader::kMinimumResizeWidth, width));
    }
    d->scheduleLayout();
}

int ShadTable::getColumnUserWidth(int column) const
{
    Q_D(const ShadTable);
    return d->_userWidths.value(column, -1);
}

void ShadTable::resetColumnWidths()
{
    Q_D(ShadTable);
    if (d->_userWidths.isEmpty())
    {
        return;
    }
    d->_userWidths.clear();
    d->scheduleLayout();
}

void ShadTable::setTextSelectable(bool selectable)
{
    Q_D(ShadTable);
    if (d->_isTextSelectable == selectable)
    {
        return;
    }
    d->_isTextSelectable = selectable;
    if (!selectable)
    {
        clearSelection();
    }
    setSelectionMode(selectable ? QAbstractItemView::ContiguousSelection : QAbstractItemView::NoSelection);
    setFocusPolicy(selectable ? Qt::ClickFocus : Qt::NoFocus);
    viewport()->update();
}

bool ShadTable::isTextSelectable() const
{
    Q_D(const ShadTable);
    return d->_isTextSelectable;
}

void ShadTable::setEditable(bool editable)
{
    const QAbstractItemView::EditTriggers triggers = editable ? QAbstractItemView::EditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed) : QAbstractItemView::EditTriggers(QAbstractItemView::NoEditTriggers);
    setEditTriggers(triggers);
}

bool ShadTable::isEditable() const
{
    return editTriggers().toInt() != 0;
}

void ShadTable::setColumnsMovable(bool movable)
{
    Q_D(ShadTable);
    d->_isColumnsMovable = movable;
    d->_header->setMoveEnabled(movable);
}

bool ShadTable::isColumnsMovable() const
{
    Q_D(const ShadTable);
    return d->_isColumnsMovable;
}

void ShadTable::setRowHeaderVisible(bool visible)
{
    verticalHeader()->setVisible(visible);
    updateGeometry();
}

bool ShadTable::isRowHeaderVisible() const
{
    return !verticalHeader()->isHidden();
}

void ShadTable::setRowDragEnabled(bool enabled)
{
    Q_D(ShadTable);
    d->_isRowDragEnabled = enabled;
    if (!enabled)
    {
        d->cancelRowDrag();
    }
}

bool ShadTable::isRowDragEnabled() const
{
    Q_D(const ShadTable);
    return d->_isRowDragEnabled;
}

QString ShadTable::selectedText() const
{
    Q_D(const ShadTable);
    const QItemSelectionModel* selection = selectionModel();
    if (selection == nullptr || !selection->hasSelection())
    {
        return QString();
    }
    QModelIndexList indexes = selection->selectedIndexes();
    std::sort(indexes.begin(), indexes.end(), [](const QModelIndex& first, const QModelIndex& second) { return first.row() != second.row() ? first.row() < second.row() : first.column() < second.column(); });
    QString text;
    int lastRow = -1;
    for (const QModelIndex& index : std::as_const(indexes))
    {
        // 固定列在侧边表格中显示
        const bool isHidden = isRowHidden(index.row()) || (isColumnHidden(index.column()) && !d->isGrouped());
        if (index.column() == d->_selectionColumn || index.column() == d->_actionColumn || index.column() == d->_expandColumn || isHidden)
        {
            continue;
        }
        if (lastRow >= 0)
        {
            text += index.row() == lastRow ? QLatin1Char('\t') : QLatin1Char('\n');
        }
        text += index.data(Qt::DisplayRole).toString();
        lastRow = index.row();
    }
    return text;
}

void ShadTable::copySelection()
{
    const QString text = selectedText();
    QClipboard* clipboard = QGuiApplication::clipboard();
    if (!text.isEmpty() && clipboard != nullptr)
    {
        clipboard->setText(text);
    }
}

QSize ShadTable::sizeHint() const
{
    Q_D(const ShadTable);
    const int frame = 2 * frameWidth();
    const int rowHeaderWidth = verticalHeader()->isHidden() ? 0 : verticalHeader()->sizeHint().width();
    const int width = d->totalNaturalWidth() + rowHeaderWidth + frame;
    if (!d->_isAutoHeight)
    {
        return QSize(width, kDefaultScrollHeight);
    }
    const int headerHeight = horizontalHeader()->isHidden() ? 0 : horizontalHeader()->sizeHint().height();
    int height = headerHeight + d->contentHeight() + frame;
    if (horizontalScrollBar()->maximum() > horizontalScrollBar()->minimum())
    {
        height += horizontalScrollBar()->sizeHint().height();
    }
    return QSize(width, height);
}

QSize ShadTable::minimumSizeHint() const
{
    Q_D(const ShadTable);
    if (!d->_isAutoHeight)
    {
        const int headerHeight = horizontalHeader()->isHidden() ? 0 : horizontalHeader()->sizeHint().height();
        return QSize(kMinimumWidth, headerHeight + d->rowHeight());
    }
    return QSize(kMinimumWidth, sizeHint().height());
}

QItemSelectionModel::SelectionFlags ShadTable::selectionCommand(const QModelIndex& index, const QEvent* event) const
{
    Q_D(const ShadTable);
    if (index.isValid() && (index.column() == d->_selectionColumn || index.column() == d->_actionColumn || index.column() == d->_expandColumn))
    {
        return QItemSelectionModel::NoUpdate;
    }
    return QTableView::selectionCommand(index, event);
}

bool ShadTable::eventFilter(QObject* watched, QEvent* event)
{
    Q_D(ShadTable);
    if (watched == d->_cornerButton && event->type() == QEvent::Paint)
    {
        QPainter painter(d->_cornerButton);
        const QColor border = shadTheme->getColor(ShadThemeType::Border);
        const QRect rect = d->_cornerButton->rect();
        painter.fillRect(QRect(0, rect.height() - 1, rect.width(), 1), border);
        painter.fillRect(QRect(isRightToLeft() ? 0 : rect.width() - 1, 0, 1, rect.height()), border);
        return true;
    }
    return QTableView::eventFilter(watched, event);
}

void ShadTable::keyPressEvent(QKeyEvent* event)
{
    Q_D(ShadTable);
    const bool hasSelection = selectionModel() != nullptr && selectionModel()->hasSelection();
    if (d->_isTextSelectable && event->matches(QKeySequence::Copy))
    {
        copySelection();
        event->accept();
        return;
    }
    if (d->_isTextSelectable && hasSelection && event->key() == Qt::Key_Escape)
    {
        clearSelection();
        event->accept();
        return;
    }
    QTableView::keyPressEvent(event);
}

void ShadTable::contextMenuEvent(QContextMenuEvent* event)
{
    Q_D(ShadTable);
    if (!d->_isTextSelectable)
    {
        QTableView::contextMenuEvent(event);
        return;
    }
    ShadTextContextMenu::show(this, event->globalPos(), !selectedText().isEmpty(), d->rowCount() > 0, [this]() { copySelection(); }, [this]() { selectAll(); });
    event->accept();
}

bool ShadTable::viewportEvent(QEvent* event)
{
    Q_D(ShadTable);
    if (event->type() == QEvent::Leave)
    {
        d->clearHover();
    }
    if (event->type() == QEvent::LayoutRequest && !d->_rowDetails.isEmpty())
    {
        d->scheduleLayout();
    }
    return QTableView::viewportEvent(event);
}

void ShadTable::mousePressEvent(QMouseEvent* event)
{
    Q_D(ShadTable);
    const QPoint pos = event->position().toPoint();
    if (indexAt(pos).isValid() && !d->cellAt(pos).isValid())
    {
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton && d->_isRowDragEnabled && !d->_isTextSelectable)
    {
        const QModelIndex index = indexAt(pos);
        const bool isDraggable = index.isValid() && index.column() != d->_selectionColumn && index.column() != d->_actionColumn && index.column() != d->_expandColumn;
        d->_dragPressRow = isDraggable ? index.row() : -1;
        d->_dragPressPos = pos;
    }
    QTableView::mousePressEvent(event);
}

void ShadTable::mouseMoveEvent(QMouseEvent* event)
{
    Q_D(ShadTable);
    const QPoint pos = event->position().toPoint();
    const bool isLeftDown = event->buttons().testFlag(Qt::LeftButton);
    if (d->_draggingRow < 0 && d->_dragPressRow >= 0 && isLeftDown && (pos - d->_dragPressPos).manhattanLength() >= QApplication::startDragDistance())
    {
        d->_draggingRow = d->_dragPressRow;
        d->clearHover();
        viewport()->setCursor(Qt::ClosedHandCursor);
    }
    if (d->_draggingRow >= 0)
    {
        if (pos.y() < kDragScrollMargin)
        {
            verticalScrollBar()->setValue(verticalScrollBar()->value() - d->rowHeight() / 2);
        }
        else if (pos.y() > viewport()->height() - kDragScrollMargin)
        {
            verticalScrollBar()->setValue(verticalScrollBar()->value() + d->rowHeight() / 2);
        }
        d->_dropSlot = d->dropSlotAt(pos.y());
        viewport()->update();
        event->accept();
        return;
    }
    d->updateHover(pos);
    QTableView::mouseMoveEvent(event);
}

void ShadTable::mouseReleaseEvent(QMouseEvent* event)
{
    Q_D(ShadTable);
    if (event->button() == Qt::LeftButton && d->_draggingRow >= 0)
    {
        const int from = d->_draggingRow;
        const int slot = d->_dropSlot;
        d->cancelRowDrag();
        d->moveRow(from, slot);
        event->accept();
        return;
    }
    d->_dragPressRow = -1;
    if (event->button() == Qt::LeftButton)
    {
        const QPoint pos = event->position().toPoint();
        const QModelIndex index = d->cellAt(pos);
        // 行选择列整个单元格都可以点击切换（对应 [role=checkbox] 单元格）
        if (index.isValid() && index.column() == d->_selectionColumn)
        {
            d->toggleRowChecked(index);
            event->accept();
            return;
        }
        if (index.isValid() && index.column() == d->_expandColumn && d->_expandHandler)
        {
            d->_expandHandler(index.row());
            event->accept();
            return;
        }
        if (index.isValid() && index.column() == d->_actionColumn)
        {
            const QRect buttonRect = d->_delegate->actionButtonRect(visualRect(index), index, layoutDirection());
            if (buttonRect.contains(pos))
            {
                Q_EMIT actionRequested(index.row(), QRect(viewport()->mapToGlobal(buttonRect.topLeft()), buttonRect.size()));
                event->accept();
                return;
            }
        }
    }
    QTableView::mouseReleaseEvent(event);
}

void ShadTable::mouseDoubleClickEvent(QMouseEvent* event)
{
    Q_D(ShadTable);
    // 行选择列、行操作列与展开列的双击按两次单击处理，不触发视图的 doubleClicked；展开内容区域不响应
    const QPoint pos = event->position().toPoint();
    const QModelIndex index = d->cellAt(pos);
    const bool isDetailArea = !index.isValid() && indexAt(pos).isValid();
    if (isDetailArea || (index.isValid() && (index.column() == d->_selectionColumn || index.column() == d->_actionColumn || index.column() == d->_expandColumn)))
    {
        event->accept();
        return;
    }
    QTableView::mouseDoubleClickEvent(event);
}

void ShadTable::resizeEvent(QResizeEvent* event)
{
    Q_D(ShadTable);
    QTableView::resizeEvent(event);
    // 宽度变化时立即重新分配列宽，避免拖动窗口时列宽滞后
    d->updateLayout();
}

void ShadTable::paintEvent(QPaintEvent* event)
{
    Q_D(ShadTable);
    QTableView::paintEvent(event);
    // 行之后依次绘制空状态行、表尾与说明文字
    QPainter painter(viewport());
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    const int rows = d->rowCount();
    int top = rows > 0 ? rowViewportPosition(rows - 1) + rowHeight(rows - 1) : 0;
    if (rows == 0 && !d->_emptyText.isEmpty())
    {
        painter.setFont(font());
        painter.setPen(shadTheme->getColor(ShadThemeType::Foreground));
        painter.drawText(QRect(0, top, viewport()->width(), ShadTablePrivate::kEmptyHeight), Qt::AlignCenter, d->_emptyText);
        top += ShadTablePrivate::kEmptyHeight;
    }
    d->paintFooter(&painter, top);
    d->paintCaption(&painter, top + d->footerHeight());
    if (d->_draggingRow >= 0 && d->_dropSlot >= 0)
    {
        const int lineTop = qBound(0, d->dropSlotTop(d->_dropSlot) - kDropLineWidth / 2, qMax(0, viewport()->height() - kDropLineWidth));
        painter.fillRect(QRect(0, lineTop, viewport()->width(), kDropLineWidth), shadTheme->getColor(ShadThemeType::Primary));
    }
}
