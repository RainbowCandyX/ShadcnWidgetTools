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
        // 遮罩盖住 host->window()，host 同时是父对象
        explicit ShadTour(QWidget* host);
        ~ShadTour() override;

        // target 为 nullptr 时卡片在窗口居中且不镂空
        int addStep(QWidget* target, const QString& title, const QString& description, ShadPlacementType::Side side = ShadPlacementType::Bottom, ShadPlacementType::Align align = ShadPlacementType::Center);
        void setStepText(int index, const QString& title, const QString& description);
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
        void currentStepChanged(int index);
        void finished();
        void closed();
};

#endif // SHADTOUR_H
