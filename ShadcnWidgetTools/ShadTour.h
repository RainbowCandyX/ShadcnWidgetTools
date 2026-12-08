#ifndef SHADTOUR_H
#define SHADTOUR_H

#include <QObject>
#include <QString>

#include "ShadDef.h"
#include "ShadProperty.h"

class QWidget;

class ShadTourPrivate;

class SHADCN_EXPORT ShadTour : public QObject
{
    Q_OBJECT
    SHAD_Q_CREATE(ShadTour)
    Q_PROPERTY(int currentStep READ getCurrentStep WRITE setCurrentStep NOTIFY currentStepChanged)
    Q_PROPERTY(bool maskVisible READ isMaskVisible WRITE setMaskVisible)
    Q_PROPERTY(bool maskClosable READ isMaskClosable WRITE setMaskClosable)
    Q_PROPERTY(int spotlightPadding READ getSpotlightPadding WRITE setSpotlightPadding)

    public:
        // 遮罩盖住 host->window() 以及步骤目标所在的其他可见窗口，卡片与镂空显示在当前步骤所在的窗口；host 同时是父对象
        explicit ShadTour(QWidget* host);
        ~ShadTour() override;

        // target 可以位于其他顶层窗口；target 为 nullptr 或其窗口不可见时卡片在当前窗口居中且不镂空
        // 目标所在的窗口可以在 stepAboutToShow 的槽里用 show 或 open 打开，不要用 exec
        int addStep(QWidget* target, const QString& title, const QString& description, ShadPlacementType::Side side = ShadPlacementType::Bottom, ShadPlacementType::Align align = ShadPlacementType::Center);
        void setStepText(int index, const QString& title, const QString& description);
        // 修改的是正在显示的步骤时立即按新目标重新定位
        void setStepTarget(int index, QWidget* target);
        void clearSteps();
        int stepCount() const;
        bool isActive() const;

        // 未激活时只记录，越界值忽略
        void setCurrentStep(int index);
        int getCurrentStep() const;

        void setMaskVisible(bool visible);
        bool isMaskVisible() const;

        void setMaskClosable(bool closable);
        bool isMaskClosable() const;

        void setSpotlightPadding(int padding);
        int getSpotlightPadding() const;

    public Q_SLOTS:
        // 每次 start 都会发出 currentStepChanged
        void start(int index = 0);
        void next();
        void previous();
        void close();

    Q_SIGNALS:
        // 切换到某一步、定位其目标之前发出，包括 start 的第一步；槽里可以打开或关闭窗口、调用 setStepTarget
        void stepAboutToShow(int index);
        void currentStepChanged(int index);
        void finished();
        void closed();
};

#endif // SHADTOUR_H
