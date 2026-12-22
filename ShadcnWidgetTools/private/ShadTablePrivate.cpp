#include "ShadTablePrivate.h"

#include <QAbstractItemModel>
#include <QColor>
#include <QFont>
#include <QHeaderView>
#include <QModelIndex>
#include <QObject>
#include <QPainter>
#include <QRect>
#include <QScrollBar>
#include <QSet>
#include <QSizePolicy>
#include <QStandardItemModel>
#include <QStyleOptionViewItem>
#include <QVariant>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include <utility>

#include "ShadStyleHelper.h"
#include "ShadTable.h"
#include "ShadTableDelegate.h"
#include "ShadTableHeader.h"
#include "ShadTheme.h"

namespace
{
    constexpr int kDefaultRowHeight = 36;
    constexpr int kActionRowHeight = 48;
} // namespace

ShadTablePrivate::ShadTablePrivate()
{
}

ShadTablePrivate::~ShadTablePrivate()
{
}

int ShadTablePrivate::rowHeight() const
{
    if (_mainTable != nullptr)
    {
        return _mainTable->rowHeight();
    }
    if (_defaultRowHeight > 0)
    {
        return _defaultRowHeight;
    }
    const int baseHeight = _actionColumn >= 0 ? kActionRowHeight : kDefaultRowHeight;
    return qMax(baseHeight, _contentRowHeight);
}

void ShadTablePrivate::measureContentRowHeight()
{
    Q_Q(const ShadTable);
    _contentRowHeight = 0;
    const QAbstractItemModel* model = q->model();
    if (model == nullptr || _mainTable != nullptr)
    {
        return;
    }
    // 所有行等高：取各单元格所需高度的最大值（图片列、两行文字）
    QStyleOptionViewItem option;
    option.font = q->font();
    const int rows = qMin(rowCount(), kMaxMeasureRows);
    const int columns = model->columnCount(q->rootIndex());
    for (int row = 0; row < rows; ++row)
    {
        for (int column = 0; column < columns; ++column)
        {
            if (!q->isColumnHidden(column) || !_pinnedTables.isEmpty())
            {
                _contentRowHeight = qMax(_contentRowHeight, _delegate->sizeHint(option, model->index(row, column, q->rootIndex())).height());
            }
        }
    }
}

int ShadTablePrivate::footerHeight() const
{
    return _footerCells.isEmpty() ? 0 : kFooterHeight;
}

int ShadTablePrivate::captionHeight() const
{
    return _caption.isEmpty() ? 0 : kCaptionTop + kCaptionHeight;
}

int ShadTablePrivate::rowCount() const
{
    Q_Q(const ShadTable);
    const QAbstractItemModel* model = q->model();
    return model != nullptr ? model->rowCount(q->rootIndex()) : 0;
}

int ShadTablePrivate::contentHeight() const
{
    const int rows = rowCount();
    const int emptyHeight = rows == 0 && !_emptyText.isEmpty() ? kEmptyHeight : 0;
    return rows * rowHeight() + rowDetailHeight() + emptyHeight + footerHeight() + captionHeight();
}

int ShadTablePrivate::naturalColumnWidth(int column) const
{
    Q_Q(const ShadTable);
    int width = _header->contentWidth(column);
    const QAbstractItemModel* model = q->model();
    if (model == nullptr)
    {
        return width;
    }
    QStyleOptionViewItem option;
    option.font = q->font();
    option.rect = QRect(0, 0, width, rowHeight());
    const int rows = qMin(rowCount(), kMaxMeasureRows);
    for (int row = 0; row < rows; ++row)
    {
        width = qMax(width, _delegate->sizeHint(option, model->index(row, column, q->rootIndex())).width());
    }
    return width;
}

int ShadTablePrivate::totalNaturalWidth() const
{
    Q_Q(const ShadTable);
    const QAbstractItemModel* model = q->model();
    if (model == nullptr)
    {
        return 0;
    }
    int total = 0;
    const int columnCount = model->columnCount(q->rootIndex());
    for (int column = 0; column < columnCount; ++column)
    {
        if (q->isColumnHidden(column))
        {
            continue;
        }
        if (_fixedWidths.value(column, -1) >= 0)
        {
            total += _fixedWidths.value(column);
        }
        else if (_userWidths.contains(column))
        {
            total += _userWidths.value(column);
        }
        else
        {
            total += naturalColumnWidth(column);
        }
    }
    return total;
}

void ShadTablePrivate::scheduleLayout()
{
    Q_Q(ShadTable);
    if (_isLayoutPending)
    {
        return;
    }
    _isLayoutPending = true;
    QMetaObject::invokeMethod(q, [this]() { updateLayout(); }, Qt::QueuedConnection);
}

void ShadTablePrivate::updateLayout()
{
    Q_Q(ShadTable);
    _isLayoutPending = false;
    measureContentRowHeight();
    q->verticalHeader()->setDefaultSectionSize(rowHeight());
    QAbstractItemModel* model = q->model();
    if (model == nullptr)
    {
        q->updateGeometry();
        return;
    }
    updateRowDetailHeights();
    // 只测量需要自然宽度的列；固定宽度与拖动过的列不测量
    _naturalWidths.clear();
    const int columnCount = model->columnCount(q->rootIndex());
    for (int column = 0; column < columnCount; ++column)
    {
        if (!q->isColumnHidden(column) && _fixedWidths.value(column, -1) < 0 && !_userWidths.contains(column))
        {
            _naturalWidths.insert(column, naturalColumnWidth(column));
        }
    }
    applyColumnWidths();
    positionRowDetails();
    updatePinnedTables();
}

int ShadTablePrivate::baseColumnWidth(int column) const
{
    const int fixedWidth = _fixedWidths.value(column, -1);
    if (fixedWidth >= 0)
    {
        return fixedWidth;
    }
    if (_userWidths.contains(column))
    {
        return _userWidths.value(column);
    }
    return _naturalWidths.value(column, 0);
}

void ShadTablePrivate::applyColumnWidths()
{
    Q_Q(ShadTable);
    QAbstractItemModel* model = q->model();
    if (model == nullptr)
    {
        return;
    }
    const int columnCount = model->columnCount(q->rootIndex());
    QList<int> widths(columnCount, 0);
    int total = 0;
    int flexibleTotal = 0;
    int lastFlexibleColumn = -1;
    for (int column = 0; column < columnCount; ++column)
    {
        if (q->isColumnHidden(column))
        {
            continue;
        }
        const int width = baseColumnWidth(column);
        widths[column] = width;
        total += width;
        // 只有自然宽度的列参与分配剩余宽度
        if (_fixedWidths.value(column, -1) < 0 && !_userWidths.contains(column))
        {
            flexibleTotal += width;
            lastFlexibleColumn = column;
        }
    }
    if (_mainTable != nullptr)
    {
        q->setFixedWidth(total + 2 * q->frameWidth());
    }
    // 宽度有剩余时按自然宽度的比例分给只有自然宽度的列，舍入误差归最后一列；没有这样的列时剩余宽度留在右侧
    const int extraWidth = _mainTable != nullptr ? 0 : q->viewport()->width() - total;
    if (extraWidth > 0 && flexibleTotal > 0)
    {
        int distributedWidth = 0;
        for (int column = 0; column < columnCount; ++column)
        {
            if (q->isColumnHidden(column) || _fixedWidths.value(column, -1) >= 0 || _userWidths.contains(column))
            {
                continue;
            }
            if (column == lastFlexibleColumn)
            {
                widths[column] += extraWidth - distributedWidth;
                break;
            }
            const int addition = int(qint64(extraWidth) * widths[column] / flexibleTotal);
            widths[column] += addition;
            distributedWidth += addition;
        }
    }
    for (int column = 0; column < columnCount; ++column)
    {
        if (!q->isColumnHidden(column))
        {
            _header->resizeSection(column, widths[column]);
        }
    }
    // 不能拖动的列：行选择列、行操作列与固定宽度的列
    QSet<int> nonResizableColumns(_fixedWidths.keyBegin(), _fixedWidths.keyEnd());
    nonResizableColumns.insert(_selectionColumn);
    nonResizableColumns.insert(_actionColumn);
    nonResizableColumns.insert(_expandColumn);
    _header->setNonResizableColumns(nonResizableColumns);
    _header->setNonMovableColumns(QSet<int>{_selectionColumn, _actionColumn, _expandColumn});
    q->updateGeometry();
    q->viewport()->update();
    _header->viewport()->update();
}

QModelIndex ShadTablePrivate::cellAt(const QPoint& pos) const
{
    Q_Q(const ShadTable);
    const QModelIndex index = q->indexAt(pos);
    return index.isValid() && _delegate->cellContentRect(q->visualRect(index)).contains(pos) ? index : QModelIndex();
}

void ShadTablePrivate::updateHover(const QPoint& pos)
{
    Q_Q(ShadTable);
    const QModelIndex index = cellAt(pos);
    const int row = index.isValid() ? index.row() : -1;
    int actionRow = -1;
    if (index.isValid() && index.column() == _actionColumn && _delegate->actionButtonRect(q->visualRect(index), index, q->layoutDirection()).contains(pos))
    {
        actionRow = row;
    }
    setHoveredRow(row, actionRow);
    const bool isOverToggle = index.isValid() && (index.column() == _selectionColumn || index.column() == _expandColumn);
    q->viewport()->setCursor(actionRow >= 0 || isOverToggle ? Qt::PointingHandCursor : Qt::ArrowCursor);
}

void ShadTablePrivate::setHoveredRow(int row, int actionRow)
{
    Q_Q(ShadTable);
    if (row == _delegate->getHoveredRow() && actionRow == _delegate->getHoveredActionRow())
    {
        return;
    }
    _delegate->setHoveredActionRow(actionRow);
    q->viewport()->update();
    for (ShadTablePrivate* table : tableGroup())
    {
        table->_delegate->setHoveredRow(row);
        table->q_ptr->viewport()->update();
    }
}

QList<ShadTablePrivate*> ShadTablePrivate::tableGroup()
{
    ShadTablePrivate* mainTable = _mainTable != nullptr ? _mainTable : this;
    QList<ShadTablePrivate*> tables = {mainTable};
    tables.append(mainTable->_pinnedTables);
    return tables;
}

bool ShadTablePrivate::isGrouped() const
{
    return _mainTable != nullptr || !_pinnedTables.isEmpty();
}

void ShadTablePrivate::attachPinnedTable(ShadTablePrivate* table)
{
    Q_Q(ShadTable);
    ShadTable* pinnedTable = table->q_ptr;
    table->_mainTable = this;
    _pinnedTables.append(table);
    pinnedTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    pinnedTable->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Ignored);
    QObject::connect(q->verticalScrollBar(), &QScrollBar::valueChanged, pinnedTable->verticalScrollBar(), &QScrollBar::setValue);
    QObject::connect(pinnedTable->verticalScrollBar(), &QScrollBar::valueChanged, q->verticalScrollBar(), &QScrollBar::setValue);
    QObject::connect(q->horizontalScrollBar(), &QScrollBar::rangeChanged, pinnedTable, [this]() { updatePinnedTables(); });
    scheduleLayout();
}

void ShadTablePrivate::detachPinnedTables()
{
    if (_mainTable != nullptr)
    {
        _mainTable->_pinnedTables.removeOne(this);
        _mainTable = nullptr;
    }
    Q_Q(ShadTable);
    for (ShadTablePrivate* table : std::as_const(_pinnedTables))
    {
        table->_mainTable = nullptr;
        QObject::disconnect(q->verticalScrollBar(), nullptr, table->q_ptr->verticalScrollBar(), nullptr);
        QObject::disconnect(table->q_ptr->verticalScrollBar(), nullptr, q->verticalScrollBar(), nullptr);
        QObject::disconnect(q->horizontalScrollBar(), nullptr, table->q_ptr, nullptr);
    }
    _pinnedTables.clear();
}

void ShadTablePrivate::updatePinnedTables()
{
    Q_Q(ShadTable);
    // 侧边表格留出与主表格横向滚动条相同的高度
    const bool hasScrollBar = q->horizontalScrollBar()->maximum() > q->horizontalScrollBar()->minimum();
    const QList<ShadTablePrivate*> tables = _pinnedTables;
    for (ShadTablePrivate* table : tables)
    {
        table->q_ptr->setHorizontalScrollBarPolicy(hasScrollBar ? Qt::ScrollBarAlwaysOn : Qt::ScrollBarAlwaysOff);
        table->updateLayout();
        table->q_ptr->verticalScrollBar()->setValue(q->verticalScrollBar()->value());
    }
}

void ShadTablePrivate::setExpandColumn(int column)
{
    _expandColumn = column;
    _delegate->setExpandColumn(column);
    scheduleLayout();
}

void ShadTablePrivate::setRowDetails(const QHash<int, QWidget*>& details)
{
    Q_Q(ShadTable);
    const QList<QWidget*> widgets = details.values();
    for (const QPointer<QWidget>& widget : std::as_const(_rowDetails))
    {
        if (!widget.isNull() && !widgets.contains(widget.data()))
        {
            widget->hide();
        }
    }
    _rowDetails.clear();
    for (auto iterator = details.cbegin(); iterator != details.cend(); ++iterator)
    {
        if (iterator.value()->parentWidget() != q->viewport())
        {
            iterator.value()->setParent(q->viewport());
        }
        _rowDetails.insert(iterator.key(), iterator.value());
    }
    const QSet<int> rows(details.keyBegin(), details.keyEnd());
    for (ShadTablePrivate* table : tableGroup())
    {
        table->_delegate->setExpandedRows(rows);
        table->q_ptr->viewport()->update();
    }
    scheduleLayout();
}

void ShadTablePrivate::updateRowDetailHeights()
{
    Q_Q(ShadTable);
    if (_mainTable == nullptr)
    {
        _rowDetailHeights.clear();
        const int width = q->viewport()->width();
        for (auto iterator = _rowDetails.cbegin(); iterator != _rowDetails.cend(); ++iterator)
        {
            const QWidget* widget = iterator.value().data();
            if (widget == nullptr)
            {
                continue;
            }
            const int height = widget->hasHeightForWidth() ? widget->heightForWidth(width) : widget->sizeHint().height();
            // 1px 为行底部的分隔线
            _rowDetailHeights.insert(iterator.key(), qMax(height, widget->minimumHeight()) + 1);
        }
    }
    const QHash<int, int>& heights = _mainTable != nullptr ? _mainTable->_rowDetailHeights : _rowDetailHeights;
    QHeaderView* rowHeader = q->verticalHeader();
    for (const int row : std::as_const(_resizedRows))
    {
        if (row < rowHeader->count() && !heights.contains(row))
        {
            rowHeader->resizeSection(row, rowHeight());
        }
    }
    _resizedRows.clear();
    for (auto iterator = heights.cbegin(); iterator != heights.cend(); ++iterator)
    {
        if (iterator.key() < rowHeader->count())
        {
            rowHeader->resizeSection(iterator.key(), rowHeight() + iterator.value());
            _resizedRows.append(iterator.key());
        }
    }
    _delegate->setCellHeight(_resizedRows.isEmpty() ? 0 : rowHeight());
}

void ShadTablePrivate::positionRowDetails()
{
    Q_Q(ShadTable);
    for (auto iterator = _rowDetails.cbegin(); iterator != _rowDetails.cend(); ++iterator)
    {
        QWidget* widget = iterator.value().data();
        const int height = _rowDetailHeights.value(iterator.key(), 0) - 1;
        if (widget == nullptr || height <= 0 || iterator.key() >= rowCount())
        {
            continue;
        }
        widget->setGeometry(0, q->rowViewportPosition(iterator.key()) + rowHeight(), q->viewport()->width(), height);
        widget->show();
    }
}

int ShadTablePrivate::rowDetailHeight() const
{
    int total = 0;
    for (const int height : _rowDetailHeights)
    {
        total += height;
    }
    return total;
}

void ShadTablePrivate::clearHover()
{
    Q_Q(ShadTable);
    if (_delegate->getHoveredRow() < 0 && _delegate->getHoveredActionRow() < 0)
    {
        return;
    }
    setHoveredRow(-1, -1);
    q->viewport()->setCursor(Qt::ArrowCursor);
}

void ShadTablePrivate::toggleRowChecked(const QModelIndex& index)
{
    Q_Q(ShadTable);
    QAbstractItemModel* model = q->model();
    if (model == nullptr || _selectionColumn < 0)
    {
        return;
    }
    const QModelIndex checkIndex = index.siblingAtColumn(_selectionColumn);
    const bool isChecked = checkIndex.data(Qt::CheckStateRole).toInt() == Qt::Checked;
    model->setData(checkIndex, static_cast<int>(isChecked ? Qt::Unchecked : Qt::Checked), Qt::CheckStateRole);
}

void ShadTablePrivate::toggleAllChecked()
{
    Q_Q(ShadTable);
    QAbstractItemModel* model = q->model();
    if (model == nullptr || _selectionColumn < 0)
    {
        return;
    }
    const Qt::CheckState target = _header->selectionState() == Qt::Checked ? Qt::Unchecked : Qt::Checked;
    const int rows = rowCount();
    for (int row = 0; row < rows; ++row)
    {
        model->setData(model->index(row, _selectionColumn, q->rootIndex()), static_cast<int>(target), Qt::CheckStateRole);
    }
}

QAbstractItemModel* ShadTablePrivate::ensureModel()
{
    Q_Q(ShadTable);
    if (q->model() == nullptr)
    {
        q->setModel(new QStandardItemModel(q));
    }
    return q->model();
}

void ShadTablePrivate::connectModel()
{
    Q_Q(ShadTable);
    QAbstractItemModel* model = q->model();
    if (model == nullptr)
    {
        return;
    }
    // 数据或结构变化都可能改变列宽、高度与全选状态
    const auto relayout = [this]()
    {
        scheduleLayout();
        _header->viewport()->update();
    };
    _modelConnections.append(QObject::connect(model, &QAbstractItemModel::rowsInserted, q, relayout));
    _modelConnections.append(QObject::connect(model, &QAbstractItemModel::rowsRemoved, q, relayout));
    _modelConnections.append(QObject::connect(model, &QAbstractItemModel::columnsInserted, q, relayout));
    _modelConnections.append(QObject::connect(model, &QAbstractItemModel::columnsRemoved, q, relayout));
    _modelConnections.append(QObject::connect(model, &QAbstractItemModel::modelReset, q, relayout));
    _modelConnections.append(QObject::connect(model, &QAbstractItemModel::layoutChanged, q, relayout));
    _modelConnections.append(QObject::connect(model, &QAbstractItemModel::dataChanged, q, relayout));
    _modelConnections.append(QObject::connect(model, &QAbstractItemModel::headerDataChanged, q, relayout));
}

void ShadTablePrivate::disconnectModel()
{
    for (const QMetaObject::Connection& connection : std::as_const(_modelConnections))
    {
        QObject::disconnect(connection);
    }
    _modelConnections.clear();
}

void ShadTablePrivate::paintFooter(QPainter* painter, int top) const
{
    Q_Q(const ShadTable);
    if (_footerCells.isEmpty())
    {
        return;
    }
    const int width = q->viewport()->width();
    painter->fillRect(QRect(0, top, width, kFooterHeight), ShadStyleHelper::withAlpha(shadTheme->getColor(ShadThemeType::Muted), 0.5));
    painter->fillRect(QRect(0, top, width, 1), shadTheme->getColor(ShadThemeType::Border));
    QFont font = q->font();
    font.setWeight(QFont::Medium);
    painter->setFont(font);
    painter->setPen(shadTheme->getColor(ShadThemeType::Foreground));
    for (const FooterCell& cell : _footerCells)
    {
        if (cell.column < 0 || cell.column >= _header->count())
        {
            continue;
        }
        // 取跨越各列表头区域的并集，RTL 时列从右向左排列，同样适用
        QRect cellRect;
        for (int column = cell.column; column < cell.column + qMax(1, cell.span) && column < _header->count(); ++column)
        {
            if (!_header->isSectionHidden(column))
            {
                cellRect |= QRect(_header->sectionViewportPosition(column), top, _header->sectionSize(column), kFooterHeight);
            }
        }
        if (cellRect.isEmpty())
        {
            continue;
        }
        const QRect textRect = cellRect.adjusted(ShadTableDelegate::kCellPaddingX, 0, -ShadTableDelegate::kCellPaddingX, 0);
        Qt::Alignment alignment = cell.alignment;
        if ((alignment & Qt::AlignVertical_Mask) == 0)
        {
            alignment |= Qt::AlignVCenter;
        }
        painter->drawText(textRect, ShadStyleHelper::visualAlignment(q->layoutDirection(), alignment), ShadStyleHelper::elideText(font, cell.text, textRect.width()));
    }
}

int ShadTablePrivate::dropSlotAt(int y) const
{
    Q_Q(const ShadTable);
    const int rows = rowCount();
    const int row = q->rowAt(y);
    if (row < 0)
    {
        return y < 0 ? 0 : rows;
    }
    return y < q->rowViewportPosition(row) + q->rowHeight(row) / 2 ? row : row + 1;
}

int ShadTablePrivate::dropSlotTop(int slot) const
{
    Q_Q(const ShadTable);
    const int rows = rowCount();
    if (rows == 0)
    {
        return 0;
    }
    if (slot >= rows)
    {
        return q->rowViewportPosition(rows - 1) + q->rowHeight(rows - 1);
    }
    return q->rowViewportPosition(qMax(0, slot));
}

void ShadTablePrivate::moveRow(int from, int slot)
{
    Q_Q(ShadTable);
    QAbstractItemModel* model = q->model();
    if (model == nullptr || from < 0 || from >= rowCount() || slot < 0 || slot == from || slot == from + 1)
    {
        return;
    }
    const QModelIndex root = q->rootIndex();
    const int target = slot > from ? slot - 1 : slot;
    bool isMoved = model->moveRow(root, from, root, slot);
    if (!isMoved && !root.isValid())
    {
        // QStandardItemModel 没有实现 moveRows
        if (QStandardItemModel* standardModel = qobject_cast<QStandardItemModel*>(model))
        {
            standardModel->insertRow(target, standardModel->takeRow(from));
            isMoved = true;
        }
    }
    if (isMoved)
    {
        Q_EMIT q->rowMoved(from, target);
    }
}

void ShadTablePrivate::cancelRowDrag()
{
    Q_Q(ShadTable);
    const bool wasDragging = _draggingRow >= 0;
    _dragPressRow = -1;
    _draggingRow = -1;
    _dropSlot = -1;
    if (wasDragging)
    {
        q->viewport()->setCursor(Qt::ArrowCursor);
        q->viewport()->update();
    }
}

void ShadTablePrivate::paintCaption(QPainter* painter, int top) const
{
    Q_Q(const ShadTable);
    if (_caption.isEmpty())
    {
        return;
    }
    // caption-bottom 默认水平居中
    painter->setFont(q->font());
    painter->setPen(shadTheme->getColor(ShadThemeType::MutedForeground));
    painter->drawText(QRect(0, top + kCaptionTop, q->viewport()->width(), kCaptionHeight), Qt::AlignHCenter | Qt::AlignVCenter, _caption);
}
