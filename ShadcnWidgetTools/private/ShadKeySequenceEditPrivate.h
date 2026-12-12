#ifndef SHADKEYSEQUENCEEDITPRIVATE_H
#define SHADKEYSEQUENCEEDITPRIVATE_H

#include <QKeyCombination>
#include <QKeySequence>
#include <QList>
#include <QPoint>
#include <QRectF>
#include <QString>
#include <QStringList>
#include <QtCore/qnamespace.h>

#include "ShadProperty.h"

class QTimer;
class ShadKeySequenceEdit;

class ShadKeySequenceEditPrivate
{
    SHAD_D_CREATE(ShadKeySequenceEdit)

    public:
        ShadKeySequenceEditPrivate();
        ~ShadKeySequenceEditPrivate();

        // 只关心这四个修饰键，忽略小键盘等标志
        static Qt::KeyboardModifiers relevantModifiers(Qt::KeyboardModifiers modifiers);
        static bool isModifierKey(int key);

        // 结束侧清除按钮的区域（组件坐标），没有值或禁用时不显示
        QRectF clearButtonRect() const;
        bool isClearVisible() const;
        // 当前应显示的各段组合键
        QList<QStringList> displayChords() const;
        static QKeySequence truncated(const QKeySequence& sequence, int count);
        // 设置新值（只保留前 _maximumLength 段），变化时发出 keySequenceChanged
        void applySequence(const QKeySequence& sequence);
        // 达到 _maximumLength 段时立即完成，否则等待下一段
        void recordChord(QKeyCombination chord);
        void finishRecording();
        // 放弃录制进度，保留当前值
        void cancelRecording();
        void updateClearHover(const QPoint& pos);

        static constexpr int kMaximumLength = 4;

        QKeySequence _sequence;
        // 获得焦点时的值，Esc 时恢复
        QKeySequence _sequenceBeforeEdit;
        QString _placeholderText;
        Qt::KeyboardModifiers _pendingModifiers;
        int _maximumLength{1};
        // 已录制的段数，0 表示不在录制中
        int _recordedCount{0};
        QTimer* _finishTimer{nullptr};
        bool _isInvalid{false};
        bool _isClearHovered{false};
};

#endif // SHADKEYSEQUENCEEDITPRIVATE_H
