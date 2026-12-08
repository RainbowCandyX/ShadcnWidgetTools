#ifndef SHADTOURPRIVATE_H
#define SHADTOURPRIVATE_H

#include <QList>
#include <QObject>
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

        ShadTourOverlay* createOverlay(QWidget* window, bool current);
        ShadTourOverlay* overlayFor(QWidget* window) const;
        // 给 host 所在窗口与步骤目标所在的可见窗口补建非当前遮罩，返回 currentWindow 上的遮罩
        ShadTourOverlay* syncOverlays(QWidget* currentWindow);
        void removeOverlay(ShadTourOverlay* overlay);
        void releaseOverlay(ShadTourOverlay* overlay);
        // 返回是否切换到了另一个窗口
        bool activateOverlay(ShadTourOverlay* overlay);
        QWidget* resolveWindow(QWidget* target) const;
        void handleWindowHidden(ShadTourOverlay* overlay);
        void handleOverlayDestroyed(QObject* object);
        void showStep(int index, bool animated);
        // 按当前步骤的目标摆放卡片与镂空，失败时结束引导并返回 false
        bool placeStep(bool animated);
        void updateCard();
        void scrollIntoView(QWidget* target);
        void finish(bool isCompleted);

        QList<Step> _steps;
        QPointer<QWidget> _host;
        QList<QPointer<ShadTourOverlay>> _overlays;
        QPointer<ShadTourOverlay> _overlay;
        QPointer<QWidget> _previousFocus;
        int _currentStep{0};
        int _spotlightPadding{kDefaultSpotlightPadding};
        // 每次 showStep 加一，用于发现 stepAboutToShow 的槽里发生的嵌套切换
        int _showSerial{0};
        // 大于 0 表示正在发出 stepAboutToShow
        int _aboutToShowDepth{0};
        bool _isMaskVisible{true};
        bool _isMaskClosable{false};
        bool _isActive{false};
};

#endif // SHADTOURPRIVATE_H
