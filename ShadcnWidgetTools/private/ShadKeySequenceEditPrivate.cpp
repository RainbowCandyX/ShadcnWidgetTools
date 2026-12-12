#include "ShadKeySequenceEditPrivate.h"

#include <QKeyCombination>
#include <QTimer>
#include <QtGlobal>

#include "ShadKbd.h"
#include "ShadKeySequenceEdit.h"
#include "ShadStyleHelper.h"

namespace
{
    // 清除按钮 size-6，距边框 6px，与 ShadInput 的尾部按钮一致
    constexpr int kClearButtonSize = 24;
    constexpr int kClearRightGap = 6;
} // namespace

ShadKeySequenceEditPrivate::ShadKeySequenceEditPrivate()
{
}

ShadKeySequenceEditPrivate::~ShadKeySequenceEditPrivate()
{
}

Qt::KeyboardModifiers ShadKeySequenceEditPrivate::relevantModifiers(Qt::KeyboardModifiers modifiers)
{
    return modifiers & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
}

bool ShadKeySequenceEditPrivate::isModifierKey(int key)
{
    switch (key)
    {
        case Qt::Key_Shift:
        case Qt::Key_Control:
        case Qt::Key_Alt:
        case Qt::Key_AltGr:
        case Qt::Key_Meta:
        case Qt::Key_Super_L:
        case Qt::Key_Super_R:
        case Qt::Key_Hyper_L:
        case Qt::Key_Hyper_R:
        case Qt::Key_CapsLock:
            return true;
        default:
            break;
    }
    return false;
}

QRectF ShadKeySequenceEditPrivate::clearButtonRect() const
{
    Q_Q(const ShadKeySequenceEdit);
    // 按 LTR 计算，RTL 时镜像到左侧
    const int inset = 1 + ShadStyleHelper::kFocusRingWidth;
    const QRectF logicalRect(q->width() - inset - kClearRightGap - kClearButtonSize, (q->height() - kClearButtonSize) / 2.0, kClearButtonSize, kClearButtonSize);
    return ShadStyleHelper::visualRect(q->layoutDirection(), QRectF(q->rect()), logicalRect);
}

bool ShadKeySequenceEditPrivate::isClearVisible() const
{
    Q_Q(const ShadKeySequenceEdit);
    return !_sequence.isEmpty() && q->isEnabled();
}

QList<QStringList> ShadKeySequenceEditPrivate::displayChords() const
{
    Q_Q(const ShadKeySequenceEdit);
    QList<QStringList> chords;
    // 录制中按住修饰键时先显示修饰键，松开前还没有主键
    const bool hasPending = q->hasFocus() && _pendingModifiers != Qt::NoModifier;
    if (!hasPending || _recordedCount > 0)
    {
        for (int index = 0; index < _sequence.count(); ++index)
        {
            chords.append(ShadKbdGroup::keyTexts(_sequence[index]));
        }
    }
    if (hasPending)
    {
        chords.append(ShadKbdGroup::keyTexts(QKeyCombination(_pendingModifiers, Qt::Key(0))));
    }
    return chords;
}

QKeySequence ShadKeySequenceEditPrivate::truncated(const QKeySequence& sequence, int count)
{
    const QKeyCombination none = QKeyCombination::fromCombined(0);
    QKeyCombination chords[kMaximumLength] = {none, none, none, none};
    const int kept = qBound(0, count, qMin(kMaximumLength, sequence.count()));
    for (int index = 0; index < kept; ++index)
    {
        chords[index] = sequence[index];
    }
    return QKeySequence(chords[0], chords[1], chords[2], chords[3]);
}

void ShadKeySequenceEditPrivate::applySequence(const QKeySequence& sequence)
{
    Q_Q(ShadKeySequenceEdit);
    const QKeySequence limited = truncated(sequence, _maximumLength);
    if (limited == _sequence)
    {
        q->update();
        return;
    }
    _sequence = limited;
    _isClearHovered = false;
    q->update();
    Q_EMIT q->keySequenceChanged(_sequence);
}

void ShadKeySequenceEditPrivate::recordChord(QKeyCombination chord)
{
    const QKeyCombination none = QKeyCombination::fromCombined(0);
    QKeyCombination chords[kMaximumLength] = {none, none, none, none};
    const int kept = qMin(_recordedCount, qMin(_sequence.count(), kMaximumLength - 1));
    for (int index = 0; index < kept; ++index)
    {
        chords[index] = _sequence[index];
    }
    chords[kept] = chord;
    _recordedCount = kept + 1;
    applySequence(QKeySequence(chords[0], chords[1], chords[2], chords[3]));
    if (_recordedCount >= _maximumLength)
    {
        finishRecording();
        return;
    }
    _finishTimer->start();
}

void ShadKeySequenceEditPrivate::finishRecording()
{
    Q_Q(ShadKeySequenceEdit);
    if (_recordedCount == 0)
    {
        return;
    }
    cancelRecording();
    _sequenceBeforeEdit = _sequence;
    q->update();
    Q_EMIT q->editingFinished();
}

void ShadKeySequenceEditPrivate::cancelRecording()
{
    _finishTimer->stop();
    _recordedCount = 0;
}

void ShadKeySequenceEditPrivate::updateClearHover(const QPoint& pos)
{
    Q_Q(ShadKeySequenceEdit);
    const bool isHovered = isClearVisible() && clearButtonRect().contains(pos);
    if (isHovered == _isClearHovered)
    {
        return;
    }
    _isClearHovered = isHovered;
    q->setCursor(isHovered ? Qt::PointingHandCursor : Qt::ArrowCursor);
    q->update();
}
