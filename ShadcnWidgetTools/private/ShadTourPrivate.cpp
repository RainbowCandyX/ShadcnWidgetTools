#include "ShadTourPrivate.h"

#include <QList>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QRect>
#include <QScrollArea>
#include <QWidget>
#include <QtCore/qnamespace.h>

#include <utility>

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

ShadTourOverlay* ShadTourPrivate::createOverlay(QWidget* window, bool current)
{
    Q_Q(ShadTour);
    ShadTourOverlay* overlay = new ShadTourOverlay(window);
    overlay->setMaskVisible(_isMaskVisible);
    overlay->setSpotlightPadding(_spotlightPadding);
    overlay->setCurrent(current);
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
    QObject::connect(overlay, &ShadTourOverlay::windowHidden, q, [this, overlay]() { handleWindowHidden(overlay); });
    QObject::connect(overlay, &QObject::destroyed, q, [this](QObject* object) { handleOverlayDestroyed(object); });
    _overlays.append(overlay);
    overlay->show();
    overlay->bringToFront();
    return overlay;
}

ShadTourOverlay* ShadTourPrivate::overlayFor(QWidget* window) const
{
    for (const QPointer<ShadTourOverlay>& overlay : _overlays)
    {
        if (!overlay.isNull() && overlay->parentWidget() == window)
        {
            return overlay.data();
        }
    }
    return nullptr;
}

ShadTourOverlay* ShadTourPrivate::syncOverlays(QWidget* currentWindow)
{
    _overlays.removeIf([](const QPointer<ShadTourOverlay>& overlay) { return overlay.isNull(); });
    QList<QWidget*> windows;
    QWidget* hostWindow = _host.isNull() ? nullptr : _host->window();
    if (hostWindow != nullptr && hostWindow->isVisible())
    {
        windows.append(hostWindow);
    }
    for (const Step& step : std::as_const(_steps))
    {
        QWidget* window = step.target.isNull() ? nullptr : step.target->window();
        if (window != nullptr && window->isVisible() && !windows.contains(window))
        {
            windows.append(window);
        }
    }
    if (!windows.contains(currentWindow))
    {
        windows.append(currentWindow);
    }
    ShadTourOverlay* currentOverlay = nullptr;
    for (QWidget* window : std::as_const(windows))
    {
        ShadTourOverlay* overlay = overlayFor(window);
        if (overlay == nullptr)
        {
            overlay = createOverlay(window, false);
        }
        if (window == currentWindow)
        {
            currentOverlay = overlay;
        }
    }
    return currentOverlay;
}

void ShadTourPrivate::removeOverlay(ShadTourOverlay* overlay)
{
    _overlays.removeIf([overlay](const QPointer<ShadTourOverlay>& item) { return item.isNull() || item.data() == overlay; });
    if (_overlay.data() == overlay)
    {
        _overlay = nullptr;
    }
    releaseOverlay(overlay);
}

void ShadTourPrivate::releaseOverlay(ShadTourOverlay* overlay)
{
    Q_Q(ShadTour);
    QObject::disconnect(overlay, nullptr, q, nullptr);
    QObject::disconnect(overlay->card(), nullptr, q, nullptr);
    ShadStyleHelper::clearFocusWithin(overlay);
    overlay->hide();
    overlay->deleteLater();
}

bool ShadTourPrivate::activateOverlay(ShadTourOverlay* overlay)
{
    if (_overlay.data() == overlay)
    {
        return false;
    }
    if (!_overlay.isNull())
    {
        _overlay->setCurrent(false);
    }
    _overlay = overlay;
    overlay->setCurrent(true);
    overlay->bringToFront();
    QWidget* window = overlay->window();
    window->raise();
    window->activateWindow();
    overlay->card()->setFocus(Qt::PopupFocusReason);
    return true;
}

QWidget* ShadTourPrivate::resolveWindow(QWidget* target) const
{
    if (target != nullptr && target->window()->isVisible())
    {
        return target->window();
    }
    QWidget* currentWindow = _overlay.isNull() ? nullptr : _overlay->window();
    if (currentWindow != nullptr && currentWindow->isVisible())
    {
        return currentWindow;
    }
    return _host.isNull() ? nullptr : _host->window();
}

void ShadTourPrivate::handleWindowHidden(ShadTourOverlay* overlay)
{
    if (!_isActive)
    {
        return;
    }
    const bool isCurrent = _overlay.data() == overlay;
    removeOverlay(overlay);
    if (isCurrent && _aboutToShowDepth == 0)
    {
        finish(false);
    }
}

void ShadTourPrivate::handleOverlayDestroyed(QObject* object)
{
    if (static_cast<QObject*>(_overlay.data()) == object)
    {
        _overlay = nullptr;
    }
    _overlays.removeIf([object](const QPointer<ShadTourOverlay>& overlay) { return overlay.isNull() || static_cast<QObject*>(overlay.data()) == object; });
    if (_isActive && _overlay.isNull() && _aboutToShowDepth == 0)
    {
        finish(false);
    }
}

void ShadTourPrivate::showStep(int index, bool animated)
{
    Q_Q(ShadTour);
    const int serial = ++_showSerial;
    const QPointer<ShadTour> guard(q);
    ++_aboutToShowDepth;
    Q_EMIT q->stepAboutToShow(index);
    if (guard.isNull())
    {
        return;
    }
    --_aboutToShowDepth;
    if (!_isActive || serial != _showSerial)
    {
        return;
    }
    if (index < 0 || index >= _steps.size())
    {
        if (_overlay.isNull())
        {
            finish(false);
        }
        return;
    }
    _currentStep = index;
    if (!placeStep(animated))
    {
        return;
    }
    Q_EMIT q->currentStepChanged(index);
}

bool ShadTourPrivate::placeStep(bool animated)
{
    const Step step = _steps.at(_currentStep);
    QWidget* target = step.target.data();
    QWidget* window = resolveWindow(target);
    if (window == nullptr)
    {
        finish(false);
        return false;
    }
    ShadTourOverlay* overlay = syncOverlays(window);
    const bool isSwitched = activateOverlay(overlay);
    if (target != nullptr)
    {
        scrollIntoView(target);
    }
    updateCard();
    overlay->setTarget(target, step.side, step.align, animated && !isSwitched);
    return true;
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
    const QList<QPointer<ShadTourOverlay>> overlays = _overlays;
    _overlays.clear();
    _overlay = nullptr;
    for (const QPointer<ShadTourOverlay>& overlay : overlays)
    {
        if (!overlay.isNull())
        {
            releaseOverlay(overlay.data());
        }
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
