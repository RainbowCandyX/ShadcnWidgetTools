#include "ShadDataTable.h"

#include <QAbstractItemModel>
#include <QDate>
#include <QEvent>
#include <QHBoxLayout>
#include <QIODevice>
#include <QLineEdit>
#include <QPaintEvent>
#include <QPainter>
#include <QRectF>
#include <QSaveFile>
#include <QString>
#include <QStringConverter>
#include <QStringList>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariant>

#include "ShadButton.h"
#include "ShadDataTableFilterModel.h"
#include "ShadDataTableModel.h"
#include "ShadDataTablePrivate.h"
#include "ShadDropdownMenu.h"
#include "ShadInput.h"
#include "ShadLabel.h"
#include "ShadModelTexts.h"
#include "ShadPagination.h"
#include "ShadStyleHelper.h"
#include "ShadTable.h"
#include "ShadTheme.h"

namespace
{
    // 工具栏与分页栏扣除组件四周的焦点环边距
    constexpr int kBarPaddingY = 16 - ShadStyleHelper::kFocusRingWidth;
    // 筛选输入框最大宽度（含左右焦点环边距）
    constexpr int kFilterMaxWidth = 384 + 2 * ShadStyleHelper::kFocusRingWidth;
    // 已选择行数与分页之间的间距，扣除分页的焦点环边距
    constexpr int kPaginationSpacing = 16 - ShadStyleHelper::kFocusRingWidth;
    constexpr int kBorderWidth = 1;

    // 包裹表格的圆角边框
    class TableFrame : public QWidget
    {
        public:
            explicit TableFrame(QWidget* parent = nullptr)
                : QWidget(parent)
            {
                connect(shadTheme, &ShadTheme::themeChanged, this, [this]() { update(); });
            }

        protected:
            void paintEvent(QPaintEvent* event) override
            {
                Q_UNUSED(event);
                QPainter painter(this);
                ShadStyleHelper::strokeRoundedRect(&painter, QRectF(rect()), shadTheme->getRadius(ShadThemeType::Medium), shadTheme->getColor(ShadThemeType::Border));
            }
    };
} // namespace

ShadDataTable::ShadDataTable(QWidget* parent)
    : QWidget(parent), d_ptr(new ShadDataTablePrivate())
{
    Q_D(ShadDataTable);
    d->q_ptr = this;

    // 数据流：源模型 -> 排序筛选代理 -> 分页与附加列 -> ShadTable
    d->_proxyModel = new ShadDataTableFilterModel(this);
    d->_proxyModel->setFilterCaseSensitivity(Qt::CaseInsensitive);
    d->_proxyModel->setSortCaseSensitivity(Qt::CaseInsensitive);
    d->_tableModel = new ShadDataTableModel(this);
    d->_tableModel->setProxyModel(d->_proxyModel);
    d->_tableModel->setPage(0, d->_pageSize);
    d->_queryTimer = new QTimer(this);
    d->_queryTimer->setSingleShot(true);
    connect(d->_queryTimer, &QTimer::timeout, this, [d]() { d->emitQuery(); });

    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // 工具栏
    d->_toolbar = new QWidget(this);
    QHBoxLayout* toolbarLayout = new QHBoxLayout(d->_toolbar);
    toolbarLayout->setContentsMargins(0, kBarPaddingY, 0, kBarPaddingY);
    toolbarLayout->setSpacing(0);
    d->_filterInput = new ShadInput(d->_toolbar);
    d->_filterInput->setMaximumWidth(kFilterMaxWidth);
    d->_clearFiltersButton = new ShadButton(QString(), ShadButtonType::Ghost, d->_toolbar);
    d->_clearFiltersButton->setShadIcon(ShadIconType::X);
    d->_columnsButton = new ShadButton(QString(), ShadButtonType::Outline, d->_toolbar);
    d->_columnsButton->setShadIcon(ShadIconType::Columns3);
    d->_columnsMenu = new ShadDropdownMenu(this);
    toolbarLayout->addWidget(d->_filterInput, 1);
    toolbarLayout->addWidget(d->_clearFiltersButton);
    toolbarLayout->addStretch(0);
    toolbarLayout->addWidget(d->_columnsButton);
    mainLayout->addWidget(d->_toolbar);

    TableFrame* tableFrame = new TableFrame(this);
    d->_tableLayout = new QHBoxLayout(tableFrame);
    d->_tableLayout->setContentsMargins(kBorderWidth, kBorderWidth, kBorderWidth, kBorderWidth);
    d->_tableLayout->setSpacing(0);
    d->_table = new ShadTable(tableFrame);
    d->_table->setModel(d->_tableModel);
    d->_tableLayout->addWidget(d->_table);
    mainLayout->addWidget(tableFrame);

    // 分页栏
    QWidget* paginationBar = new QWidget(this);
    QHBoxLayout* paginationLayout = new QHBoxLayout(paginationBar);
    paginationLayout->setContentsMargins(0, kBarPaddingY, 0, kBarPaddingY);
    paginationLayout->setSpacing(kPaginationSpacing);
    d->_summaryLabel = new ShadLabel(paginationBar);
    d->_summaryLabel->setColorRole(ShadThemeType::MutedForeground);
    ShadStyleHelper::applyFont(d->_summaryLabel, 14, QFont::Normal);
    // 分页靠结束侧；没有已选择行数时分页占满整行，内容仍靠结束侧
    d->_pagination = new ShadPagination(paginationBar);
    d->_pagination->setAlignment(Qt::AlignRight);
    paginationLayout->addWidget(d->_summaryLabel, 1);
    paginationLayout->addWidget(d->_pagination);
    mainLayout->addWidget(paginationBar);

    connect(d->_filterInput, &QLineEdit::textChanged, this, [d](const QString& text)
    {
        d->_proxyModel->setFilterFixedString(text);
        d->handleFilterChanged();
    });
    connect(d->_clearFiltersButton, &ShadButton::clicked, this, &ShadDataTable::clearColumnFilters);
    connect(d->_columnsButton, &ShadButton::clicked, this, [d]() { d->showColumnsMenu(); });
    // 分页的页码从 1 开始，表格模型的页序号从 0 开始
    connect(d->_pagination, &ShadPagination::currentPageChanged, this, [d](int page) { d->changePage(page - 1); });
    d->connectTable(d->_table);
    connect(d->_tableModel, &ShadDataTableModel::pageStateChanged, this, [d]()
    {
        d->updatePagination();
        d->syncRowDetails();
    });
    connect(d->_tableModel, &ShadDataTableModel::selectionChanged, this, [this, d]()
    {
        d->updatePagination();
        Q_EMIT selectionChanged();
    });

    d->updateToolbar();
    // setSelectionSummaryFormat 会调用 updatePagination
    retranslate();
}

ShadDataTable::~ShadDataTable()
{
}

void ShadDataTable::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange)
    {
        retranslate();
    }
    QWidget::changeEvent(event);
}

void ShadDataTable::retranslate()
{
    Q_D(ShadDataTable);
    ShadInput* filterInput = d->_filterInput;
    ShadButton* columnsButton = d->_columnsButton;
    ShadButton* clearFiltersButton = d->_clearFiltersButton;
    ShadTable* table = d->_table;
    ShadStyleHelper::applyDefaultText(clearFiltersButton, "text", clearFiltersButton->text(), tr("清除筛选"), [clearFiltersButton](const QString& text) { clearFiltersButton->setText(text); });
    ShadStyleHelper::applyDefaultText(filterInput, "placeholderText", filterInput->placeholderText(), tr("筛选..."), [filterInput](const QString& text) { filterInput->setPlaceholderText(text); });
    ShadStyleHelper::applyDefaultText(columnsButton, "text", columnsButton->text(), tr("列"), [columnsButton](const QString& text) { columnsButton->setText(text); });
    ShadStyleHelper::applyDefaultText(table, "emptyText", table->getEmptyText(), tr("没有结果"), [table](const QString& text) { table->setEmptyText(text); });
    ShadStyleHelper::applyDefaultText(this, "selectionSummaryFormat", d->_summaryFormat, tr("已选择 %1 / %2 行"), [this](const QString& text) { setSelectionSummaryFormat(text); });
}

void ShadDataTable::setSourceModel(QAbstractItemModel* model)
{
    Q_D(ShadDataTable);
    d->collapseAllRows();
    clearColumnFilters();
    d->_sourceModel = model;
    d->_hiddenColumns.clear();
    d->_sortColumn = -1;
    d->_sortOrder = Qt::AscendingOrder;
    // 先恢复原始顺序再更换模型，-1 表示不排序
    d->_proxyModel->sort(-1);
    d->_proxyModel->setSourceModel(model);
    d->_tableModel->clearSelection();
    d->_tableModel->setPage(0, d->_pageSize);
    d->updateVisibleColumns();
    d->updatePagination();
}

QAbstractItemModel* ShadDataTable::getSourceModel() const
{
    Q_D(const ShadDataTable);
    return d->_sourceModel.data();
}

void ShadDataTable::setHeaderLabels(const QStringList& labels)
{
    Q_D(ShadDataTable);
    QAbstractItemModel* model = d->ensureSourceModel();
    const int columnCount = model->columnCount();
    ShadModelTexts::setHeaderLabels(model, labels);
    d->syncColumnCount(columnCount);
}

int ShadDataTable::addRow(const QStringList& texts)
{
    Q_D(ShadDataTable);
    QAbstractItemModel* model = d->ensureSourceModel();
    const int columnCount = model->columnCount();
    const int row = ShadModelTexts::insertRow(model, -1, texts);
    d->syncColumnCount(columnCount);
    return row;
}

void ShadDataTable::insertRow(int row, const QStringList& texts)
{
    Q_D(ShadDataTable);
    QAbstractItemModel* model = d->ensureSourceModel();
    const int columnCount = model->columnCount();
    ShadModelTexts::insertRow(model, row, texts);
    d->syncColumnCount(columnCount);
}

void ShadDataTable::removeRow(int row)
{
    Q_D(ShadDataTable);
    ShadModelTexts::removeRow(d->_sourceModel.data(), row);
}

void ShadDataTable::clearRows()
{
    Q_D(ShadDataTable);
    ShadModelTexts::clearRows(d->_sourceModel.data());
}

int ShadDataTable::getRowCount() const
{
    Q_D(const ShadDataTable);
    return ShadModelTexts::rowCount(d->_sourceModel.data());
}

int ShadDataTable::getColumnCount() const
{
    Q_D(const ShadDataTable);
    return ShadModelTexts::columnCount(d->_sourceModel.data());
}

void ShadDataTable::setItemText(int row, int column, const QString& text)
{
    Q_D(ShadDataTable);
    ShadModelTexts::setItemText(d->_sourceModel.data(), row, column, text);
}

QString ShadDataTable::getItemText(int row, int column) const
{
    Q_D(const ShadDataTable);
    return ShadModelTexts::itemText(d->_sourceModel.data(), row, column);
}

void ShadDataTable::setRowTexts(int row, const QStringList& texts)
{
    Q_D(ShadDataTable);
    ShadModelTexts::setRowTexts(d->_sourceModel.data(), row, texts);
}

QStringList ShadDataTable::getRowTexts(int row) const
{
    Q_D(const ShadDataTable);
    return ShadModelTexts::rowTexts(d->_sourceModel.data(), row);
}

void ShadDataTable::setFilterColumn(int column)
{
    Q_D(ShadDataTable);
    d->_filterColumn = column;
    d->_proxyModel->setFilterKeyColumn(column);
    d->updateToolbar();
}

int ShadDataTable::getFilterColumn() const
{
    Q_D(const ShadDataTable);
    return d->_filterColumn;
}

void ShadDataTable::setFilterPlaceholderText(const QString& text)
{
    Q_D(ShadDataTable);
    d->_filterInput->setPlaceholderText(text);
}

QString ShadDataTable::getFilterText() const
{
    Q_D(const ShadDataTable);
    return d->_filterInput->text();
}

void ShadDataTable::setColumnFilterType(int column, ShadTableType::FilterType type)
{
    Q_D(ShadDataTable);
    if (column < 0 || getColumnFilterType(column) == type)
    {
        return;
    }
    const bool wasActive = d->_columnFilters.take(column).isActive();
    if (type != ShadTableType::NoFilter)
    {
        ShadDataTableFilter filter;
        filter.type = type;
        d->_columnFilters.insert(column, filter);
    }
    if (wasActive)
    {
        d->applyColumnFilters();
    }
    d->updateTableColumns();
}

ShadTableType::FilterType ShadDataTable::getColumnFilterType(int column) const
{
    Q_D(const ShadDataTable);
    return d->_columnFilters.value(column).type;
}

void ShadDataTable::setColumnFilterText(int column, const QString& text)
{
    Q_D(ShadDataTable);
    if (getColumnFilterType(column) != ShadTableType::TextFilter || getColumnFilterText(column) == text)
    {
        return;
    }
    d->_columnFilters[column].text = text;
    d->applyColumnFilters();
}

QString ShadDataTable::getColumnFilterText(int column) const
{
    Q_D(const ShadDataTable);
    return d->_columnFilters.value(column).text;
}

void ShadDataTable::setColumnFilterValues(int column, const QStringList& values)
{
    Q_D(ShadDataTable);
    if (getColumnFilterType(column) != ShadTableType::SelectFilter || getColumnFilterValues(column) == values)
    {
        return;
    }
    d->_columnFilters[column].values = values;
    d->applyColumnFilters();
}

QStringList ShadDataTable::getColumnFilterValues(int column) const
{
    Q_D(const ShadDataTable);
    return d->_columnFilters.value(column).values;
}

void ShadDataTable::setColumnFilterRange(int column, const QVariant& minimum, const QVariant& maximum)
{
    Q_D(ShadDataTable);
    const ShadTableType::FilterType type = getColumnFilterType(column);
    if (type != ShadTableType::NumberFilter && type != ShadTableType::DateFilter)
    {
        return;
    }
    // 无法转换的值视为不限制
    const auto toBound = [type](const QVariant& value) -> QVariant
    {
        if (type == ShadTableType::DateFilter)
        {
            const QDate date = ShadDataTableFilterModel::toDate(value);
            return date.isValid() ? QVariant(date) : QVariant();
        }
        bool isNumber = false;
        const double number = value.toDouble(&isNumber);
        return isNumber ? QVariant(number) : QVariant();
    };
    ShadDataTableFilter& filter = d->_columnFilters[column];
    const QVariant newMinimum = toBound(minimum);
    const QVariant newMaximum = toBound(maximum);
    if (filter.minimum == newMinimum && filter.maximum == newMaximum)
    {
        return;
    }
    filter.minimum = newMinimum;
    filter.maximum = newMaximum;
    d->applyColumnFilters();
}

QVariant ShadDataTable::getColumnFilterMinimum(int column) const
{
    Q_D(const ShadDataTable);
    return d->_columnFilters.value(column).minimum;
}

QVariant ShadDataTable::getColumnFilterMaximum(int column) const
{
    Q_D(const ShadDataTable);
    return d->_columnFilters.value(column).maximum;
}

void ShadDataTable::setColumnFilterOptions(int column, const QStringList& options)
{
    Q_D(ShadDataTable);
    if (options.isEmpty())
    {
        d->_filterOptions.remove(column);
    }
    else
    {
        d->_filterOptions.insert(column, options);
    }
}

void ShadDataTable::clearColumnFilters()
{
    Q_D(ShadDataTable);
    if (!d->hasActiveColumnFilter())
    {
        return;
    }
    for (ShadDataTableFilter& filter : d->_columnFilters)
    {
        const ShadTableType::FilterType type = filter.type;
        filter = ShadDataTableFilter();
        filter.type = type;
    }
    d->applyColumnFilters();
}

QString ShadDataTable::toCsv(ShadTableType::ExportScope scope) const
{
    Q_D(const ShadDataTable);
    QString text;
    QTextStream stream(&text, QIODevice::WriteOnly);
    d->writeCsv(stream, scope);
    stream.flush();
    return text;
}

bool ShadDataTable::exportCsv(const QString& filePath, ShadTableType::ExportScope scope) const
{
    Q_D(const ShadDataTable);
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly))
    {
        return false;
    }
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream.setGenerateByteOrderMark(true);
    d->writeCsv(stream, scope);
    stream.flush();
    return stream.status() == QTextStream::Ok && file.commit();
}

void ShadDataTable::setColumnSortable(int column, bool sortable)
{
    Q_D(ShadDataTable);
    if (sortable)
    {
        d->_sortableColumns.insert(column);
    }
    else
    {
        d->_sortableColumns.remove(column);
    }
    d->updateTableColumns();
}

void ShadDataTable::setSortRole(int role)
{
    Q_D(ShadDataTable);
    d->_proxyModel->setSortRole(role);
}

int ShadDataTable::getSortColumn() const
{
    Q_D(const ShadDataTable);
    return d->_sortColumn;
}

Qt::SortOrder ShadDataTable::getSortOrder() const
{
    Q_D(const ShadDataTable);
    return d->_sortOrder;
}

void ShadDataTable::setColumnPinned(int column, ShadTableType::PinSide side)
{
    Q_D(ShadDataTable);
    if (column < 0 || getColumnPinned(column) == side)
    {
        return;
    }
    if (side == ShadTableType::NotPinned)
    {
        d->_pinnedColumns.remove(column);
    }
    else
    {
        d->_pinnedColumns.insert(column, side);
    }
    d->updateVisibleColumns();
}

ShadTableType::PinSide ShadDataTable::getColumnPinned(int column) const
{
    Q_D(const ShadDataTable);
    return d->_pinnedColumns.value(column, ShadTableType::NotPinned);
}

void ShadDataTable::setColumnHideable(int column, bool hideable)
{
    Q_D(ShadDataTable);
    if (hideable)
    {
        d->_hideableColumns.insert(column);
    }
    else
    {
        d->_hideableColumns.remove(column);
    }
    d->updateToolbar();
}

void ShadDataTable::setColumnVisible(int column, bool visible)
{
    Q_D(ShadDataTable);
    if (visible == !d->_hiddenColumns.contains(column))
    {
        return;
    }
    if (visible)
    {
        d->_hiddenColumns.remove(column);
    }
    else
    {
        d->_hiddenColumns.insert(column);
    }
    d->updateVisibleColumns();
}

bool ShadDataTable::isColumnVisible(int column) const
{
    Q_D(const ShadDataTable);
    return !d->_hiddenColumns.contains(column);
}

void ShadDataTable::setColumnFixedWidth(int column, int width)
{
    Q_D(ShadDataTable);
    if (width < 0)
    {
        d->_fixedWidths.remove(column);
    }
    else
    {
        d->_fixedWidths.insert(column, width);
    }
    d->updateTableColumns();
}

void ShadDataTable::setColumnImage(int column, const QSize& size, ShadTableType::ImageShape shape)
{
    Q_D(ShadDataTable);
    if (column < 0 || size.isEmpty())
    {
        return;
    }
    ShadDataTablePrivate::ImageColumn image;
    image.size = size;
    image.shape = shape;
    d->_imageColumns.insert(column, image);
    d->updateTableColumns();
}

void ShadDataTable::clearColumnImage(int column)
{
    Q_D(ShadDataTable);
    if (d->_imageColumns.remove(column) == 0)
    {
        return;
    }
    d->updateTableColumns();
}

void ShadDataTable::setColumnsResizable(bool resizable)
{
    Q_D(ShadDataTable);
    const QList<ShadTable*> tables = d->tables();
    for (ShadTable* table : tables)
    {
        table->setColumnsResizable(resizable);
    }
}

bool ShadDataTable::isColumnsResizable() const
{
    Q_D(const ShadDataTable);
    return d->_table->isColumnsResizable();
}

void ShadDataTable::setTextSelectable(bool selectable)
{
    Q_D(ShadDataTable);
    const QList<ShadTable*> tables = d->tables();
    for (ShadTable* table : tables)
    {
        table->setTextSelectable(selectable);
    }
}

bool ShadDataTable::isTextSelectable() const
{
    Q_D(const ShadDataTable);
    return d->_table->isTextSelectable();
}

QString ShadDataTable::selectedText() const
{
    Q_D(const ShadDataTable);
    return d->_table->selectedText();
}

void ShadDataTable::copySelection()
{
    Q_D(ShadDataTable);
    d->_table->copySelection();
}

void ShadDataTable::setColumnUserWidth(int column, int width)
{
    Q_D(ShadDataTable);
    if (column < 0)
    {
        return;
    }
    if (width < 0)
    {
        d->_userWidths.remove(column);
    }
    else
    {
        d->_userWidths.insert(column, width);
    }
    d->updateTableColumns();
}

int ShadDataTable::getColumnUserWidth(int column) const
{
    Q_D(const ShadDataTable);
    return d->_userWidths.value(column, -1);
}

void ShadDataTable::resetColumnWidths()
{
    Q_D(ShadDataTable);
    d->_userWidths.clear();
    const QList<ShadTable*> tables = d->tables();
    for (ShadTable* table : tables)
    {
        table->resetColumnWidths();
    }
}

void ShadDataTable::setSelectionEnabled(bool enabled)
{
    Q_D(ShadDataTable);
    d->_tableModel->setSelectionEnabled(enabled);
    d->updateTableColumns();
    d->updatePagination();
}

bool ShadDataTable::isSelectionEnabled() const
{
    Q_D(const ShadDataTable);
    return d->_tableModel->selectionColumn() >= 0;
}

QList<int> ShadDataTable::getSelectedRows() const
{
    Q_D(const ShadDataTable);
    return d->_tableModel->getSelectedSourceRows();
}

void ShadDataTable::clearSelection()
{
    Q_D(ShadDataTable);
    d->_tableModel->clearSelection();
}

void ShadDataTable::setRowActionMenu(ShadDropdownMenu* menu)
{
    Q_D(ShadDataTable);
    d->_rowActionMenu = menu;
    d->_tableModel->setActionEnabled(menu != nullptr);
    d->updateTableColumns();
}

int ShadDataTable::getActionRow() const
{
    Q_D(const ShadDataTable);
    return d->_actionRow;
}

void ShadDataTable::setRowDetailFactory(const std::function<QWidget*(int row)>& factory)
{
    Q_D(ShadDataTable);
    d->collapseAllRows();
    d->_rowDetailFactory = factory;
    d->_tableModel->setExpandEnabled(static_cast<bool>(factory));
    d->updateTableColumns();
}

void ShadDataTable::setRowExpanded(int row, bool expanded)
{
    Q_D(ShadDataTable);
    d->setRowExpanded(row, expanded);
}

bool ShadDataTable::isRowExpanded(int row) const
{
    Q_D(const ShadDataTable);
    return d->isRowExpanded(row);
}

void ShadDataTable::collapseAllRows()
{
    Q_D(ShadDataTable);
    d->collapseAllRows();
}

void ShadDataTable::setManualPagination(bool manual)
{
    Q_D(ShadDataTable);
    if (isManualPagination() == manual)
    {
        return;
    }
    d->_queryTimer->stop();
    d->_tableModel->setManualPagination(manual);
    d->_proxyModel->setFilteringEnabled(!manual);
    d->_proxyModel->sort(manual ? -1 : d->_sortColumn, d->_sortOrder);
}

bool ShadDataTable::isManualPagination() const
{
    Q_D(const ShadDataTable);
    return d->_tableModel->isManualPagination();
}

void ShadDataTable::setTotalRowCount(int count)
{
    Q_D(ShadDataTable);
    const int previousIndex = getPageIndex();
    d->_tableModel->setTotalRowCount(count);
    if (getPageIndex() != previousIndex)
    {
        d->_queryTimer->start(0);
    }
}

int ShadDataTable::getTotalRowCount() const
{
    Q_D(const ShadDataTable);
    return d->_tableModel->getTotalRowCount();
}

void ShadDataTable::setPageSize(int pageSize)
{
    Q_D(ShadDataTable);
    const int previousSize = d->_pageSize;
    const int previousIndex = getPageIndex();
    d->_pageSize = qMax(1, pageSize);
    d->_tableModel->setPage(0, d->_pageSize);
    if (d->_pageSize != previousSize || previousIndex != 0)
    {
        d->emitQuery();
    }
}

int ShadDataTable::getPageSize() const
{
    Q_D(const ShadDataTable);
    return d->_pageSize;
}

void ShadDataTable::setPageIndex(int pageIndex)
{
    Q_D(ShadDataTable);
    d->changePage(pageIndex);
}

int ShadDataTable::getPageIndex() const
{
    Q_D(const ShadDataTable);
    return d->_tableModel->getPageIndex();
}

int ShadDataTable::getPageCount() const
{
    Q_D(const ShadDataTable);
    return d->_tableModel->getPageCount();
}

void ShadDataTable::setEmptyText(const QString& text)
{
    Q_D(ShadDataTable);
    d->_table->setEmptyText(text);
}

void ShadDataTable::setColumnsButtonText(const QString& text)
{
    Q_D(ShadDataTable);
    d->_columnsButton->setText(text);
}

void ShadDataTable::setPaginationTexts(const QString& previousText, const QString& nextText)
{
    Q_D(ShadDataTable);
    d->_pagination->setPreviousText(previousText);
    d->_pagination->setNextText(nextText);
}

void ShadDataTable::setSelectionSummaryFormat(const QString& format)
{
    Q_D(ShadDataTable);
    d->_summaryFormat = format;
    d->updatePagination();
}

ShadTable* ShadDataTable::getTable() const
{
    Q_D(const ShadDataTable);
    return d->_table;
}

ShadPagination* ShadDataTable::getPagination() const
{
    Q_D(const ShadDataTable);
    return d->_pagination;
}
