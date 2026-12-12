#include "ShadTableRowHeader.h"

#include <QAbstractItemModel>
#include <QColor>
#include <QFont>
#include <QPaintEvent>
#include <QPainter>
#include <QRect>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include "ShadStyleHelper.h"
#include "ShadTheme.h"

namespace
{
    // 对应 px-2
    constexpr int kCellPaddingX = 8;
    constexpr int kMinimumWidth = 32;
} // namespace

ShadTableRowHeader::ShadTableRowHeader(QWidget* parent)
    : QHeaderView(Qt::Vertical, parent)
{
    setSectionsClickable(false);
    setSectionsMovable(false);
    setHighlightSections(false);
    setSectionResizeMode(QHeaderView::Fixed);
    setMinimumSectionSize(0);
    viewport()->setAutoFillBackground(false);
    ShadStyleHelper::applyFont(this, 14, QFont::Normal);
    connect(shadTheme, &ShadTheme::themeChanged, this, [this]() { viewport()->update(); });
}

ShadTableRowHeader::~ShadTableRowHeader()
{
}

QSize ShadTableRowHeader::sizeHint() const
{
    const int rows = count();
    const int textWidth = rows > 0 ? ShadStyleHelper::textWidth(font(), rowText(rows - 1)) : 0;
    return QSize(qMax(kMinimumWidth, textWidth + 2 * kCellPaddingX), QHeaderView::sizeHint().height());
}

void ShadTableRowHeader::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    // 不调用 QHeaderView::paintEvent，避免绘制原生样式的表头背景
    QPainter painter(viewport());
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.setFont(font());
    const QColor border = shadTheme->getColor(ShadThemeType::Border);
    const int width = viewport()->width();
    const int rows = count();
    for (int row = 0; row < rows; ++row)
    {
        if (isSectionHidden(row))
        {
            continue;
        }
        const QRect rect(0, sectionViewportPosition(row), width, sectionSize(row));
        if (rect.bottom() < 0 || rect.top() > viewport()->height())
        {
            continue;
        }
        painter.setPen(shadTheme->getColor(ShadThemeType::MutedForeground));
        painter.drawText(rect, Qt::AlignCenter, rowText(row));
        if (row < rows - 1)
        {
            painter.fillRect(QRect(0, rect.bottom(), width, 1), border);
        }
    }
    painter.fillRect(QRect(isRightToLeft() ? 0 : width - 1, 0, 1, viewport()->height()), border);
}

QString ShadTableRowHeader::rowText(int row) const
{
    const QAbstractItemModel* headerModel = model();
    return headerModel != nullptr ? headerModel->headerData(row, Qt::Vertical, Qt::DisplayRole).toString() : QString();
}
