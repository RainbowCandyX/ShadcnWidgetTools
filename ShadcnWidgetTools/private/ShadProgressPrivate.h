#ifndef SHADPROGRESSPRIVATE_H
#define SHADPROGRESSPRIVATE_H

#include <QString>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include "ShadProperty.h"

class QVariantAnimation;
class ShadProgress;
class ShadTransition;

class ShadProgressPrivate
{
    SHAD_D_CREATE(ShadProgress)

    public:
        ShadProgressPrivate();
        ~ShadProgressPrivate();

        // 显式开启，或最小值等于最大值
        bool isBusy() const;
        qreal ratio() const;
        QString formatText(int value) const;
        // 取最小值与最大值两种文字中较宽的一个，数值变化时轨道长度不变
        int reservedTextWidth() const;
        void updateBusyAnimation(bool isShown);

        int _value{0};
        int _minimum{0};
        int _maximum{100};
        bool _isIndeterminate{false};
        bool _isTextVisible{false};
        bool _isInvertedAppearance{false};
        QString _format{QStringLiteral("%p%")};
        Qt::Orientation _orientation{Qt::Horizontal};
        // 当前显示比例 0 到 1，对应 transition-all
        ShadTransition* _valueTransition{nullptr};
        QVariantAnimation* _busyAnimation{nullptr};
        qreal _busyProgress{0.0};
};

#endif // SHADPROGRESSPRIVATE_H
