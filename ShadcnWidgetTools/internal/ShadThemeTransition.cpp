#include "ShadThemeTransition.h"

#include <QApplication>
#include <QCoreApplication>
#include <QEasingCurve>
#include <QList>
#include <QMetaObject>
#include <QPaintEvent>
#include <QPainter>
#include <QSize>
#include <QtCore/qnamespace.h>

#include "ShadFrameAnimation.h"

ShadThemeTransition::ShadThemeTransition(QWidget* window, const QPixmap& snapshot, int duration)
    : QWidget(window), _snapshot(snapshot)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
    setGeometry(window->rect());
    raise();
    show();
    QMetaObject::invokeMethod(this, [this]() { raise(); }, Qt::QueuedConnection);
    _animation = new ShadFrameAnimation(this);
    _animation->setStartValue(0.0);
    _animation->setEndValue(1.0);
    _animation->setDuration(duration);
    _animation->setEasingCurve(QEasingCurve::InOutQuad);
    connect(_animation, &ShadFrameAnimation::valueChanged, this, [this](qreal value)
    {
        _progress = value;
        update();
    });
    connect(_animation, &ShadFrameAnimation::finished, this, [this]() { finish(); });
    _animation->start();
}

ShadThemeTransition::~ShadThemeTransition()
{
}

void ShadThemeTransition::start(int duration)
{
    if (qobject_cast<QApplication*>(QCoreApplication::instance()) == nullptr)
    {
        return;
    }
    const QList<QWidget*> windows = QApplication::topLevelWidgets();
    for (QWidget* window : windows)
    {
        const Qt::WindowType type = window->windowType();
        if ((type != Qt::Window && type != Qt::Dialog && type != Qt::Sheet) || !window->isVisible() || window->isMinimized() || window->size().isEmpty())
        {
            continue;
        }
        const QPixmap snapshot = window->grab();
        const QList<ShadThemeTransition*> previous = window->findChildren<ShadThemeTransition*>(Qt::FindDirectChildrenOnly);
        for (ShadThemeTransition* transition : previous)
        {
            transition->finish();
        }
        new ShadThemeTransition(window, snapshot, duration);
    }
}

void ShadThemeTransition::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setOpacity(1.0 - _progress);
    painter.drawPixmap(0, 0, _snapshot);
}

void ShadThemeTransition::finish()
{
    _animation->stop();
    hide();
    deleteLater();
}
