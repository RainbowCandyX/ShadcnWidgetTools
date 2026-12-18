#ifndef SHADTABLE_H
#define SHADTABLE_H

#include <QItemSelectionModel>
#include <QModelIndex>
#include <QRect>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTableView>
#include <QtCore/qnamespace.h>

#include "ShadDef.h"
#include "ShadProperty.h"

class QAbstractItemModel;
class QContextMenuEvent;
class QEvent;
class QKeyEvent;
class QMouseEvent;
class QObject;
class QPaintEvent;
class QResizeEvent;

// 表格，对应 shadcn Table：接受任意 QAbstractItemModel，只负责外观
// 表头 h-10 px-2 font-medium，单元格 p-2，每行 border-b，悬停 bg-muted/50；对齐读取 TextAlignmentRole，字重等读取 FontRole
// 列宽按内容计算，宽度有剩余时按比例铺满（对应 w-full 的自动表格布局），内容超宽时横向滚动
// 默认开启自动高度：高度随行数撑开、不在表格内部纵向滚动，由外层页面滚动
// 图片列（setColumnImage）：Qt::DecorationRole 的 QPixmap / QImage / QIcon 按 object-cover 显示为圆角矩形或圆形，有文字时显示在图片右侧
// 所有行等高：默认按单元格内容自动计算（普通行 36，有行操作列时 48，图片列为图片高度加 16，有说明文字时至少 56）
class ShadTablePrivate;

class SHADCN_EXPORT ShadTable : public QTableView
{
    Q_OBJECT
    SHAD_Q_CREATE(ShadTable)
    Q_PROPERTY(bool autoHeight READ isAutoHeight WRITE setAutoHeight)
    Q_PROPERTY(QString caption READ getCaption WRITE setCaption)
    Q_PROPERTY(QString emptyText READ getEmptyText WRITE setEmptyText)
    Q_PROPERTY(int defaultRowHeight READ getDefaultRowHeight WRITE setDefaultRowHeight)
    Q_PROPERTY(bool textSelectable READ isTextSelectable WRITE setTextSelectable)
    Q_PROPERTY(bool editable READ isEditable WRITE setEditable)
    Q_PROPERTY(bool columnsMovable READ isColumnsMovable WRITE setColumnsMovable)
    Q_PROPERTY(bool rowHeaderVisible READ isRowHeaderVisible WRITE setRowHeaderVisible)
    Q_PROPERTY(bool rowDragEnabled READ isRowDragEnabled WRITE setRowDragEnabled)

    public:
        // 单元格第二行说明文字的数据角色（QString）：有内容时文字下方显示一行 muted-foreground 色的说明，例如头像列中姓名下方的邮箱
        static constexpr int DescriptionRole = Qt::UserRole + 0x201;

        explicit ShadTable(QWidget* parent = nullptr);
        ~ShadTable() override;

        void setModel(QAbstractItemModel* model) override;

        // 按行列读写文字：没有模型时自动创建 QStandardItemModel，模型只读时不处理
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

        // 固定列宽（对应 w-[100px]），不参与剩余宽度分配；width 小于 0 时取消
        void setColumnFixedWidth(int column, int width);

        // 表尾一个单元格，对应 TableFooter：bg-muted/50 border-t font-medium；span 为跨越的列数（对应 colSpan）
        void setFooterText(int column, const QString& text, Qt::Alignment alignment = Qt::AlignLeft | Qt::AlignVCenter, int span = 1);
        void clearFooter();

        // 表格下方的说明文字，对应 TableCaption：mt-4 text-sm text-muted-foreground，水平居中
        void setCaption(const QString& caption);
        QString getCaption() const;

        // 没有数据时在表体居中显示的文字（对应 h-24 text-center 的 "No results." 行），默认为空不显示
        void setEmptyText(const QString& text);
        QString getEmptyText() const;

        // 自动高度，默认开启；关闭后表格内部纵向滚动，表尾与说明文字跟在最后一行之后，只在内容不超过可视高度时可见
        void setAutoHeight(bool autoHeight);
        bool isAutoHeight() const;

        // 行选择列：该列显示复选框（读写模型的 Qt::CheckStateRole），点击单元格切换；表头显示全选复选框（支持半选）；勾选的行为 bg-muted
        void setSelectionColumn(int column);
        int getSelectionColumn() const;

        // 行操作列：该列每行显示 more-horizontal 图标按钮，点击时发出 actionRequested；设置后行高为 48px
        void setActionColumn(int column);
        int getActionColumn() const;

        // 可排序列：表头显示 ghost 按钮与排序图标，点击时发出 sortRequested，实际排序由调用方完成
        void setColumnSortable(int column, bool sortable);
        // 表头排序图标的状态，column 为 -1 时都显示未排序图标
        void setSortIndicator(int column, Qt::SortOrder order);

        // 图片列：图片尺寸与形状按列设置，同一表格中可以有多个不同尺寸的图片列；没有图片的单元格显示占位块
        void setColumnImage(int column, const QSize& size, ShadTableType::ImageShape shape = ShadTableType::Rounded);
        void clearColumnImage(int column);

        // 统一行高，-1（默认）为按内容自动计算；函数名避开 QTableView::setRowHeight(int row, int height)
        void setDefaultRowHeight(int height);
        int getDefaultRowHeight() const;

        // 拖动表头列的结束边缘调整列宽，双击边缘恢复自动宽度，默认开启；行选择列、行操作列与固定宽度的列不能拖动
        // 拖动过的列保持该宽度，其余列仍按内容计算并分配剩余宽度；所有列都拖动过时剩余宽度留在右侧
        void setColumnsResizable(bool resizable);
        bool isColumnsResizable() const;
        // 拖动后的列宽，可用于保存与恢复；width 小于 0 时恢复自动宽度（不发出 columnResized）
        void setColumnUserWidth(int column, int width);
        int getColumnUserWidth(int column) const;
        // 全部恢复自动宽度
        void resetColumnWidths();

        // 拖动选中单元格范围，Ctrl+C 或右键菜单复制，默认关闭
        void setTextSelectable(bool selectable);
        bool isTextSelectable() const;
        // 同一行的单元格用制表符分隔，行之间换行；不含行选择列与行操作列
        QString selectedText() const;

        // 单元格编辑：双击编辑，要求单元格带 Qt::ItemIsEditable；默认关闭
        void setEditable(bool editable);
        bool isEditable() const;

        // 拖动表头换列，默认关闭
        void setColumnsMovable(bool movable);
        bool isColumnsMovable() const;

        // 行表头：显示模型的纵向表头文字，默认不显示
        void setRowHeaderVisible(bool visible);
        bool isRowHeaderVisible() const;

        // 拖动行调整顺序，默认关闭；要求模型实现 moveRows 或为 QStandardItemModel，开启 textSelectable 时不生效
        void setRowDragEnabled(bool enabled);
        bool isRowDragEnabled() const;

        QSize sizeHint() const override;
        QSize minimumSizeHint() const override;

    public Q_SLOTS:
        void copySelection();

    Q_SIGNALS:
        void sortRequested(int column);
        // row 为视图中的行号，buttonRect 为按钮的屏幕坐标区域，可直接传给 ShadDropdownMenu::popup
        void actionRequested(int row, const QRect& buttonRect);
        // 用户拖动结束或双击恢复时发出，恢复自动宽度时 width 为 -1
        void columnResized(int column, int width);
        // 拖动行调整顺序后发出
        void rowMoved(int from, int to);

    protected:
        QItemSelectionModel::SelectionFlags selectionCommand(const QModelIndex& index, const QEvent* event = nullptr) const override;
        bool eventFilter(QObject* watched, QEvent* event) override;
        void keyPressEvent(QKeyEvent* event) override;
        void contextMenuEvent(QContextMenuEvent* event) override;
        bool viewportEvent(QEvent* event) override;
        void mousePressEvent(QMouseEvent* event) override;
        void mouseMoveEvent(QMouseEvent* event) override;
        void mouseReleaseEvent(QMouseEvent* event) override;
        void mouseDoubleClickEvent(QMouseEvent* event) override;
        void resizeEvent(QResizeEvent* event) override;
        void paintEvent(QPaintEvent* event) override;
};

#endif // SHADTABLE_H
