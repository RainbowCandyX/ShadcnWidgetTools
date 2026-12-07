#ifndef HEXVIEWPAGE_H
#define HEXVIEWPAGE_H

#include "ExampleBasePage.h"

class QWidget;

class HexViewPage : public ExampleBasePage
{
    Q_OBJECT

    public:
        explicit HexViewPage(QWidget* parent = nullptr);
        ~HexViewPage() override;
};

#endif // HEXVIEWPAGE_H
