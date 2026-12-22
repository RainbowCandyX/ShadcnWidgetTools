#include "ShadDataTablePrivate.h"

#include <QAbstractItemModel>
#include <QAction>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QLatin1Char>
#include <QLatin1String>
#include <QModelIndex>
#include <QObject>
#include <QPoint>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariant>
#include <QtGlobal>

#include <utility>

#include "ShadButton.h"
#include "ShadDataTable.h"
#include "ShadDataTableFilterPanel.h"
#include "ShadDataTableModel.h"
#include "ShadDropdownMenu.h"
#include "ShadInput.h"
#include "ShadLabel.h"
#include "ShadPagination.h"
#include "ShadPopover.h"
#include "ShadSeparator.h"
#include "ShadStyleHelper.h"
#include "ShadTable.h"
#include "ShadTableHeader.h"
#include "ShadTablePrivate.h"

namespace
{
    // 按 RFC 4180 转义
    QString csvField(const QString& text)
    {
        if (!text.contains(QLatin1Char(',')) && !text.contains(QLatin1Char('"')) && !text.contains(QLatin1Char('\n')) && !text.contains(QLatin1Char('\r')))
        {
            return text;
        }
        QString escaped = text;
        escaped.replace(QLatin1String("\""), QLatin1String("\"\""));
        return QLatin1Char('"') + escaped + QLatin1Char('"');
    }
} // namespace

ShadDataTablePrivate::ShadDataTablePrivate()
{
}

ShadDataTablePrivate::~ShadDataTablePrivate()
{
}

void ShadDataTablePrivate::updateVisibleColumns()
{
    QList<int> startColumns;
    QList<int> columns;
    QList<int> endColumns;
    const int columnCount = _proxyModel->columnCount();
    for (int column = 0; column < columnCount; ++column)
    {
        if (_hiddenColumns.contains(column))
        {
            continue;
        }
        switch (_pinnedColumns.value(column, ShadTableType::NotPinned))
        {
            case ShadTableType::NotPinned:
                columns.append(column);
                break;
            case ShadTableType::PinnedStart:
                startColumns.append(column);
                break;
            case ShadTableType::PinnedEnd:
                endColumns.append(column);
                break;
        }
    }
    _tableModel->setVisibleColumns(startColumns + columns + endColumns);
    updateTableColumns();
}

void ShadDataTablePrivate::updateTableColumns()
{
    updatePinnedTables();
    const QList<ShadTable*> allTables = tables();
    const int tableColumnCount = _tableModel->columnCount();
    const int clearCount = qMax(_lastTableColumnCount, tableColumnCount);
    _lastTableColumnCount = tableColumnCount;
    for (ShadTable* table : allTables)
    {
        table->setSelectionColumn(_tableModel->selectionColumn());
        table->setActionColumn(_tableModel->actionColumn());
        table->d_func()->setExpandColumn(_tableModel->expandColumn());
        const ShadTableType::PinSide side = table == _startTable ? ShadTableType::PinnedStart : table == _endTable ? ShadTableType::PinnedEnd : ShadTableType::NotPinned;
        for (int column = 0; column < tableColumnCount; ++column)
        {
            table->setColumnHidden(column, tableColumnSide(column) != side);
        }
        // 先清除上一次映射的列设置，列数可能因隐藏列或行选择列而变化
        for (int column = 0; column < clearCount; ++column)
        {
            table->setColumnSortable(column, false);
            table->setColumnFixedWidth(column, -1);
            table->clearColumnImage(column);
            table->setColumnUserWidth(column, -1);
        }
        for (const int column : std::as_const(_sortableColumns))
        {
            const int tableColumn = _tableModel->tableColumn(column);
            if (tableColumn >= 0)
            {
                table->setColumnSortable(tableColumn, true);
            }
        }
        for (auto iterator = _fixedWidths.cbegin(); iterator != _fixedWidths.cend(); ++iterator)
        {
            const int tableColumn = _tableModel->tableColumn(iterator.key());
            if (tableColumn >= 0)
            {
                table->setColumnFixedWidth(tableColumn, iterator.value());
            }
        }
        for (auto iterator = _imageColumns.cbegin(); iterator != _imageColumns.cend(); ++iterator)
        {
            const int tableColumn = _tableModel->tableColumn(iterator.key());
            if (tableColumn >= 0)
            {
                table->setColumnImage(tableColumn, iterator.value().size, iterator.value().shape);
            }
        }
        for (auto iterator = _userWidths.cbegin(); iterator != _userWidths.cend(); ++iterator)
        {
            const int tableColumn = _tableModel->tableColumn(iterator.key());
            if (tableColumn >= 0)
            {
                table->setColumnUserWidth(tableColumn, iterator.value());
            }
        }
        table->setSortIndicator(_sortColumn >= 0 ? _tableModel->tableColumn(_sortColumn) : -1, _sortOrder);
    }
    updateFilterButtons();
    syncRowDetails();
}

void ShadDataTablePrivate::updatePagination()
{
    // 同步分页的页数与当前页，不触发 currentPageChanged
    {
        const QSignalBlocker blocker(_pagination);
        _pagination->setPageCount(qMax(1, _tableModel->getPageCount()));
        _pagination->setCurrentPage(_tableModel->getPageIndex() + 1);
    }
    _summaryLabel->setText(_summaryFormat.arg(_tableModel->getFilteredSelectedCount()).arg(_tableModel->getFilteredRowCount()));
    _summaryLabel->setVisible(_tableModel->selectionColumn() >= 0);
}

void ShadDataTablePrivate::updateToolbar()
{
    const bool hasColumnFilter = hasActiveColumnFilter();
    _filterInput->setVisible(_filterColumn >= 0);
    _clearFiltersButton->setVisible(hasColumnFilter);
    _columnsButton->setVisible(!_hideableColumns.isEmpty());
    _toolbar->setVisible(_filterColumn >= 0 || hasColumnFilter || !_hideableColumns.isEmpty());
}

QAbstractItemModel* ShadDataTablePrivate::ensureSourceModel()
{
    Q_Q(ShadDataTable);
    if (_sourceModel.isNull())
    {
        q->setSourceModel(new QStandardItemModel(q));
    }
    return _sourceModel.data();
}

void ShadDataTablePrivate::syncColumnCount(int previousColumnCount)
{
    if (!_sourceModel.isNull() && _sourceModel->columnCount() != previousColumnCount)
    {
        updateVisibleColumns();
    }
}

void ShadDataTablePrivate::showColumnsMenu()
{
    Q_Q(ShadDataTable);
    // 每次打开时按当前列显示状态重建，对应 DropdownMenuCheckboxItem（capitalize）
    _columnsMenu->clear();
    const int columnCount = _proxyModel->columnCount();
    for (int column = 0; column < columnCount; ++column)
    {
        if (!_hideableColumns.contains(column))
        {
            continue;
        }
        QString text = _proxyModel->headerData(column, Qt::Horizontal, Qt::DisplayRole).toString();
        if (!text.isEmpty())
        {
            text[0] = text.at(0).toUpper();
        }
        QAction* action = _columnsMenu->addCheckableItem(text, !_hiddenColumns.contains(column));
        QObject::connect(action, &QAction::toggled, q, [q, column](bool checked) { q->setColumnVisible(column, checked); });
    }
    _columnsMenu->popup(_columnsButton, Qt::AlignRight);
}

void ShadDataTablePrivate::handleSortRequested(int tableColumn)
{
    const int column = _tableModel->proxyColumn(tableColumn);
    if (column < 0)
    {
        return;
    }
    // 第一次点击升序，再次点击在升序与降序之间切换
    _sortOrder = column == _sortColumn && _sortOrder == Qt::AscendingOrder ? Qt::DescendingOrder : Qt::AscendingOrder;
    _sortColumn = column;
    if (!_tableModel->isManualPagination())
    {
        _proxyModel->sort(column, _sortOrder);
    }
    _tableModel->setPage(0, _pageSize);
    updateTableColumns();
    emitQuery();
}

void ShadDataTablePrivate::handleActionRequested(int tableRow, const QRect& buttonRect)
{
    Q_Q(ShadDataTable);
    _actionRow = _tableModel->sourceRow(tableRow);
    Q_EMIT q->rowActionRequested(_actionRow);
    if (!_rowActionMenu.isNull())
    {
        // 对应 DropdownMenuContent align="end"
        _rowActionMenu->popup(buttonRect, Qt::AlignRight);
    }
}

void ShadDataTablePrivate::handleColumnResized(int tableColumn, int width)
{
    Q_Q(ShadDataTable);
    // 拖动调整的列宽按源模型列号保存（代理模型不改变列号）
    const int column = _tableModel->proxyColumn(tableColumn);
    if (column < 0)
    {
        return;
    }
    if (width < 0)
    {
        _userWidths.remove(column);
    }
    else
    {
        _userWidths.insert(column, width);
    }
    Q_EMIT q->columnResized(column, width);
}

QList<ShadTable*> ShadDataTablePrivate::tables() const
{
    QList<ShadTable*> result = {_table};
    if (_startTable != nullptr)
    {
        result.append(_startTable);
    }
    if (_endTable != nullptr)
    {
        result.append(_endTable);
    }
    return result;
}

void ShadDataTablePrivate::connectTable(ShadTable* table)
{
    Q_Q(ShadDataTable);
    QObject::connect(table, &ShadTable::sortRequested, q, [this](int tableColumn) { handleSortRequested(tableColumn); });
    QObject::connect(table, &ShadTable::actionRequested, q, [this](int tableRow, const QRect& buttonRect) { handleActionRequested(tableRow, buttonRect); });
    QObject::connect(table, &ShadTable::columnResized, q, [this](int tableColumn, int width) { handleColumnResized(tableColumn, width); });
    QObject::connect(table->d_func()->_header, &ShadTableHeader::filterClicked, q, [this, table](int tableColumn, const QRect& buttonRect) { showFilterPanel(table, tableColumn, buttonRect); });
    table->d_func()->_expandHandler = [this](int tableRow)
    {
        const int row = _tableModel->sourceRow(tableRow);
        setRowExpanded(row, !isRowExpanded(row));
    };
}

void ShadDataTablePrivate::updatePinnedTables()
{
    bool hasStart = false;
    bool hasEnd = false;
    const int tableColumnCount = _tableModel->columnCount();
    for (int tableColumn = 0; tableColumn < tableColumnCount; ++tableColumn)
    {
        const int column = _tableModel->proxyColumn(tableColumn);
        const ShadTableType::PinSide side = column >= 0 ? _pinnedColumns.value(column, ShadTableType::NotPinned) : ShadTableType::NotPinned;
        hasStart = hasStart || side == ShadTableType::PinnedStart;
        hasEnd = hasEnd || side == ShadTableType::PinnedEnd;
    }
    if (hasStart && _startTable == nullptr)
    {
        createPinnedTable(ShadTableType::PinnedStart);
    }
    else if (!hasStart && _startTable != nullptr)
    {
        removePinnedTable(ShadTableType::PinnedStart);
    }
    if (hasEnd && _endTable == nullptr)
    {
        createPinnedTable(ShadTableType::PinnedEnd);
    }
    else if (!hasEnd && _endTable != nullptr)
    {
        removePinnedTable(ShadTableType::PinnedEnd);
    }
}

void ShadDataTablePrivate::createPinnedTable(ShadTableType::PinSide side)
{
    QWidget* parent = _table->parentWidget();
    ShadTable* table = new ShadTable(parent);
    table->setModel(_tableModel);
    QItemSelectionModel* ownSelectionModel = table->selectionModel();
    table->setSelectionModel(_table->selectionModel());
    delete ownSelectionModel;
    table->setTextSelectable(_table->isTextSelectable());
    table->setColumnsResizable(_table->isColumnsResizable());
    ShadSeparator* separator = new ShadSeparator(Qt::Vertical, parent);
    separator->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Ignored);
    if (side == ShadTableType::PinnedStart)
    {
        _startTable = table;
        _startSeparator = separator;
        _tableLayout->insertWidget(0, table);
        _tableLayout->insertWidget(1, separator);
    }
    else
    {
        _endTable = table;
        _endSeparator = separator;
        _tableLayout->addWidget(separator);
        _tableLayout->addWidget(table);
    }
    _table->d_func()->attachPinnedTable(table->d_func());
    connectTable(table);
}

void ShadDataTablePrivate::removePinnedTable(ShadTableType::PinSide side)
{
    ShadTable*& table = side == ShadTableType::PinnedStart ? _startTable : _endTable;
    ShadSeparator*& separator = side == ShadTableType::PinnedStart ? _startSeparator : _endSeparator;
    table->d_func()->detachPinnedTables();
    const QList<QWidget*> widgets = {table, separator};
    for (QWidget* widget : widgets)
    {
        _tableLayout->removeWidget(widget);
        widget->hide();
        widget->deleteLater();
    }
    table = nullptr;
    separator = nullptr;
}

ShadTableType::PinSide ShadDataTablePrivate::tableColumnSide(int tableColumn) const
{
    const int column = _tableModel->proxyColumn(tableColumn);
    if (column >= 0)
    {
        return _pinnedColumns.value(column, ShadTableType::NotPinned);
    }
    if (tableColumn == _tableModel->actionColumn())
    {
        return _endTable != nullptr ? ShadTableType::PinnedEnd : ShadTableType::NotPinned;
    }
    return _startTable != nullptr ? ShadTableType::PinnedStart : ShadTableType::NotPinned;
}

bool ShadDataTablePrivate::hasActiveColumnFilter() const
{
    for (const ShadDataTableFilter& filter : _columnFilters)
    {
        if (filter.isActive())
        {
            return true;
        }
    }
    return false;
}

void ShadDataTablePrivate::applyColumnFilters()
{
    _proxyModel->setColumnFilters(_columnFilters);
    updateFilterButtons();
    updateToolbar();
    handleFilterChanged();
}

void ShadDataTablePrivate::handleFilterChanged()
{
    Q_Q(ShadDataTable);
    // 筛选后回到第一页
    _tableModel->setPage(0, _pageSize);
    Q_EMIT q->filterChanged();
    if (_tableModel->isManualPagination())
    {
        _queryTimer->start(kQueryDelayMs);
    }
}

void ShadDataTablePrivate::updateFilterButtons()
{
    QSet<int> filterable;
    QSet<int> filtered;
    for (auto iterator = _columnFilters.cbegin(); iterator != _columnFilters.cend(); ++iterator)
    {
        const int tableColumn = _tableModel->tableColumn(iterator.key());
        if (tableColumn < 0)
        {
            continue;
        }
        filterable.insert(tableColumn);
        if (iterator.value().isActive())
        {
            filtered.insert(tableColumn);
        }
    }
    const QList<ShadTable*> allTables = tables();
    for (ShadTable* table : allTables)
    {
        table->d_func()->_header->setFilterColumns(filterable, filtered);
    }
}

void ShadDataTablePrivate::showFilterPanel(ShadTable* table, int tableColumn, const QRect& buttonRect)
{
    Q_Q(ShadDataTable);
    const int column = _tableModel->proxyColumn(tableColumn);
    if (!_columnFilters.contains(column))
    {
        return;
    }
    if (_filterPopover == nullptr)
    {
        _filterPopover = new ShadPopover(q);
        _filterAnchor = new QWidget(q);
        _filterAnchor->hide();
    }
    delete _filterPanel;
    const ShadDataTableFilter filter = _columnFilters.value(column);
    _filterPanel = new ShadDataTableFilterPanel(filter, filter.type == ShadTableType::SelectFilter ? filterOptions(column) : QStringList());
    QObject::connect(_filterPanel, &ShadDataTableFilterPanel::filterEdited, q, [this, column](const ShadDataTableFilter& edited)
    {
        _columnFilters.insert(column, edited);
        applyColumnFilters();
    });
    QObject::connect(_filterPanel, &ShadDataTableFilterPanel::clearRequested, q, [this, column]()
    {
        _filterPopover->hide();
        ShadDataTableFilter& current = _columnFilters[column];
        if (!current.isActive())
        {
            return;
        }
        const ShadTableType::FilterType type = current.type;
        current = ShadDataTableFilter();
        current.type = type;
        applyColumnFilters();
    });
    _filterPopover->contentLayout()->addWidget(_filterPanel);
    const int margin = ShadStyleHelper::kFocusRingWidth;
    const QPoint topLeft = table->horizontalHeader()->viewport()->mapTo(q, buttonRect.topLeft());
    _filterAnchor->setGeometry(QRect(topLeft, buttonRect.size()).adjusted(-margin, -margin, margin, margin));
    _filterPopover->popup(_filterAnchor, ShadPlacementType::Bottom, ShadPlacementType::Start);
}

QStringList ShadDataTablePrivate::filterOptions(int column) const
{
    if (_filterOptions.contains(column))
    {
        return _filterOptions.value(column);
    }
    if (_sourceModel.isNull())
    {
        return QStringList();
    }
    QSet<QString> texts;
    const int rowCount = _sourceModel->rowCount();
    for (int row = 0; row < rowCount; ++row)
    {
        texts.insert(_sourceModel->index(row, column).data(Qt::DisplayRole).toString());
    }
    QStringList options(texts.cbegin(), texts.cend());
    options.sort(Qt::CaseInsensitive);
    return options;
}

void ShadDataTablePrivate::changePage(int pageIndex)
{
    const int previousIndex = _tableModel->getPageIndex();
    _tableModel->setPage(pageIndex, _pageSize);
    if (_tableModel->getPageIndex() != previousIndex)
    {
        emitQuery();
    }
}

void ShadDataTablePrivate::emitQuery()
{
    Q_Q(ShadDataTable);
    if (!_tableModel->isManualPagination())
    {
        return;
    }
    _queryTimer->stop();
    _tableModel->clearSelection();
    collapseAllRows();
    Q_EMIT q->queryChanged();
}

QList<int> ShadDataTablePrivate::exportRows(ShadTableType::ExportScope scope) const
{
    QList<int> rows;
    if (_sourceModel.isNull())
    {
        return rows;
    }
    if (scope == ShadTableType::FilteredRows)
    {
        const int rowCount = _proxyModel->rowCount();
        rows.reserve(rowCount);
        for (int row = 0; row < rowCount; ++row)
        {
            rows.append(_proxyModel->mapToSource(_proxyModel->index(row, 0)).row());
        }
        return rows;
    }
    // 已选择的行与全部行不受筛选影响
    QSortFilterProxyModel sortedModel;
    sortedModel.setSortRole(_proxyModel->sortRole());
    sortedModel.setSortCaseSensitivity(_proxyModel->sortCaseSensitivity());
    sortedModel.setSourceModel(_sourceModel.data());
    sortedModel.sort(_proxyModel->sortColumn(), _proxyModel->sortOrder());
    const QList<int> selectedList = _tableModel->getSelectedSourceRows();
    const QSet<int> selectedRows(selectedList.cbegin(), selectedList.cend());
    const int rowCount = sortedModel.rowCount();
    for (int row = 0; row < rowCount; ++row)
    {
        const int sourceRow = sortedModel.mapToSource(sortedModel.index(row, 0)).row();
        if (scope == ShadTableType::AllRows || selectedRows.contains(sourceRow))
        {
            rows.append(sourceRow);
        }
    }
    return rows;
}

void ShadDataTablePrivate::writeCsv(QTextStream& stream, ShadTableType::ExportScope scope) const
{
    if (_sourceModel.isNull())
    {
        return;
    }
    QList<int> columns;
    QStringList headers;
    const int tableColumnCount = _tableModel->columnCount();
    for (int tableColumn = 0; tableColumn < tableColumnCount; ++tableColumn)
    {
        const int column = _tableModel->proxyColumn(tableColumn);
        if (column >= 0)
        {
            columns.append(column);
            headers.append(csvField(_sourceModel->headerData(column, Qt::Horizontal, Qt::DisplayRole).toString()));
        }
    }
    const QLatin1Char separator(',');
    const QLatin1String lineEnd("\r\n");
    stream << headers.join(separator) << lineEnd;
    const QList<int> rows = exportRows(scope);
    for (const int row : rows)
    {
        QStringList fields;
        fields.reserve(columns.size());
        for (const int column : std::as_const(columns))
        {
            fields.append(csvField(_sourceModel->index(row, column).data(Qt::DisplayRole).toString()));
        }
        stream << fields.join(separator) << lineEnd;
    }
}

bool ShadDataTablePrivate::isRowExpanded(int row) const
{
    if (_sourceModel.isNull() || row < 0 || row >= _sourceModel->rowCount())
    {
        return false;
    }
    return !_expandedRows.value(QPersistentModelIndex(_sourceModel->index(row, 0))).isNull();
}

void ShadDataTablePrivate::setRowExpanded(int row, bool expanded)
{
    Q_Q(ShadDataTable);
    if (_sourceModel.isNull() || row < 0 || row >= _sourceModel->rowCount() || isRowExpanded(row) == expanded)
    {
        return;
    }
    const QPersistentModelIndex key(_sourceModel->index(row, 0));
    if (expanded)
    {
        QWidget* widget = _rowDetailFactory ? _rowDetailFactory(row) : nullptr;
        if (widget == nullptr)
        {
            return;
        }
        widget->hide();
        widget->setParent(_table->viewport());
        _expandedRows.insert(key, QPointer<QWidget>(widget));
    }
    else
    {
        const QPointer<QWidget> widget = _expandedRows.take(key);
        widget->hide();
        widget->deleteLater();
    }
    syncRowDetails();
    Q_EMIT q->rowExpandedChanged(row, expanded);
}

void ShadDataTablePrivate::collapseAllRows()
{
    const QList<QPersistentModelIndex> keys = _expandedRows.keys();
    for (const QPersistentModelIndex& key : keys)
    {
        if (key.isValid())
        {
            setRowExpanded(key.row(), false);
        }
    }
    syncRowDetails();
}

void ShadDataTablePrivate::syncRowDetails()
{
    if (!_rowDetailFactory)
    {
        return;
    }
    // 源模型中已删除的行
    for (auto iterator = _expandedRows.begin(); iterator != _expandedRows.end();)
    {
        if (iterator.key().isValid() && !iterator.value().isNull())
        {
            ++iterator;
            continue;
        }
        if (!iterator.value().isNull())
        {
            iterator.value()->hide();
            iterator.value()->deleteLater();
        }
        iterator = _expandedRows.erase(iterator);
    }
    QHash<int, QWidget*> details;
    if (!_expandedRows.isEmpty() && !_sourceModel.isNull())
    {
        const int rowCount = _tableModel->rowCount();
        for (int tableRow = 0; tableRow < rowCount; ++tableRow)
        {
            const QPointer<QWidget> widget = _expandedRows.value(QPersistentModelIndex(_sourceModel->index(_tableModel->sourceRow(tableRow), 0)));
            if (!widget.isNull())
            {
                details.insert(tableRow, widget.data());
            }
        }
    }
    _table->d_func()->setRowDetails(details);
}
