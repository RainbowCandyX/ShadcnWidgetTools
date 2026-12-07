#ifndef SHADTOURPRIVATE_H
#define SHADTOURPRIVATE_H

#include <QList>
#include <QPointer>
#include <QString>
#include <QWidget>

#include "ShadDef.h"
#include "ShadProperty.h"

class ShadTour;
class ShadTourOverlay;

class ShadTourPrivate
{
    SHAD_D_CREATE(ShadTour)

    public:
        ShadTourPrivate();
        ~ShadTourPrivate();

        static constexpr int kDefaultSpotlightPadding = 4;

        struct Step
        {
            QPointer<QWidget> target;
            QString title;
            QString description;
            ShadPlacementType::Side side{ShadPlacementType::Bottom};
            ShadPlacementType::Align align{ShadPlacementType::Center};
        };

        void createOverlay(QWidget* window);
        void showStep(int index, bool animated);
        void updateCard();
        void scrollIntoView(QWidget* target);
        void finish(bool isCompleted);

        QList<Step> _steps;
        QPointer<QWidget> _host;
        QPointer<ShadTourOverlay> _overlay;
        QPointer<QWidget> _previousFocus;
        int _currentStep{0};
        int _spotlightPadding{kDefaultSpotlightPadding};
        bool _isMaskVisible{true};
        bool _isMaskClosable{false};
        bool _isActive{false};
};

#endif // SHADTOURPRIVATE_H
