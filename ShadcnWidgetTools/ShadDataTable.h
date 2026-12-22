#ifndef SHADDATATABLE_H
#define SHADDATATABLE_H

#include <QList>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QWidget>
#include <QtCore/qnamespace.h>

#include <functional>

#include "ShadDef.h"
#include "ShadProperty.h"

class QAbstractItemModel;
class QEvent;
class ShadDropdownMenu;
class ShadPagination;
class ShadTable;

// 数据表格，对应 shadcn Data Table：在 ShadTable 外组合筛选、排序、列显示、行选择、行操作与分页
// 上方：筛选输入框与右侧"列"按钮（列显示菜单）；中间：圆角边框包裹的表格；下方：已选择行数与 ShadPagination 分页（上一页、页码、下一页）
// 接口中的列号与行号都是源模型（setSourceModel 传入的模型）中的列号与行号
class ShadDataTablePrivate;

class SHADCN_EXPORT ShadDataTable : public QWidget
{
    Q_OBJECT
    SHAD_Q_CREATE(ShadDataTable)

    public:
        explicit ShadDataTable(QWidget* parent = nullptr);
        ~ShadDataTable() override;

        // 数据源模型，不接管所有权；更换模型会清空行选择、展开的行、排序、列显示设置与各列的筛选条件
        void setSourceModel(QAbstractItemModel* model);
        QAbstractItemModel* getSourceModel() const;

        // 按行列读写文字：没有源模型时自动创建 QStandardItemModel，模型只读时不处理
        void setHeaderLabels(const QStringList& labels);
        // 返回行号，失败时返回 -1；texts 多于列数时补列
        int addRow(const QStringList& texts);
        // row 超出范围时加到末尾
        void insertRow(int row, const QStringList& texts);
        void removeRow(int row);
        // 保留表头
        void clearRows();
        int getRowCount() const;
        int getColumnCount() const;
        void setItemText(int row, int column, const QString& text);
        QString getItemText(int row, int column) const;
        void setRowTexts(int row, const QStringList& texts);
        QStringList getRowTexts(int row) const;

        // 筛选：按该列做不区分大小写的包含匹配，-1 时不显示筛选输入框（默认）
        void setFilterColumn(int column);
        int getFilterColumn() const;
        void setFilterPlaceholderText(const QString& text);
        QString getFilterText() const;

        // 设置类型后表头显示漏斗按钮，各列条件与筛选输入框同时生效；更换类型会清空该列的条件
        // NumberFilter 与 DateFilter 优先读取 setSortRole 的角色，其次读取显示文字
        void setColumnFilterType(int column, ShadTableType::FilterType type);
        ShadTableType::FilterType getColumnFilterType(int column) const;
        // 与该列的筛选类型不符时不处理
        void setColumnFilterText(int column, const QString& text);
        QString getColumnFilterText(int column) const;
        void setColumnFilterValues(int column, const QStringList& values);
        QStringList getColumnFilterValues(int column) const;
        // 包含两端，无效的 QVariant 表示不限制
        void setColumnFilterRange(int column, const QVariant& minimum, const QVariant& maximum);
        QVariant getColumnFilterMinimum(int column) const;
        QVariant getColumnFilterMaximum(int column) const;
        // SelectFilter 的候选值，空列表时取该列的不重复文字
        void setColumnFilterOptions(int column, const QStringList& options);
        // 保留筛选类型
        void clearColumnFilters();

        // 只含可见列，按当前排序包含所有页；服务端分页时只含已加载的行
        QString toCsv(ShadTableType::ExportScope scope = ShadTableType::FilteredRows) const;
        // UTF-8 带 BOM，写入失败时返回 false
        bool exportCsv(const QString& filePath, ShadTableType::ExportScope scope = ShadTableType::FilteredRows) const;

        // 排序：可排序列的表头显示排序按钮，点击在升序与降序之间切换，排序后回到第一页
        void setColumnSortable(int column, bool sortable);
        // 排序使用的数据角色，默认 Qt::DisplayRole；数值列可把原始数值放在其他角色（例如 Qt::UserRole）中按数值排序
        void setSortRole(int role);
        // 没有排序时为 -1
        int getSortColumn() const;
        Qt::SortOrder getSortOrder() const;

        // 横向滚动时保持可见；行选择列与行展开列跟随起始侧，行操作列跟随结束侧
        void setColumnPinned(int column, ShadTableType::PinSide side);
        ShadTableType::PinSide getColumnPinned(int column) const;

        // 列显示：可隐藏的列出现在"列"菜单中，没有可隐藏的列时不显示该按钮
        void setColumnHideable(int column, bool hideable);
        void setColumnVisible(int column, bool visible);
        bool isColumnVisible(int column) const;

        // 固定列宽，width 小于 0 时取消
        void setColumnFixedWidth(int column, int width);

        // 图片列：与 ShadTable::setColumnImage 相同，列号为源模型列号；第二行说明文字使用 ShadTable::DescriptionRole
        void setColumnImage(int column, const QSize& size, ShadTableType::ImageShape shape = ShadTableType::Rounded);
        void clearColumnImage(int column);

        // 调整列宽：与 ShadTable 相同，默认开启；拖动后的宽度按源模型列号保存，隐藏再显示列或开关行选择列后不会错位
        void setColumnsResizable(bool resizable);
        bool isColumnsResizable() const;
        void setColumnUserWidth(int column, int width);
        int getColumnUserWidth(int column) const;
        void resetColumnWidths();

        // 选中单元格并复制：与 ShadTable 相同，默认关闭，只作用于当前页
        void setTextSelectable(bool selectable);
        bool isTextSelectable() const;
        QString selectedText() const;
        void copySelection();

        // 行选择：最左侧显示复选框列，表头复选框选择当前页全部行；下方显示已选择行数
        void setSelectionEnabled(bool enabled);
        bool isSelectionEnabled() const;
        QList<int> getSelectedRows() const;
        void clearSelection();

        // 行操作：设置后最右侧每行显示 more-horizontal 按钮，点击时发出 rowActionRequested 并弹出该菜单（右对齐）
        // 菜单项触发时可通过 getActionRow 得到对应的源模型行号；菜单不归 ShadDataTable 所有，传 nullptr 移除行操作列
        void setRowActionMenu(ShadDropdownMenu* menu);
        int getActionRow() const;

        // 展开时以源模型行号调用 factory 创建显示在该行下方的组件，收起时删除
        // factory 返回 nullptr 时不展开，传入空函数移除展开箭头
        void setRowDetailFactory(const std::function<QWidget*(int row)>& factory);
        void setRowExpanded(int row, bool expanded);
        bool isRowExpanded(int row) const;
        void collapseAllRows();

        // 服务端分页：源模型只放当前页的数据，默认关闭
        // 应用在 queryChanged 中按页码、排序与筛选条件查询，再更新源模型与总行数
        void setManualPagination(bool manual);
        bool isManualPagination() const;
        void setTotalRowCount(int count);
        int getTotalRowCount() const;

        // 分页，每页默认 10 行
        void setPageSize(int pageSize);
        int getPageSize() const;
        void setPageIndex(int pageIndex);
        int getPageIndex() const;
        int getPageCount() const;

        // 界面文字：空状态默认"没有结果"，列按钮默认"列"，翻页按钮默认"上一页 / 下一页"，已选择行数默认"已选择 %1 / %2 行"（%1 为已选择行数，%2 为筛选后的总行数）
        void setEmptyText(const QString& text);
        void setColumnsButtonText(const QString& text);
        void setPaginationTexts(const QString& previousText, const QString& nextText);
        void setSelectionSummaryFormat(const QString& format);

        // 内部表格，用于调整外观；其列号包含行选择列与行展开列，与源模型列号不同；不含固定列
        ShadTable* getTable() const;
        // 下方的分页，用于调整外观（例如开启页码跳转）；页数与当前页由数据表格管理，翻页请使用 setPageIndex
        ShadPagination* getPagination() const;

    Q_SIGNALS:
        void selectionChanged();
        // 点击某行的操作按钮时发出，在弹出行操作菜单之前
        void rowActionRequested(int row);
        // 用户拖动结束或双击恢复时发出，column 为源模型列号，恢复自动宽度时 width 为 -1
        void columnResized(int column, int width);
        void filterChanged();
        // 仅服务端分页时发出，筛选条件停止改变 300ms 后发出
        void queryChanged();
        void rowExpandedChanged(int row, bool expanded);

    protected:
        void changeEvent(QEvent* event) override;

    private:
        // 设置筛选提示、列按钮、空结果与选择摘要的默认文字，使用者改过的保持不变
        void retranslate();
};

#endif // SHADDATATABLE_H
