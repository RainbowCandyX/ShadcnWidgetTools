#include "ShadTour.h"

#include <QApplication>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include <utility>

#include "ShadTourCard.h"
#include "ShadTourOverlay.h"
#include "ShadTourPrivate.h"

ShadTour::ShadTour(QWidget* host)
    : QObject(host), d_ptr(new ShadTourPrivate())
{
    Q_D(ShadTour);
    d->q_ptr = this;
    d->_host = host;
}

ShadTour::~ShadTour()
{
    Q_D(ShadTour);
    const QList<QPointer<ShadTourOverlay>> overlays = d->_overlays;
    d->_overlays.clear();
    d->_overlay = nullptr;
    for (const QPointer<ShadTourOverlay>& overlay : overlays)
    {
        if (!overlay.isNull())
        {
            QObject::disconnect(overlay.data(), nullptr, this, nullptr);
            QObject::disconnect(overlay->card(), nullptr, this, nullptr);
            delete overlay.data();
        }
    }
}

int ShadTour::addStep(QWidget* target, const QString& title, const QString& description, ShadPlacementType::Side side, ShadPlacementType::Align align)
{
    Q_D(ShadTour);
    ShadTourPrivate::Step step;
    step.target = target;
    step.title = title;
    step.description = description;
    step.side = side;
    step.align = align;
    d->_steps.append(step);
    d->updateCard();
    return int(d->_steps.size()) - 1;
}

void ShadTour::setStepText(int index, const QString& title, const QString& description)
{
    Q_D(ShadTour);
    if (index < 0 || index >= d->_steps.size())
    {
        return;
    }
    d->_steps[index].title = title;
    d->_steps[index].description = description;
    if (index == d->_currentStep)
    {
        d->updateCard();
    }
}

void ShadTour::setStepTarget(int index, QWidget* target)
{
    Q_D(ShadTour);
    if (index < 0 || index >= d->_steps.size())
    {
        return;
    }
    d->_steps[index].target = target;
    if (d->_isActive && index == d->_currentStep && d->_aboutToShowDepth == 0)
    {
        d->placeStep(true);
    }
}

void ShadTour::clearSteps()
{
    Q_D(ShadTour);
    close();
    d->_steps.clear();
    d->_currentStep = 0;
}

int ShadTour::stepCount() const
{
    Q_D(const ShadTour);
    return int(d->_steps.size());
}

bool ShadTour::isActive() const
{
    Q_D(const ShadTour);
    return d->_isActive;
}

void ShadTour::setCurrentStep(int index)
{
    Q_D(ShadTour);
    if (index < 0 || index >= d->_steps.size() || index == d->_currentStep)
    {
        return;
    }
    if (d->_isActive)
    {
        d->showStep(index, true);
        return;
    }
    d->_currentStep = index;
    Q_EMIT currentStepChanged(index);
}

int ShadTour::getCurrentStep() const
{
    Q_D(const ShadTour);
    return d->_currentStep;
}

void ShadTour::setMaskVisible(bool visible)
{
    Q_D(ShadTour);
    d->_isMaskVisible = visible;
    for (const QPointer<ShadTourOverlay>& overlay : std::as_const(d->_overlays))
    {
        if (!overlay.isNull())
        {
            overlay->setMaskVisible(visible);
        }
    }
}

bool ShadTour::isMaskVisible() const
{
    Q_D(const ShadTour);
    return d->_isMaskVisible;
}

void ShadTour::setMaskClosable(bool closable)
{
    Q_D(ShadTour);
    d->_isMaskClosable = closable;
}

bool ShadTour::isMaskClosable() const
{
    Q_D(const ShadTour);
    return d->_isMaskClosable;
}

void ShadTour::setSpotlightPadding(int padding)
{
    Q_D(ShadTour);
    const int spotlightPadding = qMax(0, padding);
    if (d->_spotlightPadding == spotlightPadding)
    {
        return;
    }
    d->_spotlightPadding = spotlightPadding;
    for (const QPointer<ShadTourOverlay>& overlay : std::as_const(d->_overlays))
    {
        if (!overlay.isNull())
        {
            overlay->setSpotlightPadding(spotlightPadding);
        }
    }
}

int ShadTour::getSpotlightPadding() const
{
    Q_D(const ShadTour);
    return d->_spotlightPadding;
}

void ShadTour::start(int index)
{
    Q_D(ShadTour);
    QWidget* window = d->_host.isNull() ? nullptr : d->_host->window();
    if (window == nullptr || index < 0 || index >= d->_steps.size())
    {
        return;
    }
    if (d->_isActive)
    {
        d->showStep(index, true);
        return;
    }
    d->_previousFocus = QApplication::focusWidget();
    d->_isActive = true;
    ShadTourOverlay* overlay = d->createOverlay(window, true);
    d->_overlay = overlay;
    overlay->card()->setFocus(Qt::PopupFocusReason);
    d->showStep(index, false);
}

void ShadTour::next()
{
    Q_D(ShadTour);
    if (!d->_isActive)
    {
        return;
    }
    if (d->_currentStep + 1 >= d->_steps.size())
    {
        d->finish(true);
        return;
    }
    d->showStep(d->_currentStep + 1, true);
}

void ShadTour::previous()
{
    Q_D(ShadTour);
    if (!d->_isActive || d->_currentStep <= 0)
    {
        return;
    }
    d->showStep(d->_currentStep - 1, true);
}

void ShadTour::close()
{
    Q_D(ShadTour);
    d->finish(false);
}
