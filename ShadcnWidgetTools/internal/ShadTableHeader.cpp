#include "ShadTableHeader.h"

#include <QAbstractItemModel>
#include <QApplication>
#include <QColor>
#include <QEvent>
#include <QList>
#include <QModelIndex>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPoint>
#include <QRect>
#include <QRectF>
#include <QSet>
#include <QVariant>
#include <QtGlobal>

#include <utility>

#include "ShadIcon.h"
#include "ShadIconType.h"
#include "ShadStyleHelper.h"
#include "ShadTheme.h"

namespace
{
    // 可排序列的 ghost 按钮
    constexpr int kButtonHeight = 36;
    constexpr int kButtonPaddingX = 12;
    constexpr int kIconGap = 8;
    constexpr int kIconSize = 16;
    constexpr int kCheckboxSize = 16;
    constexpr int kFilterButtonSize = 24;
    constexpr int kFilterButtonGap = 4;
    constexpr int kFilterIconSize = 14;
    // 拖动把手：列结束边缘左右各 4px；悬停与拖动时显示的竖条宽 2px
    constexpr int kResizeHandleHalfWidth = 4;
    constexpr int kResizeBarWidth = 2;
} // namespace

ShadTableHeader::ShadTableHeader(QWidget* parent)
    : QHeaderView(Qt::Horizontal, parent)
{
    // 列宽由 ShadTable 计算，点击由本类自行处理（只响应排序按钮与全选复选框）
    setSectionsClickable(false);
    setSectionsMovable(false);
    setHighlightSections(false);
    setSectionResizeMode(QHeaderView::Fixed);
    setMinimumSectionSize(0);
    setMouseTracking(true);
    viewport()->setMouseTracking(true);
    viewport()->setAutoFillBackground(false);
    ShadStyleHelper::applyFont(this, 14, QFont::Medium);
    connect(this, &QHeaderView::sortIndicatorChanged, this, [this]() { viewport()->update(); });
    connect(shadTheme, &ShadTheme::themeChanged, this, [this]() { viewport()->update(); });
}

ShadTableHeader::~ShadTableHeader()
{
}

void ShadTableHeader::setColumnSortable(int column, bool sortable)
{
    if (sortable)
    {
        _sortableColumns.insert(column);
    }
    else
    {
        _sortableColumns.remove(column);
    }
    viewport()->update();
}

bool ShadTableHeader::isColumnSortable(int column) const
{
    return _sortableColumns.contains(column);
}

void ShadTableHeader::setSortState(int column, Qt::SortOrder order)
{
    _sortColumn = column;
    _sortOrder = order;
    viewport()->update();
}

void ShadTableHeader::setSelectionColumn(int column)
{
    _selectionColumn = column;
    viewport()->update();
}

void ShadTableHeader::setFilterColumns(const QSet<int>& filterable, const QSet<int>& filtered)
{
    _filterableColumns = filterable;
    _filteredColumns = filtered;
    viewport()->update();
}

int ShadTableHeader::contentWidth(int column) const
{
    if (column == _selectionColumn)
    {
        // 复选框单元格没有结束侧内边距
        return kCellPaddingX + kCheckboxSize;
    }
    const int textWidth = ShadStyleHelper::textWidth(font(), headerText(column));
    const int filterWidth = _filterableColumns.contains(column) ? kFilterButtonGap + kFilterButtonSize : 0;
    if (isColumnSortable(column))
    {
        return 2 * kCellPaddingX + 2 * kButtonPaddingX + textWidth + kIconGap + kIconSize + filterWidth;
    }
    return 2 * kCellPaddingX + textWidth + filterWidth;
}

Qt::CheckState ShadTableHeader::selectionState() const
{
    const QAbstractItemModel* headerModel = model();
    if (headerModel == nullptr || _selectionColumn < 0)
    {
        return Qt::Unchecked;
    }
    const int rowCount = headerModel->rowCount();
    int checkedCount = 0;
    for (int row = 0; row < rowCount; ++row)
    {
        if (headerModel->index(row, _selectionColumn).data(Qt::CheckStateRole).toInt() == Qt::Checked)
        {
            ++checkedCount;
        }
    }
    if (checkedCount == 0)
    {
        return Qt::Unchecked;
    }
    return checkedCount == rowCount ? Qt::Checked : Qt::PartiallyChecked;
}

void ShadTableHeader::setResizeEnabled(bool enabled)
{
    if (_isResizeEnabled == enabled)
    {
        return;
    }
    _isResizeEnabled = enabled;
    _resizingColumn = -1;
    setHoveredResizeColumn(-1);
}

bool ShadTableHeader::isResizeEnabled() const
{
    return _isResizeEnabled;
}

void ShadTableHeader::setNonResizableColumns(const QSet<int>& columns)
{
    _nonResizableColumns = columns;
}

int ShadTableHeader::sortStateColumn() const
{
    return isSortIndicatorShown() ? sortIndicatorSection() : _sortColumn;
}

Qt::SortOrder ShadTableHeader::sortStateOrder() const
{
    return isSortIndicatorShown() ? sortIndicatorOrder() : _sortOrder;
}

void ShadTableHeader::setMoveEnabled(bool enabled)
{
    if (_isMoveEnabled == enabled)
    {
        return;
    }
    _isMoveEnabled = enabled;
    finishMove(false);
}

bool ShadTableHeader::isMoveEnabled() const
{
    return _isMoveEnabled;
}

void ShadTableHeader::setNonMovableColumns(const QSet<int>& columns)
{
    _nonMovableColumns = columns;
}

QSize ShadTableHeader::sizeHint() const
{
    return QSize(QHeaderView::sizeHint().width(), kHeaderHeight);
}

void ShadTableHeader::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    // 不调用 QHeaderView::paintEvent，避免绘制原生样式的表头背景
    QPainter painter(viewport());
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    if (_movingColumn >= 0 && _movingColumn < count())
    {
        painter.fillRect(sectionRect(_movingColumn), ShadStyleHelper::withAlpha(shadTheme->getColor(ShadThemeType::Muted), 0.5));
    }
    for (int visualIndex = 0; visualIndex < count(); ++visualIndex)
    {
        const int column = logicalIndex(visualIndex);
        if (!isSectionHidden(column))
        {
            paintSection(&painter, sectionRect(column), column);
        }
    }
    // 对应 TableHeader 的下边框
    painter.fillRect(QRect(0, viewport()->height() - 1, viewport()->width(), 1), shadTheme->getColor(ShadThemeType::Border));
    // 拖动把手的竖条：悬停为 border 色，拖动中为 primary 色
    const int barColumn = _resizingColumn >= 0 ? _resizingColumn : _hoveredResizeColumn;
    if (barColumn >= 0 && barColumn < count() && !isSectionHidden(barColumn))
    {
        const QColor barColor = shadTheme->getColor(_resizingColumn >= 0 ? ShadThemeType::Primary : ShadThemeType::Border);
        painter.fillRect(QRect(resizeEdge(barColumn) - kResizeBarWidth / 2, 0, kResizeBarWidth, viewport()->height()), barColor);
    }
    if (_movingColumn >= 0 && _moveSlot >= 0)
    {
        const int edge = qBound(kResizeBarWidth / 2, moveSlotEdge(_moveSlot), qMax(kResizeBarWidth / 2, viewport()->width() - kResizeBarWidth / 2));
        painter.fillRect(QRect(edge - kResizeBarWidth / 2, 0, kResizeBarWidth, viewport()->height()), shadTheme->getColor(ShadThemeType::Primary));
    }
}

void ShadTableHeader::paintSection(QPainter* painter, const QRect& rect, int logicalIndex) const
{
    using namespace ShadStyleHelper;
    if (logicalIndex == _selectionColumn)
    {
        drawCheckbox(painter, QRectF(checkboxRect()), selectionState());
        return;
    }
    const bool isFilterable = _filterableColumns.contains(logicalIndex);
    if (isFilterable)
    {
        const QRect filterRect = filterButtonRect(logicalIndex);
        const bool isFiltered = _filteredColumns.contains(logicalIndex);
        if (logicalIndex == _hoveredFilterColumn || isFiltered)
        {
            fillRoundedRect(painter, QRectF(filterRect), shadTheme->getRadius(ShadThemeType::Small), shadTheme->getColor(ShadThemeType::Accent));
        }
        ShadIcon::paint(painter, QRectF(filterRect), ShadIconType::Funnel, shadTheme->getColor(isFiltered ? ShadThemeType::Primary : ShadThemeType::MutedForeground), kFilterIconSize);
    }
    const QString text = headerText(logicalIndex);
    painter->setFont(font());
    if (!isColumnSortable(logicalIndex))
    {
        QRect logicalTextRect = rect.adjusted(kCellPaddingX, 0, -kCellPaddingX, 0);
        if (isFilterable)
        {
            const bool isEnd = logicalAlignment(layoutDirection(), headerAlignment(logicalIndex)).testFlag(Qt::AlignRight);
            const int filterWidth = kFilterButtonGap + kFilterButtonSize;
            logicalTextRect.adjust(isEnd ? filterWidth : 0, 0, isEnd ? 0 : -filterWidth, 0);
        }
        const QRect textRect = ShadStyleHelper::visualRect(layoutDirection(), rect, logicalTextRect);
        painter->setPen(shadTheme->getColor(ShadThemeType::Foreground));
        painter->drawText(textRect, visualAlignment(layoutDirection(), headerAlignment(logicalIndex)), elideText(font(), text, textRect.width()));
        return;
    }
    // ghost 按钮
    const QRect buttonRect = sortButtonRect(logicalIndex);
    const bool isHovered = logicalIndex == _hoveredSortColumn;
    if (isHovered)
    {
        const QColor accent = shadTheme->getColor(ShadThemeType::Accent);
        fillRoundedRect(painter, QRectF(buttonRect), shadTheme->getRadius(ShadThemeType::Medium), shadTheme->isDark() ? withAlpha(accent, 0.5) : accent);
    }
    const QColor color = shadTheme->getColor(isHovered ? ShadThemeType::AccentForeground : ShadThemeType::Foreground);
    // 文字在起始侧、排序图标在结束侧，按 LTR 计算后在按钮内镜像
    // QHeaderView 自身有 visualRect(QModelIndex) 成员会遮蔽 using namespace，这里必须写全限定名
    const Qt::LayoutDirection direction = layoutDirection();
    const int textWidth = ShadStyleHelper::textWidth(font(), text);
    const QRect textRect(buttonRect.left() + kButtonPaddingX, buttonRect.top(), textWidth, buttonRect.height());
    painter->setPen(color);
    painter->drawText(ShadStyleHelper::visualRect(direction, buttonRect, textRect), Qt::AlignCenter, text);
    // 未排序显示 arrow-up-down，升序 arrow-up，降序 arrow-down
    ShadIconType::IconName icon = ShadIconType::ArrowUpDown;
    if (logicalIndex == sortStateColumn())
    {
        icon = sortStateOrder() == Qt::AscendingOrder ? ShadIconType::ArrowUp : ShadIconType::ArrowDown;
    }
    const QRectF iconRect(textRect.right() + 1 + kIconGap, buttonRect.top() + (buttonRect.height() - kIconSize) / 2.0, kIconSize, kIconSize);
    ShadIcon::paint(painter, ShadStyleHelper::visualRect(direction, QRectF(buttonRect), iconRect), icon, color, kIconSize);
}

void ShadTableHeader::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint pos = event->position().toPoint();
    if (_resizingColumn >= 0)
    {
        // 向结束方向拖动变宽，RTL 时结束方向为左侧
        const int delta = isRightToLeft() ? _resizeStartX - pos.x() : pos.x() - _resizeStartX;
        Q_EMIT columnResizing(_resizingColumn, qMax(kMinimumResizeWidth, _resizeStartWidth + delta));
        event->accept();
        return;
    }
    if (_movingColumn >= 0)
    {
        _moveSlot = moveSlotAt(pos);
        viewport()->update();
        event->accept();
        return;
    }
    if (_movePressColumn >= 0 && event->buttons().testFlag(Qt::LeftButton) && (pos - _movePressPos).manhattanLength() >= QApplication::startDragDistance())
    {
        _movingColumn = _movePressColumn;
        _moveSlot = moveSlotAt(pos);
        _pressedSortColumn = -1;
        _pressedFilterColumn = -1;
        setHoveredSortColumn(-1);
        setHoveredFilterColumn(-1);
        setHoveredResizeColumn(-1);
        viewport()->setCursor(Qt::ClosedHandCursor);
        viewport()->update();
        event->accept();
        return;
    }
    const int resizeColumn = resizeHandleAt(pos);
    setHoveredResizeColumn(resizeColumn);
    if (resizeColumn >= 0)
    {
        setHoveredSortColumn(-1);
        setHoveredFilterColumn(-1);
        viewport()->setCursor(Qt::SplitHCursor);
        event->accept();
        return;
    }
    setHoveredFilterColumn(filterColumnAt(pos));
    if (_hoveredFilterColumn >= 0)
    {
        setHoveredSortColumn(-1);
        viewport()->setCursor(Qt::PointingHandCursor);
        event->accept();
        return;
    }
    int hoveredColumn = -1;
    for (const int column : std::as_const(_sortableColumns))
    {
        if (column < count() && !isSectionHidden(column) && sortButtonRect(column).contains(pos))
        {
            hoveredColumn = column;
            break;
        }
    }
    setHoveredSortColumn(hoveredColumn);
    const bool isOverCheckbox = _selectionColumn >= 0 && checkboxRect().contains(pos);
    viewport()->setCursor(hoveredColumn >= 0 || isOverCheckbox ? Qt::PointingHandCursor : Qt::ArrowCursor);
    event->accept();
}

void ShadTableHeader::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && _hoveredResizeColumn >= 0)
    {
        // 按下拖动把手：记录起始位置与列宽，拖动中按差值计算新宽度
        _resizingColumn = _hoveredResizeColumn;
        _resizeStartX = event->position().toPoint().x();
        _resizeStartWidth = sectionSize(_resizingColumn);
        _pressedSortColumn = -1;
        _pressedFilterColumn = -1;
        _isCheckboxPressed = false;
        viewport()->update();
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton)
    {
        const QPoint pos = event->position().toPoint();
        _pressedSortColumn = _hoveredSortColumn;
        _pressedFilterColumn = filterColumnAt(pos);
        _isCheckboxPressed = _selectionColumn >= 0 && checkboxRect().contains(pos);
        const int column = logicalIndexAt(pos);
        const bool isMovable = _isMoveEnabled && !_isCheckboxPressed && column >= 0 && !_nonMovableColumns.contains(column);
        _movePressColumn = isMovable ? column : -1;
        _movePressPos = pos;
    }
    event->accept();
}

void ShadTableHeader::mouseReleaseEvent(QMouseEvent* event)
{
    const QPoint pos = event->position().toPoint();
    if (event->button() == Qt::LeftButton && _resizingColumn >= 0)
    {
        const int column = _resizingColumn;
        _resizingColumn = -1;
        setHoveredResizeColumn(resizeHandleAt(pos));
        viewport()->setCursor(_hoveredResizeColumn >= 0 ? Qt::SplitHCursor : Qt::ArrowCursor);
        viewport()->update();
        Q_EMIT columnResizeFinished(column, sectionSize(column));
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton && _movingColumn >= 0)
    {
        finishMove(true);
        viewport()->setCursor(Qt::ArrowCursor);
        event->accept();
        return;
    }
    _movePressColumn = -1;
    if (event->button() == Qt::LeftButton)
    {
        const int filterColumn = _pressedFilterColumn;
        if (filterColumn >= 0 && filterColumnAt(pos) == filterColumn)
        {
            _pressedSortColumn = -1;
            _pressedFilterColumn = -1;
            Q_EMIT filterClicked(filterColumn, filterButtonRect(filterColumn));
        }
        else if (_pressedSortColumn >= 0 && sortButtonRect(_pressedSortColumn).contains(pos))
        {
            Q_EMIT sortClicked(_pressedSortColumn);
        }
        else if (_isCheckboxPressed && checkboxRect().contains(pos))
        {
            Q_EMIT selectAllClicked();
        }
    }
    _pressedSortColumn = -1;
    _pressedFilterColumn = -1;
    _isCheckboxPressed = false;
    event->accept();
}

void ShadTableHeader::mouseDoubleClickEvent(QMouseEvent* event)
{
    // 双击拖动把手：恢复自动宽度
    const int resizeColumn = event->button() == Qt::LeftButton ? resizeHandleAt(event->position().toPoint()) : -1;
    if (resizeColumn >= 0)
    {
        Q_EMIT columnResetRequested(resizeColumn);
        event->accept();
        return;
    }
    // 不交给 QHeaderView：双击分隔处会自动调整列宽
    // 快速连点时第二次按下以双击事件送达，按一次普通按下处理，排序按钮与全选框松开时照常触发
    mousePressEvent(event);
}

void ShadTableHeader::leaveEvent(QEvent* event)
{
    setHoveredSortColumn(-1);
    setHoveredFilterColumn(-1);
    // 拖动中光标可能移出表头，保持竖条直到松开
    if (_resizingColumn < 0)
    {
        setHoveredResizeColumn(-1);
    }
    QHeaderView::leaveEvent(event);
}

int ShadTableHeader::resizeEdge(int column) const
{
    const int position = sectionViewportPosition(column);
    return isRightToLeft() ? position : position + sectionSize(column);
}

int ShadTableHeader::resizeHandleAt(const QPoint& pos) const
{
    if (!_isResizeEnabled)
    {
        return -1;
    }
    // 多个边缘都在范围内时取最近的一个
    int result = -1;
    int bestDistance = kResizeHandleHalfWidth + 1;
    for (int column = 0; column < count(); ++column)
    {
        if (isSectionHidden(column) || _nonResizableColumns.contains(column))
        {
            continue;
        }
        const int distance = qAbs(pos.x() - resizeEdge(column));
        if (distance <= kResizeHandleHalfWidth && distance < bestDistance)
        {
            result = column;
            bestDistance = distance;
        }
    }
    return result;
}

void ShadTableHeader::setHoveredResizeColumn(int column)
{
    if (_hoveredResizeColumn == column)
    {
        return;
    }
    _hoveredResizeColumn = column;
    viewport()->update();
}

QList<int> ShadTableHeader::visibleColumns() const
{
    QList<int> columns;
    for (int visual = 0; visual < count(); ++visual)
    {
        const int column = logicalIndex(visual);
        if (!isSectionHidden(column))
        {
            columns.append(column);
        }
    }
    return columns;
}

int ShadTableHeader::moveSlotAt(const QPoint& pos) const
{
    const QList<int> columns = visibleColumns();
    for (int slot = 0; slot < columns.size(); ++slot)
    {
        const int center = sectionRect(columns.at(slot)).center().x();
        if (isRightToLeft() ? pos.x() > center : pos.x() < center)
        {
            return slot;
        }
    }
    return int(columns.size());
}

int ShadTableHeader::moveSlotEdge(int slot) const
{
    const QList<int> columns = visibleColumns();
    if (columns.isEmpty())
    {
        return 0;
    }
    if (slot >= columns.size())
    {
        return resizeEdge(columns.last());
    }
    const int column = columns.at(slot);
    const int position = sectionViewportPosition(column);
    return isRightToLeft() ? position + sectionSize(column) : position;
}

void ShadTableHeader::finishMove(bool apply)
{
    const int column = _movingColumn;
    const int slot = _moveSlot;
    _movingColumn = -1;
    _moveSlot = -1;
    _movePressColumn = -1;
    viewport()->update();
    const QList<int> columns = visibleColumns();
    if (!apply || column < 0 || slot < 0 || columns.isEmpty())
    {
        return;
    }
    const int from = visualIndex(column);
    const int slotVisual = slot < columns.size() ? visualIndex(columns.at(slot)) : visualIndex(columns.last()) + 1;
    const int to = slotVisual > from ? slotVisual - 1 : slotVisual;
    if (to != from)
    {
        moveSection(from, to);
    }
}

QRect ShadTableHeader::sortButtonRect(int column) const
{
    const QRect section = sectionRect(column);
    const int textWidth = ShadStyleHelper::textWidth(font(), headerText(column));
    const int buttonWidth = 2 * kButtonPaddingX + textWidth + kIconGap + kIconSize;
    const int top = (height() - kButtonHeight) / 2;
    // 表头对齐到结束侧时按钮靠结束侧，其余靠起始侧；按 LTR 计算后在区域内镜像
    const Qt::LayoutDirection direction = layoutDirection();
    const bool isEnd = ShadStyleHelper::logicalAlignment(direction, headerAlignment(column)).testFlag(Qt::AlignRight);
    const int left = isEnd ? section.right() + 1 - kCellPaddingX - buttonWidth : section.left() + kCellPaddingX;
    return ShadStyleHelper::visualRect(direction, section, QRect(left, top, buttonWidth, kButtonHeight));
}

QRect ShadTableHeader::filterButtonRect(int column) const
{
    const QRect section = sectionRect(column);
    const Qt::LayoutDirection direction = layoutDirection();
    const Qt::Alignment alignment = ShadStyleHelper::logicalAlignment(direction, headerAlignment(column));
    const int textWidth = ShadStyleHelper::textWidth(font(), headerText(column));
    int extent = isColumnSortable(column) ? 2 * kButtonPaddingX + textWidth + kIconGap + kIconSize : textWidth;
    const int maxExtent = qMax(0, section.width() - 2 * kCellPaddingX - kFilterButtonGap - kFilterButtonSize);
    // 居中的文字占满剩余宽度，按钮贴结束侧
    extent = alignment.testFlag(Qt::AlignHCenter) ? maxExtent : qMin(extent, maxExtent);
    const int offset = kCellPaddingX + extent + kFilterButtonGap;
    const int left = alignment.testFlag(Qt::AlignRight) ? section.right() + 1 - offset - kFilterButtonSize : section.left() + offset;
    return ShadStyleHelper::visualRect(direction, section, QRect(left, (height() - kFilterButtonSize) / 2, kFilterButtonSize, kFilterButtonSize));
}

int ShadTableHeader::filterColumnAt(const QPoint& pos) const
{
    for (const int column : _filterableColumns)
    {
        if (column < count() && !isSectionHidden(column) && filterButtonRect(column).contains(pos))
        {
            return column;
        }
    }
    return -1;
}

void ShadTableHeader::setHoveredFilterColumn(int column)
{
    if (_hoveredFilterColumn == column)
    {
        return;
    }
    _hoveredFilterColumn = column;
    viewport()->update();
}

QRect ShadTableHeader::checkboxRect() const
{
    if (_selectionColumn < 0 || _selectionColumn >= count() || isSectionHidden(_selectionColumn))
    {
        return QRect();
    }
    const QRect section = sectionRect(_selectionColumn);
    return ShadStyleHelper::visualRect(layoutDirection(), section, QRect(section.left() + kCellPaddingX, (height() - kCheckboxSize) / 2, kCheckboxSize, kCheckboxSize));
}

QRect ShadTableHeader::sectionRect(int column) const
{
    return QRect(sectionViewportPosition(column), 0, sectionSize(column), height());
}

QString ShadTableHeader::headerText(int column) const
{
    const QAbstractItemModel* headerModel = model();
    return headerModel != nullptr ? headerModel->headerData(column, Qt::Horizontal, Qt::DisplayRole).toString() : QString();
}

Qt::Alignment ShadTableHeader::headerAlignment(int column) const
{
    // 默认左对齐并垂直居中；模型可通过 TextAlignmentRole 指定（例如金额列右对齐）
    const QAbstractItemModel* headerModel = model();
    const QVariant value = headerModel != nullptr ? headerModel->headerData(column, Qt::Horizontal, Qt::TextAlignmentRole) : QVariant();
    Qt::Alignment alignment = value.isValid() ? Qt::Alignment(value.toInt()) : Qt::Alignment(Qt::AlignLeft);
    if ((alignment & Qt::AlignVertical_Mask) == 0)
    {
        alignment |= Qt::AlignVCenter;
    }
    return alignment;
}

void ShadTableHeader::setHoveredSortColumn(int column)
{
    if (_hoveredSortColumn == column)
    {
        return;
    }
    _hoveredSortColumn = column;
    viewport()->update();
}
