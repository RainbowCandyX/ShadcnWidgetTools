#ifndef SHADMOTION_H
#define SHADMOTION_H

#include <QAbstractAnimation>

#include "ShadTheme.h"

namespace ShadMotion
{
    // 启动一次性动画，减少动画时直接到达终点
    inline void start(QAbstractAnimation* animation)
    {
        animation->start();
        if (shadTheme->isReducedMotion() && animation->state() == QAbstractAnimation::Running)
        {
            animation->setCurrentTime(animation->direction() == QAbstractAnimation::Forward ? animation->duration() : 0);
        }
    }
} // namespace ShadMotion

#endif // SHADMOTION_H
