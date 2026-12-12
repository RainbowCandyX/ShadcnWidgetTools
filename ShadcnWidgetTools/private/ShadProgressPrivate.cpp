#include "ShadProgressPrivate.h"

#include <QAbstractAnimation>
#include <QEasingCurve>
#include <QObject>
#include <QVariant>
#include <QVariantAnimation>

#include "ShadProgress.h"
#include "ShadStyleHelper.h"

namespace
{
    constexpr int kBusyDurationMs = 1500;
} // namespace

ShadProgressPrivate::ShadProgressPrivate()
{
}

ShadProgressPrivate::~ShadProgressPrivate()
{
}

bool ShadProgressPrivate::isBusy() const
{
    return _isIndeterminate || _minimum == _maximum;
}

qreal ShadProgressPrivate::ratio() const
{
    if (_minimum == _maximum)
    {
        return 0.0;
    }
    return (static_cast<qreal>(_value) - _minimum) / (static_cast<qreal>(_maximum) - _minimum);
}

QString ShadProgressPrivate::formatText(int value) const
{
    const qint64 totalSteps = static_cast<qint64>(_maximum) - _minimum;
    const qint64 percent = totalSteps > 0 ? (static_cast<qint64>(value) - _minimum) * 100 / totalSteps : 0;
    QString text = _format;
    text.replace(QStringLiteral("%p"), QString::number(percent));
    text.replace(QStringLiteral("%v"), QString::number(value));
    text.replace(QStringLiteral("%m"), QString::number(totalSteps));
    return text;
}

int ShadProgressPrivate::reservedTextWidth() const
{
    Q_Q(const ShadProgress);
    return qMax(ShadStyleHelper::textWidth(q->font(), formatText(_minimum)), ShadStyleHelper::textWidth(q->font(), formatText(_maximum)));
}

void ShadProgressPrivate::updateBusyAnimation(bool isShown)
{
    Q_Q(ShadProgress);
    if (!isBusy() || !isShown)
    {
        if (_busyAnimation != nullptr)
        {
            _busyAnimation->stop();
        }
        return;
    }
    if (_busyAnimation == nullptr)
    {
        _busyAnimation = new QVariantAnimation(q);
        _busyAnimation->setStartValue(0.0);
        _busyAnimation->setEndValue(1.0);
        _busyAnimation->setDuration(kBusyDurationMs);
        _busyAnimation->setLoopCount(-1);
        _busyAnimation->setEasingCurve(QEasingCurve::InOutSine);
        QObject::connect(_busyAnimation, &QVariantAnimation::valueChanged, q, [this, q](const QVariant& value)
        {
            _busyProgress = value.toReal();
            q->update();
        });
    }
    if (_busyAnimation->state() != QAbstractAnimation::Running)
    {
        _busyAnimation->start();
    }
}
