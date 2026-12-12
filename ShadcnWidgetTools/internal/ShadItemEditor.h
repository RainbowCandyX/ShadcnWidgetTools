#ifndef SHADITEMEDITOR_H
#define SHADITEMEDITOR_H

#include <QRect>

class QModelIndex;
class QWidget;

// 视图单元格的编辑器，组件库内部使用：整数为 ShadSpinBox，浮点数为 ShadDoubleSpinBox，其余为 ShadInput
namespace ShadItemEditor
{
    QWidget* create(QWidget* parent, const QModelIndex& index);
    QRect geometry(const QRect& cellRect);
} // namespace ShadItemEditor

#endif // SHADITEMEDITOR_H
