#include "ShadItemEditor.h"

#include <QMetaType>
#include <QModelIndex>
#include <QVariant>
#include <QWidget>
#include <QtCore/qnamespace.h>

#include <limits>

#include "ShadDoubleSpinBox.h"
#include "ShadInput.h"
#include "ShadSpinBox.h"
#include "ShadStyleHelper.h"

namespace
{
    constexpr int kCellInset = 2;
} // namespace

namespace ShadItemEditor
{
    QWidget* create(QWidget* parent, const QModelIndex& index)
    {
        switch (index.data(Qt::EditRole).userType())
        {
            case QMetaType::Int:
            case QMetaType::UInt:
            case QMetaType::LongLong:
            case QMetaType::ULongLong:
                {
                    ShadSpinBox* spinBox = new ShadSpinBox(parent);
                    spinBox->setRange(std::numeric_limits<int>::min(), std::numeric_limits<int>::max());
                    return spinBox;
                }
            case QMetaType::Double:
            case QMetaType::Float:
                {
                    ShadDoubleSpinBox* spinBox = new ShadDoubleSpinBox(parent);
                    spinBox->setRange(std::numeric_limits<double>::lowest(), std::numeric_limits<double>::max());
                    return spinBox;
                }
            default:
                break;
        }
        return new ShadInput(parent);
    }

    QRect geometry(const QRect& cellRect)
    {
        const int margin = ShadStyleHelper::kFocusRingWidth - kCellInset;
        return cellRect.adjusted(-margin, -margin, margin, margin);
    }
} // namespace ShadItemEditor
