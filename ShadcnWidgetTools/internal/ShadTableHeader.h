#ifndef SHADTABLEHEADER_H
#define SHADTABLEHEADER_H

#include <QHeaderView>
#include <QList>
#include <QPoint>
#include <QRect>
#include <QSet>
#include <QSize>
#include <QString>
#include <QtCore/qnamespace.h>

class QEvent;
class QMouseEvent;
class QPaintEvent;
class QPainter;

// ShadTable 的表头，对应 TableHead：medium 字重，下方 1px 边框，不对外导出
// 可排序列显示 ghost 按钮（文字 + 排序图标），行选择列显示全选复选框
// 开启拖动调整列宽后：列的结束边缘左右 4px 为拖动把手，悬停时显示 2px border 色竖条，拖动中为 primary 色，双击发出重置请求
// 本类只发出请求信号，实际列宽由使用方设置（ShadTable 保存拖动后的宽度并重新分配其余列）
class ShadTableHeader : public QHeaderView
{
    Q_OBJECT

    public:
        static constexpr int kHeaderHeight = 40;
        static constexpr int kCellPaddingX = 8;
        // 拖动调整时的最小列宽
        static constexpr int kMinimumResizeWidth = 48;

        explicit ShadTableHeader(QWidget* parent = nullptr);
        ~ShadTableHeader() override;

        void setColumnSortable(int column, bool sortable);
        bool isColumnSortable(int column) const;
        // column 为 -1 时没有排序列
        void setSortState(int column, Qt::SortOrder order);
        void setSelectionColumn(int column);
        void setFilterColumns(const QSet<int>& filterable, const QSet<int>& filtered);

        // 表头内容所需宽度（含内边距），用于计算列宽
        int contentWidth(int column) const;
        // 当前页（全部行）的勾选状态：全部勾选、部分勾选或没有勾选
        Qt::CheckState selectionState() const;

        // 拖动调整列宽，默认关闭
        void setResizeEnabled(bool enabled);
        bool isResizeEnabled() const;
        // 不能拖动的列（例如行选择列、行操作列、固定宽度的列）
        void setNonResizableColumns(const QSet<int>& columns);
        // 视图开启排序时取 QHeaderView 自身的排序指示，否则取 setSortState 设置的值
        int sortStateColumn() const;
        Qt::SortOrder sortStateOrder() const;
        // 拖动表头换列，默认关闭
        void setMoveEnabled(bool enabled);
        bool isMoveEnabled() const;
        void setNonMovableColumns(const QSet<int>& columns);

        QSize sizeHint() const override;

    Q_SIGNALS:
        void sortClicked(int column);
        void selectAllClicked();
        // buttonRect 为视口坐标
        void filterClicked(int column, const QRect& buttonRect);
        // 拖动中按鼠标位置计算的新列宽（不小于 kMinimumResizeWidth）
        void columnResizing(int column, int width);
        // 拖动结束，width 为该列当前宽度
        void columnResizeFinished(int column, int width);
        // 双击拖动把手：恢复自动宽度
        void columnResetRequested(int column);

    protected:
        void paintEvent(QPaintEvent* event) override;
        void paintSection(QPainter* painter, const QRect& rect, int logicalIndex) const override;
        void mouseMoveEvent(QMouseEvent* event) override;
        void mousePressEvent(QMouseEvent* event) override;
        void mouseReleaseEvent(QMouseEvent* event) override;
        void mouseDoubleClickEvent(QMouseEvent* event) override;
        void leaveEvent(QEvent* event) override;

    private:
        // 可排序列 ghost 按钮在表头中的区域
        QRect sortButtonRect(int column) const;
        // 文字靠结束侧的列位于文字之前，其余位于文字之后
        QRect filterButtonRect(int column) const;
        int filterColumnAt(const QPoint& pos) const;
        void setHoveredFilterColumn(int column);
        // 行选择列复选框在表头中的区域
        QRect checkboxRect() const;
        QRect sectionRect(int column) const;
        QString headerText(int column) const;
        Qt::Alignment headerAlignment(int column) const;
        void setHoveredSortColumn(int column);
        // 列的结束边缘在视口中的横坐标（RTL 时为左边缘）
        int resizeEdge(int column) const;
        // pos 处的拖动把手所属的列，没有时为 -1
        int resizeHandleAt(const QPoint& pos) const;
        void setHoveredResizeColumn(int column);
        QList<int> visibleColumns() const;
        // 插入位置：0 到可见列数
        int moveSlotAt(const QPoint& pos) const;
        int moveSlotEdge(int slot) const;
        void finishMove(bool apply);

        QSet<int> _sortableColumns;
        QSet<int> _nonResizableColumns;
        bool _isResizeEnabled{false};
        int _hoveredResizeColumn{-1};
        // 正在拖动的列与拖动开始时的鼠标位置、列宽
        int _resizingColumn{-1};
        int _resizeStartX{0};
        int _resizeStartWidth{0};
        int _sortColumn{-1};
        Qt::SortOrder _sortOrder{Qt::AscendingOrder};
        int _selectionColumn{-1};
        int _hoveredSortColumn{-1};
        int _pressedSortColumn{-1};
        QSet<int> _filterableColumns;
        QSet<int> _filteredColumns;
        int _hoveredFilterColumn{-1};
        int _pressedFilterColumn{-1};
        bool _isCheckboxPressed{false};
        bool _isMoveEnabled{false};
        QSet<int> _nonMovableColumns;
        int _movePressColumn{-1};
        QPoint _movePressPos;
        int _movingColumn{-1};
        int _moveSlot{-1};
};

#endif // SHADTABLEHEADER_H
