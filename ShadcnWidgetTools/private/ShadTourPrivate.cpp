#include "ShadTourPrivate.h"

#include <QObject>
#include <QPoint>
#include <QRect>
#include <QScrollArea>
#include <QtCore/qnamespace.h>

#include "ShadStyleHelper.h"
#include "ShadTour.h"
#include "ShadTourCard.h"
#include "ShadTourOverlay.h"

ShadTourPrivate::ShadTourPrivate()
{
}

ShadTourPrivate::~ShadTourPrivate()
{
}

void ShadTourPrivate::createOverlay(QWidget* window)
{
    Q_Q(ShadTour);
    ShadTourOverlay* overlay = new ShadTourOverlay(window);
    _overlay = overlay;
    overlay->setMaskVisible(_isMaskVisible);
    overlay->setSpotlightPadding(_spotlightPadding);
    ShadTourCard* card = overlay->card();
    QObject::connect(card, &ShadTourCard::previousRequested, q, &ShadTour::previous);
    QObject::connect(card, &ShadTourCard::nextRequested, q, &ShadTour::next);
    QObject::connect(card, &ShadTourCard::closeRequested, q, &ShadTour::close);
    QObject::connect(overlay, &ShadTourOverlay::maskPressed, q, [this]()
    {
        if (_isMaskClosable)
        {
            finish(false);
        }
    });
}

void ShadTourPrivate::showStep(int index, bool animated)
{
    Q_Q(ShadTour);
    if (_overlay.isNull())
    {
        finish(false);
        return;
    }
    const Step step = _steps.at(index);
    if (!step.target.isNull())
    {
        scrollIntoView(step.target.data());
    }
    _currentStep = index;
    updateCard();
    _overlay->setTarget(step.target.data(), step.side, step.align, animated);
    Q_EMIT q->currentStepChanged(index);
}

void ShadTourPrivate::updateCard()
{
    if (_overlay.isNull() || _currentStep < 0 || _currentStep >= _steps.size())
    {
        return;
    }
    const Step& step = _steps.at(_currentStep);
    _overlay->card()->setContent(step.title, step.description, _currentStep, int(_steps.size()));
}

void ShadTourPrivate::scrollIntoView(QWidget* target)
{
    if (!target->isVisible())
    {
        return;
    }
    for (QWidget* widget = target->parentWidget(); widget != nullptr; widget = widget->parentWidget())
    {
        QScrollArea* scrollArea = qobject_cast<QScrollArea*>(widget);
        if (scrollArea != nullptr && scrollArea->widget() != nullptr && scrollArea->widget()->isAncestorOf(target))
        {
            const QRect targetRect(target->mapTo(scrollArea->viewport(), QPoint(0, 0)), target->size());
            if (!scrollArea->viewport()->rect().contains(targetRect))
            {
                scrollArea->ensureWidgetVisible(target);
            }
        }
        if (widget->isWindow())
        {
            break;
        }
    }
}

void ShadTourPrivate::finish(bool isCompleted)
{
    Q_Q(ShadTour);
    if (!_isActive)
    {
        return;
    }
    _isActive = false;
    ShadTourOverlay* overlay = _overlay.data();
    _overlay = nullptr;
    if (overlay != nullptr)
    {
        QObject::disconnect(overlay, nullptr, q, nullptr);
        QObject::disconnect(overlay->card(), nullptr, q, nullptr);
        ShadStyleHelper::clearFocusWithin(overlay);
        overlay->hide();
        overlay->deleteLater();
    }
    if (!_previousFocus.isNull() && _previousFocus->isVisible())
    {
        _previousFocus->setFocus(Qt::OtherFocusReason);
    }
    _previousFocus = nullptr;
    if (isCompleted)
    {
        Q_EMIT q->finished();
    }
    Q_EMIT q->closed();
}
