#ifndef SHADDATATABLEPRIVATE_H
#define SHADDATATABLEPRIVATE_H

#include <QHash>
#include <QList>
#include <QPersistentModelIndex>
#include <QPointer>
#include <QRect>
#include <QSet>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <QtCore/qnamespace.h>

#include <functional>

#include "ShadDataTableFilterModel.h"
#include "ShadDef.h"
#include "ShadProperty.h"

class QAbstractItemModel;
class QHBoxLayout;
class QTextStream;
class QTimer;
class ShadButton;
class ShadDataTable;
class ShadDataTableFilterPanel;
class ShadDataTableModel;
class ShadDropdownMenu;
class ShadInput;
class ShadLabel;
class ShadPagination;
class ShadPopover;
class ShadSeparator;
class ShadTable;

class ShadDataTablePrivate
{
    SHAD_D_CREATE(ShadDataTable)

    public:
        ShadDataTablePrivate();
        ~ShadDataTablePrivate();

        // 图片列的尺寸与形状（源模型列号）
        struct ImageColumn
        {
            QSize size;
            ShadTableType::ImageShape shape{ShadTableType::Rounded};
        };

        static constexpr int kQueryDelayMs = 300;

        void updateVisibleColumns();
        // 把源模型列号的设置（可排序、排序状态、固定列宽、图片列、行选择列与行操作列）映射到表格列号
        void updateTableColumns();
        // 刷新翻页按钮可用状态与已选择行数
        void updatePagination();
        void updateToolbar();
        // 没有源模型时创建 QStandardItemModel
        QAbstractItemModel* ensureSourceModel();
        // 列数变化时重新计算可见列
        void syncColumnCount(int previousColumnCount);
        void showColumnsMenu();
        void handleSortRequested(int tableColumn);
        void handleActionRequested(int tableRow, const QRect& buttonRect);
        void handleColumnResized(int tableColumn, int width);

        // 主表格与固定列的侧边表格
        QList<ShadTable*> tables() const;
        void connectTable(ShadTable* table);
        void updatePinnedTables();
        void createPinnedTable(ShadTableType::PinSide side);
        void removePinnedTable(ShadTableType::PinSide side);
        // 行展开列与行选择列跟随起始侧固定列，行操作列跟随结束侧固定列
        ShadTableType::PinSide tableColumnSide(int tableColumn) const;

        bool hasActiveColumnFilter() const;
        void applyColumnFilters();
        void handleFilterChanged();
        void updateFilterButtons();
        void showFilterPanel(ShadTable* table, int tableColumn, const QRect& buttonRect);
        // 没有指定时取源模型中该列的不重复文字
        QStringList filterOptions(int column) const;

        void changePage(int pageIndex);
        // 仅服务端分页时处理，同时清空行选择与展开的行
        void emitQuery();

        // 按当前排序返回源模型行号
        QList<int> exportRows(ShadTableType::ExportScope scope) const;
        void writeCsv(QTextStream& stream, ShadTableType::ExportScope scope) const;

        bool isRowExpanded(int row) const;
        void setRowExpanded(int row, bool expanded);
        void collapseAllRows();
        void syncRowDetails();

        QPointer<QAbstractItemModel> _sourceModel;
        ShadDataTableFilterModel* _proxyModel{nullptr};
        ShadDataTableModel* _tableModel{nullptr};
        ShadTable* _table{nullptr};
        ShadTable* _startTable{nullptr};
        ShadTable* _endTable{nullptr};
        ShadSeparator* _startSeparator{nullptr};
        ShadSeparator* _endSeparator{nullptr};
        QHBoxLayout* _tableLayout{nullptr};
        QWidget* _toolbar{nullptr};
        ShadInput* _filterInput{nullptr};
        ShadButton* _clearFiltersButton{nullptr};
        ShadButton* _columnsButton{nullptr};
        ShadDropdownMenu* _columnsMenu{nullptr};
        ShadLabel* _summaryLabel{nullptr};
        ShadPagination* _pagination{nullptr};
        ShadPopover* _filterPopover{nullptr};
        ShadDataTableFilterPanel* _filterPanel{nullptr};
        QWidget* _filterAnchor{nullptr};
        QTimer* _queryTimer{nullptr};
        QPointer<ShadDropdownMenu> _rowActionMenu;
        QSet<int> _sortableColumns;
        QSet<int> _hideableColumns;
        QSet<int> _hiddenColumns;
        QHash<int, int> _fixedWidths;
        QHash<int, ImageColumn> _imageColumns;
        // 拖动后的列宽（源模型列号），列映射变化后重新应用到表格
        QHash<int, int> _userWidths;
        QHash<int, ShadTableType::PinSide> _pinnedColumns;
        QHash<int, ShadDataTableFilter> _columnFilters;
        QHash<int, QStringList> _filterOptions;
        std::function<QWidget*(int)> _rowDetailFactory;
        // 键为源模型第 0 列的索引
        QHash<QPersistentModelIndex, QPointer<QWidget>> _expandedRows;
        QString _summaryFormat;
        int _filterColumn{-1};
        int _sortColumn{-1};
        Qt::SortOrder _sortOrder{Qt::AscendingOrder};
        int _pageSize{10};
        int _actionRow{-1};
        // 上次映射到表格时的列数，用于清除旧的列设置
        int _lastTableColumnCount{0};
};

#endif // SHADDATATABLEPRIVATE_H
