#ifndef TOURPAGE_H
#define TOURPAGE_H

#include "ExampleBasePage.h"

class QWidget;
class ShadDialog;

class TourPage : public ExampleBasePage
{
    Q_OBJECT

    public:
        explicit TourPage(QWidget* parent = nullptr);
        ~TourPage() override;

    private:
        ShadDialog* _crossDialog{nullptr};
};

#endif // TOURPAGE_H
